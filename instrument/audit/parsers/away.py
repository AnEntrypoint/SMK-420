import os, pathlib, subprocess, sys

WORK = pathlib.Path('/kaggle/working')
PLACE = pathlib.Path('/tmp/audit')
HERE = 'instrument/audit/parsers/'
ORDER = {'checks': f'python3 {HERE}run.py checks', 'breaks': f'python3 {HERE}run.py breaks', 'upstream': f'bash {HERE}upstream.sh - -', 'upstream_breaks': f'python3 {HERE}upstream_breaks.py - -'}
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


def runs(before):
    for name, (flags, text, given) in TRIAL.items():
        (PLACE / f'{name}.c').write_text(text)
        must(f'clang {flags} -o {name} {name}.c', cwd=PLACE)
        if any(do(f'{before}./{name} {given}', cwd=PLACE)[0] for _ in range(20)):
            return False
    return True


def main():
    tree = PLACE / 'tree'
    tree.mkdir(parents=True)
    print(must('apt-get update -q > /dev/null; apt-get install -y -q clang cbmc > /dev/null; nproc; clang --version | head -1; cbmc --version; gcc --version | head -1; cat /proc/sys/vm/mmap_rnd_bits'), flush=True)
    before = next((b for b in ('', 'setarch -R ') if runs(b)), None)
    if before is None:
        sys.exit('the sanitizers do not run here')
    print('sanitizers run' + (' with fixed addresses' if before else ''), flush=True)
    for step in ('git init -q', 'git remote add origin https://github.com/AnEntrypoint/smk37-instrument', f'git fetch -q --depth 1 origin {COMMIT}', 'git checkout -q FETCH_HEAD'):
        must(step, cwd=tree)
    env = dict(os.environ, AUDIT_CORPUS=str(PLACE / 'corpus'), AUDIT_JOBS=str(os.cpu_count()), PYTHONDONTWRITEBYTECODE='1')
    red = False
    for job in JOBS:
        name, *rest = job.split()
        code, text = do(' '.join([before + ORDER[name], *rest]), cwd=tree, env=env)
        (WORK / f'{name}.txt').write_text(f'{COMMIT}\n{text}\nexit {code}\n')
        print(f'== {job}: exit {code}\n{text[-6000:]}', flush=True)
        red |= code != 0
    sys.exit(red)


main()
