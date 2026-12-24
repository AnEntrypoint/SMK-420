import datetime, json, pathlib, re, runpy, sys

here, played = pathlib.Path(__file__).resolve().parent, pathlib.Path(sys.argv[1])
package, out, commit, run = ([one for one in sys.argv if not one.startswith('--')] + [''] * 5)[2:6]
made = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
parts_of = runpy.run_path(str(here / 'parts.py'))['parts_of']
BUTTONS = {'KNOB BANK': 'KB', 'FADER BANK': 'FB', '<': 'UNDO', '>': 'OUT', 'OCTAVE -': 'OCT-', 'OCTAVE +': 'OCT+', 'NOTE REPEAT': 'REP', **{b: b for b in 'ARP SCALE CHORD GLOBE BT PATCH PARA FX SEQ PLAY REC'.split()}}
SETUPS = {'S': 'SK', 'M': 'MA', 'both': 'SKMA'}
WORDS = {'S': 'Alone', 'K': 'With a KO', 'M': 'With an MC-420', 'A': 'With both'}
NOTE = 'Played in the emulator, not on a keyboard. This is not a package to install. Wrong means that a check did not end as it should; the cause can be the firmware or the check.'
named = lambda text: text.lower().replace(' / ', '-/-').replace(' ', '-')

def blocks():
    cases, given = {}, {}
    for text in [path.read_text() for path in sorted(here.glob('*.case')) if path.name != 'each.case'] + [turns['generated'](here)]:
        for block in re.split(r'\n\s*\n', text.strip()):
            lines = block.strip().split('\n')
            (cases if lines[0].startswith('case ') else given)[lines[0].split(' ', 1)[1]] = lines[1:]
    return cases, given

def unrolled(lines, given):
    for at, line in enumerate(lines):
        if line.startswith('given ') and line[6:] in given: yield from unrolled(given[line[6:]], given)
        elif line.startswith('each '): yield from (l.replace('EACH', one) for one in line.split()[1:] for l in lines[at + 1:next((i for i in range(at, len(lines)) if lines[i] == 'end'), len(lines))])
        else: yield line

def worked(lines, given):
    held, seen = set(), []
    for line in unrolled(lines, given):
        w = line.split()
        if w[0] == 'at' or w[0] == 'during': w = w[w.index('tap'):] if 'tap' in w else w
        if w[0] == 'preset': w = w[1:]
        if w[0] in ('down', 'tap', 'turn', 'dial', 'fader') and len(w) > 1: seen.append((w[1], frozenset(held)))
        if w[0] == 'down': held.add(w[1])
        if w[0] == 'up': held.discard(w[1])
    return seen

EFFECT = ('heard', 'sent', 'lit', 'stored')
caught = {}

def verdicts():
    found = {}
    caught.clear()
    for path in sorted(played.rglob('*.txt')):
        last = None
        for line in path.read_text(errors='replace').splitlines():
            if m := re.match(r'(ok  |FAIL|\?\?\?\?) ([a-z0-9-]+) \[(\S+)\]', line):
                last = m[2], m[3]
                found[last] = ({'ok  ': 'right', 'FAIL': 'wrong'}.get(m[1], 'not known'), '')
            elif last and (m := re.match(r'\s+fault (\w+) ([^:]+): (\w+)', line)): caught.setdefault(last, {})[m[2] if m[1] == 'still' else m[1] + ' ' + m[2]] = m[3]
            elif last and not found[last][1] and (m := re.match(r'\s+\d+ ms\s+(.*)', line)): found[last] = found[last][0], m[1]
    return found

turns = runpy.run_path(str(here / 'turns.py'))
cases, given = blocks()
found = verdicts()
doubt = dict(line.split('\t')[:2] for line in (here / 'not-known.tsv').read_text().splitlines()) if (here / 'not-known.tsv').exists() else {}
broken = dict(line.split('\t') for line in (here / 'known-wrong.tsv').read_text().splitlines())
caught_by = here.parent / 'audit/mutation/planted.tsv'
marks = [line.split('\t') for line in caught_by.read_text().splitlines()] if caught_by.exists() else [['check', 'fault', 'commit', 'run', 'result']]
assert marks[0][:5] == ['check', 'fault', 'commit', 'run', 'result'], 'planted.tsv: check, fault, commit, run, result'
planted = {mark[0] for mark in marks[1:] if len(mark) >= 5 and mark[0] in cases and mark[3].strip().isdigit() and mark[4].strip() == 'red'}
asked = {}
for line in turns['read'](here):
    for setup in line[2].split(): asked.setdefault((line[0], line[1], setup), set()).update([line[9]] if line[8] == 'by hand' else [case[0].split()[1] for case in turns['built'](line)])
touched = {name: worked(lines[2:], given) for name, lines in cases.items()}
table = [line.split('\t') for line in (here / 'map.tsv').read_text().splitlines()[1:]]
sheet = []
for control, hold, side, job, *_ in table:
    row = named(control) + (hold and '@' + named(hold)) + {'S': ':s', 'M': ':m', 'both': ''}[side]
    parts = parts_of(control)
    buttons = {token for word, token in BUTTONS.items() if word in re.split(r' \+ |, | or ', hold)}
    alone, either = not buttons or 'pad held, or' in hold, 'any of' in hold
    about = [name for name, lines in cases.items() if row in lines[0].split()[1:]]
    for setup in SETUPS[side]:
        mine = {name: found[name, setup] for name in about if (name, setup) in found}
        right = [name for name, (verdict, _) in mine.items() if verdict == 'right' and name not in doubt]
        done = {what for name in right for what, held in touched[name] if alone or buttons <= held or either and buttons & held}
        due = {part: asked.get((row, part, setup), set()) for part in parts}
        missing = [part for part in parts if part not in done or not due[part] <= set(right)]
        wrong = [f'{name}: {why}' for name, (verdict, why) in mine.items() if verdict == 'wrong']
        unsure = [f'{name}: {doubt.get(name) or why}' for name, (verdict, why) in mine.items() if verdict == 'not known' or verdict == 'right' and name in doubt]
        if wrong: state, why = 'wrong', ' | '.join(wrong)
        elif unsure and not right: state, why = 'unknown', ' | '.join(unsure)
        elif not mine: state, why = 'unknown', 'no case played in this setup'
        elif missing: state, why = 'unknown', 'never worked by a right case of its own: ' + ' '.join(missing)
        else: state, why = 'proven', ''
        if row in broken and state != 'wrong' and (missing or not mine): state, why = 'wrong', broken[row]
        noticed = {part for name in right for part, kind in caught.get((name, setup), {}).items() if kind in EFFECT}
        never = [name for name in right if name not in planted and not any(kind in EFFECT for kind in caught.get((name, setup), {}).values())]
        still = [part for part in parts or sorted({token for word, token in BUTTONS.items() if word in control.split(' ')}) if part not in noticed]
        sheet.append((row, setup, control, hold, side, job, right, state, why, mine, still, never))
def one_fault(text):
    kind, *who = text.split() if text.split()[0] in ('exchange', 'swallow') else ['still', *text.split()]
    return kind, ' '.join(sorted(who))

heard_by = {}
for case, faults in caught.items():
    if found[case][0] == 'right' and case[0] not in doubt:
        for text, kind in faults.items(): heard_by.setdefault(one_fault(text), set()).add(kind)
silent = sorted(fault for fault, kinds in heard_by.items() if not kinds & set(EFFECT))
functions = []
for row, setup, control, hold, side, job, right, state, why, mine, still, never in sheet:
    plays = state == 'proven'
    if plays:
        if still: state, why = 'unknown', 'nothing hears it when it does nothing: ' + ' '.join(still)
        elif never: state, why = 'unknown', 'no planted fault yet: ' + ' '.join(never)
    functions.append({'id': f'{row}/{setup}', 'group': WORDS[setup], 'name': (hold and hold + ' + ') + control + ': ' + job, 'played': plays, 'state': state, 'off': False, 'why': why,
        'checks': [{'name': name, 'result': {'right': 'passed', 'wrong': 'failed'}.get('not known' if name in doubt and verdict == 'right' else verdict, 'not known'),
            'fault': 'caught' if name in planted or any(kind in EFFECT for kind in caught.get((name, setup), {}).values()) else 'missed' if (name, setup) in caught else 'none', 'by': ' and '.join(['the tool'] * any(kind in EFFECT for kind in caught.get((name, setup), {}).values()) + ['the source'] * (name in planted)), 'at': made} for name, (verdict, _) in mine.items()]})
functions.sort(key=lambda one: ('wrong', 'unknown', 'proven').index(one['state']))
count = {state: sum(one['state'] == state for one in functions) for state in ('proven', 'unknown', 'wrong')}
untested = sum(one['played'] and one['state'] != 'proven' for one in functions)
if out: pathlib.Path(out).write_text(json.dumps({'instrument': 'SMK-420', 'note': NOTE, 'commit': commit, 'run': run, 'made': made, 'packages': [{'name': 'package.fwsc', 'sha256': package}], 'functions': functions}, indent=1) + '\n')
print(f"package {package}\n{len(table)} rows, {len(functions)} with their setups: {count['proven']} proven, {count['unknown']} not known, {count['wrong']} wrong\n{untested} of the not known ones are right in every part and only want a planted fault\n{len(found)} runs read")
for kind in ('still', 'exchange', 'swallow'):
    tried = sum(fault[0] == kind for fault in heard_by)
    if tried: print(f"{kind}: {tried} planted, caught by no right case: {', '.join(who for what, who in silent if what == kind) or 'none'}")
for one in functions:
    if one['state'] != 'proven' and '--list' in sys.argv: print(one['state'], one['id'], one['why'][:160], sep='\t')
if '--gate' in sys.argv: sys.exit(count['proven'] != len(functions))
