import json, os, pathlib, random, re, subprocess, sys, time

import mutate

FILES = sys.argv[4].split(',') if len(sys.argv) > 4 else ['cases.rs', 'judge.rs', 'faults.rs', 'hear.rs']
root, since, end = pathlib.Path(sys.argv[1]).resolve(), sys.argv[2], float(sys.argv[3])
source = root / 'crates/smk37-live/src'
ENV = dict(os.environ, CARGO_PROFILE_RELEASE_LTO='off', CARGO_PROFILE_RELEASE_CODEGEN_UNITS='16', CARGO_INCREMENTAL='1', CARGO_TARGET_DIR=str(root / 'quick'), CARGO_TERM_COLOR='never')
TEST = ['cargo', 'test', '--release', '--locked', '-q', '-p', 'smk37-live', '--lib']
lines = []


def say(text):
    print(text, flush=True)
    lines.append(text)


def cargo(*more, limit=60):
    try:
        return subprocess.run([*TEST, *more], cwd=root, env=ENV, capture_output=True, text=True, timeout=max(1, min(limit, end - time.time())))
    except subprocess.TimeoutExpired:
        return None


def judged():
    built = cargo('--no-run')
    if built is None:
        return 'not run'
    if built.returncode:
        return 'does not compile'
    done = cargo('--', *(f'{name[:-3]}::' for name in FILES))
    return ('not run' if time.time() >= end else 'caught') if done is None or done.returncode else 'LEFT'


def may_compile(text, at, old):
    before, after = text[:at], text[at + len(old):]
    if old in ('<', '>', '<=', '>=', '&&', '||'):
        return before[-1:].isspace() and after[:1].isspace()
    if old == '!':
        return not re.search(r'\w$', before)
    return not (old.isdigit() and before[-1:] == '.')


def hardly_told(line, old, new):
    return {old, new} in ({'<', '<='}, {'>', '>='}) and bool(re.search(r'\d\.\d|[A-Z]_(MS|DB)\b', line))


def main():
    if subprocess.run(['git', '-C', str(root), 'cat-file', '-e', since + '^{commit}'], capture_output=True).returncode:
        since_known = 'HEAD~1'
    else:
        since_known = since
    todo = []
    for name in FILES:
        whole = (source / name).read_text()
        text = re.split(r'^#\[cfg\(test\)\]\nmod ', whole, flags=re.M)[0]
        touched = mutate.lines_since(since_known, source / name)
        todo += [(name, whole, at, old, new) for at, old, new, _ in mutate.mutants(text, rust=True) if text.count('\n', 0, at) + 1 in touched and may_compile(text, at, old)]
    if not todo:
        return say('no change can be made in the lines just pushed')
    if cargo('--no-run', limit=600) is None:
        return say(f'{len(todo)} changes possible, none tried: the build took all the time; the next push finds it ready')
    before = judged()
    if before != 'LEFT':
        return say(f'the tests are {before} without a change, so nothing can be told')
    random.Random(since).shuffle(todo)
    todo.sort(key=lambda one: hardly_told(one[1].splitlines()[one[1].count('\n', 0, one[2])], one[3], one[4]))
    count = {}
    for name, whole, at, old, new in todo:
        if time.time() >= end:
            break
        (source / name).write_text(whole[:at] + new + whole[at + len(old):])
        verdict = judged()
        (source / name).write_text(whole)
        count[verdict] = count.get(verdict, 0) + 1
        line = whole.count('\n', 0, at) + 1
        if verdict == 'LEFT':
            say(f"no test sees it: {name}:{line} {' '.join(old.split())[:60]!r} -> {new!r} | {whole.splitlines()[line - 1].strip()[:140]}")
    say(f"{count.get('caught', 0)} caught, {count.get('LEFT', 0)} left, {count.get('does not compile', 0)} do not compile, {len(todo) - sum(count.values()) + count.get('not run', 0)} of {len(todo)} not tried")


main()
if 'GITHUB_STEP_SUMMARY' in os.environ:
    with open(os.environ['GITHUB_STEP_SUMMARY'], 'a') as out:
        out.write('\n'.join('    ' + line for line in lines) + '\n')
