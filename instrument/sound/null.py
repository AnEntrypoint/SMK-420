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


def main(before, after):
    for path in sorted(pathlib.Path(before).glob('*.f32')):
        a = np.fromfile(path, np.float32).reshape(-1, 2).astype(float)
        b = np.fromfile(pathlib.Path(after) / path.name, np.float32).reshape(-1, 2).astype(float)
        whole = (a ** 2).sum() + 1e-30
        left = 10 * np.log10(((b - a) ** 2).sum() / whole + 1e-20)
        loud = 10 * np.log10(((b ** 2).sum() + 1e-30) / whole)
        p, q = bands(a), bands(b)
        heard = p > p.max() * 1e-5
        change = np.where(heard, 10 * np.log10((q + 1e-30) / (p + 1e-30)), 0.0)
        far = np.flatnonzero(np.abs(a - b).max(1) > 1e-3)
        print(f'null {path.stem:22} left {left:6.1f} dB, level {loud:+5.2f}, bands ' + ' '.join(f'{x:+.1f}' for x in change)
              + f', first {far[0] if len(far) else -1}, peak {np.abs(b).max():.2f}, mean {b.mean():+.5f}')


main(sys.argv[1], sys.argv[2])
