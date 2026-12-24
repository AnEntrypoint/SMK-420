import os, pathlib, subprocess, sys

TREE = pathlib.Path('/tmp/audit')
SAID = pathlib.Path('/kaggle/working/store.txt')
HERE = 'instrument/audit/flash'

TREE.mkdir(parents=True)
for step in ('git init -q', 'git remote add origin https://github.com/AnEntrypoint/SMK-420', f'git fetch -q --depth 1 origin {CANDIDATE}', 'git checkout -q FETCH_HEAD', f'git fetch -q --depth 1 origin {JUDGE}', f'git checkout -q FETCH_HEAD -- {HERE}'):
    subprocess.run(step, shell=True, check=True, cwd=TREE)
done = subprocess.run(['python3', f'{HERE}/store.py', *HOW], cwd=TREE, env=dict(os.environ, AUDIT_JOBS=str(os.cpu_count())), text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
SAID.write_text(f'candidate {CANDIDATE}\njudged by {JUDGE}\n{done.stdout}\nexit {done.returncode}\n')
print(done.stdout[-8000:], 'exit', done.returncode)
sys.exit(done.returncode)
