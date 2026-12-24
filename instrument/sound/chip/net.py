# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import sys

import numpy as np

BLOCK, AIM, LOW = 725, 650, 75
rows = []
for path in sys.argv[1:]:
    for line in pathlib.Path(path).read_text().splitlines():
        head, jobs, *tracks = line.split('|')
        rows.append(([float(x) for x in head.split()], [int(float(x)) for x in jobs.split()], ' | '.join(' '.join(t.split()) for t in tracks)))
head = np.array([r[0] for r in rows])
time, low, beside, way = head[:, 5], head[:, 5] - head[:, 4], head[:, 6], head[:, 7]
WAYS = {0: 'no moves, 116 us of controls'}
for first, drums in ((1, 'sixteenths at 140'), (5, 'every 29 ms')):
    WAYS |= {first + i: f'96 moves, 12 drums {drums}, {hands} us of controls' for i, hands in enumerate(('80', '126', '80 and every 100th block 275', '195'))}
whole = time + beside
last = np.append(head[1:, 1] == 0, True)
print(f'net {len(rows)} blocks: us at 50, 90, 99, 99.9, 100 percent', np.percentile(time, [50, 90, 99, 99.9, 100]).round())
print('net count too low by', np.percentile(low, [50, 99, 99.9, 100]).round(), f'us; tracks pushed to half in {(head[:, 3] > 0).mean():.1%} of the blocks, {int(head[last, 2].sum())} tails let go')
for kind, name in WAYS.items():
    its = way == kind
    if not its.any():
        continue
    print(f'net {name}: {its.sum()} blocks, {(head[its, 3] > 0).mean():.1%} with a track forced to half, {int(head[last & its, 2].sum())} tails let go, sound on average {time[its].mean():.0f}, longest {time[its].max():.0f}, whole block at most {whole[its].max():.0f} us of {BLOCK}, {int((whole[its] > AIM).sum())} over the aim of {AIM}, {int((whole[its] > BLOCK).sum())} late')
for name, order in (('longest', np.argsort(-whole)[:4]), ('count too low', np.argsort(-low)[:4])):
    for i in order:
        print('net', name, head[i].tolist(), rows[i][1], rows[i][2])
if whole.max() > BLOCK or low.max() > LOW:
    sys.exit(f'net: a block of {whole.max():.0f} us with the controls, limit {BLOCK}; count too low by {low.max():.0f} us, limit {LOW}')
