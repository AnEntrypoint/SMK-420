# SPDX-License-Identifier: GPL-3.0-only
import concurrent.futures
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

here = pathlib.Path(__file__).resolve().parent
rows = [line.split('\t') for line in (here / 'faults.tsv').read_text().splitlines()[1:]]
rows = [[part.replace('\\n', '\n') for part in row] for row in rows]


def tried(row):
    test, name, old, new = row
    with tempfile.TemporaryDirectory() as folder:
        work = pathlib.Path(folder) / 'sound'
        shutil.copytree(here, work, ignore=shutil.ignore_patterns('chip', '__pycache__'))
        source = (work / name).read_text()
        if source.count(old) != 1:
            return f'{source.count(old)} places instead of one'
        (work / name).write_text(source.replace(old, new))
        made = subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-o', work / 'test', work / f'{test}_test.c', '-lm', '-pthread'], capture_output=True, text=True)
        if made.returncode:
            return 'does not compile: ' + made.stderr[:200]
        try:
            ran = subprocess.run([work / 'test'], capture_output=True, text=True, timeout=400, cwd=folder)
        except subprocess.TimeoutExpired:
            return ''
        return '' if ran.returncode else 'NOT SEEN'


with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    said = list(pool.map(tried, rows))
for (test, name, old, new), wrong in zip(rows, said):
    print('red ' if not wrong else 'LEFT', test, name, repr(old[:70]), '->', repr(new[:70]), wrong)
print(f'planted faults: {sum(not s for s in said)} of {len(said)} seen')
sys.exit(any(said))
