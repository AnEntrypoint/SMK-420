import pathlib
import tempfile

import numpy as np
import soundfile as sf

import check

RATE = check.RATE
time = np.arange(RATE * 2) / RATE


def saw(frequency, partials=12):
    return sum(np.sin(2 * np.pi * frequency * k * time) / k for k in range(1, partials + 1)) * 0.2


def written(sound):
    path = pathlib.Path(tempfile.mkdtemp()) / 'x.wav'
    sf.write(path, np.stack([sound, sound], 1), RATE, subtype='PCM_16')
    return path


fade = np.minimum(1, np.minimum(time / 0.02, (1.5 - time).clip(0) / 0.02))
clean = saw(110) * fade
notes = [(0, 3, 45, 100)]
found = check.examine(written(clean), notes=notes)
assert not check.faults(found), found

for cents in (-20, 9, 25):
    found = check.examine(written(saw(110 * 2 ** (cents / 1200)) * fade), notes=notes)
    assert abs(found['cents'][45] - cents) < 1, (cents, found)
    assert check.faults(found)

broken = clean.copy()
broken[RATE:] += 0.15 * (time[RATE:] < 1.4)
found = check.examine(written(broken))
assert any(abs(at - 1) < 0.02 for at in found['clicks']), found
found = check.examine(written(broken), starts=(2, 2.8))
assert not found['clicks'], found

clipped = np.clip(saw(55) * fade * 4, -0.6, 0.6)
assert check.examine(written(clipped))['flat_runs'] > 20
assert check.faults(check.examine(written(clean * 0))) == ['silent']
assert any('tail' in f for f in check.faults(check.examine(written(saw(110) * np.minimum(1, time / 0.02)))))

noise = np.random.default_rng(1).normal(0, 0.1, len(time)) * fade
assert not check.examine(written(noise))['clicks']
edges = 0.4 * (2 * (41.2 * time % 1) - 1) * fade
assert not check.examine(written(edges))['clicks'], check.examine(written(edges))['clicks'][:5]
torn = saw(41.2, 60) * fade
torn[RATE + 300:RATE + 302] += 0.9
assert len(check.examine(written(np.clip(torn, -1, 1)))['clicks']) == 1
print('check: all passed')
