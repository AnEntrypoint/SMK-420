# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import sys

import numpy as np

EDGES = [30, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000, 22050]


def bands(x):
    size = 4096
    padded = np.pad(x, ((0, size), (0, 0)))
    window = np.hanning(size)[:, None]
    power = sum(np.abs(np.fft.rfft(padded[at:at + size] * window, axis=0)) ** 2 for at in range(0, len(x), size // 2)).sum(1)
    hertz = np.fft.rfftfreq(size, 1 / 44100)
    return np.array([power[(hertz >= low) & (hertz < high)].sum() for low, high in zip(EDGES, EDGES[1:])])


def alike(x):
    hits = x.sum(1).reshape(256, -1)[:, :4096]
    hits = hits / np.sqrt((hits ** 2).sum(1, keepdims=True) + 1e-30)
    return (hits[1:] * hits[:-1]).sum(1).max()


def main(before, after):
    wrong = []
    played = [{path.name for path in pathlib.Path(side).glob('*.f32')} for side in (before, after)]
    for name in sorted(played[0] ^ played[1]):
        print(f'null {name[:-4]:22} FAIL: only one side plays it')
        wrong.append(name[:-4])
    for path in sorted(pathlib.Path(before) / name for name in played[0] & played[1]):
        a = np.fromfile(path, np.float32).reshape(-1, 2).astype(float)
        b = np.fromfile(pathlib.Path(after) / path.name, np.float32).reshape(-1, 2).astype(float)
        if a.shape != b.shape or not np.isfinite(b).all():
            print(f'null {path.stem:22} FAIL: not the same length, or not a number')
            wrong.append(path.stem)
            continue
        whole = (a ** 2).sum() + 1e-30
        chance = path.stem.startswith('hits-')
        same = (alike(a), alike(b)) if chance else (0.0, 0.0)
        late = min(range(9), key=lambda late: ((b[late:] - a[:len(a) - late]) ** 2).sum())
        a = np.pad(a, ((late, 0), (0, 0)))[:len(b)]
        mixed = path.stem.startswith('all-')
        left = 10 * np.log10(((b - a) ** 2).sum() / whole + 1e-20)
        loud = 10 * np.log10(((b ** 2).sum() + 1e-30) / whole)
        p, q = bands(a), bands(b)
        heard = p > p.max() * 1e-5
        change = np.where(heard, 10 * np.log10((q + 1e-30) / (p + 1e-30)), 0.0)
        far = np.flatnonzero(np.abs(a - b).max(1) > 1e-3)
        print(f'null {path.stem:22} left {left:6.1f} dB, late {late}, level {loud:+5.2f}, bands ' + ' '.join(f'{x:+.1f}' for x in change)
              + f', first {far[0] if len(far) else -1}, peak {np.abs(b).max():.2f}, mean {b.mean():+.5f}')
        names = [f'{low} Hz {x:+.2f}' for low, x, power in zip(EDGES, change, p) if abs(x) > (1 if power > p.max() * (1e-2 if chance else 1e-4) else 99 if chance else 2)]
        if abs(loud) > 0.3:
            names.append(f'level {loud:+.2f}')
        if left > -15 and not mixed and not chance:
            names.append(f'left {left:.1f}')
        if same[1] > 0.95 >= same[0]:
            names.append(f'neighbouring hits alike {same[1]:.3f}, before {same[0]:.3f}')
        if names:
            print(f'null {path.stem:22} OVER ' + ', '.join(names))
            wrong.append(path.stem)
    print(f'null: {len(wrong)} failures ' + ' '.join(wrong))
    return 1 if wrong else 0


sys.exit(main(sys.argv[1], sys.argv[2]))
