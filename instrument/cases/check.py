import re, runpy, sys, pathlib

here = pathlib.Path(sys.argv[1])
table = [line.split('\t') for line in (here / 'map.tsv').read_text().splitlines()]
assert table[0] == 'control hold side job range curve default light screen after way'.split() and all(len(row) == 11 and row[0] and row[2] in ('S', 'M', 'both') and row[3] and row[8] and row[9] and row[10] for row in table[1:]), 'map.tsv: eleven columns; a side, a job, a picture, what stays and the way there in every row'
named = lambda text: text.lower().replace(' / ', '-/-').replace(' ', '-')
names = [named(c) + (hold and '@' + named(hold)) + {'S': ':s', 'M': ':m', 'both': ''}[side] for c, hold, side, *_ in table[1:]]
if '--rows' in sys.argv: (here / 'rows.txt').write_text('\n'.join(names) + '\n')
rows = set((here / 'rows.txt').read_text().split())
turns, sheet = runpy.run_path(str(here / 'turns.py')), runpy.run_path(str(here / 'parts.py'))
turns['AFTERS'].extend((name, row[9]) for name, row in zip(names, table[1:]))
if '--write' in sys.argv: (here / 'each.case').write_text(turns['generated'](here))
untested = turns['missing'](here, [(name, row[0], row[2]) for name, row in zip(names, table[1:])], sheet['parts_of'])
PAD = r'(PAD\d+(\.\.PAD\d+)?)'
KEY = r'([LU]\d+)'
BUTTON = r'(KB|FB|UNDO|OUT|OCT-|OCT\+|ARP|REP|SCALE|CHORD|GLOBE|BT|PATCH|PARA|FX|SEQ|PLAY|REC)'
TOUCH = rf'({PAD}|{KEY}|{BUTTON}|EACH)'
KNOB = r'(K[1-8]|F[1-4])'
VALUE = r'("[^"]+"|-?\d+(\.\d+)?)'
N = r'\d+(\.\d+)?'
W = r'[a-z][a-z0-9]*'
MEASURE = r'(level|brightness|pitch|repeats|time|length|width|movement)'
LINES = [
    rf'(wait|beats) {N}', rf'tap {TOUCH}( \d+)?( vel \d+)?', rf'(down|up) {TOUCH}', r'pedal (down|up)', r'at beat tap ' + TOUCH + r'( \d+)?',
    rf'turn K[1-8] -?\d+ over \d+', rf'dial K[1-8] {VALUE}', r'(preset )?fader F[1-4] \d+', r'wheel (PITCH|MOD) (top|middle|bottom)',
    rf'repeat \d+', rf'each( {TOUCH})+', 'end', r'given [a-z-]+', 'fill all pads', 'power off-on', 'clear( writes)?', 'count presses', r'presses are \d+',
    rf'listen {W} \d+', rf'during {W}( at \d+)? tap {TOUCH}( \d+)?( vel \d+)?',
    rf'{W} (sound|silent|moves|all-different|never above full)( from \d+)?', rf'{W} starts within \d+',
    rf'{W} (louder|quieter|brighter|darker|thinner) than {W}( above \d+)?( by -?\d+)?( from \d+)?', rf'{W} moves more than {W}', rf'{W} dips by \d+ (every \d+|after drum {KEY})', rf'{W} (has|lacks) note [A-G]#?\d',
    rf'{W} (same as|differs from) {W}', rf'{W} pitch ({N}|any|[+-]?\d+ of {W})', rf'{W} in scale [A-G]#? [a-z]+',
    rf'{W} {MEASURE} (over|under) {W} by {N}( to {N})?( from \d+)?( or silent)?', rf'{W} {MEASURE} like {W} within {N}( from \d+)?',
    rf'{W} (has|lacks) (key|drum) {KEY}( at( \d+)+| until \d+)?', rf'{W} rises over \d+', rf'{W} repeats every {N}( after \d+)?',
    rf'{W} onsets \d+ every {N}( of (key|drum) {KEY})?', rf'{W} onsets at( \d+)+', rf'{W} onsets \d+ in 16 places without( \d+)+ of key {KEY}',
    r'audio never late', r'light ' + rf'({PAD}|EACH|{BUTTON}) (dark|on|off|faint|blinking|(red|green|yellow|white|blue|magenta|cyan|violet)(-faint|-blink)?|(red-green|green-yellow|yellow-green)-blink)', r'screen (has|lacks) "[^"]+"', r'screen noted( over \d+ ms)?', r'screen changes( within \d+ ms)?', r'screen as noted', r'knobs noted', r'knobs [KF]\d-[KF]\d as noted',
    rf'knob {KNOB} (is (still|moving|{VALUE}( within \d+(\.\d+)?)?)|named ("[^"]+"|[A-Z]+)|shows "[^"]+"|steps through( {VALUE})+)',
    r'watch PAD\d+ \d+ (lit|steady|dimmer|peaks \d+ every \d+)',
    r'writes (none|at most \d+ sectors)', r'usb silent', r'usb gets (clock \d+ for \d+|program \d+|controls all)',
    r'jack (silent|starts( \d+| at the top| with [a-z][a-z0-9]*)?|stops|notes none|clocks \d+|(plays|ends) \d+( \d+)+|counts \d+ \d+ \d+)',
    r'radio (silent on \d+|releases \d+( \d+)+|bends-or-turns \d+|plays \d+ (any|\d+( \d+)*)|turns \d+( \d+)+)',
    r'mc (on|off|clocks-the-ko|beats \d+|loop \d+ (plays|records|mutes|empty|closes in \d+)|sends [0-9A-F]{2}( (\d+|"[^"]+"))+|says parameter \d+ is not there)',
]
DOES = set('wait beats tap down up pedal at turn dial preset fader wheel repeat each end given fill power clear count listen during mc'.split())
LOOKS = set('presses audio light screen knob knobs watch writes usb jack radio'.split())
NOTHING = re.compile(r'.* (still|silent|none|dark|off|same as \S+|as noted)|\S+ lacks .*|usb silent|jack notes none|audio never late|radio silent on \d+|presses are \d+|\S+ never above full')
LINE = re.compile('|'.join(f'(?:{one})' for one in LINES))
bad, seen, covered, given, used = [], set(), set(), set(), set()
texts = [(path.name, path.read_text()) for path in sorted(here.glob('*.case')) if path.name != 'each.case'] + [('each.case', turns['generated'](here))]
for file, text in texts:
    head, windows, depth, name, judged = 0, set(), 0, None, None
    for number, line in enumerate(text.splitlines() + [''], 1):
        where = f'{file}:{number}: {line}'
        if not line:
            if depth: bad.append(where + ' open block')
            if judged is not None and not judged: bad.append(f'{file}: {name} checks nothing')
            elif judged and all(NOTHING.fullmatch(one) for one in judged): bad.append(f'{file}: {name} passes on a dead keyboard: ' + ', '.join(judged))
            name, depth, judged = None, 0, None
        elif m := re.fullmatch(r'(case|given) ([a-z0-9-]+)', line) if name is None else None:
            name, windows, head, judged = m[2], set(), 2 if m[1] == 'case' else 0, [] if m[1] == 'case' else None
            (seen if m[1] == 'case' else given).add(name) if name not in seen | given else bad.append(where + ' twice')
        elif head == 2 and line.startswith('covers '):
            covered |= set(line.split()[1:])
            head = 1
        elif head == 1 and re.fullmatch(r'in( (S|K|M|A|S>M))+( cold| strict)?', line): head = 0
        elif head or name is None or not LINE.fullmatch(line): bad.append(where)
        else:
            word = line.split()
            depth += word[0] in ('repeat', 'each') and 1 or word[0] == 'end' and -1 or 0
            if judged is not None and word[0] not in DOES and not line.startswith('usb gets') and word[1] != 'noted': judged.append(line)
            if word[0] not in DOES | LOOKS and word[0] not in windows: bad.append(where + ' never recorded')
            if word[:3] == ['jack', 'starts', 'with'] and word[3] not in windows: bad.append(where + ' never recorded')
            if word[0] in ('screen', 'knobs') and word[1] == 'noted': windows.add(word[0] + ' noted')
            if word[0] in ('screen', 'knobs') and (word[1] == 'changes' or line.endswith('as noted')) and word[0] + ' noted' not in windows: bad.append(where + ' nothing noted')
            if word[0] == 'given': used.add(word[1])
            if word[0] == 'listen':
                windows.add(word[1])
                if word[1] in DOES | LOOKS: bad.append(where + ' named like a verb')
            if word[0] == 'during' and word[1] not in windows: bad.append(where + ' no such window')
            if m := re.search(r' (?:than|as|from|of) ([a-z][a-z0-9]*)( |$)', line):
                if word[0] in windows and m[1] not in windows | {'key', 'drum'}: bad.append(where + ' no such window')
bad += untested
bad += [f'map.tsv has twice: {r}' for r in sorted({r for r in names if names.count(r) > 1})] + [f'rows.txt is not map.tsv: {r}' for r in sorted(rows ^ set(names))]
bad += [f'no such row: {r}' for r in sorted(covered - rows)] + [f'no case for row: {r}' for r in sorted(rows - covered)] + [f'no such given: {g}' for g in sorted(used - given)]
bad += [f'known-wrong.tsv: no such row: {line}' for line in (here / 'known-wrong.tsv').read_text().splitlines() if line.split('\t')[0] not in rows or line.count('\t') != 1]
ready = here / 'ready.txt'
bad += [f'ready.txt: no such case: {r}' for r in (ready.read_text().split() if ready.exists() else []) if r not in seen]
reach = runpy.run_path(str(here / 'reach.py'))
bad += reach['check'](here)
reach_rows = [line.split('\t') for line in (here / 'reach.tsv').read_text().splitlines()[1:]]
own = len(reach['own_parameters'](here))
print('\n'.join(bad) or f'{len(seen)} cases, {len(rows)} rows of the map, all covered; {own} engine parameters: {sum(bool(r[2]) for r in reach_rows if len(r) == 4)} panel ways, {sum(bool(r[3]) for r in reach_rows if len(r) == 4)} fixed per patch')
sys.exit(bool(bad))
