#!/usr/bin/env python3
import importlib
import json
import os
import pathlib
import random
import sys

import numpy as np

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here / 'families'), str(here.parent)]
sys.dont_write_bytecode = True
import gate
import kits
from bench import apart, print_of
from gate import cut, loudest

WORDS = ('SOFT', 'HARD', 'WILD')
HATS = ('CLOSED_HAT', 'OPEN_HAT', 'SHAKER', 'RIDE')
KICKS = ('KICK', 'KICK_SHORT')
PAGE = {'SOFT': 'velocity-and-ghost-notes', 'HARD': 'saturation-and-clipping', 'WILD': 'zaps-and-glitch-percussion'}


def soft(p, drum, s, one):
    p['push'] = 1 + (p.get('push', 1) - 1) * s(0.2, 0.6)
    p['click'] = p.get('click', 0) * s(0.1, 0.5)
    p['air'] = p.get('air', 80) - s(3, 9)
    p['air_high'] = p.get('air_high', 0) * s(0.2, 0.6)
    p['metal'] = p.get('metal', 0) * s(0.3, 0.8)
    if drum in KICKS:
        p['decay'] = p.get('decay', 0.2) * s(0.9, 1.25)
        p['snap'] = p.get('snap', 0) * s(0.3, 0.7)
        p['ring'] = p.get('ring', 0) * s(0.2, 0.7)
    elif drum in HATS:
        p['air_decay'] = p.get('air_decay', 0.05) * s(0.6, 0.9)
        p['air_attack'] = p.get('air_attack', 0) + s(0.001, 0.006)
    else:
        p['noise'] = p.get('noise', 0) * s(0.3, 0.75)
        p['decay'] = p.get('decay', 0.2) * s(0.7, 1.1)
        p['air_decay'] = p.get('air_decay', 0.05) * s(0.6, 0.95)
        p['note'] = p.get('note', 50) - s(0, 2.5)


def hard(p, drum, s, one):
    p['push'] = p.get('push', 1) * s(1.3, 2.0) + 0.2
    p['click'] = min(1, p.get('click', 0) + s(0.08, 0.3))
    p['air_high'] = min(1, p.get('air_high', 0) + s(0.05, 0.25))
    if drum in KICKS:
        p['snap'] = p.get('snap', 0) + s(0.2, 0.8)
        p['drop'] = p.get('drop', 0) * s(1.05, 1.5)
        p['decay'] = p.get('decay', 0.2) * s(0.7, 0.95)
    elif drum in HATS:
        p['metal'] = min(1, p.get('metal', 0) + s(0.1, 0.35))
        p['air_decay'] = p.get('air_decay', 0.05) * s(0.6, 1.0)
        p['air'] = p.get('air', 100) + s(0, 4)
    else:
        p['noise'] = p.get('noise', 0) * s(1.1, 1.7) + s(0, 0.1)
        p['note'] = p.get('note', 50) + s(0.5, 3)
        p['drop'] = p.get('drop', 0) + s(0.03, 0.25)
        p['decay'] = p.get('decay', 0.2) * s(0.6, 0.95)
        p['air'] = p.get('air', 80) + s(1, 5)


def wild(p, drum, s, one):
    if drum in KICKS:
        p['drop'] = p.get('drop', 0) * s(1.1, 1.8) + s(0.05, 0.3)
        p['drop_time'] = p.get('drop_time', 0.05) * s(1.2, 2.2)
        p['ring'] = p.get('ring', 0) + s(0.2, 0.8)
        p['push'] = p.get('push', 1) * s(1.0, 1.5)
        return
    p['ratio'] = one((1.41, 1.78, 2.32, 2.76, 3.14, 3.9, 4.6, 5.4)) * s(0.97, 1.03)
    p['ring'] = min(3, p.get('ring', 0) * s(1.1, 1.6) + s(0.3, 1.2))
    p['vary'] = min(1, p.get('vary', 0) + s(0.2, 0.5))
    p['click'] = min(1, p.get('click', 0) + s(0, 0.15))
    if drum in HATS:
        p['air'] = p.get('air', 100) + s(-12, 2)
        p['metal'] = min(1, p.get('metal', 0) + s(0.1, 0.5))
        p['air_width'] = p.get('air_width', 1) * s(0.35, 0.7)
        p['tone'] = min(1, p.get('tone', 0) + s(0.05, 0.3))
        p['decay'] = p.get('decay', 0.03) * s(1.2, 3)
        return
    p['note'] = p.get('note', 50) + one((-5, -3, 3, 5, 7)) + s(-0.5, 0.5)
    p['drop'] = (p.get('drop', 0) + s(0.2, 1.2)) * (1 if p.get('drop', 0) >= 0 else -1)
    p['drop_time'] = p.get('drop_time', 0.05) * s(1.0, 2.5)
    p['air_width'] = p.get('air_width', 1) * s(0.5, 0.9)


MAKE = {'SOFT': soft, 'HARD': hard, 'WILD': wild}
LEAST = {'SOFT': 1.7, 'HARD': 1.7, 'WILD': 2.6}


def tidy(p):
    return {k: (v if isinstance(v, int) else float(f'{v:.4g}')) for k, v in p.items()}


def hit(name, kit, drum):
    return cut(kits.struck(name, kit, drum, (100,)), 0.5, 1.9)


def one_drum(name, kit, word, drum, prints, chance, tries):
    s = lambda a, b: min(b, max(a, chance.gauss((a + b) / 2, (b - a) / 4)))
    was = hit(name, kit, drum)
    own, level = print_of(was), loudest(was, 0.05)
    best = None
    for _ in range(tries):
        p = dict(kit['drums'][drum])
        MAKE[word](p, drum, s, chance.choice)
        p = tidy(p)
        made = kit | {'drums': kit['drums'] | {drum: p}}
        now = hit(f'{name} {word}', made, drum)
        here_ = loudest(now, 0.05)
        if not np.isfinite(here_) or here_ < -70:
            continue
        p['level'] = round(min(2.5, p.get('level', 0.5) * 10 ** ((level - here_) / 20)), 4)
        now = hit(f'{name} {word}', made, drum)
        if abs(loudest(now, 0.05) - level) > 1.5:
            continue
        away = apart(print_of(now), own)
        rest = min((apart(print_of(now), q) for q in prints), default=9)
        if away < LEAST[word] or rest < 1.6:
            continue
        alone, _, _ = kits.judged(f'{name} {word}', {'drums': {drum: p}})
        alone = [w for w in alone if not w.startswith('missing') and 'under the kick' not in w]
        if alone:
            continue
        score = abs(away - (3 if word != 'WILD' else 5))
        if best is None or score < best[0]:
            best = (score, p, print_of(now), round(float(away), 1))
    return best


def main():
    family, out, tries = sys.argv[1], pathlib.Path(sys.argv[2]), int(sys.argv[3])
    modules = {f: importlib.import_module(f) for f in gate.FAMILIES}
    own = modules[family].KITS
    prints = {d: [] for d in kits.DRUM_NAMES}
    for f, m in modules.items():
        for n, k in getattr(m, 'KITS', {}).items():
            for d in k['drums']:
                if k.get('names', {}).get(d) != 'Empty':
                    prints[d].append(print_of(hit(n, k, d)))
    done = json.loads(out.read_text()) if out.exists() else {}
    for name, kit in own.items():
        known = {w.split(': bass')[0] for w in kits.together(family, {name: kit}, modules[family].SOUNDS)}
        for word in WORDS:
            if done.get(name, {}).get(word):
                continue
            chance, drums, kept, why = random.Random(f'{name}/{word}/{os.environ.get("SEED", 0)}'), {}, [], []
            for drum, p in kit['drums'].items():
                if kit.get('names', {}).get(drum) == 'Empty':
                    drums[drum] = p
                    continue
                best = one_drum(name, kit, word, drum, prints[drum], chance, tries)
                if best:
                    drums[drum] = best[1]
                    kept.append((drum, best[2], best[3]))
                else:
                    drums[drum] = p
                    why.append(drum)
            for _ in range(4):
                wrong, _, _ = kits.judged(f'{name} {word}', kit | {'drums': drums})
                wrong += [w for w in kits.together(family, {name: kit | {'drums': drums}}, modules[family].SOUNDS) if w.split(': bass')[0] not in known]
                back = [d for d, _, _ in kept if any(d in w.replace(',', ' ').replace(':', ' ').split() for w in wrong)][-1:]
                if not back and any(': bass' in w for w in wrong):
                    back = [d for d, _, _ in kept if d in KICKS][:1]
                if not back:
                    break
                drums[back[0]] = kit['drums'][back[0]]
                kept, why = [k for k in kept if k[0] != back[0]], why + back
            print(name, word, 'changed', len(kept), 'as before', why, 'wrong', wrong, flush=True)
            if wrong or len(kept) < 7:
                continue
            for d, q, _ in kept:
                prints[d].append(q)
            done.setdefault(name, {})[word] = {'page': PAGE[word], 'drums': {d: {k: v for k, v in p.items() if kit['drums'][d].get(k) != v} for d, p in drums.items()}, 'apart': {d: a for d, _, a in kept}}
            out.write_text(json.dumps(done, indent=1))


if __name__ == '__main__':
    main()
