import atexit, collections, concurrent.futures, json, os, pathlib, re, shutil, subprocess, sys, tempfile, time

here = pathlib.Path(__file__).resolve().parent
instrument = here.parents[1]
root = instrument.parent
CASES = instrument / 'cases'
MADE = pathlib.Path(tempfile.mkdtemp()) / 'cases'
atexit.register(shutil.rmtree, MADE.parent, True)
shutil.copytree(CASES, MADE)
subprocess.run([sys.executable, '-I', str(MADE / 'check.py'), str(MADE), '--write'], capture_output=True)
PLANTED = here / 'planted.tsv'
COLUMNS = ['check', 'fault', 'commit', 'run', 'result']
REPOSITORY = 'AnEntrypoint/SMK-420'
LOOKS = {'presses', 'audio', 'light', 'screen', 'knob', 'knobs', 'watch', 'writes', 'usb', 'jack', 'radio'}
DOES = {'wait', 'beats', 'tap', 'down', 'up', 'pedal', 'at', 'turn', 'dial', 'preset', 'fader', 'wheel', 'repeat', 'each', 'end', 'given', 'fill', 'power', 'clear', 'count', 'listen', 'during', 'mc', 'case', 'covers', 'in'}
NOT_CHECKS = {'choose', 'tell'}
CONTROLS = {'first-key-sounds-in-two-seconds', 'the-name-goes-at-the-first-touch'}
SCENES = instrument / 'audit/emulator'
NOT_SCENES = {'scene', 'long'}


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
            one = found.setdefault(row['fault'], dict(checks=set(), edits=[], start=path.stem.endswith('start')))
            one['checks'] |= set(row['checks'].split())
            one['edits'].append((row['file'], plain(row['old']), plain(row['new'])))
    return found


def builds():
    known, shared, units = faults(), collections.OrderedDict(), []
    for row in table(here / 'together.tsv'):
        shared.setdefault(row['build'], []).append((row['part'], row['fault']))
    inside = {fault for rows in shared.values() for _, fault in rows}
    for name, one in known.items():
        if name not in inside:
            units.append({name: one})
    for rows in shared.values():
        units.append({fault: known[fault] for _, fault in rows if fault in known})
    return units, shared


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
    for path in sorted(MADE.glob('*.case')):
        for line in path.read_text().splitlines():
            yield line.strip()


CASE_NAMES = {line[5:] for line in case_lines() if line.startswith('case ')}


def checks():
    found = [f'{group}/{path.name}' for group, pattern in (('controls', '*test.c'), ('screen', '*_test.c'), ('sound', '*_test.c')) for path in sorted((instrument / group).glob(pattern))]
    found += [f'emu/{path.stem}' for path in sorted((instrument / 'emu/src/bin').glob('*.rs'))]
    found += [f'scene/{name}' for name in re.findall(r'"(\w+)" => \1\b', (SCENES / 'src/bin/faults.rs').read_text()) if name not in NOT_SCENES]
    found += [line[5:] for line in case_lines() if line.startswith('case ')]
    found += sorted({v for v in map(verb, case_lines()) if v})
    for path in sorted((root / '.github/workflows').glob('audit-*.yml')):
        jobs = path.read_text().split('\njobs:\n')[1]
        found += [f'{path.stem}/{job}' for job in re.findall(r'^  ([a-z_-]+):$', jobs, re.M) if job not in NOT_CHECKS]
    return found


def fits():
    wrong = []
    known = set(checks())
    units, shared = builds()
    for fault, one in faults().items():
        with tempfile.TemporaryDirectory() as place:
            for file in {e[0] for e in one['edits']}:
                if (root / file).exists():
                    (pathlib.Path(place) / file).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy(root / file, pathlib.Path(place) / file)
            said = planted_in(pathlib.Path(place), one['edits'])
        wrong += [f'{fault}: {said}'] if said else []
        wrong += [f'{fault}: no such check: {c}' for c in sorted(one['checks'] - known)]
    for name, rows in shared.items():
        parts = [part for some, _ in rows for part in some.split()]
        cases = [c for _, fault in rows for c in faults().get(fault, dict(checks=()))['checks']]
        wrong += [f'build {name}: {x} stands there twice' for x in sorted(set(parts + cases)) if (parts + cases).count(x) > 1]
        wrong += [f'build {name}: no such fault: {fault}' for _, fault in rows if fault not in faults()]
    print('\n'.join(wrong) or f'{len(faults())} faults fit, {len(units)} builds')
    sys.exit(bool(wrong))


def built(top, out):
    done = subprocess.run(['bash', str(top / 'instrument/ci/build.sh'), str(out)], capture_output=True, text=True)
    return done.returncode == 0, (done.stdout + done.stderr)[-1500:]


def seen(top, out, names):
    (out / 'pictures').mkdir(parents=True, exist_ok=True)
    package = out / 'package.fwsc'
    found = {}

    def bench(name):
        tool = [str(root / 'instrument/emu/target/release' / name[4:]), str(package), str(out / 'pictures'), str(out)]
        if name.startswith('scene/'):
            if not (SCENES / 'target/release/faults').exists():
                return name, 'not known', 'the scenes do not build'
            tool = [str(SCENES / 'target/release/faults'), str(package), str(out), name[6:]]
        try:
            done = subprocess.run(tool, capture_output=True, text=True, timeout=1500)
            return name, 'green' if done.returncode == 0 else 'red', (done.stdout + done.stderr)
        except subprocess.TimeoutExpired:
            return name, 'red', 'not over after 1500 s'
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        for name, result, said in pool.map(bench, sorted(n for n in names if n.startswith(('emu/', 'scene/')))):
            found[name, ''] = (result, next((l.strip() for l in said.splitlines() if 'FAIL' in l), said.strip().splitlines()[-1] if result == 'red' and said.strip() else ''))
    every = sorted(n for n in names if '/' not in n and ' ' not in n)
    for cases, folder in (([n for n in every if not n.startswith('each-')], CASES), ([n for n in every if n.startswith('each-')], MADE)):
        if not cases:
            continue
        try:
            done = subprocess.run(['smk37', str(package), 'run', *cases, '--cases', str(folder), '--players', '4', '--out', str(out / 'seen')], capture_output=True, text=True, timeout=1500)
        except subprocess.TimeoutExpired:
            print('the cases were not over after 1500 s and are not judged:', *cases, flush=True)
            continue
        last = None
        for line in done.stdout.splitlines():
            head = re.match(r'(ok  |FAIL|\?\?\?\?|left) ([a-z0-9-]+) \[(\S+)\]', line)
            if head:
                last = head[2], head[3]
                found[last] = ({'ok  ': 'green', 'FAIL': 'red'}.get(head[1], 'not known'), '')
            elif last and not found[last][1] and (m := re.match(r'\s+\d+ ms\s+(.*)', line)):
                found[last] = found[last][0], m[1]
    return found


def tree_in(top):
    shutil.rmtree(top, ignore_errors=True)
    top.mkdir()
    archive = subprocess.run(['git', '-C', str(root), 'archive', 'HEAD'], capture_output=True, check=True).stdout
    subprocess.run(['tar', '-x', '-C', str(top)], input=archive, check=True)
    return top


def judged(fault, one, found, right):
    good = {name for name, setup in found if name in CONTROLS and found[name, setup][0] == 'green' and right.get((name, setup), ('',))[0] == 'green'}
    rows = []
    for check in sorted(one['checks']):
        if not one['start'] and not good - {check}:
            print(f'counts for nothing, no control case is played right beside it: {check} | {fault}', flush=True)
            continue
        pairs = [now for key, now in found.items() if key[0] == check and right.get(key, ('',))[0] == 'green']
        red = [why for result, why in pairs if result == 'red']
        result = 'red' if red else 'green' if pairs and all(r == 'green' for r, _ in pairs) else 'not judged'
        print(f'{result:10} {check} | {fault} | {red[0][:200] if red else ""}', flush=True)
        if result != 'not judged':
            rows.append((check, fault, result))
        if red and check in CASE_NAMES and verb(red[0]):
            rows.append((verb(red[0]), fault, 'red'))
    if len({row[0] for row in rows} & one['checks']) < len(one['checks']) and not any(row[2] == 'red' for row in rows):
        print(f'NOT KNOWN, a check of it is not judged and none is red: {fault}', flush=True)
        return []
    return rows


def build(share, out):
    number, of = map(int, share.split('/'))
    mine = builds()[0][number::of]
    end = time.time() + 60 * float(os.environ.get('MINUTES', 90))
    work = pathlib.Path(tempfile.mkdtemp())
    out.mkdir(parents=True, exist_ok=True)
    top = tree_in(work / 'tree')
    good, said = built(top, work / 'right')
    if not good:
        sys.exit('the firmware does not build without a fault\n' + said)
    names = {c for unit in mine for one in unit.values() for c in one['checks']} | CONTROLS
    subprocess.run(['bash', str(root / 'instrument/emu/run.sh'), str(work / 'right')], capture_output=True)
    if any(n.startswith('scene/') for n in names):
        made = subprocess.run(['cargo', 'build', '--release', '-q', '--bin', 'faults', '--manifest-path', str(SCENES / 'Cargo.toml')], capture_output=True, text=True)
        if made.returncode:
            print('THE SCENES DO NOT BUILD, none is judged:', made.stderr[-3000:], flush=True)
    right = seen(top, work / 'right', names)
    for key, (result, why) in sorted(right.items()):
        print('without a fault', result, *key, why[:200], flush=True)
    rows = []
    for n, unit in enumerate(mine):
        name = ' + '.join(unit)
        if time.time() > end:
            print(f'NOT TRIED, no time left: {name}', flush=True)
            continue
        top = tree_in(work / 'tree')
        said = [s for s in (planted_in(top, one['edits']) for one in unit.values()) if s]
        if said:
            print(f'DOES NOT FIT {name}: {said}', flush=True)
            continue
        good, said = built(top, work / str(n))
        if not good:
            print(f'DOES NOT BUILD, counts for nothing: {name}: {said[-400:]}', flush=True)
            continue
        found = seen(top, work / str(n), {c for one in unit.values() for c in one['checks']} | CONTROLS)
        for fault, one in unit.items():
            rows += judged(fault, one, found, right)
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
    proven = table(here / 'proven.tsv')
    print(f"beside them {len({r['check'] for r in proven})} checks of the emulator prove themselves with {len(proven)} faults of its own model (proven.tsv)")
    sys.exit(bool(left))


if __name__ == '__main__':
    ways = {'fits': fits, 'missing': missing, 'take': take, 'take-folder': lambda f, c, r: take_folder(pathlib.Path(f), c, r), 'build': lambda s, o: build(s, pathlib.Path(o))}
    ways[sys.argv[1]](*sys.argv[2:])
