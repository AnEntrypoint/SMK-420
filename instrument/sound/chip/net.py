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
USUAL = 1
WAYS = {0: 'load tool, 13 notes and 12 drums, 35 us of controls', USUAL: 'usual playing, a bass, a lead or a chord of four, four to six drums, 35 us of controls'}
for first, drums, most in ((2, 'sixteenths at 140', 3), (5, 'every 29 ms', 4)):
    WAYS |= {first + i: f'96 moves, 12 drums {drums}, {hands} us of controls' for i, hands in enumerate(('80', '126', '80 and every 100th block 275', '195')[:most])}
whole = time + beside
OUTER = [kind for kind, name in WAYS.items() if name.endswith('195 us of controls')]
inner = ~np.isin(way, OUTER)
last = np.append(head[1:, 1] == 0, True)
print(f'net {len(rows)} blocks: us at 50, 90, 99, 99.9, 100 percent', np.percentile(time, [50, 90, 99, 99.9, 100]).round())
print('net count too low by', np.percentile(low, [50, 99, 99.9, 100]).round(), f'us; tracks pushed to half in {(head[:, 3] % 64 > 0).mean():.1%} of the blocks, {int(head[last, 2].sum())} tails let go')
for kind, name in WAYS.items():
    its = way == kind
    if not its.any():
        continue
    print(f'net {name}: {its.sum()} blocks, {(head[its, 3] % 64 > 0).mean():.1%} with a track forced to half, {(head[its, 3] >= 64).mean():.1%} with drums at half the rate, {int(head[last & its, 2].sum())} tails let go ({int(head[last & its, 8].sum())} loud), sound on average {time[its].mean():.0f}, longest {time[its].max():.0f}, whole block at most {whole[its].max():.0f} us of {BLOCK}, {int((whole[its] > AIM).sum())} over the aim of {AIM}, {int((whole[its] > BLOCK).sum())} late')
    late = its & (whole > BLOCK)
    if late.any():
        parts = 'bass lead stab pad drums effects mix'.split()
        spent = np.array([r[1] for r in rows])
        print('net   the late ones against all, us: ' + ', '.join(f'{part} {a:.0f}/{b:.0f}' for part, a, b in zip(parts, spent[late].mean(0), spent[its].mean(0))) + f'; {(head[late, 3] >= 64).mean():.0%} with drums at half the rate; seen by the rule {head[late, 4].mean():.0f}, took {time[late].mean():.0f}')
for name, order in (('longest', np.argsort(-whole)[:4]), ('count too low', np.argsort(-low)[:4])):
    for i in order:
        print('net', name, head[i].tolist(), rows[i][1], rows[i][2])
usual = way == USUAL
dull, loud = int((head[usual, 3] >= 64).sum()), int(head[last & usual, 8].sum())
if dull or loud:
    print(f'net: usual playing has {dull} blocks with drums at half the rate and {loud} loud tails let go, none is allowed')
if dull or loud or whole[inner].max() > BLOCK or low.max() > LOW:
    sys.exit(f'net: a block of {whole[inner].max():.0f} us with the controls (195 us at every block left out), limit {BLOCK}; count too low by {low.max():.0f} us, limit {LOW}')
