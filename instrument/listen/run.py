import concurrent.futures
import importlib
import json
import os
import pathlib
import subprocess
import sys

import numpy as np
import soundfile as sf

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here / 'scores')]
import check
import ear
import loud

tool, package, out = sys.argv[1], *map(pathlib.Path, sys.argv[2:4])
score = importlib.import_module(sys.argv[4] if len(sys.argv) > 4 else 'own')
for folder in ('scores', 'work', 'files', 'pictures', 'logs'):
    (out / folder).mkdir(parents=True, exist_ok=True)
takes = list(score.takes())
usb = '--usb-audio' in subprocess.run([tool, 'help'], capture_output=True, text=True).stdout


def play(take):
    steps, work = out / 'scores' / f'{take.name}.steps', out / 'work' / take.name
    steps.write_text(take.text())
    done = subprocess.run([tool, package, 'listen', steps, '--json', '--out', work, *['--strict'] * take.strict, *['--usb-audio'] * (take.usb_audio and usb)], capture_output=True, text=True)
    (out / 'logs' / f'{take.name}.txt').write_text(done.stdout + done.stderr[-3000:])
    return done.returncode, json.loads(done.stdout) if done.stdout.strip() else {}


with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('PLAYERS', os.cpu_count() if os.environ.get('GITHUB_ACTIONS') else 2))) as pool:
    results = list(pool.map(play, takes))
reference = json.loads((here / 'reference.json').read_text())
report, wrong = {}, 0
for take, (code, told) in zip(takes, results):
    path = out / 'work' / take.name / f'{take.name}.wav'
    faults = [f'halted: {told.get("halted")}'] * bool(told.get('halted')) + [f'the tool could not play it, {code}'] * (code > 1 or not told)
    if path.exists():
        found = check.examine(path, take.bpm, getattr(take, 'starts', ()), getattr(take, 'scale', ()), wide=getattr(take, 'wide', False))
        faults += check.faults(found)
        sound, rate = sf.read(path, always_2d=True)
        volume = loud.measure(sound, rate)
        found['lufs'] = volume['integrated']
        found['bands'] = ear.bands(sound, rate)
        found['width'] = {name: ear.width(sound, rate, low, high) for name, low, high in (('low', 20, 120), ('middle', 300, 3000), ('high', 3000, 14000))}
        beside = reference.get(take.name)
        if beside:
            found['against FMini-1'] = {name: round(found['bands'][name] - found['lufs'] - value, 1) for name, value in beside['bands'].items()}
            found['louder than FMini-1 as it left the keyboard, dB'] = round(found['lufs'] - beside['lufs'], 1)
        if beside or getattr(take, 'keep', False):
            loud.save(out / 'files' / f'{take.name}--smk-420.opus', sound, rate, loud.gain_for(volume))
            loud.save_mp3(out / 'files' / f'{take.name}--smk-420.mp3', sound, rate, loud.gain_for(volume))
    else:
        found, faults = {}, faults + ['no recording']
    if told.get('missed'):
        faults.append(f'{told["missed"]} audio blocks missed')
    if take.usb_audio:
        found['usb audio'] = told.get('usb_audio', 'not measured')
        gaps = [event.get('usb_empty', 0) + event.get('usb_underruns', 0) for event in told.get('events', [])]
        if any(gaps):
            faults.append(f'{sum(gaps)} USB audio gaps while it played')
    report[take.name] = {'faults': faults, **found}
    wrong += len(faults)
    print(f'{take.name}: {"; ".join(faults) or "ok"}')
    print('   ', json.dumps(found))
for image in (out / 'work').glob('*/*.png'):
    image.rename(out / 'pictures' / image.name)
(out / 'report.json').write_text(json.dumps(report, indent=1))
print(f'{wrong} faults in {len(takes)} takes')
sys.exit(wrong > 0)
