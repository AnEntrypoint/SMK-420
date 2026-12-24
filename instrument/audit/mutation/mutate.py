import concurrent.futures, json, os, pathlib, random, re, shutil, subprocess, sys, tempfile, time

ROOT = pathlib.Path(__file__).resolve().parents[2]
EMULATOR = pathlib.Path(os.environ.get('EMULATOR', ROOT.parents[1] / 'smk37-emulator')).resolve()
SAN = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all']
GROUPS = {
    'controls': (ROOT / 'controls', ['*test.c', '../screen/far_test.c'], SAN, 90),
    'sound': (ROOT / 'sound', ['*_test.c'], SAN + ['-lm'], 70),
    'screen': (ROOT / 'screen', ['*_test.c'], SAN, 60),
}
JUDGES = {
    str(EMULATOR / 'crates/smk37-live/src/hear.rs'): (['rustc', '--edition', '2021', '-O', '-A', 'warnings', '--test', '-o', '{place}/hear', '{place}/tests/hear_limits.rs'], ['prlimit', '--as=4000000000', '{place}/hear', '--test-threads=1']),
    'listen/check.py': (None, ['python3', '{folder}/check_test.py']),
}
GIVEN = {'far_test.c': [str(ROOT / 'screen/messages.txt')]}
LEFT_OUT = {'check.h', 'faces.h'}
TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|^[ \t]*#(?:\\\n|[^\n])*|->|<<=|>>=|<<|>>|<=|>=|==|!=|&&|\|\||\+\+|--|[-+*/%&|^]=|0[xX][0-9A-Fa-f]+[uUlL]*|(?:\d+\.\d*|\.\d+)(?:[eE][-+]?\d+)?[fF]?|\d+[uUlL]*|[A-Za-z_]\w*|\s+|.', re.S | re.M)
SWAP = {'<': '<=', '<=': '<', '>': '>=', '>=': '>', '==': '!=', '!=': '==', '&&': '||', '||': '&&', '<<': '>>', '>>': '<<', '+=': '-=', '-=': '+=', '|=': '&=', '&=': '|=', '/': '*', '%': '+'}
TYPES = {'const', 'static', 'return', 'if', 'for', 'while', 'else', 'do', 'switch', 'case', 'default', 'break', 'continue', 'typedef', 'struct', 'enum', 'goto', 'inline', 'extern', 'volatile'}


def tokens(text):
    at = 0
    for m in TOKEN.finditer(text):
        yield m.start(), m[0]


def mutants(text, flat=False):
    all_tokens = [(at, t) for at, t in tokens(text) if not t.isspace() and not t.startswith(('/*', '//', '#')) and t.strip()[:1] != '#']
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


def plan(group, most):
    folder, patterns, _, _ = GROUPS[group]
    tests = tests_of(group)
    reach = {t: used((folder / t).resolve()) for t in tests}
    out = []
    for header in sorted(folder.glob('*.h')):
        if header.name in LEFT_OUT:
            continue
        text = header.read_text()
        by_kind = {}
        for m in mutants(text):
            by_kind.setdefault(m[3], []).append(m)
        chance = random.Random(header.name)
        quota = max(45, min(most, text.count('\n') // 2))
        chosen = []
        for kind, share in (('statement', 0.4), ('operator', 0.4), ('number', 0.2)):
            some = by_kind.get(kind, [])
            chosen += chance.sample(some, min(len(some), int(quota * share)))
        with_it = [t for t in tests if header.resolve() in reach[t]]
        out += [(group, header.name, at, old, new, kind, with_it) for at, old, new, kind in sorted(chosen)]
    return out


def judges(blind, out, most):
    results = []
    todo = []
    for name, (build_it, run_it) in JUDGES.items():
        text = (ROOT / name).read_text().split('#[cfg(test)]')[0]
        found = mutants(text, name.endswith('.py'))
        todo += [(name, m, build_it, run_it) for m in random.Random(pathlib.Path(name).name).sample(found, min(len(found), most))]

    def one(job):
        name, (at, old, new, kind), build_it, run_it = job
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
            if build_it and run(fill(build_it), 300)[0] != 0:
                verdict = 'does not compile'
            elif not blind and run(fill(run_it), 120)[0] != 0:
                verdict = 'caught'
            line = text.count('\n', 0, at) + 1
            return dict(group='judges-all' if most > 160 else 'judges', file=pathlib.Path(name).name, line=line, kind=kind, old=old, new=new, verdict=verdict, text=text.splitlines()[line - 1].strip()[:200])
    for name, (build_it, run_it) in JUDGES.items():
        assert one((name, (0, '', '', 'none'), build_it, run_it))['verdict'] == ('SURVIVED'), name
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', os.cpu_count()))) as pool:
        results = list(pool.map(one, todo))
    out.mkdir(parents=True, exist_ok=True)
    (out / 'judges-0.json').write_text(json.dumps(results))
    print({v: sum(r['verdict'] == v for r in results) for v in {r['verdict'] for r in results}})


def run(args, limit):
    try:
        done = subprocess.run(args, capture_output=True, timeout=limit)
        return done.returncode, (done.stdout + done.stderr).decode(errors='replace')
    except subprocess.TimeoutExpired:
        return 'time', ''


def build(folder, test, flags):
    binary = folder / (test + '.run')
    first = [f for f in flags if f != '-lm']
    code, text = run(['gcc', '-std=gnu11', '-O2', '-w', *first, '-o', str(binary), str(folder / test), '-lm'], 300)
    return binary if code == 0 else None


def judge(mutant, blind, base):
    group, name, at, old, new, kind, with_it = mutant
    source, _, flags, limit = GROUPS[group]
    with tempfile.TemporaryDirectory() as place:
        tree = pathlib.Path(place) / 'instrument'
        for part in {'controls', 'sound', 'screen'} if group != 'sound' else {'sound'}:
            shutil.copytree(ROOT / part, tree / part, ignore=shutil.ignore_patterns('chip', 'target'))
        folder = tree / source.name
        text = (folder / name).read_text()
        assert text[at:at + len(old)] == old
        (folder / name).write_text(text[:at] + new + text[at + len(old):])
        if not with_it:
            return 'NO TEST'
        for test in with_it:
            binary = build(folder, test, flags)
            if binary is None:
                return 'does not compile'
            if blind:
                continue
            code, said = run([str(binary), *GIVEN.get(pathlib.Path(test).name, []), place], base[test] * 4 + 20)
            if code != 0:
                return 'caught'
    return 'SURVIVED'


def times(group):
    folder, _, flags, limit = GROUPS[group]
    out = {}
    with tempfile.TemporaryDirectory() as place:
        for test in tests_of(group):
            binary = pathlib.Path(place) / pathlib.Path(test).name
            code, said = run(['gcc', '-std=gnu11', '-O2', '-w', *[f for f in flags if f != '-lm'], '-o', str(binary), str(folder / test), '-lm'], 300)
            assert code == 0, said
            begun = time.time()
            code, said = run([str(binary), *GIVEN.get(pathlib.Path(test).name, []), place], 600)
            if code != 0:
                print(f'unchanged {test} fails: {code}\n{said[-1500:]}')
                out[test] = None
            else:
                out[test] = time.time() - begun
            print(f'unchanged {test}: {out[test]}')
    return out


def main():
    group, share, out = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
    blind = 'blind' in sys.argv
    if group == 'judges':
        return judges(blind, out, 10000 if 'all' in sys.argv else 160)
    number, of = map(int, share.split('/'))
    everything = plan(group, int(os.environ.get('MOST', 90)))
    random.Random(1).shuffle(everything)
    mine = [m for i, m in enumerate(everything) if i % of == number]
    base = times(group)
    healthy = {t for t, took in base.items() if took is not None}
    mine = [(*m[:6], sorted([t for t in m[6] if t in healthy], key=lambda t: base[t])) for m in mine]
    print(f'{group}: {len(everything)} changes in all, {len(mine)} here', flush=True)
    results = []
    end = time.time() + 60 * float(os.environ.get('MINUTES', 40))
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', os.cpu_count()))) as pool:
        def one(m):
            return m, judge(m, blind, base) if time.time() < end else 'not run'
        for m, verdict in pool.map(one, mine):
            text = (GROUPS[group][0] / m[1]).read_text()
            line = text.count('\n', 0, m[2]) + 1
            whole = text.splitlines()[line - 1].strip()
            results.append(dict(group=group, file=m[1], line=line, kind=m[5], old=m[3], new=m[4], verdict=verdict, text=whole[:200]))
    out.mkdir(parents=True, exist_ok=True)
    (out / f'{group}-{number}.json').write_text(json.dumps(results))
    print({v: sum(r['verdict'] == v for r in results) for v in {r['verdict'] for r in results}})


if __name__ == '__main__':
    main()
