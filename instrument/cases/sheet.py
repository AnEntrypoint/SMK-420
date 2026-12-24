import datetime, json, pathlib, re, sys

here, played = pathlib.Path(__file__).resolve().parent, pathlib.Path(sys.argv[1])
package, out, commit, run = ([one for one in sys.argv if not one.startswith('--')] + [''] * 5)[2:6]
made = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
BUTTONS = {'KNOB BANK': 'KB', 'FADER BANK': 'FB', '<': 'UNDO', '>': 'OUT', 'OCTAVE -': 'OCT-', 'OCTAVE +': 'OCT+', 'NOTE REPEAT': 'REP', **{b: b for b in 'ARP SCALE CHORD GLOBE BT PATCH PARA FX SEQ PLAY REC'.split()}}
KEYS = {'low octave': range(1, 13), 'low c..a': range(1, 11), 'low white keys': (1, 3, 5, 6, 8, 10, 12), 'low black keys': (2, 4, 7, 9, 11)}
SETUPS = {'S': 'SK', 'M': 'MA', 'both': 'SKMA'}
WORDS = {'S': 'Alone', 'K': 'With a KO', 'M': 'With an MC-420', 'A': 'With both'}
NOTE = 'Played in the emulator, not on a keyboard. This is not a package to install.'
named = lambda text: text.lower().replace(' / ', '-/-').replace(' ', '-')

def parts_of(control):
    text = control.lower()
    for words, keys in KEYS.items():
        if text.startswith(words): return [f'L{k}' for k in keys] + [k.upper() for k in re.findall(r'k\d', text[len(words):])]
    if text.startswith('rate keys'): return [f'U{k}' for k in range(13, 21)]
    found = []
    for bank, first, last in re.findall(r'\b([kf])(\d)(?:-[kf](\d))?', text): found += [f'{bank.upper()}{n}' for n in range(int(first), int(last or first) + 1)]
    return found

def blocks():
    cases, given = {}, {}
    for path in sorted(here.glob('*.case')):
        for block in re.split(r'\n\s*\n', path.read_text().strip()):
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

def verdicts():
    found = {}
    for path in sorted(played.rglob('*.txt')):
        last = None
        for line in path.read_text(errors='replace').splitlines():
            if m := re.match(r'(ok  |FAIL|\?\?\?\?) ([a-z0-9-]+) \[(\S+)\]', line):
                last = m[2], m[3]
                found[last] = ({'ok  ': 'right', 'FAIL': 'wrong'}.get(m[1], 'not known'), '')
            elif last and not found[last][1] and (m := re.match(r'\s+\d+ ms\s+(.*)', line)): found[last] = found[last][0], m[1]
    return found

cases, given = blocks()
found = verdicts()
doubt = dict(line.split('\t')[:2] for line in (here / 'not-known.tsv').read_text().splitlines()) if (here / 'not-known.tsv').exists() else {}
caught_by = here.parent / 'audit/mutation/planted.tsv'
planted = {case for line in (caught_by.read_text().splitlines() if caught_by.exists() else []) for case in re.findall(r'[a-z0-9]+(?:-[a-z0-9]+)+', line) if case in cases}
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
        missing = [part for part in parts if part not in done]
        wrong = [f'{name}: {why}' for name, (verdict, why) in mine.items() if verdict == 'wrong']
        unsure = [f'{name}: {doubt.get(name) or why}' for name, (verdict, why) in mine.items() if verdict == 'not known' or verdict == 'right' and name in doubt]
        if wrong: state, why = 'wrong', ' | '.join(wrong)
        elif unsure and not right: state, why = 'unknown', ' | '.join(unsure)
        elif not mine: state, why = 'unknown', 'no case played in this setup'
        elif missing: state, why = 'unknown', 'never worked by a right case: ' + ' '.join(missing)
        else: state, why = 'proven', ''
        sheet.append((row, setup, control, hold, side, job, right, state, why, mine))
functions = []
for row, setup, control, hold, side, job, right, state, why, mine in sheet:
    caught = [name for name in right if name in planted]
    plays = state == 'proven'
    if plays and not caught: state, why = 'unknown', 'no planted fault yet'
    functions.append({'id': f'{row}/{setup}', 'group': WORDS[setup], 'name': (hold and hold + ' + ') + control + ': ' + job, 'played': plays, 'state': state, 'off': False, 'why': why,
        'checks': [{'name': name, 'result': {'right': 'passed', 'wrong': 'failed'}.get('not known' if name in doubt and verdict == 'right' else verdict, 'not known'), 'fault': 'caught' if name in planted else 'none', 'at': made} for name, (verdict, _) in mine.items()]})
functions.sort(key=lambda one: ('wrong', 'unknown', 'proven').index(one['state']))
count = {state: sum(one['state'] == state for one in functions) for state in ('proven', 'unknown', 'wrong')}
untested = sum(one['played'] and one['state'] != 'proven' for one in functions)
if out: pathlib.Path(out).write_text(json.dumps({'instrument': 'SMK-420', 'note': NOTE, 'commit': commit, 'run': run, 'made': made, 'packages': [{'name': 'package.fwsc', 'sha256': package}], 'functions': functions}, indent=1) + '\n')
print(f"package {package}\n{len(table)} rows, {len(functions)} with their setups: {count['proven']} proven, {count['unknown']} not known, {count['wrong']} wrong\n{untested} of the not known ones are right in every part and only want a planted fault\n{len(found)} runs read")
for one in functions:
    if one['state'] != 'proven' and '--list' in sys.argv: print(one['state'], one['id'], one['why'][:160], sep='\t')
if '--gate' in sys.argv: sys.exit(count['proven'] != len(functions))
