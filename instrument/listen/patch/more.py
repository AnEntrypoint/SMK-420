import importlib.util
import json
import os
import pathlib
import sys

here = pathlib.Path(__file__).resolve().parent
FOLDER = pathlib.Path(os.environ.get('PATCHES', here / 'families'))
MORE = pathlib.Path(os.environ.get('MORE', os.environ.get('PATCHES', here)))
FAMILIES = ('psy', 'psydub', 'roots', 'deep')
FILES = {'sounds': 'more.json', 'kits': 'more_kits.json'}
TURNS, A_TURN, LETTERS = (1, 2, 3, 4), 100, 12


def family(name):
    path = FOLDER / f'{name}.py'
    if not path.exists():
        return None
    spec = importlib.util.spec_from_file_location(f'family_{name}', path)
    module = importlib.util.module_from_spec(spec)
    sys.dont_write_bytecode = True
    spec.loader.exec_module(module)
    return module


def read(what):
    path = MORE / FILES[what]
    return json.loads(path.read_text()) if path.exists() else {}


def write(what, made):
    (MORE / FILES[what]).write_text(json.dumps(made, indent=1, ensure_ascii=False) + '\n')


def listed(what):
    return sorted((e for e in json.loads((here / 'list.json').read_text())[what] if e['state'] == 'passed'), key=lambda e: e['number'])


def short_of(first, turn):
    return f'{first[:LETTERS - 2].rstrip()} {turn}'


def firsts(what):
    return {name: entry | {'family': f, 'turn': 1, 'pad': name} for f in FAMILIES for name, entry in getattr(family(f), what.upper(), {}).items()}


def every(what):
    first, more = firsts(what), read(what)
    twice = sorted(set(first) & set(more))
    if twice:
        sys.exit(f'more: {", ".join(twice)} is the name of a first one too')
    return first | more


def numbers(what):
    of = {(e['family'].lower(), e['name']): e['number'] for e in listed(what)}
    return {name: of[e['family'], e['pad']] + A_TURN * (e['turn'] - 1) for name, e in every(what).items() if (e['family'], e['pad']) in of}


def pads(what, draft=False):
    first, more, found = firsts(what), read(what), []
    at, wrong = {}, []
    for name, entry in more.items():
        pad = first.get(entry['pad'])
        if not pad or pad['family'] != entry['family'] or pad.get('kind') != entry.get('kind'):
            wrong.append(f"{name}: {entry['family']} has no such pad {entry['pad']}")
        if entry['turn'] not in TURNS[1:]:
            wrong.append(f"{name}: turn {entry['turn']}")
        if len(name) > LETTERS:
            wrong.append(f'{name} has more than {LETTERS} letters')
        if (entry['pad'], entry['turn']) in at:
            wrong.append(f"{name} and {at[entry['pad'], entry['turn']]} are both number {entry['turn']} of {entry['pad']}")
        at[entry['pad'], entry['turn']] = name
    for entry in listed(what):
        name = entry['name']
        row = [(name, first[name] | {'listed': entry})]
        for turn in TURNS[1:]:
            other = at.get((name, turn))
            if not other and not draft:
                wrong.append(f'{name} has no number {turn}')
            row.append((other, more[other]) if other else (short_of(name, turn), first[name] | {'listed': entry, 'stands_in': True}))
        found.append((entry, row))
    if wrong:
        sys.exit('more: ' + '; '.join(wrong[:12]) + (f' and {len(wrong) - 12} more' if len(wrong) > 12 else ''))
    return found


def main():
    for what, folder in (('sounds', 'made'), ('kits', 'made_kits')):
        made, was = read(what), read(what)
        for path in sorted((pathlib.Path(sys.argv[1]) / folder).glob('*.json')):
            for name, entry in json.loads(path.read_text()).items():
                old, part = was.get(name, {}), 'patch' if what == 'sounds' else 'drums'
                measured = {k: old[k] for k in ('look', 'lasts') if k in old and old[part] == entry[part]}
                made[name] = {k: v for k, v in entry.items() if k not in ('tries', 'found')} | measured
        if made:
            write(what, made)
        print(f'more: {len(made)} {what} beside the first ones')


if __name__ == '__main__':
    main()
