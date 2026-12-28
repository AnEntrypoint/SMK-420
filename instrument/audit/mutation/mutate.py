import collections, concurrent.futures, hashlib, json, os, pathlib, random, re, shutil, subprocess, sys, tempfile, time

ROOT = pathlib.Path(__file__).resolve().parents[2]
EMULATOR = pathlib.Path(os.environ.get('EMULATOR', ROOT.parents[1] / 'smk37-emulator')).resolve()
SAN = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all']
GROUPS = {
    'controls': (ROOT / 'controls', ['*test.c', 'audit_*.c', '../screen/far_test.c'], SAN, 90),
    'sound': (ROOT / 'sound', ['*_test.c', 'audit_*.c'], SAN + ['-lm'], 70),
    'screen': (ROOT / 'screen', ['*_test.c', 'audit_*.c'], SAN, 60),
}
RUSTC = ['rustc', '--edition', '2021', '-O', '-A', 'warnings', '--test', '-o']
JUDGES = {
    str(EMULATOR / 'crates/smk37-live/src/hear.rs'): [
        ([*RUSTC, '{place}/hear', '{place}/tests/hear_limits.rs'], ['prlimit', '--as=4000000000', '{place}/hear', '--test-threads=1']),
        ([*RUSTC, '{place}/own', '{file}'], ['prlimit', '--as=4000000000', '{place}/own', '--test-threads=2']),
    ],
    'listen/check.py': [(None, ['python3', '{folder}/check_test.py'])],
}
GIVEN = {'far_test.c': [str(ROOT / 'screen/messages.txt')], 'words_test.c': [str(ROOT / 'cases/map.tsv')]}
LEFT_OUT = {'check.h', 'faces.h', 'test_homes.h'}
ALONE = ['-fkeep-static-functions', '-fkeep-inline-functions', '-fno-inline', '-fno-partial-inlining', '-fno-ipa-cp', '-fno-ipa-bit-cp', '-fno-ipa-vrp', '-fno-ipa-sra', '-fno-ipa-pure-const', '-fno-ipa-reference', '-fno-ipa-modref', '-fno-ipa-icf', '-fno-ipa-ra']
EQUAL = pathlib.Path(__file__).with_name('equal.txt')
SECONDS = float(os.environ.get('LONGEST', 600))
TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|^[ \t]*#(?:\\\n|[^\n])*|->|<<=|>>=|<<|>>|<=|>=|==|!=|&&|\|\||\+\+|--|[-+*/%&|^]=|0[xX][0-9A-Fa-f]+[uUlL]*|(?:\d+\.\d*|\.\d+)(?:[eE][-+]?\d+)?[fF]?|\d+[uUlL]*|[A-Za-z_]\w*|\s+|.', re.S | re.M)
SWAP = {'<': '<=', '<=': '<', '>': '>=', '>=': '>', '==': '!=', '!=': '==', '&&': '||', '||': '&&', '<<': '>>', '>>': '<<', '+=': '-=', '-=': '+=', '|=': '&=', '&=': '|=', '/': '*', '%': '+'}
TYPES = {'const', 'static', 'return', 'if', 'for', 'while', 'else', 'do', 'switch', 'case', 'default', 'break', 'continue', 'typedef', 'struct', 'enum', 'goto', 'inline', 'extern', 'volatile'}


RUST = re.compile(TOKEN.pattern.replace(r"""\'(?:\\.|[^\'\\])*\'""", r"""b?'(?:\\(?:u\{\w+\}|x\w\w|.)|[^'\\])'|'[A-Za-z_]\w*"""), re.S | re.M)
assert RUST.pattern != TOKEN.pattern


def tokens(text, rust=False):
    for m in (RUST if rust else TOKEN).finditer(text):
        yield m.start(), m[0]


def mutants(text, flat=False, rust=False):
    all_tokens = [(at, t) for at, t in tokens(text, rust) if not t.isspace() and not t.startswith(('/*', '//', '#')) and t.strip()[:1] != '#']
    found = []
    depth = 0
    for i, (at, t) in enumerate(all_tokens):
        before = all_tokens[i - 1][1] if i else ''
        depth += t == '{'
        depth -= t == '}'
        if not depth and not flat:
            continue
        if flat and t in ('and', 'or', 'min', 'max', 'any', 'all'):
            found.append((at, t, {'and': 'or', 'or': 'and', 'min': 'max', 'max': 'min', 'any': 'all', 'all': 'any'}[t], 'operator'))
            continue
        ends = bool(re.match(r'[\w)\]]', before[-1:])) and before not in TYPES
        if t in SWAP:
            found.append((at, t, SWAP[t], 'operator'))
        elif t in '+-' and ends:
            found.append((at, t, '-' if t == '+' else '+', 'operator'))
        elif t == '!' :
            found.append((at, t, '', 'operator'))
        elif re.fullmatch(r'\d+[uUlL]*', t) and before != '[':
            n = int(re.match(r'\d+', t)[0])
            found.append((at, t, str(n + 1) + t[len(str(n)):], 'number'))
        elif re.fullmatch(r'(\d+\.\d*|\.\d+)([eE][-+]?\d+)?[fF]?', t):
            value = float(t.rstrip('fF'))
            found.append((at, t, repr(value * 1.25 if value else 0.1) + ('f' if t[-1] in 'fF' else ''), 'number'))
    begin = None
    level = 0
    for i, (at, t) in enumerate(all_tokens):
        level += t in '([' and len(t) == 1
        level -= t in ')]' and len(t) == 1
        if t in ('{', '}', ';') and not level or t == ')' and not level:
            if t == ';' and begin is not None:
                part = text[begin:at]
                words = [w for _, w in tokens(part) if not w.isspace()]
                first_equals = next((k for k, w in enumerate(words) if re.fullmatch(r'(<<|>>|[-+*/%&|^])?=', w)), None)
                declares = len(words) > 1 and re.match(r'[A-Za-z_]', words[0]) and (re.match(r'[A-Za-z_]', words[1]) or words[1] == '*' and first_equals is not None and first_equals == 3)
                acts = first_equals is not None or '++' in words or '--' in words or (len(words) > 2 and words[1] == '(')
                if words and words[0] not in TYPES and not declares and acts:
                    found.append((begin, part, '', 'statement'))
            begin = None
            level = max(level, 0)
        elif begin is None:
            begin = at
    return found


def used(path, seen=None):
    seen = seen if seen is not None else set()
    for name in re.findall(r'^\s*#include "([^"]+)"', path.read_text(), re.M):
        other = (path.parent / name).resolve()
        if other.exists() and other not in seen:
            seen.add(other)
            used(other, seen)
    return seen


def tests_of(group):
    folder, patterns = GROUPS[group][:2]
    return sorted({os.path.relpath(t, folder) for p in patterns for t in (folder / pathlib.Path(p).parent).resolve().glob(pathlib.Path(p).name)})


def flat(text):
    return ' '.join(text.split())


def changed(text, at, old, new):
    return text[:at] + new + text[at + len(old):]


def bodies(text):
    found, depth, before, start = [], 0, '', None
    for at, t in tokens(text):
        if t.isspace() or t.startswith(('/*', '//')) or t.strip()[:1] == '#':
            continue
        if t == '{':
            if not depth:
                start = at if before == ')' else None
            depth += 1
        elif t == '}':
            depth -= 1
            if not depth and start is not None:
                found.append((start, at))
        before = t
    return found


def named(name, text):
    lines = text.splitlines()
    met = collections.Counter()
    out = []
    for at, old, new, kind in sorted(mutants(text)):
        begin = text.rfind('\n', 0, at) + 1
        same = (kind, flat(lines[text.count('\n', 0, at)]), flat(text[begin:at]), flat(old), new)
        met[same] += 1
        out.append((hashlib.sha256(repr((name, same, met[same])).encode()).hexdigest()[:16], at, old, new, kind))
    return out


def lowest(found, quota, salt):
    chosen = set()
    for kind, share in (('statement', 0.4), ('operator', 0.4), ('number', 0.2)):
        some = sorted((hashlib.sha256((salt + m[0]).encode()).hexdigest(), m[0]) for m in found if m[4] == kind)
        chosen |= {key for _, key in some[:int(quota * share)]}
    return chosen


def commit_of():
    said = subprocess.run(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'], capture_output=True, text=True)
    return os.environ.get('COMMIT') or said.stdout.strip() or 'none'


def lines_since(commit, path):
    said = subprocess.run(['git', '-C', str(path.parent), 'diff', '-U0', commit, 'HEAD', '--', path.name], capture_output=True, text=True, check=True).stdout
    spans = [(int(a), int(n or 1)) for a, n in re.findall(r'^@@ \S+ \+(\d+)(?:,(\d+))? @@', said, re.M)]
    return {line for a, n in spans for line in range(a, a + n)}


def plan(group, most, only, everything, since):
    folder = GROUPS[group][0]
    tests = tests_of(group)
    reach = {t: used((folder / t).resolve()) for t in tests}
    commit = commit_of()
    out = []
    for header in sorted(folder.glob('*.h')):
        if header.name in LEFT_OUT or only and header.name not in only:
            continue
        text = header.read_text()
        found = named(header.name, text)
        quota = max(45, min(most, text.count('\n') // 2))
        fixed, fresh = lowest(found, quota, ''), lowest(found, quota, commit)
        touched = lines_since(since, header) if since else set()
        with_it = [t for t in tests if header.resolve() in reach[t]]
        for key, at, old, new, kind in found:
            sets = [name for name, chosen in (('fixed', fixed), ('fresh', fresh)) if key in chosen]
            line = text.count('\n', 0, at) + 1
            if everything or (line in touched if since else sets):
                out.append(dict(group=group, file=header.name, key=key, at=at, line=line, kind=kind, old=old, new=new, sets=sets, of=len(found), tests=with_it, text=text.splitlines()[line - 1].strip()[:200]))
    return out


def equals(group, name, text):
    out = []
    for line in EQUAL.read_text().splitlines() if EQUAL.exists() else []:
        file, old, new, reason = line.split('\t')
        if file == f'{group}/{name}' and flat(text).count(flat(old)) == 1:
            out.append(flat(text).replace(flat(old), flat(new)))
    return out


def judges(blind, out, most):
    results = []
    todo = []
    for name, checks in JUDGES.items():
        text = (ROOT / name).read_text().split('#[cfg(test)]')[0]
        found = mutants(text, name.endswith('.py'), name.endswith('.rs'))
        todo += [(name, m, checks) for m in random.Random(pathlib.Path(name).name).sample(found, min(len(found), most))]

    def one(job):
        name, (at, old, new, kind), checks = job
        with tempfile.TemporaryDirectory() as place:
            folder = pathlib.Path(place) / (ROOT / name).parent.name
            if (ROOT / name).parent.with_name('tests').exists():
                shutil.copytree((ROOT / name).parent.with_name('tests'), pathlib.Path(place) / 'tests')
            shutil.copytree((ROOT / name).parent, folder, ignore=shutil.ignore_patterns('target', 'player', 'rig', 'scores', 'bin'))
            file = folder / pathlib.Path(name).name
            text = file.read_text()
            file.write_text(text[:at] + new + text[at + len(old):])
            fill = lambda args: [a.format(place=place, folder=folder, file=file) for a in args]
            verdict = 'SURVIVED'
            for build_it, run_it in checks:
                if build_it and run(fill(build_it), 300)[0] != 0:
                    verdict = 'does not compile'
                elif not blind and run(fill(run_it), 600)[0] != 0:
                    verdict = 'caught'
                if verdict != 'SURVIVED':
                    break
            line = text.count('\n', 0, at) + 1
            return dict(group='judges-all' if most > 160 else 'judges', file=pathlib.Path(name).name, line=line, kind=kind, old=old, new=new, verdict=verdict, text=text.splitlines()[line - 1].strip()[:200])
    for name, checks in JUDGES.items():
        assert one((name, (0, '', '', 'none'), checks))['verdict'] == ('SURVIVED'), name
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', os.cpu_count()))) as pool:
        results = list(pool.map(one, todo))
    out.mkdir(parents=True, exist_ok=True)
    (out / 'judges-0.json').write_text(json.dumps(results))
    print({v: sum(r['verdict'] == v for r in results) for v in {r['verdict'] for r in results}})


def run(args, limit, place=None):
    try:
        done = subprocess.run(args, capture_output=True, timeout=limit, cwd=place)
        return done.returncode, (done.stdout + done.stderr).decode(errors='replace')
    except subprocess.TimeoutExpired:
        return 'time', ''


def built(folder, test, flags, binary):
    first = [f for f in flags if f != '-lm']
    return run(['gcc', '-std=gnu11', '-O2', '-w', *first, '-o', str(binary), test, '-lm'], 300, folder)


def copied(group, place):
    tree = pathlib.Path(place) / 'instrument'
    for part in {'controls', 'sound', 'screen'} if group != 'sound' else {'sound'}:
        shutil.copytree(ROOT / part, tree / part, ignore=shutil.ignore_patterns('chip', 'target'))
    return tree / GROUPS[group][0].name


def print_of(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def alone(folder, name):
    code, said = run(['gcc', '-std=gnu11', '-O2', '-w', *ALONE, '-S', '-o', '-', '-x', 'c', name], 300, folder)
    return hashlib.sha256(said.encode()).hexdigest() if code == 0 else None


def reached(folder, test, place):
    binary = place / 'reached'
    code, said = run(['gcc', '-std=gnu11', '-O0', '-w', '--coverage', '-fprofile-update=atomic', '-o', str(binary), str(folder / test), '-lm'], 300, place)
    if code:
        return None
    code, said = run([str(binary), *GIVEN.get(pathlib.Path(test).name, []), str(place)], SECONDS, place)
    notes = list(place.glob('*.gcda'))
    if code or not notes:
        return None
    done = subprocess.run(['gcov', '--json-format', '--stdout', str(notes[0])], capture_output=True, text=True, cwd=place)
    if done.returncode:
        return None
    lines = {}
    for file in json.loads(done.stdout.splitlines()[0])['files']:
        path = str((place / file['file']).resolve())
        for line in file['lines']:
            lines[path, line['line_number']] = lines.get((path, line['line_number']), 0) + line['count']
    return lines


def base_of(group, how):
    flags = GROUPS[group][2]

    def one(test):
        with tempfile.TemporaryDirectory() as place:
            folder = copied(group, place)
            binary = pathlib.Path(place) / 'run'
            code, said = built(folder, test, flags, binary)
            assert code == 0, said
            begun = time.time()
            code, said = run([str(binary), *GIVEN.get(pathlib.Path(test).name, []), place], SECONDS)
            took = time.time() - begun
            if code != 0:
                print(f'unchanged {test} fails: {code}\n{said[-1500:]}', flush=True)
                return test, None
            lines = None
            if how != 'quick':
                here = pathlib.Path(place) / 'cover'
                here.mkdir()
                lines = reached(folder, test, here)
                lines = lines and {(pathlib.Path(p).relative_to(pathlib.Path(place).resolve() / 'instrument').as_posix(), n): c for (p, n), c in lines.items() if p.startswith(str(pathlib.Path(place).resolve() / 'instrument'))}
            print(f'unchanged {test}: {took:.1f} s, lines known {len(lines or {})}', flush=True)
            return test, dict(took=took, code=print_of(binary), lines=lines)
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', os.cpu_count()))) as pool:
        return {t: b for t, b in pool.map(one, tests_of(group)) if b}


def judge(m, blind, base, untouched):
    group, name = m['group'], m['file']
    flags = GROUPS[group][2]
    if not m['tests']:
        return 'NO TEST'
    if not m['able']:
        return 'only red tests'
    with tempfile.TemporaryDirectory() as place:
        folder = copied(group, place)
        text = (folder / name).read_text()
        assert text[m['at']:m['at'] + len(m['old'])] == m['old']
        whole = changed(text, m['at'], m['old'], m['new'])
        (folder / name).write_text(whole)
        if untouched[name]:
            by_itself = alone(folder, name)
            if by_itself is None:
                return 'does not compile'
            if m['inside'] and by_itself == untouched[name]:
                return 'same code'
        ran = False
        for test in m['able']:
            count = (base[test]['lines'] or {}).get((f'{group}/{name}', m['line']))
            if m['inside'] and count == 0:
                continue
            binary = folder / 'judged.run'
            if built(folder, test, flags, binary)[0] != 0:
                return 'does not compile'
            if print_of(binary) == base[test]['code']:
                continue
            ran = True
            if not blind and run([str(binary), *GIVEN.get(pathlib.Path(test).name, []), place], base[test]['took'] * 4 + 20)[0] != 0:
                m['by'] = os.path.normpath(f'{group}/{test}')
                return 'caught'
        if flat(whole) in equals(group, name, text):
            return 'equal'
    return 'SURVIVED' if ran else 'NEVER RUN'


def main():
    group, share, out = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
    words = dict(w.split('=', 1) if '=' in w else (w, '1') for w in sys.argv[4:])
    assert not set(words) - {'blind', 'all', 'fixed', 'part', 'files', 'since', 'quick'}, words
    blind = 'blind' in words
    if group == 'judges':
        return judges(blind, out, 10000 if 'all' in words else 160)
    number, of = map(int, share.split('/'))
    only = set(words['files'].split(',')) if 'files' in words else None
    everything = plan(group, int(os.environ.get('MOST', 90)), only, 'all' in words, words.get('since'))
    if 'fixed' in words:
        everything = [m for m in everything if 'fixed' in m['sets']]
    if 'part' in words:
        night, nights = map(int, words['part'].split('/'))
        everything = [m for m in everything if m['sets'] or int(m['key'][:8], 16) % nights == night]
    missing = (only or set()) - {m['file'] for m in everything}
    assert not missing or 'since' in words, missing
    mine = sorted((m for m in everything if int(m['key'][8:], 16) % of == number), key=lambda m: ('fixed' not in m['sets'], not m['sets'], m['key']))
    print(f'{group}: {len(everything)} changes in all, {len(mine)} here, commit {commit_of()}', flush=True)
    results = []
    if mine:
        end = time.time() + 60 * float(os.environ.get('MINUTES', 40))
        base = base_of(group, 'quick' if 'quick' in words else 'whole')
        assert base, 'no test is green without a change'
        source = GROUPS[group][0]
        names = {m['file'] for m in mine}
        spans = {n: bodies((source / n).read_text()) for n in names}
        with tempfile.TemporaryDirectory() as place:
            folder = copied(group, place)
            untouched = {n: alone(folder, n) for n in names}
        print('not compiled alone:', sorted(n for n in names if not untouched[n]), flush=True)
        for m in mine:
            m['able'] = sorted((t for t in m['tests'] if t in base), key=lambda t: base[t]['took'])
            m['inside'] = any(a < m['at'] and m['at'] + len(m['old']) <= b for a, b in spans[m['file']])
        with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', os.cpu_count()))) as pool:
            verdicts = pool.map(lambda m: judge(m, blind, base, untouched) if time.time() < end else 'not run', mine)
            for m, verdict in zip(mine, verdicts):
                results.append({k: v for k, v in m.items() if k not in ('tests', 'able', 'inside', 'at')} | dict(verdict=verdict))
    out.mkdir(parents=True, exist_ok=True)
    (out / f'{group}-{number}.json').write_text(json.dumps(results))
    print(dict(collections.Counter(r['verdict'] for r in results)))


if __name__ == '__main__':
    main()
