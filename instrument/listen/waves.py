import json
import pathlib
import subprocess
import sys

source, out = map(pathlib.Path, sys.argv[1:3])
measured = {}


def loudness(path):
    text = subprocess.run(['ffmpeg', '-hide_banner', '-i', path, '-af', 'ebur128=peak=true', '-f', 'null', '-'], capture_output=True, text=True).stderr
    moments = [float(line.split('M:')[1].split()[0]) for line in text.splitlines() if 'M:' in line and 'S:' in line]
    summary = text[text.rindex('Summary:'):]
    return float(summary.split('I:')[1].split()[0]), max(moments, default=-99.0), float(summary.split('Peak:')[1].split()[0])


for path in sorted(source.rglob('*.wav')):
    folder = path.relative_to(source).parts[-2] if len(path.relative_to(source).parts) > 1 else 'rig'
    whole, moment, peak = loudness(path)
    if peak < -60:
        measured[f'{folder}/{path.stem}'] = 'silent'
        continue
    gain = min(-18 - whole if folder == 'rig' else -20 - moment, -1.5 - peak)
    target = out / ('demos' if folder == 'rig' else 'sounds') / ('.' if folder == 'rig' else folder) / f'{path.stem}--ours.opus'
    target.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['ffmpeg', '-y', '-v', 'error', '-i', path, '-af', f'volume={gain}dB', '-ar', '48000', '-c:a', 'libopus', '-b:a', '128k' if folder == 'rig' else '96k', target], check=True)
    measured[f'{folder}/{path.stem}'] = {'as made': {'integrated': whole, 'momentary': moment, 'peak': peak}, 'gain': round(gain, 1), 'after': dict(zip(('integrated', 'momentary', 'peak'), loudness(target)))}
    print(folder, path.stem, json.dumps(measured[f'{folder}/{path.stem}']))
(out / 'demos').mkdir(parents=True, exist_ok=True)
(out / 'demos' / 'measured.json').write_text(json.dumps(measured, indent=1))
