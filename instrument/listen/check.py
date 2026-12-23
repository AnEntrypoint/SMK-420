import json
import pathlib
import sys

import numpy as np
import soundfile as sf

LIMITS = {'peak_dbfs': -0.3, 'flat_runs': 0, 'offset': 0.003, 'clicks': 0, 'cents': 6.0, 'cents of a wide sound': 15.0, 'cents of a wide sound on average': 4.0, 'tail_dbfs': -60.0}
RATE = 44100
CREST = 2.5 / 32768


def db(value):
    return round(float(20 * np.log10(value + 1e-9)), 1)


def flat_runs(sound, shortest=4):
    runs = 0
    for channel in sound.T:
        top = np.abs(channel).max()
        if top < 0.05:
            continue
        still = np.concatenate([[0], ((np.abs(channel[1:]) > top * 0.98) & (np.diff(channel) == 0)).astype(int), [0]])
        edges = np.diff(still)
        first, last = np.flatnonzero(edges == 1), np.flatnonzero(edges == -1)
        around = np.abs(np.diff(np.pad(channel, 1, mode='edge')))
        cut = np.maximum(around[first], around[last + 1]) > CREST
        runs += int(((last - first >= shortest - 1) & cut).sum())
    return runs


def clicks(sound, starts=(), ratio=14.0, floor=0.004, allowed_ms=15, alike=0.35, near_ms=70, rate=RATE):
    allowed = np.sort(np.asarray(list(starts), float))
    found = set()
    size = 64
    reach = round(near_ms / 1000 * rate / size)
    for channel in sound.T:
        sharp = np.abs(np.diff(channel, 3, prepend=[channel[0]] * 3)) / 8
        blocks = sharp[:len(sharp) // size * size].reshape(-1, size)
        peak, usual = blocks.max(1), np.median(blocks, 1)
        for block in np.flatnonzero(peak > floor):
            level = max(np.median(usual[max(0, block - 6):block + 7]), usual[max(0, block - 2):block + 3].max())
            if peak[block] <= ratio * (level + 1e-5) or peak[block] < peak[max(0, block - 2):block + 3].max():
                continue
            others = np.concatenate([peak[max(0, block - reach):max(0, block - 2)], peak[block + 3:block + reach]])
            if others.max(initial=0) > alike * peak[block]:
                continue
            at = (block * size + int(blocks[block].argmax())) / rate
            if not len(allowed) or np.abs(allowed - at).min() * 1000 > allowed_ms:
                found.add(round(float(at), 2))
    return sorted(found)


def pitch(sound, expected, rate=RATE):
    mono = sound.mean(1)
    window = np.hanning(len(mono))
    size = max(2 ** 18, len(mono))
    spectrum = np.abs(np.fft.rfft(mono * window, size))
    total = np.zeros(601)
    cents = np.linspace(-60, 60, 601)
    for harmonic in range(1, 7):
        frequency = expected * harmonic * 2 ** (cents / 1200)
        if frequency[-1] < 9000:
            total += np.log(np.interp(frequency * size / rate, np.arange(len(spectrum)), spectrum) + 1e-6)
    return round(float(cents[total.argmax()]), 1)


def tuning(sound, notes, bpm, shift=0, rate=RATE):
    beat = 60 / bpm
    result = {}
    for start, length, note, *_ in notes:
        first, last = round((start * beat + 0.15) * rate), round((start + length) * beat * rate)
        part = sound[first:last]
        if np.abs(part).max(initial=0) < 0.002:
            result[note] = None
            continue
        result[note] = pitch(part, 440 * 2 ** ((note + shift - 69) / 12), rate)
    return result


def examine(path, bpm=120, starts=(), notes=(), shift=0, wide=False):
    sound, rate = sf.read(path, always_2d=True)
    found = {'peak_dbfs': db(np.abs(sound).max(initial=0)), 'rms_dbfs': db(np.sqrt((sound ** 2).mean())), 'flat_runs': flat_runs(sound),
             'offset': round(float(np.abs(sound.mean(0)).max()), 5), 'clicks': clicks(sound, [s * 60 / bpm for s in starts], rate=rate),
             'tail_dbfs': db(np.abs(sound[-rate // 4:]).max(initial=0))}
    if notes:
        found['cents'], found['wide'] = tuning(sound, notes, bpm, shift, rate), wide
    return found


def faults(found):
    wrong = []
    if found['rms_dbfs'] < -70:
        return ['silent']
    for name in ('peak_dbfs', 'flat_runs', 'offset', 'tail_dbfs'):
        if found[name] > LIMITS[name]:
            wrong.append(f'{name} {found[name]} above {LIMITS[name]}')
    if len(found['clicks']) > LIMITS['clicks']:
        wrong.append(f"{len(found['clicks'])} clicks at {found['clicks'][:8]} s")
    for note, cents in found.get('cents', {}).items():
        if cents is None:
            wrong.append(f'note {note} silent')
        elif abs(cents) > (LIMITS['cents of a wide sound'] if found.get('wide') else LIMITS['cents']):
            wrong.append(f'note {note} {cents:+} cents')
    heard = [cents for cents in found.get('cents', {}).values() if cents is not None]
    if found.get('wide') and heard and abs(np.mean(heard)) > LIMITS['cents of a wide sound on average']:
        wrong.append(f'{np.mean(heard):+.1f} cents on average')
    return wrong


def compare(own, reference):
    return {name: round(own[name] - reference[name], 1) for name in ('peak_dbfs', 'rms_dbfs')}


if __name__ == '__main__':
    for path in map(pathlib.Path, sys.argv[1:]):
        found = examine(path)
        print(path.name, json.dumps(found), 'FAULTS' if faults(found) else 'ok', faults(found))
