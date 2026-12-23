import json
import pathlib
import re
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw

here = pathlib.Path(__file__).resolve().parent.parent
sys.path[:0] = [str(here / 'scores')]
import ear
import rig_score
import songs
import timbre

player, out = sys.argv[1], pathlib.Path(sys.argv[2])
(out / 'work').mkdir(parents=True, exist_ok=True)
(out / 'files').mkdir(parents=True, exist_ok=True)
RATE = rig_score.RATE
NAMES = re.findall(r'\{"([A-Z ]+)", \{\.tone', (rig_score.SOUND / 'sounds.h').read_text())
KIT_NAMES = re.findall(r'"([A-Z]+)"', re.search(r'SND_KIT_NAME.*?;', (rig_score.SOUND / 'kits.h').read_text())[0])
STYLES = [name[4:] for name in sorted(rig_score.STYLES, key=rig_score.STYLES.get)]
RIFF = {'bass': 'bass', 'lead': 'lead', 'stab': 'chord', 'pad': 'chord'}


def play(score, name):
    text, raw = out / 'work' / f'{name}.txt', out / 'work' / f'{name}.raw'
    text.write_text(score.text(songs.SINGLES_BEATS, 3))
    subprocess.run([player, text, raw], check=True)
    sound = np.fromfile(raw, np.float32).reshape(-1, 2).astype(float)
    raw.unlink()
    return sound


def picture(sound, title, wide=330, high=130):
    mono = sound.mean(1)
    mono = mono / (np.abs(mono).max() + 1e-9)
    size = 2048
    starts = np.linspace(0, len(mono) - size, wide).astype(int)
    frames = np.stack([mono[s:s + size] for s in starts]) * np.hanning(size)
    level = 20 * np.log10(np.abs(np.fft.rfft(frames)) / size * 4 + 1e-7)
    rows = np.geomspace(30, 18000, high)
    hertz = np.fft.rfftfreq(size, 1 / RATE)
    shown = np.stack([np.interp(rows, hertz, line) for line in level], 1)[::-1]
    image = Image.fromarray((np.clip((shown + 85) / 80, 0, 1) * 255).astype('uint8'))
    ImageDraw.Draw(image).text((3, 2), title, fill=255)
    return np.array(image)


pictures, report = [], {}
for i, name in enumerate(NAMES):
    kind, style = i // len(STYLES), STYLES[i % len(STYLES)]
    role = ('bass', 'lead', 'stab', 'pad')[kind]
    score = rig_score.Score(name, songs.SINGLES_BPM, style, 'TECHNO')
    riff = songs.SINGLES[RIFF[role]]
    score.notes(kind, riff)
    report[f'{role} {name}'] = (play(score, name.replace(' ', '-')), riff)
for i, kit in enumerate(KIT_NAMES):
    for role, hits in (('kick', songs.SINGLES['kick']), ('hat', songs.SINGLES['hat']), ('claps', [(b, 0.2, n, 110) for b, n in ((0, 39), (2, 38), (4, 45), (5, 50), (6, 70))])):
        score = rig_score.Score(kit, songs.SINGLES_BPM, kit, kit)
        score.hits(hits)
        report[f'{role} {kit}'] = (play(score, f'{kit}-{role}'), hits)
for name, (sound, riff) in report.items():
    pictures.append(picture(sound, name))
    found = timbre.describe(sound, RATE, songs.SINGLES_BPM, riff)
    if name.startswith('kick'):
        found['pitch ms Hz dB'] = ear.pitch_curve(sound[:RATE], RATE)[:24:2]
        found['falls 6, 20, 40 dB in ms'] = [ear.decay_ms(sound[:RATE // 2], RATE, fall) for fall in (6, 20, 40)]
    print(f'SOUND {name} ' + json.dumps(found))
while len(pictures) % 6:
    pictures.append(np.zeros_like(pictures[0]))
Image.fromarray(np.vstack([np.hstack(pictures[i:i + 6]) for i in range(0, len(pictures), 6)])).save(out / 'files' / 'sounds.jpg', quality=60)
