import json
import pathlib
import sys

import soundfile as sf

import loud

source, out = map(pathlib.Path, sys.argv[1:3])
measured = {}
(out / 'demos').mkdir(parents=True, exist_ok=True)
for path in sorted(source.rglob('*.wav')):
    parts = path.relative_to(source).parts
    folder = parts[-2] if len(parts) > 1 else 'rig'
    sound, rate = sf.read(path, always_2d=True)
    found = loud.measure(sound, rate)
    if found['peak'] < -60:
        measured[f'{folder}/{path.stem}'] = 'silent'
        continue
    target = out / 'demos' if folder == 'rig' else out / 'sounds' / folder
    target.mkdir(parents=True, exist_ok=True)
    gain = loud.gain_for(found, folder != 'rig')
    loud.save(target / f'{path.stem}--smk-420.opus', sound, rate, gain)
    measured[f'{folder}/{path.stem}'] = {**found, 'gain': round(gain, 1)}
(out / 'demos' / 'measured.json').write_text(json.dumps(measured, indent=1))
