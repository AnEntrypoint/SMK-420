import concurrent.futures
import importlib
import json
import os
import pathlib
import re
import subprocess
import sys

import numpy as np
import soundfile as sf

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here / 'scores')]
import check
import ear

player, package, modules, out = sys.argv[1], *map(pathlib.Path, sys.argv[2:5])
score = importlib.import_module(sys.argv[5] if len(sys.argv) > 5 else 'own')
for folder in ('scores', 'work', 'files', 'pictures', 'logs'):
    (out / folder).mkdir(parents=True, exist_ok=True)
flash = out / 'flash.bin'
subprocess.run([player, 'prepare', package, modules, flash, out / 'work'], check=True)
takes = list(score.takes())


def play(take):
    text, work = out / 'scores' / f'{take.name}.txt', out / 'work' / take.name
    text.write_text(take.text())
    done = subprocess.run([player, package, text, work, '--flash', flash, *['--strict'] * take.strict, *['--usb-audio'] * take.usb_audio], capture_output=True, text=True)
    (out / 'logs' / f'{take.name}.txt').write_text(done.stdout + done.stderr[-3000:])
    return done.returncode, done.stdout


def loudness(path):
    text = subprocess.run(['ffmpeg', '-hide_banner', '-nostats', '-i', path, '-af', 'ebur128=peak=true', '-f', 'null', '-'], capture_output=True, text=True).stderr
    summary = text[text.rindex('Summary:'):]
    return float(summary.split('I:')[1].split()[0])


with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    results = list(pool.map(play, takes))
reference = json.loads((here / 'reference.json').read_text())
report, wrong = {}, 0
for take, (code, text) in zip(takes, results):
    path = out / 'work' / take.name / f'{take.name}.wav'
    faults = [f'player ended with {code}'] * (code != 0)
    if path.exists():
        found = check.examine(path, take.bpm, getattr(take, 'starts', ()), getattr(take, 'scale', ()))
        faults += check.faults(found)
        found['lufs'] = loudness(path)
        sound = sf.read(path, always_2d=True)[0]
        found['bands'] = ear.bands(sound, check.RATE)
        found['width'] = {name: ear.width(sound, check.RATE, low, high) for name, low, high in (('low', 20, 120), ('middle', 300, 3000), ('high', 3000, 14000))}
        beside = reference.get(take.name)
        if beside:
            found['against FMini-1'] = {name: round(found['bands'][name] - found['lufs'] - value, 1) for name, value in beside['bands'].items()}
            found['louder than FMini-1 as it left the keyboard, dB'] = round(found['lufs'] - beside['lufs'], 1)
            gain = min(-18 - found['lufs'], -1.5 - found['peak_dbfs'])
            sf.write(out / 'work' / 'level.wav', sound * 10 ** (gain / 20), check.RATE, subtype='FLOAT')
            subprocess.run(['ffmpeg', '-y', '-v', 'error', '-i', out / 'work' / 'level.wav', '-c:a', 'libopus', '-b:a', '128k', out / 'files' / f'{take.name}--own.opus'], check=True)
    else:
        found, faults = {}, faults + ['no recording']
    starved = [int(n) for n in re.findall(r'take \S+ .* starved (\d+)', text)]
    if any(starved):
        faults.append(f'{starved[0]} audio blocks missed')
    empty = re.search(r'usb-audio .* empty (\d+) underruns (\d+)', text)
    if take.usb_audio and not empty:
        faults.append('no USB audio')
    elif empty and any(map(int, empty.groups())):
        faults.append(f'USB audio gaps {empty.groups()}')
    report[take.name] = {'faults': faults, **found}
    wrong += len(faults)
    print(f'{take.name}: {"; ".join(faults) or "ok"}')
    print('   ', json.dumps(found))
for image in (out / 'work').glob('*/*.ppm'):
    from PIL import Image
    Image.open(image).resize((480, 660), Image.NEAREST).save(out / 'pictures' / f'{image.stem}.png')
(out / 'report.json').write_text(json.dumps(report, indent=1))
print(f'{wrong} faults in {len(takes)} takes')
sys.exit(wrong > 0)
