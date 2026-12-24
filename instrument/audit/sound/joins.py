# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import subprocess
import sys

import numpy as np
from scipy.signal import butter, sosfilt

from nearer import DRUMS, RATE, STYLES, build

MS, HITS, BLOCKS = 44, 6, 900
NOISY = ('rim', 'snare', 'clap', 'shaker', 'tom', 'open hat', 'ride')
SHARP = {low: butter(4, low, 'high', fs=RATE, output='sos') for low in (1500, 5000)}


def hits(program, kit, name, decay):
    done = subprocess.run([program, 'ring', str(kit), str(DRUMS.index(name)), str(HITS), '127', str(decay), str(BLOCKS)], capture_output=True, check=True)
    x = np.frombuffer(done.stdout, np.float32).reshape(-1, 2).astype(float).sum(1).reshape(HITS, -1)
    joins = np.array(done.stderr.split(), int)
    return x, [joins[joins // BLOCKS == hit] % BLOCKS for hit in range(HITS)]


def loudness(x, low):
    y = sosfilt(SHARP[low], x)
    return np.sqrt((y[:len(y) // MS * MS].reshape(-1, MS) ** 2).mean(1))


def pieces(x, joins, low, peak):
    beside, rest = [], []
    for hit in range(HITS):
        e = loudness(x[hit], low)
        near = {b * 32 // MS + k for b in joins[hit] for k in (-1, 0, 1, 2)}
        for i in range(20, len(e) - 12):
            usual = np.median(e[i - 10:i + 11])
            if usual > 1e-7 and e[i] > peak * 1e-3:
                (beside if i in near else rest).append((20 * np.log10(e[i] / usual), 20 * np.log10(e[i] / peak), i, hit))
    return beside, rest


def planted(x, joins, size, peak, dice):
    y, places = x.copy(), []
    for hit in range(HITS):
        loud = np.sqrt((x[hit][:BLOCKS * 32].reshape(-1, 32) ** 2).mean(1)) > peak * 1e-2
        chosen = [b for b in joins[hit] if 32 < b < BLOCKS - 40 and loud[b]]
        if chosen:
            at = dice.choice(chosen) * 32 + dice.integers(32)
            y[hit][at:] += size * peak * 0.978 ** np.arange(len(y[hit]) - at)
            places.append((hit, at // MS))
    return y, places


def together(x, joins, low, peak):
    beside, rest = [], []
    for hit in range(HITS):
        e = loudness(x[hit], low)
        near = {(b * 32 + 16) // MS + k for b in joins[hit] for k in (0, 1)}
        wide = {k + m for k in near for m in (-1, 1)} | near
        for i in range(20, len(e) - 12):
            usual = np.median(e[i - 10:i + 11])
            if usual > 1e-7 and e[i] > peak * 1e-3:
                if i in near:
                    beside.append(20 * np.log10(e[i] / usual))
                elif i not in wide:
                    rest.append(20 * np.log10(e[i] / usual))
    return beside, rest


def everywhere(x, joins, size, peak, dice):
    y = x.copy()
    for hit in range(HITS):
        loud = np.sqrt((x[hit][:BLOCKS * 32].reshape(-1, 32) ** 2).mean(1))
        for b in joins[hit]:
            if 32 < b < BLOCKS - 40 and loud[b] > peak * 1e-3:
                at = b * 32 + dice.integers(32)
                y[hit][at:at + 400] += size * loud[b] * dice.choice((-1, 1)) * 0.978 ** np.arange(len(y[hit][at:at + 400]))
    return y


def main(work, after, before):
    new, old = build(pathlib.Path(work), after), build(pathlib.Path(work), before)
    cases = [(name, decay, kit) for name in NOISY for decay in (-1, 12288, 16383) for kit in range(6)]
    steps, dice = range(-60, -5, 3), np.random.default_rng(7)
    sizes = (0, 1 / 512, 1 / 128, 1 / 32, 0.125, 0.5, 2, 4, 8)
    means = {(name, size, low): ([], []) for name in NOISY for size in sizes for low in SHARP}
    seen, found, caught = 0, [], {(name, step): [0, 0] for name in NOISY for step in steps}
    for name, decay, kit in cases:
        x, joins = hits(new, kit, name, decay)
        y, none = hits(old, kit, name, decay)
        peak, limits = np.abs(x).max(), {}
        for low in SHARP:
            beside, rest = pieces(x, joins, low, peak)
            usual = pieces(y, none, low, np.abs(y).max())[1]
            limits[low] = max((v[0] for v in rest + usual), default=0)
            seen += len(beside)
            found += [(v[0] - limits[low], *v, name, STYLES[kit], decay, low) for v in beside if v[0] > limits[low]]
        for size in sizes:
            z = everywhere(x, joins, size, peak, dice) if size else x
            for low in SHARP:
                for kept, more in zip(means[name, size, low], together(z, joins, low, peak)):
                    kept += more
        for step in steps:
            z, places = planted(x, joins, 10 ** (step / 20), peak, dice)
            if not places:
                continue
            over = {(v[3], v[2] + k) for low in SHARP for v in pieces(z, joins, low, peak)[0] if v[0] > max(limits[low], 0) + 3.5 for k in (-1, 0, 1)}
            caught[name, step][0] += sum(place in over for place in places)
            caught[name, step][1] += len(places)
    worst = max((f[0] for f in found), default=0)
    print(f'{len(found)} of {seen} pieces of 1 ms beside a join stand out more than anything elsewhere in the hits of either version')
    for f in sorted(found, reverse=True)[:12]:
        print('  %.1f dB more than elsewhere, %.1f dB over its surroundings, %.0f dB under the peak, %d ms after hit %d: %s %s decay %s above %d Hz' % (f[0], f[1], -f[2], f[3], f[4], f[5], f[6], f[7], f[8]))
    print('a step planted at a join, its size against the peak of the hit, and how many of them are found 3.5 dB over anything elsewhere')
    for name in NOISY:
        shares = [(step, *caught[name, step]) for step in steps if caught[name, step][1]]
        sure = [step for step, hit, tried in shares if all(h >= 0.9 * t for s, h, t in shares if s >= step)]
        print(f'  {name}: ' + ', '.join(f'{step} dB {hit}/{tried}' for step, hit, tried in shares) + (f'; nine of ten from {min(sure)} dB up' if sure else '; never nine of ten'))
    print('all joins of a drum together: how much louder the 2 ms at a join are than those away from one, and with a step planted at every join, its size against the loudness there')
    wrong = 0
    for name in NOISY:
        said, least = [], None
        for size in sizes:
            most, doubt = max((np.mean(a) - np.mean(b), np.hypot(np.std(a) / np.sqrt(len(a)), np.std(b) / np.sqrt(len(b)))) for a, b in (means[name, size, low] for low in SHARP) if a and b)
            over = most > 1 and most > 4 * doubt
            said.append(f'{size:.3g} times {most:+.2f} dB' if size else f'as it is {most:+.2f} (+-{2 * doubt:.2f}) dB')
            wrong += over and not size
            least = size if over and least is None else least
        print(f'  {name}: ' + ', '.join(said) + ('; never seen' if least is None else f'; seen from {least:.3g} times up' if least else '; SEEN AS IT IS'))
    window = 10 * np.log10(1 + (10 ** 0.1 - 1) * 2 / 8)
    print('FAIL' if wrong else 'ok  ', f'drums whose joins are louder than the rest by more than 1 dB: {wrong}; the one that stands out most: {worst:.1f} dB; 1 dB for 2 ms is {window:.2f} dB over the 8 ms the ear adds up, and noise must be 0.41 dB louder to be noticed (Miller 1947)')
    return int(wrong > 0)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:4]))
