import collections, json, pathlib, sys

LINK = {'controls/link.h', 'controls/linked.h', 'controls/far.h', 'screen/far.h'}
LEFT = ('SURVIVED', 'NO TEST', 'NEVER RUN', 'only red tests')
here = pathlib.Path(__file__).parent
rows = [r for path in sorted(pathlib.Path(sys.argv[1]).rglob('*.json')) for r in json.loads(path.read_text())]
floors = dict(line.split() for line in (here / 'floors.txt').read_text().splitlines())
for r in rows:
    r['file'] = pathlib.Path(r['file']).name
    r['name'] = r['group'] + '/' + r['file']
    r.setdefault('sets', ['fixed'])
sizes = {r['name']: r.get('of', 0) for r in rows}
names = sorted(sizes)


def share(some):
    judged = [r for r in some if r['verdict'] == 'caught' or r['verdict'] in LEFT]
    return (100 * sum(r['verdict'] == 'caught' for r in judged) / len(judged) if judged else None), len(judged)


def figure(name, kind):
    return share([r for r in rows if r['name'] == name and (kind == 'all' or kind in r['sets'])])


def shown(value):
    return '   -' if value is None else f'{value:3.0f}%'


def whole(members, kind):
    parts = [(figure(n, kind)[0], sizes[n]) for n in members]
    parts = [(value, size) for value, size in parts if value is not None and size]
    return sum(value * size for value, size in parts) / sum(size for _, size in parts) if parts else None


print(f'{"file":24} fixed fresh  every one run   same code, equal, not compiled, not run, of all')
for name in names:
    count = collections.Counter(r['verdict'] for r in rows if r['name'] == name)
    every, judged = figure(name, 'all')
    print(f'{name:24} {shown(figure(name, "fixed")[0])}  {shown(figure(name, "fresh")[0])}  {shown(every)} of {judged:4}   {count["same code"]:4} {count["equal"]:4} {count["does not compile"]:4} {count["not run"]:4} {sizes[name]:5}')
print('by group, each file weighed by the number of changes possible in it')
for group, members in [(g, [n for n in names if n.split('/')[0] == g]) for g in ('controls', 'screen', 'sound')] + [('link', [n for n in names if n in LINK])]:
    if members:
        print(f'{group:24} {shown(whole(members, "fixed"))}  {shown(whole(members, "fresh"))}  {shown(whole(members, "all"))}')
for r in sorted(rows, key=lambda r: (r['name'], r['line'])):
    if r['verdict'] in LEFT:
        print(f"{r['verdict']} {r['name']}:{r['line']} {r['kind']} {r['old'][:70]!r} -> {r['new'][:30]!r} | {r['text'][:150]}")
wrong = []
for name in names:
    value = figure(name, 'fixed')[0]
    if name in floors and value is not None and round(value) < int(floors[name]):
        wrong.append(f'{name}: {value:.0f} % caught, at least {floors[name]} % before')
if '--part' not in sys.argv:
    wrong += [f'{name}: has a floor, but no change was made in it' for name in floors if name.split('/')[0] in {r['group'] for r in rows} and name not in names]
places = here.parents[1]
for line in (here / 'equal.txt').read_text().splitlines() if (here / 'equal.txt').exists() else []:
    file, old, new, reason = line.split('\t')
    text = ' '.join((places / file).read_text().split()) if (places / file).exists() else ''
    if text.count(' '.join(old.split())) != 1:
        print(f'fell out of equal.txt, its line has changed or stands there more than once: {file} {old[:90]}')
print('\n'.join(wrong) or 'no file fell below its floor')
sys.exit(bool(wrong) or not rows)
