#!/usr/bin/env python3
import importlib
import json
import math
import os
import pathlib
import sys

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), os.environ.get('PATCHES', str(here / 'families'))]
sys.dont_write_bytecode = True
import more

FAMILIES = ('psy', 'psydub', 'roots', 'deep')
GUIDE = pathlib.Path(os.environ.get('GUIDE', here.parents[3] / 'sounddesign/data'))


def hz(note):
    return 440 * 2 ** ((note - 69) / 12)


def rest(p, note):
    return hz(p['cutoff'] + p.get('open', 0) + p['track'] * (note - 48))


def peak(p, note):
    return hz(p['cutoff'] + p.get('open', 0) + p['track'] * (note - 48) + p['contour'])


def ms(seconds):
    return 1000 * seconds


def percent(share):
    return 100 * share


def cents(detune):
    return detune


def octaves(semitones):
    return semitones / 12


def beat_hz(beats, bpm):
    return bpm / 60 / beats


def db(share):
    return 20 * math.log10(max(share, 1e-6))


def fall(drum):
    return 12 * math.log2(1 + drum['drop'] + drum['snap'])


def place(value, sweet, widest):
    if sweet[0] - 1e-9 <= value <= sweet[1] + 1e-9:
        return 'sweet'
    return 'range' if widest[0] - 1e-9 <= value <= widest[1] + 1e-9 else 'OUTSIDE'


def checked(family):
    follows = importlib.import_module('follows_mended').mended(importlib.import_module(f'follows_{family}').FOLLOWS)
    made = importlib.import_module(family)
    lines, wrong = [], []
    things = {**{n: s['patch'] for n, s in made.SOUNDS.items()}, **{n: k['drums'] for n, k in made.KITS.items()}}
    for name in things:
        if name not in follows:
            wrong.append(f'{name}: no page named')
            continue
        entry = follows[name]
        known = {}
        for page in entry['pages']:
            file = GUIDE / f'{page}.json'
            known[page] = {s['name'] for s in json.loads(file.read_text())['settings']} if file.exists() else None
            if known[page] is None and GUIDE.exists():
                wrong.append(f'{name}: no page {page}')
        seen = set()
        for row in entry['rows']:
            page, setting, value, sweet, widest = row[:5]
            excuse = row[5] if len(row) > 5 else ''
            number = value(things[name])
            at = place(number, sweet, widest)
            seen.add((page, setting))
            lines.append((name, page, setting, round(number, 4), sweet, widest, at, excuse))
            if known.get(page) and setting not in known[page]:
                wrong.append(f'{name}: {page} has no setting {setting}')
            if at == 'OUTSIDE' or at == 'range' and not excuse:
                wrong.append(f'{name}: {page}, {setting} is {number:.4g}, {at}: sweet {sweet}, range {widest}')
        for page, settings in known.items():
            for setting in sorted((settings or set()) - {s for p, s in seen if p == page} - {s for p, s, _ in entry.get('not_here', []) if p == page}):
                wrong.append(f'{name}: {page}, {setting} neither checked nor given a reason')
    return lines, wrong


def spans_of(entry):
    if 'patch' in entry:
        return [(field, entry['patch'].get(field, 0), span) for field, span in entry.get('spans', {}).items()]
    return [(f'{drum} {field}', entry['drums'][drum].get(field, 0), span) for drum, spans in entry.get('spans', {}).items() for field, span in spans.items()]


def within(family):
    lines, wrong = [], []
    for what in more.FILES:
        for name, entry in more.read(what).items():
            if entry['family'] != family:
                continue
            spans, pages = spans_of(entry), entry.get('pages', [])
            if not spans or not pages:
                wrong.append(f'{name}: no page named')
            named = {span[2].split('|')[0].strip() for _, _, span in spans} - {'own'}
            wrong += [f'{name}: no page {page}' for page in sorted(named | set(pages)) if GUIDE.exists() and not (GUIDE / f'{page}.json').exists()]
            for field, number, (low, high, why) in spans:
                if field.split()[-1] == 'level':
                    continue
                at = 'span' if low - 1e-3 <= number <= high + 1e-3 else 'OUTSIDE'
                lines.append((name, *(part.strip() for part in why.split('|', 1)), field, number, (low, high), at))
                if at == 'OUTSIDE':
                    wrong.append(f'{name}: {field} is {number:.4g}, {why} asks for {low} to {high}')
    return lines, wrong


def main():
    bad = 0
    for family in sys.argv[1:] or FAMILIES:
        lines, wrong = checked(family)
        for line in lines:
            print(family, *line, sep=' | ')
        count = {w: sum(l[6] == w for l in lines) for w in ('sweet', 'range', 'OUTSIDE')}
        more_lines, more_wrong = within(family)
        for line in more_lines:
            print(family, *line, sep=' | ')
        wrong += more_wrong
        print(family, len(lines), 'rows', count, 'and', len(more_lines), 'numbers of the new ones,', len(wrong), 'open')
        for w in wrong:
            print('  OPEN', w)
        bad += len(wrong)
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
