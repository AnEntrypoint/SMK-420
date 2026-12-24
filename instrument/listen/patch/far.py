import concurrent.futures
import json
import os
import pathlib
import subprocess
import sys
import tarfile

root = pathlib.Path(__file__).resolve().parents[3]
work, out, given = pathlib.Path('/tmp/work'), pathlib.Path('/tmp/out'), pathlib.Path('/tmp/in')
base = dict(os.environ, SET=str(given / 'out/set'), SOUND=str(root / 'instrument/sound'), PATCHES=str(work / 'patches'), BENCH='/tmp/bench', ONE_HELD='1', OUT=str(out), TOOLS=str(pathlib.Path(__file__).parent),
            PYTHONPATH=f'{pathlib.Path(__file__).parent}:{work}/patches', PYTHONDONTWRITEBYTECODE='1', OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1')
base.pop('BENCH_KEY', None)


def do(job):
    n, command = job
    done = subprocess.run(command, shell=True, cwd=work, env=base, text=True, errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    (out / f'said-{n}.txt').write_text(f'{command}\n{done.stdout}\nexit {done.returncode}\n')
    return done.returncode


def main():
    for folder in (work, out, given):
        folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open('/tmp/pack.tar') as tar:
        tar.extractall(work, filter='data')
    if pathlib.Path('/tmp/given.tar').exists():
        with tarfile.open('/tmp/given.tar') as tar:
            tar.extractall(given, members=[m for m in tar if m.name.startswith('out/set/')], filter='data')
    commands = json.loads((work / 'commands.json').read_text())
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        codes = list(pool.map(do, enumerate(commands, 1)))
    parts = {'out': [], 'clips': [], 'set': []}
    for path in sorted(p for p in out.rglob('*') if p.is_file()):
        name = path.relative_to(out)
        parts['set' if name.parts[0] == 'set' else 'clips' if path.suffix in ('.mp3', '.wav', '.flac') else 'out'].append(name)
    for part, names in parts.items():
        if names:
            with tarfile.open(f'/tmp/{part}.tar', 'w') as tar:
                for name in names:
                    tar.add(out / name, pathlib.Path('out') / name)
    print('commands ended with', codes)


if __name__ == '__main__':
    sys.exit(main())
