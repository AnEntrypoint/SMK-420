import concurrent.futures
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[3]
FLAGS = ['-std=gnu11', '-O2', '-w', '-ffp-contract=off']
WATCH = {'healing': ['-g', '-fsanitize=address,bounds', '-fno-sanitize-recover=all'], 'cores': ['-g', '-fsanitize=thread', '-no-pie']}
ENV = {**os.environ, 'ASAN_OPTIONS': 'abort_on_error=1', 'UBSAN_OPTIONS': 'abort_on_error=1'}
STILL = ['setarch', os.uname().machine, '-R']
if subprocess.run([*STILL, 'true'], capture_output=True).returncode:
    STILL = []


def fails(test, source=None, old=None, new=None):
    with tempfile.TemporaryDirectory() as folder:
        top = pathlib.Path(folder)
        for part in ('instrument/sound', 'instrument/controls', 'instrument/screen', 'instrument/audit/sound'):
            shutil.copytree(root / part, top / part, ignore=shutil.ignore_patterns('target'))
        (top / 'firmware/src').mkdir(parents=True)
        shutil.copy(root / 'firmware/src/instrument.c', top / 'firmware/src')
        if source:
            path = top / 'instrument' / source
            text = path.read_text()
            if text.count(old) != 1:
                return None
            path.write_text(text.replace(old, new))
        binary = top / 'run'
        subprocess.run(['gcc', *FLAGS, *WATCH.get(test, []), '-I', top / 'firmware/src', '-I', top / 'instrument/controls', '-o', binary, top / 'instrument/audit/sound/quality.c', '-lm', '-pthread'], check=True)
        for _ in range(20):
            ran = subprocess.run([*(STILL if test == 'cores' else []), binary, test], capture_output=True, text=True, timeout=900, env=ENV)
            if 'FATAL: ThreadSanitizer' not in ran.stderr:
                break
        lines = [line for line in ran.stdout.splitlines() if line.startswith(('  ok', '  FAIL'))]
        return {i for i, line in enumerate(lines) if line.startswith('  FAIL')} if lines or source else None


rows = [[x.replace('\\n', '\n') for x in line.split('|', 3)] for line in (root / 'instrument/audit/sound/breaks.txt').read_text().splitlines()]
maybe = [row for row in rows if row[0].startswith('?')]
rows = [row for row in rows if row not in maybe] + [[row[0][1:], *row[1:]] for row in maybe if row[2] in (root / 'instrument' / row[1]).read_text()]
missing = {row[0][1:] for row in maybe} - {row[0] for row in rows}
with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', 1))) as pool:
    tests = sorted({row[0] for row in rows})
    before = dict(zip(tests, pool.map(fails, tests)))
    after = list(pool.map(lambda row: fails(*row), rows))
bad = bool(missing)
if missing:
    print('NO BREAK LEFT', *missing)
for row, found in zip(rows, after):
    verdict = 'NOT ONE PLACE' if found is None else 'NEVER WHOLE' if before[row[0]] is None else 'caught' if found - before[row[0]] else 'NOT CAUGHT'
    bad |= verdict != 'caught'
    print(f'{verdict:13} {row[0]:8} {row[1]} {row[2][:70]!r}')
sys.exit(bad)
