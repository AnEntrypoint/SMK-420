import os, pathlib, subprocess, sys

WORK = pathlib.Path('/kaggle/working')
TREE = pathlib.Path('/tmp/audit/tree')
JUDGES = pathlib.Path('/tmp/audit/judges')
JOBS = {'lint': f'bash {JUDGES}/instrument/audit/static/lint.sh {TREE} /tmp/audit/lint', 'breaks': 'python3 instrument/audit/static/breaks.py lint /tmp/audit/breaks', 'bounds': f'python3 {JUDGES}/instrument/audit/static/bounds.py {TREE} /tmp/audit/bounds', 'jobs': f'python3 {JUDGES}/instrument/audit/static/jobs.py {TREE} /tmp/audit/jobs', 'reds': f'python3 {JUDGES}/instrument/audit/static/jobs.py {TREE} /tmp/audit/jobs short', 'bytes': f'python3 {JUDGES}/instrument/audit/static/jobs.py {TREE} /tmp/audit/jobs bytes', 'repairs': f'python3 {JUDGES}/instrument/audit/static/jobs.py {TREE} /tmp/audit/jobs repairs', 'flips': f'python3 {JUDGES}/instrument/audit/static/jobs.py {TREE} /tmp/audit/jobs flips', 'moves': f'python3 {JUDGES}/instrument/audit/static/moves.py {TREE} /tmp/audit/moves'}


def do(command, **more):
    done = subprocess.run(command, shell=True, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, errors='replace', **more)
    return done.returncode, done.stdout


def must(command, **more):
    code, text = do(command, **more)
    if code:
        sys.exit(f'{command}\n{text[-1500:]}\nexit {code}')
    return text


print(must('apt-get update -q > /dev/null; apt-get install -y -q gcc-multilib clang clang-tidy cppcheck > /dev/null; gcc --version | head -1; clang-tidy --version | head -2; cppcheck --version'), flush=True)
for folder, commit in ((TREE, COMMIT), (JUDGES, JUDGE)):
    folder.mkdir(parents=True)
    for step in ('git init -q', 'git remote add origin https://github.com/AnEntrypoint/SMK-420', f'git fetch -q --depth 1 origin {commit}', 'git checkout -q FETCH_HEAD'):
        must(step, cwd=folder)
red = False
for name, command in JOBS.items():
    if name not in WANTED:
        continue
    code, text = do(command, cwd=TREE, env=dict(os.environ, LINES_EACH='200'))
    (WORK / f'{name}.txt').write_text(f'{COMMIT}\n{text}\nexit {code}\n')
    print(f'== {name}: exit {code}\n{text[-12000:]}', flush=True)
    red |= code != 0
sys.exit(red)
