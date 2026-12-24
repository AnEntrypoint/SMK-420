import collections, concurrent.futures, json, os, pathlib, re, shutil, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
instrument = here.parents[1]
root = instrument.parent
CASES = instrument / 'cases'
PLANTED = here / 'planted.tsv'
COLUMNS = ['check', 'fault', 'commit', 'run', 'result']
REPOSITORY = 'AnEntrypoint/SMK-420'
LOOKS = {'presses', 'audio', 'light', 'screen', 'knob', 'knobs', 'watch', 'writes', 'usb', 'jack', 'radio'}
DOES = {'wait', 'beats', 'tap', 'down', 'up', 'pedal', 'at', 'turn', 'dial', 'preset', 'fader', 'wheel', 'repeat', 'each', 'end', 'given', 'fill', 'power', 'clear', 'count', 'listen', 'during', 'mc', 'case', 'covers', 'in'}
NOT_CHECKS = {'choose', 'tell'}


def table(path):
    lines = path.read_text().splitlines() if path.exists() else []
    names = lines[0].split('\t') if lines else []
    rows = []
    for n, line in enumerate(lines[1:], 2):
        parts = line.split('\t')
        if len(parts) != len(names):
            sys.exit(f'{path.name}:{n}: {len(parts)} columns, {len(names)} wanted')
        rows.append(dict(zip(names, parts)))
    return rows


def plain(text):
    return re.sub(r'\\(.)', lambda m: {'n': '\n', 't': '\t'}.get(m[1], m[1]), text)


def faults():
    found = {}
    for path in sorted((here / 'faults').glob('*.tsv')):
        for row in table(path):
            one = found.setdefault(row['fault'], dict(checks=set(), edits=[]))
            one['checks'] |= set(row['checks'].split())
            one['edits'].append((row['file'], plain(row['old']), plain(row['new'])))
    return found


def planted_in(top, edits):
    for file, old, new in edits:
        path = top / file
        text = path.read_text() if path.exists() else ''
        if text.count(old) != 1:
            return f'{file}: {text.count(old)} places for {old[:80]!r}'
        path.write_text(text.replace(old, new))
    return ''


def verb(line):
    w = line.split()
    if len(w) < 2 or w[0] in DOES or line.startswith('usb gets') or w[1] == 'noted':
        return None
    if w[0] == 'light':
        return 'verb light ' + re.sub(r'^(red-green|green-yellow|yellow-green|red|green|yellow|white|blue|magenta|cyan|violet)\b', 'colour', w[2])
    if w[0] in LOOKS:
        said = w[3] if w[0] == 'watch' else w[2] if w[0] == 'knob' else w[1]
        said = w[3] if said == 'is' and w[3] in ('still', 'moving') else said
        return f'verb {w[0]} ' + ('as noted' if line.endswith('as noted') else said) + (f' {w[2]}' if said == 'starts' and len(w) > 2 and w[2] in ('at', 'with') else '')
    part = w[2:3] if w[1] in ('has', 'lacks') else []
    return ' '.join(['verb sound', w[1], *part, *[x for x in ('until', 'at', 'after', 'places') if x in w[2:]]])


def case_lines():
    for path in sorted(CASES.glob('*.case')):
        for line in path.read_text().splitlines():
            yield line.strip()


def checks():
    found = [f'{group}/{path.name}' for group, pattern in (('controls', '*test.c'), ('screen', '*_test.c'), ('sound', '*_test.c')) for path in sorted((instrument / group).glob(pattern))]
    found += [f'emu/{path.stem}' for path in sorted((instrument / 'emu/src/bin').glob('*.rs'))]
    found += [line[5:] for line in case_lines() if line.startswith('case ')]
    found += sorted({v for v in map(verb, case_lines()) if v})
    for path in sorted((root / '.github/workflows').glob('audit-*.yml')):
        jobs = path.read_text().split('\njobs:\n')[1]
        found += [f'{path.stem}/{job}' for job in re.findall(r'^  ([a-z_-]+):$', jobs, re.M) if job not in NOT_CHECKS]
    return found


def fits():
    wrong = []
    known = set(checks())
    for fault, one in faults().items():
        with tempfile.TemporaryDirectory() as place:
            for file in {e[0] for e in one['edits']}:
                if (root / file).exists():
                    (pathlib.Path(place) / file).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy(root / file, pathlib.Path(place) / file)
            said = planted_in(pathlib.Path(place), one['edits'])
        wrong += [f'{fault}: {said}'] if said else []
        wrong += [f'{fault}: no such check: {c}' for c in sorted(one['checks'] - known)]
    print('\n'.join(wrong) or f'{len(faults())} faults fit')
    sys.exit(bool(wrong))


def built(top, out):
    done = subprocess.run(['bash', str(top / 'instrument/ci/build.sh'), str(out)], capture_output=True, text=True)
    return done.returncode == 0, (done.stdout + done.stderr)[-1500:]


def seen(top, out, names):
    (out / 'pictures').mkdir(parents=True, exist_ok=True)
    package = out / 'package.fwsc'
    found = {}

    def bench(name):
        tool = root / 'instrument/emu/target/release' / name[4:]
        try:
            done = subprocess.run([str(tool), str(package), str(out / 'pictures'), str(out)], capture_output=True, text=True, timeout=1500)
            return name, 'green' if done.returncode == 0 else 'red', (done.stdout + done.stderr)
        except subprocess.TimeoutExpired:
            return name, 'red', 'not over after 1500 s'
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        for name, result, said in pool.map(bench, sorted(n for n in names if n.startswith('emu/'))):
            found[name, ''] = (result, next((l.strip() for l in said.splitlines() if 'FAIL' in l), said.strip().splitlines()[-1] if result == 'red' and said.strip() else ''))
    cases = sorted(n for n in names if '/' not in n and ' ' not in n)
    if cases:
        done = subprocess.run(['smk37', str(package), 'run', *cases, '--cases', str(CASES), '--players', '4', '--out', str(out / 'seen')], capture_output=True, text=True, timeout=3000)
        last = None
        for line in done.stdout.splitlines():
            head = re.match(r'(ok  |FAIL|\?\?\?\?|left) ([a-z0-9-]+) \[(\S+)\]', line)
            if head:
                last = head[2], head[3]
                found[last] = ({'ok  ': 'green', 'FAIL': 'red'}.get(head[1], 'not known'), '')
            elif last and not found[last][1] and (m := re.match(r'\s+\d+ ms\s+(.*)', line)):
                found[last] = found[last][0], m[1]
    return found


def build(share, out):
    number, of = map(int, share.split('/'))
    mine = list(faults().items())[number::of]
    work = pathlib.Path(tempfile.mkdtemp())
    out.mkdir(parents=True, exist_ok=True)

    def tree():
        top = work / 'tree'
        shutil.rmtree(top, ignore_errors=True)
        top.mkdir()
        archive = subprocess.run(['git', '-C', str(root), 'archive', 'HEAD'], capture_output=True, check=True).stdout
        subprocess.run(['tar', '-x', '-C', str(top)], input=archive, check=True)
        return top
    top = tree()
    good, said = built(top, work / 'right')
    if not good:
        sys.exit('the firmware does not build without a fault\n' + said)
    names = {c for _, one in mine for c in one['checks']}
    subprocess.run(['bash', str(root / 'instrument/emu/run.sh'), str(work / 'right')], capture_output=True)
    right = seen(top, work / 'right', names)
    for key, (result, why) in sorted(right.items()):
        print('without a fault', result, *key, why[:200], flush=True)
    rows = []
    for n, (fault, one) in enumerate(mine):
        top = tree()
        said = planted_in(top, one['edits'])
        if said:
            print(f'DOES NOT FIT {fault}: {said}', flush=True)
            continue
        good, said = built(top, work / str(n))
        if not good:
            print(f'DOES NOT BUILD {fault}: {said[-400:]}', flush=True)
            continue
        found = seen(top, work / str(n), one['checks'])
        for check in sorted(one['checks']):
            pairs = [(found[key], right.get(key, ('', ''))) for key in found if key[0] == check]
            judged = [now for now, before in pairs if before[0] == 'green']
            red = [why for result, why in judged if result == 'red']
            result = 'red' if red else 'green' if judged and all(r == 'green' for r, _ in judged) else 'not judged'
            print(f'{result:10} {check} | {fault} | {red[0][:200] if red else ""}', flush=True)
            if result != 'not judged':
                rows.append((check, fault, result))
            if red and verb(red[0]):
                rows.append((verb(red[0]), fault, 'red'))
        shutil.rmtree(work / str(n), ignore_errors=True)
    (out / f'planted-{number}.tsv').write_text(''.join('\t'.join(row) + '\n' for row in rows))


def merged(fresh, commit, run):
    rows = {(r['check'], r['fault']): r for r in table(PLANTED)}
    tests = {check for check, _, _ in fresh if check.endswith(('.c', '.rs', '.py'))}
    rows = {key: r for key, r in rows.items() if key[0] not in tests}
    for check, fault, result in fresh:
        rows[check, fault] = dict(zip(COLUMNS, (check, fault, commit, run, result)))
    PLANTED.write_text('\t'.join(COLUMNS) + '\n' + ''.join('\t'.join(rows[key][c] for c in COLUMNS) + '\n' for key in sorted(rows)))
    print(f'{len(fresh)} results taken, {len(rows)} lines now')


def results_in(folder):
    fresh = [tuple(line.split('\t')) for path in sorted(folder.rglob('planted-*.tsv')) for line in path.read_text().splitlines()]
    by = collections.defaultdict(list)
    for path in sorted(folder.rglob('*.json')):
        for r in json.loads(path.read_text()) if 'blind' not in path.parts else []:
            if isinstance(r, dict) and r.get('verdict') == 'caught' and r.get('by'):
                by[r['by']].append(('fixed' not in r['sets'], r['key'], f"{r['group']}/{r['file']}:{r['line']} {' '.join(r['old'].split())[:60]} -> {r['new'] or 'nothing'}"))
    return fresh + [(test, min(found)[2], 'red') for test, found in sorted(by.items())]


def take(run):
    told = json.loads(subprocess.run(['gh', 'run', 'view', run, '-R', REPOSITORY, '--json', 'status,headSha,workflowName,url'], capture_output=True, text=True, check=True).stdout)
    if told['status'] != 'completed':
        sys.exit(f'run {run} is not finished')
    with tempfile.TemporaryDirectory() as place:
        subprocess.run(['gh', 'run', 'download', run, '-R', REPOSITORY, '-p', 'planted-*', '-p', 'changes-*', '-D', place], capture_output=True)
        fresh = results_in(pathlib.Path(place))
    steps = subprocess.run(['gh', 'api', '--paginate', f'repos/{REPOSITORY}/actions/runs/{run}/jobs?per_page=100', '-q', '.jobs[] | .name as $j | .steps[] | [$j, .name, .conclusion] | @tsv'], capture_output=True, text=True, check=True).stdout
    for row in table(here / 'audits.tsv'):
        flow = row['check'].split('/')[0]
        said = [c for j, name, c in (l.split('\t') for l in steps.splitlines()) if flow == told['workflowName'] and re.search(row['step'], f'{j}: {name}') and c in ('success', 'failure')]
        if said:
            fresh.append((row['check'], row['fault'], 'red' if all(c == row['red when'] for c in said) else 'green'))
    merged(fresh, told['headSha'][:7], run)


def take_folder(folder, commit, run):
    if not list(folder.rglob('found.txt')):
        sys.exit('the run in this folder is not finished')
    merged(results_in(folder), commit[:7], run)


def missing():
    rows = table(PLANTED)
    red = {r['check'] for r in rows if r['result'] == 'red'}
    green = {r['check'] for r in rows if r['result'] == 'green'}
    every = checks()
    left = [c for c in every if c not in red]
    for check in left:
        print('stayed green' if check in green else 'no planted fault', check, sep='\t')
    gone = sorted({r['check'] for r in rows} - set(every))
    print('\n'.join(f'no longer a check\t{c}' for c in gone)) if gone else None
    print(f'{len(every) - len(left)} of {len(every)} checks have been red')
    sys.exit(bool(left))


if __name__ == '__main__':
    ways = {'fits': fits, 'missing': missing, 'take': take, 'take-folder': lambda f, c, r: take_folder(pathlib.Path(f), c, r), 'build': lambda s, o: build(s, pathlib.Path(o))}
    ways[sys.argv[1]](*sys.argv[2:])
