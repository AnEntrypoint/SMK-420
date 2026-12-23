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
    sf.write(path, sound if sound.ndim == 2 else np.stack([sound, sound], 1), RATE, subtype='PCM_16')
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


def judged(sound, expected=(), **more):
    found = check.examine(written(sound), **more)
    wrong = check.faults(found)
    assert len(wrong) == len(expected) and all(e in w for e, w in zip(expected, wrong)), (wrong, expected, found)
    return found


def level(dbfs):
    return 10 ** (dbfs / 20)


top = clean / np.abs(clean).max()
judged(top * level(-0.34))
judged(top * level(-0.2), ['peak_dbfs'])
judged(top * level(-62) / np.sqrt((top ** 2).mean()))
judged(top * level(-68) / np.sqrt((top ** 2).mean()))
judged(top * level(-72) / np.sqrt((top ** 2).mean()), ['silent'])

for wanted, expected in ((0.0027, []), (0.0033, ['offset']), (-0.0033, ['offset'])):
    judged(clean + (wanted - clean.mean()) * fade / fade.mean(), expected)

rest = np.sin(2 * np.pi * 110 * time) * (time > 1.5)
judged(clean + level(-63) * rest)
judged(clean + level(-57) * rest, ['tail_dbfs'])

ring = np.sin(2 * np.pi * 440 * time) * fade
for loud, same, near_top, expected in ((0.3, 3, 1, []), (0.3, 4, 1, ['flat_runs 1 ']), (0.046, 4, 1, []), (0.054, 4, 1, ['flat_runs 1 ']), (0.3, 4, 0.97, []), (0.3, 4, 0.99, ['flat_runs 1 '])):
    both = np.stack([ring, ring], 1) * loud
    at = RATE // 2 + int(both[RATE // 2:RATE // 2 + 100, 0].argmax())
    both[at - 1:at - 1 + same, 0] = loud * near_top
    judged(both, expected)

low = np.stack([np.sin(2 * np.pi * 45 * np.arange(RATE) / RATE + 0.3)] * 2, 1) * 0.0566
assert check.flat_runs(np.round(low * 32768) / 32768) == 0
assert check.flat_runs(np.round(np.clip(low, -0.055, 0.055) * 32768) / 32768) == 180

hiss = 0.002 * np.where(np.arange(len(time)) % 2, 1, -1)


def with_clicks(under, *peaks):
    sound = under.copy()
    for at, peak in peaks:
        sound[round(at * RATE)] += peak * 8 / 3
    return check.examine(written(sound), starts=(1,))['clicks']


quiet = np.zeros(len(time))
assert with_clicks(quiet, (0.8, 0.0037)) == []
assert with_clicks(quiet, (0.8, 0.0044)) == [0.8]
assert with_clicks(hiss, (0.8, 0.025)) == []
assert with_clicks(hiss, (0.8, 0.031)) == [0.8]
assert with_clicks(quiet, (0.5145, 0.1)) == [] and with_clicks(quiet, (0.4855, 0.1)) == []
assert with_clicks(quiet, (0.5155, 0.1)) == [0.52] and with_clicks(quiet, (0.4845, 0.1)) == [0.48]
assert with_clicks(quiet, (0.8, 0.1), (0.85, 0.040)) == []
assert with_clicks(quiet, (0.8, 0.1), (0.85, 0.031)) == [0.8]
assert with_clicks(quiet, (0.8, 0.1), (0.866, 0.1)) == []
assert with_clicks(quiet, (0.8, 0.1), (0.875, 0.1)) == [0.8, 0.88]
judged(with_one := clean + 0.5 * (np.arange(len(time)) == RATE), ['1 clicks at [1.0] s'])
judged(with_one, starts=(2,))


def two_notes(first, second, sizes=(1, 1), bpm=120, shift=0):
    sound = np.zeros(len(time))
    for i, (key, cents) in enumerate(((45, first), (52, second))):
        inside = np.minimum(1, np.minimum(time - 0.75 * i, 0.75 * (i + 1) - time).clip(0) / 0.02)
        sound += sizes[i] * saw(440 * 2 ** ((key + shift - 69) / 12 + cents / 1200)) * inside
    beats = 0.75 * bpm / 60
    return sound, dict(bpm=bpm, shift=shift, notes=[(0, beats, 45, 100), (beats, beats, 52, 100)])


for first, second, wide, expected in (
        (5.4, -5.4, False, []), (6.8, 0, False, ['note 45 +']), (0, -6.8, False, ['note 52 -']),
        (14, -14, True, []), (16.6, -16.6, True, ['note 45 +', 'note 52 -']),
        (10, -3, True, []), (-10, 3, True, []), (12, -3, True, ['+4.']), (-12, 3, True, ['-4.'])):
    sound, how = two_notes(first, second)
    judged(sound, expected, wide=wide, **how)
sound, how = two_notes(3, -3, bpm=90, shift=12)
found = judged(sound, **how)
assert abs(found['cents'][45] - 3) < 0.7 and abs(found['cents'][52] + 3) < 0.7, found
for loudest, expected in ((0.0018, ['note 52 silent']), (0.0022, [])):
    sound, how = two_notes(0, 0, (1, loudest / np.abs(saw(440 * 2 ** (-17 / 12))).max()))
    judged(sound, expected, **how)
print('check: all passed')
