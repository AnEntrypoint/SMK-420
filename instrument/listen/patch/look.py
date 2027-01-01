import json
import pathlib
import sys

import numpy as np
from scipy import signal

import gate
import more
from bench import RATE
from kits import judged, struck

HELD = {'bass': 0.5, 'lead': 1.0, 'stab': 0.5, 'pad': 8.0}


def scale(value, low, high):
    return round(float(np.clip(np.log(max(value, 1e-9) / low) / np.log(high / low), 0, 1)), 2)


def look(name, sound):
    middle, held = sound.get('note', sum(sound['range']) // 2), HELD[sound['kind']]
    heard = gate.notes(name, sound, [(0, held * 2, middle, 100)], held * 2 + 6)
    mid = heard.mean(1)
    f, t, z = signal.stft(mid, RATE, nperseg=2048, noverlap=2048 - 480)
    power = np.abs(z) ** 2
    loud = 10 * np.log10(power.sum(0) + 1e-14)
    top = int(loud.argmax())
    sounding = np.flatnonzero(loud > loud.max() - 20)
    lasts = (sounding[-1] - sounding[0] + 1) * 480 / RATE
    square = f ** 2
    ear = (12194 ** 2 * square ** 2 / ((square + 20.6 ** 2) * np.sqrt((square + 107.7 ** 2) * (square + 737.9 ** 2)) * (square + 12194 ** 2) + 1e-9)) ** 2
    part = power[:, sounding] * ear[:, None]
    centre = np.exp((np.log(f[1:, None]) * part[1:]).sum(0) / (part[1:].sum(0) + 1e-14))
    weight = part.sum(0)
    bright = np.exp((np.log(centre) * weight).sum() / weight.sum())
    edges = 60 * 2 ** (np.arange(25) / 3)
    bands = np.array([part[(f >= a) & (f < b)].sum(0) for a, b in zip(edges, edges[1:])]) + 1e-12
    shape = 10 * np.log10(bands / bands.sum(0))
    shape = np.maximum(shape, -35)
    steps = shape[:, ::max(1, len(sounding) // 24)]
    share = 10 ** (steps.mean(1) / 20)
    moving = float(np.sqrt((np.diff(steps, axis=1) ** 2 * share[:, None]).sum() / (share.sum() * max(1, steps.shape[1] - 1)))) if steps.shape[1] > 2 else 0.0
    return {'bright': scale(bright, 80, 4000), 'long': scale(lasts, 0.03, 8.5), 'moving': scale(moving, 0.5, 8)}, (round(float(bright)), round(lasts, 3), round(moving, 2))


def drum_look(name, kit, drum):
    heard = struck(name, kit, drum, (100,), 6).mean(1)
    f, t, z = signal.stft(heard, RATE, nperseg=2048, noverlap=2048 - 240)
    power = np.abs(z) ** 2
    loud = 10 * np.log10(power.sum(0) + 1e-14)
    sounding = np.flatnonzero(loud > loud.max() - 20)
    part = power[:, sounding].sum(1)
    centre = float(np.exp((np.log(f[1:]) * part[1:]).sum() / (part[1:].sum() + 1e-14)))
    return centre, max(0.01, len(sounding) * 240 / RATE - 2048 / RATE * 0.6)


def kit_look(name, kit):
    found = {drum: drum_look(name, kit, drum) for drum in kit['drums']}
    heard = {drum: value for drum, value in found.items() if kit.get('names', {}).get(drum) != 'Empty'}
    turns = np.mean([v['equal hits apart'] for v in judged(name, kit)[1].values() if 'equal hits apart' in v])
    drums = {drum: {'name': kit['names'][drum], 'kind': kit['stuff'][drum], 'lasts': scale(lasts, 0.02, 3)} for drum, (_, lasts) in found.items()}
    mean = lambda i: float(np.exp(np.mean([np.log(v[i]) for v in heard.values()])))
    return {'bright': scale(mean(0), 80, 8000), 'long': scale(mean(1), 0.02, 1.5), 'moving': scale(turns, 0.5, 8)}, drums


def main():
    path = pathlib.Path(__file__).parent / 'list.json'
    book, writes = json.loads(path.read_text()), '--write' in sys.argv
    asked = [a for a in sys.argv[1:] if a != '--write']
    made = {what: more.read(what) for what in more.FILES}
    for family in (f for f in gate.FAMILIES if f in asked or 'more' in asked):
        mine = lambda what: {n: e for n, e in more.every(what).items() if e['family'] == family and (family in asked or e['turn'] > 1)}
        for name, sound in mine('sounds').items():
            found, raw = look(name, sound)
            if name in made['sounds']:
                made['sounds'][name]['look'] = found
            print(f'{family:7} {name:13} {found} {raw}')
            for entry in book['sounds']:
                if writes and entry['name'] == name and entry['family'].lower() == family and entry['state'] == 'passed':
                    entry['look'] = found
        for name, kit in mine('kits').items():
            found, drums = kit_look(name, kit)
            if name in made['kits']:
                made['kits'][name] |= {'look': found, 'lasts': {drum: about['lasts'] for drum, about in drums.items()}}
            print(f'{family:7} kit {name:13} {found} {drums}')
            for entry in book['kits']:
                if writes and entry['name'] == name and entry['family'].lower() == family and entry['state'] == 'passed':
                    entry['look'], entry['drums'] = found, drums
    if writes:
        for what, entries in made.items():
            if entries:
                more.write(what, entries)
        rows = lambda key: ',\n'.join('  ' + json.dumps(e, separators=(',', ':'), ensure_ascii=False) for e in book[key])
        path.write_text('{\n "look":' + json.dumps(book['look']) + ',\n "families":' + json.dumps(book['families']) + ',\n "sounds":[\n' + rows('sounds') + '\n ],\n "kits":[\n' + rows('kits') + '\n ]\n}\n')


if __name__ == '__main__':
    main()
