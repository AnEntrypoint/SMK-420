import os, pathlib, subprocess, sys

WORK = pathlib.Path('/kaggle/working')
PLACE = pathlib.Path('/tmp/audit')
HERE = 'instrument/audit/parsers/'
ORDER = {'checks': f'python3 {HERE}run.py checks', 'breaks': f'python3 {HERE}run.py breaks', 'starts': f'python3 {HERE}run.py starts', 'builds': f'python3 {HERE}run.py builds', 'bounds': 'rm -rf /tmp/audit/at /tmp/audit/bounds; mkdir /tmp/audit/at; git archive ${AUDIT_COMMIT:-HEAD} firmware instrument | tar -x -C /tmp/audit/at; python3 instrument/audit/static/bounds.py /tmp/audit/at /tmp/audit/bounds', 'upstream': f'rm -rf /tmp/audit/up; mkdir /tmp/audit/up; git archive ${{AUDIT_COMMIT:-HEAD}} | tar -x -C /tmp/audit/up; rm -rf /tmp/audit/up/{HERE}; cp -r {HERE} /tmp/audit/up/{HERE}; bash /tmp/audit/up/{HERE}upstream.sh - -', 'upstream_breaks': f'python3 {HERE}upstream_breaks.py - -'}
TRIAL = {
    'fuzzer': ('-fsanitize=fuzzer,address,undefined', '#include <stdint.h>\n#include <stddef.h>\nint LLVMFuzzerTestOneInput(const uint8_t *d, size_t n) { (void)d; (void)n; return 0; }\n', '-runs=100'),
    'thread': ('-fsanitize=thread', 'int main(void) { return 0; }\n', ''),
}


def do(command, **more):
    done = subprocess.run(command, shell=True, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, errors='replace', **more)
    return done.returncode, done.stdout


def must(command, **more):
    code, text = do(command, **more)
    if code:
        sys.exit(f'{command}\n{text[-1500:]}\nexit {code}')
    return text


def starts(name, tries):
    flags, text, given = TRIAL[name]
    (PLACE / f'{name}.c').write_text(text)
    must(f'clang {flags} -o {name} {name}.c', cwd=PLACE)
    good = sum(do(f'./{name} {given}', cwd=PLACE)[0] == 0 for _ in range(tries))
    print(f'{name}: {good} of {tries} starts', flush=True)
    return good


def main():
    tree = PLACE / 'tree'
    tree.mkdir(parents=True)
    print(must('apt-get update -q > /dev/null; apt-get install -y -q clang cbmc gcc-multilib > /dev/null; nproc; clang --version | head -1; cbmc --version; gcc --version | head -1; cat /proc/sys/vm/mmap_rnd_bits'), flush=True)
    if starts('fuzzer', 20) < 20:
        sys.exit('the address sanitizer does not start every time here')
    if not starts('thread', 100):
        sys.exit('the thread sanitizer never starts here')
    for step in ('git init -q', 'git remote add origin https://github.com/AnEntrypoint/SMK-420', f'git fetch -q --depth 1 origin {COMMIT}', 'git checkout -q FETCH_HEAD'):
        must(step, cwd=tree)
    env = dict(os.environ, AUDIT_CORPUS=str(PLACE / 'corpus'), AUDIT_JOBS=str(os.cpu_count()), PYTHONDONTWRITEBYTECODE='1')
    red = False
    for number, job in enumerate(JOBS):
        words = job.split()
        given = dict(w.split('=', 1) for w in words if '=' in w)
        name, *rest = [w for w in words if '=' not in w]
        if 'AUDIT_COMMIT' in given:
            must(f'git fetch -q --depth 1 origin {given["AUDIT_COMMIT"]}', cwd=tree)
        code, text = do(' '.join([ORDER[name], *rest]), cwd=tree, env={**env, **given})
        (WORK / f'{number}_{name}.txt').write_text(f'{COMMIT}\n{job}\n{text}\nexit {code}\n')
        print(f'== {job}: exit {code}\n{text[-6000:]}', flush=True)
        red |= code != 0
    sys.exit(red)


main()
