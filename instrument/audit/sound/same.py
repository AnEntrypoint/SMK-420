import sys

import numpy as np

NAMES = ['bass', 'lead', 'stab', 'pad', 'drums', 'mix']
computer, chip = (np.fromfile(path, np.float32).reshape(-1, 12, 32) for path in sys.argv[1:3])
failed = computer.shape != chip.shape
for i, name in enumerate(NAMES):
    a, b = (np.concatenate([side[:, 2 * i].ravel(), side[:, 2 * i + 1].ravel()]).astype(float) for side in (computer, chip))
    finite = np.isfinite(a).all() and np.isfinite(b).all()
    left = 10 * np.log10((np.sum((a - b) ** 2) + 1e-30) / (np.sum(a ** 2) + 1e-20))
    apart = np.flatnonzero((computer[:, 2 * i:2 * i + 2] != chip[:, 2 * i:2 * i + 2]).any(axis=(1, 2)))
    good = finite and left < -60
    failed |= not good
    print(f'  {"ok  " if good else "FAIL"} {name:5} difference {left:7.1f} dB, first block that differs {apart[0] if len(apart) else "none"} of {len(computer)}, loudest {np.abs(a).max():.3f}')
sys.exit(failed)
