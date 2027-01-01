#!/usr/bin/env python3
import importlib
import json
import pathlib
import subprocess
import sys

import numpy as np

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here / 'families'), str(here.parent)]
sys.dont_write_bytecode = True
from bench import RATE, TOP, PART, WORK, apart, even, print_of, render
from gate import AIR, READY, cut, eighths, groove, level, loudest
from bench import measured

KNOBS = ('reverb', 'delay', 'filter', 'resonance', 'drive', 'shape', 'length', 'width', 'motion', 'envelope', 'bite', 'sub_noise')
WORDS = ('PLAIN', 'SOFT', 'HARD', 'WILD')
PLACES = 17
HEARD, LOUDER, DROWNS, FAINT, STICKS = 1.0, 3.0, -8.0, -34.0, 12.0


def sounds(family):
    made = importlib.import_module(family).SOUNDS
    versions = json.loads((here / 'versions.json').read_text())['sounds']
    for name, sound in made.items():
        for word in WORDS:
            if word == 'PLAIN':
                yield name, word, sound
            elif word in versions.get(name, {}):
                yield name, word, {**sound, 'patch': {**sound['patch'], **versions[name][word]['patch']}}


def rests():
    WORK.mkdir(parents=True, exist_ok=True)
    tool = WORK / 'rests'
    subprocess.run(['gcc', '-std=gnu11', '-O1', '-w', '-o', tool, here / 'rests.c', '-lm'], check=True)
    rows = [list(map(int, line.split())) for line in subprocess.run([tool], check=True, capture_output=True, text=True).stdout.splitlines()]
    return {row[0]: dict(zip(KNOBS, row[1:])) for row in rows}


def turned(name, sound, knob, rest):
    track, wet = PART[sound['kind']], knob in ('reverb', 'delay')
    low, high = sound['range']
    note, pad = sound.get('note', (low + high) // 2), sound['kind'] == 'pad'
    beats = 4 if pad or wet else 1
    held = (3 if pad else 0.75) if not wet else (2 if pad else 0.5)
    g = groove(name + knob, sound)
    for i in range(PLACES + 2):
        g.set(track, max(0, READY + i * beats - 0.12), **{knob: round(TOP * i / (PLACES - 1)) if i < PLACES else rest})
        g.notes(track, [(READY + i * beats, held, note, 96)])
    heard = render(g, READY + (PLACES + 2) * beats, sound['kind'], tail=1)[READY * RATE // 2:]
    return [cut(heard, i * beats, beats - (0.15 if beats > 1 else 0.12)) for i in range(PLACES + 2)], held


def good(takes, held, knob, kind):
    rest = PLACES
    if knob in ('reverb', 'delay'):
        edge = round((held + 0.2) * 0.5 * RATE)
        own = [level(t[edge:]) - loudest(t[:edge]) for t in takes]
        dry = own[0]
        own = own[:PLACES]
        return [(1 if v > max(FAINT, dry + 1.5) else 0) if v < max(DROWNS, dry + 3) else -1 for v in own], [round(v, 1) for v in own]
    sides = [measured(t) for t in takes]
    loud = [loudest(t, 0.1 if kind != 'pad' else 0.5) for t in takes]
    prints = [print_of(even(t)) if level(t) > -70 else None for t in takes]
    mean, spare = (loud[PLACES] + loud[PLACES + 1]) / 2, abs(loud[PLACES] - loud[PLACES + 1]) / 2
    chance = apart(prints[PLACES], prints[PLACES + 1])
    was = max(s['bands'][4] - max(s['bands'][:4]) for s in sides[PLACES:])
    most = (2 * LOUDER if knob in ('filter', 'envelope') else LOUDER) + spare
    bad, out, said = [], [], []
    for i, t in enumerate(takes[:PLACES]):
        edges, s = eighths(t)
        top = int(s.argmax())
        around = np.concatenate([s[max(0, top - 9):max(0, top - 1)], s[top + 2:top + 10]])
        sticks, sharp = s[top] - around.max(initial=-160), sides[i]['bands'][4] - max(sides[i]['bands'][:4])
        far = min(apart(prints[i], prints[r]) for r in (PLACES, PLACES + 1)) if prints[i] is not None else 99
        bad.append(abs(loud[i] - mean) > most or sharp > max(0, was + 2) or (sticks > STICKS and knob == 'resonance' and kind != 'bass'))
        out.append(1 if far >= max(HEARD, 1.3 * chance) else 0)
        said.append((round(loud[i] - mean, 1), round(float(far), 1), round(float(sharp), 1), round(float(sticks), 1)))
    for i in range(PLACES):
        if bad[i] and (i in (0, PLACES - 1) or bad[i - 1] or bad[min(i + 1, PLACES - 1)]):
            out[i] = -1
    return out, said


def zone(marks, knob, value):
    rest = min(PLACES - 1, round(value * (PLACES - 1) / TOP))
    low = high = rest
    marks = [max(m, 0) if i == rest else m for i, m in enumerate(marks)]
    while high + 1 < PLACES and marks[high + 1] >= 0:
        high += 1
    while low > 0 and marks[low - 1] >= 0:
        low -= 1
    if rest == 0:
        heard = [i for i in range(low, high + 1) if marks[i] > 0]
        low = heard[0] if heard else low
    return [low, high]


def main():
    family, out = sys.argv[1], pathlib.Path(sys.argv[2])
    found = json.loads(out.read_text()) if out.exists() else {}
    wanted, start = sys.argv[3:], rests()
    number = {e['name']: e['number'] for e in json.loads((here / 'list.json').read_text())['sounds']}
    for name, word, sound in sounds(family):
        if wanted and name not in wanted or (not wanted and word in found.get(name, {})):
            continue
        row = {}
        own = start[number[name] + 100 * WORDS.index(word)]
        for knob in KNOBS:
            takes, held = turned(name, sound, knob, own[knob])
            marks, said = good(takes, held, knob, sound['kind'])
            row[knob] = zone(marks, knob, own[knob])
            if wanted:
                print(name, word, knob, row[knob], ''.join('-.+'[m + 1] for m in marks), said)
        found.setdefault(name, {})[word] = row
        out.write_text(json.dumps(found))
        print(name, word, row, flush=True)


if __name__ == '__main__':
    main()
