# SPDX-License-Identifier: GPL-3.0-only
import sys

import numpy as np

PARTS = 'bass lead stab pad drums effects mix'.split()
rows, took, seen, scene, beside, early = [], [], [], [], [], []
for line in open(sys.argv[1]):
    head, jobs, *tracks = line.split('|')
    head = [float(x) for x in head.split()]
    rows.append([[int(x) for x in t.split()] for t in tracks])
    took.append([float(x) for x in jobs.split()])
    seen.append(head[4]); early.append(head[5]); beside.append(head[6]); scene.append(int(head[7]))
rows, took, seen, whole, beside, scene = np.array(rows), np.array(took), np.array(seen), np.array(early), np.array(beside), np.array(scene)


def chain(f, wide):
    sides = 1 + wide
    return np.where(wide, 9, 4) + f[:, 5] * sides * np.where(f[:, 10], 18, 8) + f[:, 6] * sides * 9 + f[:, 7] * 13


def terms(f):
    voices, half, stack, src = f[:, 0], f[:, 1], f[:, 2], f[:, 4]
    wide = (stack > 1) | (f[:, 11] > 0)
    bit = lambda b: (src >> b) & 1
    sources = 5 + 9 * bit(4) + 5 * bit(5) + 6 * bit(6) + 6 * bit(1) + 5 * bit(0) + 6 * bit(2) + 8 * bit(3)
    bent = f[:, 13]
    links = 16 + chain(f, wide)
    turns = 5 * voices * f[:, 12]
    thin = links // 2 + turns + voices * (12 + sources // 2 + (stack * np.where(bent, 4, 5) + 1) // 2 + np.where(bent, stack * 3 // 2, 0))
    full = links + turns + turns // 2 + voices * (12 + sources + stack * np.where(bent, 6, 3))
    none = 5 + np.where(half, chain(f, wide) // 2, chain(f, wide))
    return np.where(voices == 0, none, np.where(half, thin, full))


def drums(f):
    tone, ring, looped, metal, colour = f[:, 16] & 15, f[:, 16] >> 4 & 15, f[:, 16] >> 8 & 15, f[:, 16] >> 12 & 15, f[:, 16] >> 16
    return 5 + 9 * f[:, 0] + 9 * (f[:, 4] - metal) + 12 * metal + 4 * tone + 6 * f[:, 12] + 7 * f[:, 15] + 6 * colour + chain(f, np.ones(len(f), bool))


count = np.stack([terms(rows[:, k]) for k in range(4)] + [drums(rows[:, 4])], 1)
low = took[:, :5] - count
for k in range(5):
    print('costs', PARTS[k], 'took less count, us at 1 10 50 90 99 100 %:', np.percentile(low[:, k], [1, 10, 50, 90, 99, 100]).round())
print('costs effects at 50 90 99 100 %', np.percentile(took[:, 5], [50, 90, 99, 100]).round(), 'mix', np.percentile(took[:, 6], [50, 90, 99, 100]).round())
uneven = whole - took[:, 6] - took[:, :6].sum(1) / 2
print('costs longer core less half of all, at 1 50 90 99 100 %', np.percentile(uneven, [1, 50, 90, 99, 100]).round())
names = 'voices half stack bite src driven filter colour past way works wide turns bent moves k18 k19'.split()
for k in range(5):
    f = rows[:, k]
    sounding = f[:, 0] > 0
    for half in (0, 1) if k < 4 else (0,):
        at = sounding & (f[:, 1] == half)
        if at.sum() < 100:
            continue
        print('costs', PARTS[k], 'half' if half else 'full', at.sum(), 'blocks, low by', low[at, k].mean().round(1))
        for i, name in enumerate(names):
            if i in (4, 16):
                continue
            said = [f'{v}:{low[at & (f[:, i] == v), k].mean():.0f}/{(at & (f[:, i] == v)).sum()}' for v in np.unique(f[at, i])[:14] if (at & (f[:, i] == v)).sum() > 40]
            if len(said) > 1:
                print('   ', name, ' '.join(said))
        if k < 4:
            print('    sources', ' '.join(f'{b}:{low[at & (f[:, 4] >> i & 1 > 0), k].mean():.0f}/{(at & (f[:, 4] >> i & 1 > 0)).sum()}' for i, b in enumerate('noise sub sync vowel sine pulse saw'.split()) if (at & (f[:, 4] >> i & 1 > 0)).sum()))
        else:
            for name, x in (('tone', f[:, 16] & 15), ('ring', f[:, 16] >> 4 & 15), ('looped', f[:, 16] >> 8 & 15), ('metal', f[:, 16] >> 12 & 15), ('coloured', f[:, 16] >> 16)):
                print('   ', name, ' '.join(f'{v}:{low[at & (x == v), k].mean():.0f}/{(at & (x == v)).sum()}' for v in np.unique(x[at]) if (at & (x == v)).sum() > 40))
order = np.argsort(-(whole - seen))[:400:8]
for i in order:
    print('costs case', scene[i], 'seen', int(seen[i]), 'took', whole[i], 'uneven', uneven[i].round(), 'low by part', low[i].round().astype(int).tolist(), 'effects', took[i, 5].round(), 'mix', took[i, 6].round(), 'rows', ' | '.join(' '.join(map(str, r)) for r in rows[i]))
