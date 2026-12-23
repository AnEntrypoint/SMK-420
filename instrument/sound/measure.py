# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 lanmower
import pathlib
import sys

import numpy as np
from scipy import signal

RATE = 44100
EDGES = [30, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000]


def load(path):
    if path.suffix == '.wav':
        from scipy.io import wavfile
        rate, data = wavfile.read(path)
        data = data / 32768
    elif path.suffix == '.raw':
        rate, data = RATE, np.fromfile(path, np.float32).reshape(-1, 2).astype(float)
    else:
        import soundfile
        data, rate = soundfile.read(path)
    if data.ndim == 1:
        data = np.stack([data, data], 1)
    return signal.resample_poly(data, 147, 160) if rate == 48000 else data


def band(x, low, high, order=4):
    return signal.sosfiltfilt(signal.butter(order, [low, high], 'band', fs=RATE, output='sos'), x, axis=0)


def loudness(x):
    def shelf(f0, gain, q):
        k, vh = np.tan(np.pi * f0 / RATE), 10 ** (gain / 20)
        vb, a0 = vh ** 0.4996667741545416, 1 + k / q + k * k
        return [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0], [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    k, q = np.tan(np.pi * 38.13547087602444 / RATE), 0.5003270373238773
    a0 = 1 + k / q + k * k
    y = signal.lfilter(*shelf(1681.974450955533, 3.999843853973347, 0.7071752369554196), x, axis=0)
    y = signal.lfilter([1, -2, 1], [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0], y, axis=0)
    size, hop = int(0.4 * RATE), int(0.1 * RATE)
    power = np.array([np.sum(np.mean(y[i:i + size] ** 2, 0)) for i in range(0, max(1, len(y) - size), hop)])
    kept = power[power > 10 ** ((-70 + 0.691) / 10)]
    kept = kept[kept > np.mean(kept) / 10]
    return -0.691 + 10 * np.log10(np.mean(kept))


def decibels(x):
    return 10 * np.log10(np.maximum(x, 1e-12))


def onsets(mid):
    low = np.abs(signal.hilbert(band(mid, 35, 140)))
    level = signal.sosfiltfilt(signal.butter(2, 60, fs=RATE, output='sos'), low)[::44]
    rise = np.maximum(level[8:] - level[:-8], 0)
    high = np.abs(band(mid, 1000, 8000, 2))
    click = signal.sosfiltfilt(signal.butter(2, 100, fs=RATE, output='sos'), high)[::44]
    both = rise * np.maximum(click[8:] - click[:-8], 0) ** 0.25
    found, _ = signal.find_peaks(both, height=0.35 * np.percentile(both, 99.7), distance=280)
    return found * 44


def measure(x):
    x = x * 10 ** ((-18 - loudness(x)) / 20)
    mid, side = x.mean(1), (x[:, 0] - x[:, 1]) / 2
    freq, power = signal.welch(mid, RATE, nperseg=8192)
    _, wide = signal.welch(side, RATE, nperseg=8192)
    share = lambda p, a, b: p[(freq >= a) & (freq < b)].sum()
    total = power.sum()
    out = {'crest': 20 * np.log10(np.abs(x).max() / np.sqrt(np.mean(x ** 2)))}
    out['bands'] = [round(float(decibels(share(power, a, b) / total))) for a, b in zip(EDGES, EDGES[1:])]
    out['width'] = [round(float(np.sqrt(share(wide, a, b) / max(share(power, a, b), 1e-15))), 2) for a, b in ((30, 120), (120, 500), (500, 2000), (2000, 8000), (8000, 16000))]
    heard = (freq > 100) & (freq < 16000)
    out['bright'] = float(2 ** (np.sum(power[heard] * np.log2(freq[heard])) / power[heard].sum()))
    low = band(mid, 30, 120) ** 2
    hits = [h for h in onsets(mid) if h > 2000 and h + int(0.45 * RATE) < len(mid)]
    if len(hits) > 5:
        gap = float(np.median(np.diff(hits)) / RATE)
        window = lambda sig, a, b: np.median([np.mean(sig[h + int(a * RATE):h + int(b * RATE)]) for h in hits])
        strike = window(low, 0.0, 0.08)
        out['kicks'] = len(hits)
        out['gap'] = gap
        out['kick'] = float(decibels(strike))
        out['punch'] = float(decibels(window(band(mid, 1500, 8000, 2) ** 2, 0.0, 0.012)) - decibels(window(band(mid, 1500, 8000, 2) ** 2, -0.04, -0.01)))
        out['attack'] = float(decibels(window(band(mid, 120, 1500, 2) ** 2, 0.0, 0.025)) - decibels(strike))
        out['after'] = [round(float(decibels(window(low, a, a + 0.05)) - decibels(strike))) for a in (0.1, 0.17, 0.24, 0.31, 0.38)]
    size = 2048
    frames = np.abs(signal.stft(mid, RATE, nperseg=size, noverlap=size - 512)[2])
    rows = [frames[(np.arange(size // 2 + 1) * RATE / size >= a) & (np.arange(size // 2 + 1) * RATE / size < b)].sum(0) for a, b in zip(EDGES[1:], EDGES[2:])]
    rows = np.array([r / max(np.percentile(r, 95), 1e-12) for r in rows])
    out['full'] = float(np.mean(rows > 0.1))
    out['moves'] = float(np.mean(np.maximum(np.diff(rows, axis=1), 0)) * RATE / 512)
    return out


for name in sys.argv[1:]:
    root = pathlib.Path(name)
    for path in sorted(root.rglob('*')) if root.is_dir() else [root]:
        if path.suffix in ('.wav', '.opus', '.raw'):
            found = measure(load(path))
            print('mix', path.stem.ljust(34), ' '.join(f'{k} {v:.2f}' if isinstance(v, float) else f'{k} {v}' for k, v in found.items()))
