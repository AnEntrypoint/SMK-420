# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import sys

import numpy as np

LONGEST, LOW = 616 - 116 + 100, 160
rows = []
for path in sys.argv[1:]:
    for line in pathlib.Path(path).read_text().splitlines():
        head, jobs, *tracks = line.split('|')
        rows.append(([float(x) for x in head.split()], [int(float(x)) for x in jobs.split()], ' | '.join(' '.join(t.split()) for t in tracks)))
head = np.array([r[0] for r in rows])
time, low = head[:, 5], head[:, 5] - head[:, 4]
last = np.append(head[1:, 1] == 0, True)
print(f'net {len(rows)} blocks: us at 50, 90, 99, 99.9, 100 percent', np.percentile(time, [50, 90, 99, 99.9, 100]).round())
print('net count too low by', np.percentile(low, [50, 99, 99.9, 100]).round(), f'us; tracks pushed to half in {(head[:, 3] > 0).mean():.1%} of the blocks, {int(head[last, 2].sum())} tails let go')
for name, order in (('longest', np.argsort(-time)[:4]), ('count too low', np.argsort(-low)[:4])):
    for i in order:
        print('net', name, head[i].tolist(), rows[i][1], rows[i][2])
if time.max() > LONGEST or low.max() > LOW:
    sys.exit(f'net: a block of {time.max():.0f} us, limit {LONGEST}; count too low by {low.max():.0f} us, limit {LOW}')
