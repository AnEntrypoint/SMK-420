# SPDX-License-Identifier: GPL-3.0-only
import bisect
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / 'audit/static'))
import rising

ROOTS = ['bench_job', 'bench_begin', 'bench_take', 'bench_did', 'bench_early']
text = pathlib.Path(sys.argv[1]).read_text(errors='replace')
reach = rising.called(text, ROOTS)
print(f'{len(reach)} functions are reached:', ' '.join(sorted(reach)), flush=True)
if not rising.judged() or len(reach) < 40:
    sys.exit('the check itself does not see what it should')
strange = []
lined, place = [], ''
for line in pathlib.Path(sys.argv[2]).read_text(errors='replace').splitlines():
    if named := re.match(r'; (\S+):(\d+)', line):
        place = f'{named[1].rsplit("/", 1)[-1]}:{named[2]}'
    elif at := re.match(r'\s*([0-9a-f]+):\s', line):
        lined.append((int(at[1], 16), place))
fs, wide, narrow, places, alike, quiet = rising.reads(text, reach, {}, strange)
for name, rows in (('a count from memory', wide), ('a count of one byte', narrow), ('a place from memory', places), ('to be read by hand', alike)):
    print(f'loops which end by {name}: {len(rows)} in {len(fs)} functions')
    for line in rising.told(fs, rows):
        at = re.search(r'(?:\+0x[0-9a-f]+) at ([0-9a-f]+)', line)
        print(line, '--', lined[max(0, bisect.bisect(lined, (int(at[1], 16), '~')) - 1)][1] if at and lined else '')
print('loops in which no count is found:', ', '.join(f'{name}+{f.nodes[low].at - f.nodes[0].at:#x}' for name, f, low, head, stores, _ in quiet) or 'none')
print('functions not understood:', *strange or ['none'])
if wide or places or strange:
    sys.exit(f'{len(wide)} counts and {len(places)} places come from memory without a bound, {len(strange)} functions are not understood')
