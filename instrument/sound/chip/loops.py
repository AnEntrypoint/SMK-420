# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / 'audit/static'))
import rising

text = pathlib.Path(sys.argv[1]).read_text()
bodies = rising.functions(text)
calls = {name: set(re.findall(r'\bcall -?\d+ <([\w.]+?)(?:\+0x0)? : ', '\n'.join(lines))) & set(bodies) for name, lines in bodies.items()}
reach, todo = set(), ['snd_job_run'] if 'snd_job_run' in bodies else [name for name in bodies if name.startswith('bench_job') or name.startswith('snd_job')]
while todo:
    name = todo.pop()
    if name not in reach:
        reach.add(name)
        todo += calls[name]
if not rising.judged() or len(reach) < 12:
    sys.exit(f'only {len(reach)} functions are reached: {sorted(reach)}')
fs, wide, narrow, places, alike, quiet = rising.reads(text, reach, {})
for name, rows in (('a count from memory', wide), ('a count of one byte', narrow), ('a place from memory', places), ('to be read by hand', alike)):
    print(f'loops which end by {name}: {len(rows)} in {len(fs)} functions')
    print('\n'.join(rising.told(fs, rows)))
print('loops in which no count is found:', ', '.join(f'{name}+{f.nodes[low].at - f.nodes[0].at:#x}' for name, f, low, head, stores, _ in quiet) or 'none')
sys.exit(bool(wide or places))
