import json, os, pathlib, re, subprocess, sys

WORK = pathlib.Path('/kaggle/working')
PLACE = pathlib.Path('/tmp/audit')


def do(command, **more):
    return subprocess.run(command, shell=True, text=True, capture_output=True, **more)


def fetch(name, commit):
    folder = PLACE / name
    folder.mkdir(parents=True)
    for step in ('git init -q', f'git remote add origin https://github.com/AnEntrypoint/{name}', f'git fetch -q --depth 1 origin {commit}', 'git checkout -q FETCH_HEAD'):
        done = do(step, cwd=folder)
        assert done.returncode == 0, done.stderr
    return folder


def main():
    instrument, emulator = fetch('SMK-420', INSTRUMENT), fetch('smk37-emulator', EMULATOR)
    here = instrument / 'instrument/audit/mutation'
    env = dict(os.environ, EMULATOR=str(emulator), MINUTES='600', PYTHONDONTWRITEBYTECODE='1')
    print(do('nproc; gcc --version | head -1').stdout, flush=True)
    if any(job.startswith('judges') for job in JOBS):
        print(do('curl -sSf https://sh.rustup.rs | sh -s -- -y -q --profile minimal; pip install -q soundfile', env=env).stderr[-300:])
        env['PATH'] = str(pathlib.Path.home() / '.cargo/bin') + ':' + env['PATH']
    for job in JOBS:
        group, share, *how = job.split()
        out = WORK / ('blind' if 'blind' in how else 'found') / group
        done = do(f'{sys.executable} {here}/mutate.py {group} {share} {out} {" ".join(how)}', env=env)
        (WORK / (job.replace('/', '-').replace(' ', '-') + '.txt')).write_text(done.stdout + done.stderr[-3000:] + f'\nexit {done.returncode}\n')
        print(job, 'exit', done.returncode, done.stdout[-300:], flush=True)
    for kind in ('found', 'blind'):
        if (WORK / kind).exists():
            done = do(f'{sys.executable} {here}/tell.py {WORK / kind}' + ' --part' * any('files=' in job or not job.split()[1].endswith('/1') for job in JOBS))
            (WORK / f'{kind}.txt').write_text(done.stdout + done.stderr + f'\nexit {done.returncode}\n')
            print(kind, 'tell exit', done.returncode, flush=True)


main()
