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
rows = [[part.replace('\\n', '\n') for part in (row + [''])[:4]] for row in rows]


def outcome(test, name=None, old=None, new=None):
    with tempfile.TemporaryDirectory() as folder:
        work = pathlib.Path(folder) / 'sound'
        shutil.copytree(here, work, ignore=shutil.ignore_patterns('chip', '__pycache__'))
        if name:
            source = (work / name).read_text()
            if source.count(old) != 1:
                return 'NO PLACE', f'{source.count(old)} places instead of one'
            (work / name).write_text(source.replace(old, new))
        made = subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-o', work / 'test', work / f'{test}_test.c', '-lm', '-pthread'], capture_output=True, text=True)
        if made.returncode:
            return 'NOT BUILT', made.stderr[:200]
        try:
            ran = subprocess.run([work / 'test'], capture_output=True, text=True, errors='replace', timeout=400, cwd=folder)
        except subprocess.TimeoutExpired:
            return 'HANGS', ''
        if ran.returncode < 0:
            return 'CRASHES', f'signal {-ran.returncode}'
        first = next((line for line in (ran.stdout + ran.stderr).splitlines() if line.startswith('FAIL')), '')
        if ran.returncode and first:
            return 'red', first
        return ('NOT SEEN', '') if not ran.returncode else ('NO WORD', f'exit {ran.returncode} without a FAIL line')


with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    tests = sorted({row[0] for row in rows})
    clean = dict(zip(tests, pool.map(outcome, tests)))
    known = {test for test in tests if clean[test][0] == 'NOT SEEN'}
    said = list(pool.map(lambda row: outcome(*row) if row[0] in known else ('NOT KNOWN', 'the clean test is not green'), rows))
for test in tests:
    print('clean', test, 'green' if test in known else ' '.join(clean[test]))
for (test, name, old, new), (word, why) in zip(rows, said):
    print(word, test, name, repr(old[:70]), '->', repr(new[:70]), '|', why)
seen = sum(word == 'red' for word, why in said)
print(f'planted faults: {seen} of {len(said)} seen')
sys.exit(seen != len(said) or len(known) != len(tests))
