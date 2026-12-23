# SPDX-License-Identifier: GPL-3.0-only
import concurrent.futures
import pathlib
import subprocess
import sys

import numpy as np

from nearer import DRUMS, JOBS, KINDS, RATE, STYLES, build

NOISY = ['rim', 'snare', 'clap', 'closed hat', 'shaker', 'tom', 'open hat', 'ride']
BLOCK, HITS, BLOCKS, FROM = 32, 6, 900, 2048
FIRST, LAST = int(0.02 * RATE), int(0.4 * RATE)


def sound(program, words):
    done = subprocess.run([program, *map(str, words)], capture_output=True, check=True)
    return np.frombuffer(done.stdout, np.float32).reshape(-1, 2).astype(float).sum(1), np.array(done.stderr.split(), int)


def flat(x, size=1024):
    smooth = np.convolve(x ** 2, np.hanning(size) / np.hanning(size).sum(), 'same')
    return np.where(smooth > smooth.max() * 1e-9, x / np.sqrt(smooth + 1e-30), 0)


def itself(x, first=FIRST, last=LAST):
    size = 2 ** int(np.ceil(np.log2(2 * len(x))))
    both = np.fft.irfft(np.abs(np.fft.rfft(x, size)) ** 2)[:last]
    power = np.concatenate([[0], np.cumsum(x ** 2)])
    lags = np.arange(first, last)
    likeness = both[first:last] / np.sqrt(power[len(x) - lags] * (power[-1] - power[lags]) + 1e-12)
    return likeness.max(), lags[likeness.argmax()] / RATE * 1000


def pieces(x, size=1024):
    found = total = 0
    for at in range(size + FIRST, len(x) - size, size):
        piece, before = x[at:at + size], x[:at - 256]
        wide = 2 ** int(np.ceil(np.log2(len(before) + size)))
        both = np.fft.irfft(np.fft.rfft(before, wide) * np.fft.rfft(piece, wide).conj())[:len(before) - size]
        power = np.concatenate([[0], np.cumsum(before ** 2)])
        likeness = both / np.sqrt((power[size:] - power[:-size])[:len(both)] * (piece ** 2).sum() + 1e-12)
        total += 1
        found += likeness.max() > 0.9
    return found / max(total, 1)


def bends(x, joins):
    bend = np.abs(np.diff(x, 4, prepend=np.zeros(4)))
    bend = bend / (np.sqrt(np.convolve(bend ** 2, np.ones(2048) / 2048, 'same')) + 1e-12)
    most = bend[:len(bend) // BLOCK * BLOCK].reshape(-1, BLOCK).max(1)
    chosen = np.zeros(len(most), bool)
    chosen[joins[joins < len(most)]] = True
    chosen[:FROM // BLOCK] = False
    rest = ~chosen
    rest[:FROM // BLOCK] = False
    return most[chosen], most[rest]


def lines(x):
    power = np.abs(np.fft.rfft(x[:16384] * np.hanning(16384))) ** 2
    return np.sort(power)[-60:].sum() / power.sum()


def drum(program, kit, name, decay):
    x, joins = sound(program, ('ring', kit, DRUMS.index(name), HITS, 100, decay, BLOCKS))
    said = []
    clicks, usual = [], []
    for i, hit in enumerate(x.reshape(HITS, -1)):
        loud = np.flatnonzero(np.abs(hit) > np.abs(hit).max() * 1e-3)
        end = min(len(hit), loud.max() + 1) if len(loud) else 0
        own = joins[(joins >= i * BLOCKS) & (joins < (i + 1) * BLOCKS)] - i * BLOCKS
        if end < FROM + 8192:
            continue
        even = flat(hit)[FROM:end]
        at, rest = bends(hit[:end], own)
        clicks.extend(at)
        usual.extend(rest)
        said.append((*itself(even, last=min(LAST, len(even) // 2)), pieces(even), lines(even[:16384]) if len(even) >= 16384 else 0))
    return said, np.array(clicks), np.array(usual)


def main(work, commits):
    programs = [build(pathlib.Path(work), commit) for commit in commits]
    names = [commit[:7] for commit in commits]
    cases = [(kit, name, decay) for decay in (-1, 16383) for name in NOISY for kit in range(6)]
    print(f'likeness of a hit with itself {FIRST / RATE * 1000:.0f} to {LAST / RATE * 1000:.0f} ms later, worst of {HITS} hits; share of 23 ms pieces that sounded before; share of the 60 strongest lines; bends in blocks with a join against the others')
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        results = list(pool.map(lambda c: [drum(program, *c) for program in programs], cases))
        for (kit, name, decay), versions in zip(cases, results):
            if not versions[0][0]:
                continue
            row = []
            for commit, (said, clicks, usual) in zip(names, versions):
                if not said:
                    row.append(f'{commit} too short')
                    continue
                worst = max(said)
                click = f', {len(clicks)} joins, bend {clicks.mean():.2f} most {clicks.max():.1f} against {usual.mean():.2f} most {usual.max():.1f}' if len(clicks) else f', bend {usual.mean():.2f} most {usual.max():.1f}'
                row.append(f'{commit} {worst[0]:.2f} at {worst[1]:.0f} ms, pieces {np.mean([s[2] for s in said]):.2f}, lines {np.mean([s[3] for s in said]):.2f}{click}')
            print(f'  {STYLES[kit]} {name} {"longest" if decay > 0 else "as it is"}: ' + ' | '.join(row), flush=True)
    print('\nother noise over 12 s, likeness with itself 20 ms to 6 s later')
    for name, words in [('NOISE', ('noise', 16384, 0, 0, 0, 0))] + [(f'{KINDS[k]} noise, cutoff {cut}', ('breath', k, cut, 16384, 0, 0)) for k in (2, 3) for cut in (80, 130)]:
        print(f'  {name}: ' + ' | '.join(f'{commit} {best:.3f} at {at:.0f} ms' for commit, program in zip(names, programs) for best, at in [itself(sound(program, words)[0], last=int(6 * RATE))]), flush=True)
    said = []
    for commit, program in zip(names, programs):
        only = sound(program, ('rumble', 16383, 24, 0, 0, 0))[0] - sound(program, ('rumble', 0, 24, 0, 0, 0))[0]
        best, at = itself(flat(only, 8192)[8192:], last=int(6 * RATE))
        said.append(f'{commit} {best:.3f} at {at:.0f} ms, rms {np.sqrt((only ** 2).mean()):.4f}')
    print('  rumble alone: ' + ' | '.join(said))
    print('done')


main(sys.argv[1], sys.argv[2:])
