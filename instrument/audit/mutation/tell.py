import collections, json, pathlib, sys

rows = [r for path in sorted(pathlib.Path(sys.argv[1]).rglob('*.json')) for r in json.loads(path.read_text())]
floors = dict(line.split() for line in pathlib.Path(__file__).with_name('floors.txt').read_text().splitlines())
for r in rows:
    r['file'] = pathlib.Path(r['file']).name
count = collections.defaultdict(collections.Counter)
for r in rows:
    count[r['group'] + '/' + r['file']][r['verdict']] += 1
low = []
for name, c in sorted(count.items()):
    judged = c['caught'] + c['SURVIVED'] + c['NO TEST']
    share = round(100 * c['caught'] / judged) if judged else 0
    floor = int(floors.get(name, 0))
    if share < floor:
        low.append(f'{name}: {share} % caught, at least {floor} % before')
    print(f'{name:22} caught {c["caught"]:3} of {judged:3} = {share:3} %   not compiled {c["does not compile"]}, not run {c["not run"]}')
for r in sorted(rows, key=lambda r: (r['group'], r['file'], r['line'])):
    if r['verdict'] in ('SURVIVED', 'NO TEST'):
        print(f"{r['verdict']} {r['group']}/{r['file']}:{r['line']} {r['kind']} {r['old'][:70]!r} -> {r['new'][:30]!r} | {r['text'][:150]}")
low += [f'{name}: has a floor, but no change was made in it' for name in floors if name.split('/')[0] in {r['group'] for r in rows} and name not in count]
print('\n'.join(low) or 'no file fell below its floor')
sys.exit(bool(low) or not rows)
