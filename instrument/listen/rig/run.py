import json
import pathlib
import subprocess
import sys

import numpy as np
import soundfile as sf

here = pathlib.Path(__file__).resolve().parent.parent
sys.path[:0] = [str(here), str(here / 'scores')]
import check
import ear
import loud
import rig_score

player, out = sys.argv[1], pathlib.Path(sys.argv[2])
for folder in ('work', 'files'):
    (out / folder).mkdir(parents=True, exist_ok=True)
reference = json.loads((here / 'reference.json').read_text())
TRACKS = ('bass', 'lead', 'stab', 'pad', 'drums', 'kick alone')


def loudness(path):
    return loud.measure(*sf.read(path, always_2d=True))['integrated']


def play(score, only=None):
    name = score.name if only is None else f'{score.name}-{TRACKS[only]}'
    text, raw, wave = (out / 'work' / f'{name}.{end}' for end in ('txt', 'raw', 'wav'))
    text.write_text(score.text())
    subprocess.run([player, text, raw, *([] if only is None else [str(only)])], check=True)
    sf.write(wave, np.fromfile(raw, np.float32).reshape(-1, 2), check.RATE, subtype='FLOAT')
    raw.unlink()
    return wave


report, wrong = {}, 0
for score in rig_score.pieces():
    path = play(score)
    sound = sf.read(path, always_2d=True)[0]
    found = check.examine(path, score.bpm, score.starts)
    found['lufs'] = loudness(path)
    found['bands'] = {name: round(value - found['lufs'], 1) for name, value in ear.bands(sound, check.RATE).items()}
    beside = reference[score.name]['bands']
    found['against FMini-1'] = {name: round(value - beside[name], 1) for name, value in found['bands'].items()}
    found['width'] = {name: ear.width(sound, check.RATE, low, high) for name, low, high in (('low', 20, 120), ('middle', 300, 3000), ('high', 3000, 14000))}
    found['low end from beat to beat'] = ear.low_repeat(sound, check.RATE, score.bpm)
    found['low end by eighth of a beat'] = ear.beat_shape(sound, check.RATE, score.bpm)
    found['tracks lufs'] = {name: loudness(play(score, i)) for i, name in enumerate(TRACKS)}
    kick = found['tracks lufs']['kick alone']
    found['against the kick'] = {name: round(value - kick, 1) for name, value in found['tracks lufs'].items() if name != 'kick alone'}
    faults = check.faults(found)
    wrong += len(faults)
    loud.save(out / 'files' / f'{score.name}--smk-420.opus', sound, check.RATE, loud.gain_for(loud.measure(sound, check.RATE)))
    report[score.name] = {'faults': faults, **found}
    print(f'{score.name}: {"; ".join(faults) or "ok"}')
    for name, value in found.items():
        print('   ', name, json.dumps(value))
(out / 'report.json').write_text(json.dumps(report, indent=1))
print(f'{wrong} faults')
sys.exit(wrong > 0)
