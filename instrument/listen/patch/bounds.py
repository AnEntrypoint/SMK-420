import concurrent.futures
import json
import os
import pathlib
import sys

import numpy as np
from scipy import signal

import gate
import more
from bench import PART, RATE, TOP, render
from kits import struck

BOOK = pathlib.Path(__file__).parent / 'bounds.json'
ROOM = {'level': 0.7, 'cents': 6.0, 'bright': 0.08, 'length': 0.12, 'moving': 0.3, 'side': 1.2, 'low': 1.0, 'top': 1.5}
EQUAL = 6
BEFORE, UNSEEN = (0, 3, 7, 12, 18, 24), (15, 21)
FAULTS = {
    'louder by 2 dB': lambda p: p | {'level': p['level'] * 1.26},
    'darker by 5 semitones': lambda p: p | {'cutoff': p['cutoff'] - 5, 'bite': p.get('bite', 0) * 0.6},
    'shorter by a third': lambda p: p | {'decay': p['decay'] * 0.6, 'release': p['release'] * 0.5, 'sustain': p.get('sustain', 0) * 0.6},
    'bent by a semitone': lambda p: p | {'bend': p.get('bend', 0) + 1.0, 'bend_time': 1000.0},
    'narrow and still': lambda p: p | {'motion': 0, 'spread': 0, 'width': 1, 'vary': 0, 'wander': 0}}
DRUM_FAULTS = {
    'louder by 2 dB': lambda d: d | {'level': d['level'] * 1.26},
    'higher by a semitone': lambda d: d | {'note': d.get('note', 0) + 1, 'air': d.get('air', 0) + 4},
    'shorter by a third': lambda d: d | {'decay': d.get('decay', 0) * 0.6, 'air_decay': d.get('air_decay', 0) * 0.6, 'hold': d.get('hold', 0) * 0.6}}


def pitch(mono, key):
    size = 1 << 17
    power = np.abs(np.fft.rfft(mono * np.hanning(len(mono)), size))
    cents = np.arange(-150, 151, 2)
    notes = 440 * 2 ** ((key - 69 + cents / 100) / 12)
    found = sum(np.interp(notes * n, np.arange(len(power)) * RATE / size, power) / n for n in (1, 2, 3, 4))
    return float(cents[int(np.argmax(found))])


def facts(sound, key=None, held=0.0):
    mono, side = sound.mean(1), (sound[:, 0] - sound[:, 1]) / 2
    f, t, z = signal.stft(mono, RATE, nperseg=2048, noverlap=2048 - 256)
    power = np.abs(z) ** 2
    curve = 10 * np.log10(power.sum(0) + 1e-14)
    top = int(curve.argmax())
    after = np.flatnonzero(curve[top:] < curve[top] - 20)
    on = curve > curve[top] - 20
    whole = power[:, on].sum(1)
    db = lambda x: float(10 * np.log10(x + 1e-14))
    edges = 60 * 2 ** (np.arange(17) / 2)
    bands = np.array([power[(f >= a) & (f < b)][:, on].sum(0) for a, b in zip(edges, edges[1:])]) + 1e-13
    shape = np.maximum(10 * np.log10(bands / bands.sum(0)), -30)
    given = {'level': gate.loudest(sound, 0.1), 'bright': float((np.log2(f[1:]) * whole[1:]).sum() / whole[1:].sum()),
             'length': float(np.log2(max(1, after[0] if len(after) else len(curve) - top) * 256 / RATE)),
             'moving': float(np.sqrt((np.diff(shape, axis=1) ** 2).mean())) if shape.shape[1] > 1 else 0.0,
             'side': max(-40.0, db((side ** 2).mean()) - db((mono ** 2).mean())),
             'low': max(-30.0, db(whole[f < 120].sum()) - db(whole.sum())), 'top': max(-40.0, db(whole[f > 5000].sum()) - db(whole.sum()))}
    if key is not None:
        start, end = (0.45 * held, 0.95 * held) if held >= 0.15 else (0.005, max(held, 0.08))
        given['cents'] = pitch(mono[int(start * RATE):int(end * RATE)], key)
    return given


def of_sound(name, sound, before=0):
    low, high = sound['range']
    middle, hold = sound.get('note', (low + high) // 2), sound.get('hold', gate.HOLD[sound['kind']])
    gap = max(2.0, 2 * hold + 1.5)
    found = {}
    for place, key, velocity, times in (('soft', middle, 45, EQUAL), ('hard', middle, 118, EQUAL), ('low', low, 96, 3), ('high', high, 96, 3)):
        count = before + times
        heard = gate.notes(name, sound, [(i * gap, 2 * hold, key, velocity) for i in range(count)], count * gap)
        for i in range(before, count):
            for what, value in facts(gate.cut(heard, i * gap, gap), key, hold).items():
                found.setdefault(f'{place} {what}', []).append(value)
    for dial in gate.DIALS:
        for end, turn in (('down', 0.12), ('up', 0.88 if dial != 'filter' else 0.68)):
            count = before + 3
            heard = gate.notes(name, sound, [(i * gap, 2 * hold, middle, 96) for i in range(count)], count * gap, **{dial: TOP * turn})
            for i in range(before, count):
                told = facts(gate.cut(heard, i * gap, gap))
                for what in ('level', 'bright'):
                    found.setdefault(f'{dial} {end} {what}', []).append(told[what])
    return found


def of_kit(name, kit, before=0):
    found = {}
    for drum in kit['drums']:
        hits = struck(name, kit, drum, (96,) * before + (45,) * 4 + (118,) * 4)
        for i in range(8):
            told = facts(gate.cut(hits, (before + i) * 2 + 0.5, 1.9))
            for what in ('level', 'bright', 'length', 'side', 'low', 'top'):
                found.setdefault(f"{drum} {'soft' if i < 4 else 'hard'} {what}", []).append(told[what])
    return found


def bounded(found):
    book = {}
    for what, values in found.items():
        room = ROOM[what.split()[-1]] + 0.7 * (max(values) - min(values))
        book[what] = [round(min(values) - room, 2), round(max(values) + room, 2)]
    return book


def outside(takes, book):
    lines = []
    for what, (low, high) in book.items():
        values = [found.get(what, 1e9) for found in takes]
        if min(values) > high or max(values) < low:
            lines.append(f'{what} is {np.mean(values):.2f}, right is {low} to {high}')
    return lines


def changed(takes, plain):
    return any(abs(np.mean([t[what] for t in takes]) - np.mean([t[what] for t in plain])) > ROOM[what.split()[-1]] for what in plain[0])


def settled(found):
    return {what: float(np.mean(values)) for what, values in found.items()}


def job(asked):
    family, what, name, fault, takes = asked
    made = more.every(what.lower())[name]
    if fault and what == 'SOUNDS':
        made = made | {'patch': FAULTS[fault](made['patch'])}
    elif fault:
        made = made | {'drums': {d: DRUM_FAULTS[fault](v) for d, v in made['drums'].items()}}
    return asked, [settled((of_sound if what == 'SOUNDS' else of_kit)(name, made, before)) for before in takes]


def main():
    words = [w for w in sys.argv[1:] if w[0] != '-']
    all_of = [(e['family'], what.upper(), name) for what in more.FILES for listed, row in more.pads(what, True) for name, e in row if not e.get('stands_in')]
    asked = [a for a in all_of if not words or a[2] in words or a[0] in words]
    label = lambda a: f'{a[0]} {a[2]}' + (' kit' if a[1] == 'KITS' else '')
    book, bad = json.loads(BOOK.read_text()) if BOOK.exists() else {}, 0
    with concurrent.futures.ProcessPoolExecutor(os.cpu_count()) as pool:
        if '--write' in sys.argv:
            heard = {}
            for a, (found,) in pool.map(job, [(*a, None, (before,)) for a in asked for before in BEFORE]):
                for what, value in found.items():
                    heard.setdefault(label(a), {}).setdefault(what, []).append(value)
            book |= {name: bounded(found) for name, found in heard.items()}
            keep = {label(a) for a in all_of}
            rows = ',\n'.join(f' {json.dumps(k)}:{json.dumps(book[k], separators=(",", ":"))}' for k in sorted(book) if k in keep)
            BOOK.write_text('{\n' + rows + '\n}\n')
            print(len(asked), 'measured')
            return 0
        plain = {}
        for a, found in pool.map(job, [(*a, None, UNSEEN) for a in asked]):
            plain[a[:3]] = found
            lines = outside(found, book[label(a)]) if label(a) in book else ['has passed and has no bounds: bounds.py --write']
            bad += bool(lines)
            print(f"{label(a)}: {'; '.join(lines[:6]) or 'right'}{f' and {len(lines) - 6} more' if len(lines) > 6 else ''}")
        if '--faults' in sys.argv:
            planted = [(*a, fault, UNSEEN) for a in asked for fault in (FAULTS if a[1] == 'SOUNDS' else DRUM_FAULTS)]
            heard = [(a, found) for a, found in pool.map(job, planted) if changed(found, plain[a[:3]])]
            print(f'{len(planted) - len(heard)} planted faults change nothing that is measured')
            planted = heard
            missed = [f'{label(a)}: {a[3]}' for a, found in planted if not outside(found, book.get(label(a), {}))]
            print(f'{len(planted) - len(missed)} of {len(planted)} planted faults found')
            print('\n'.join(['not found:', *missed]) if missed else 'none missed')
            bad += len(missed) > len(planted) * 0.1
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
