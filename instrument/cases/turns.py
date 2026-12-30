import pathlib, re, sys

HEAD = 'row control in name low high rest with play heard lights after'.split()
AFTER = ('stays', 'stays 95', 'repeats', 'returns', 'while down', 'at once')
MEASURES = r'(level|brightness|pitch|repeats|time|length|width|movement)'
AUDIBLE = re.compile(rf'(rest|low|high|after) ({MEASURES} (over|under|like) \w+ |silent|differs|thinner|dips|repeats|has|lacks|in scale|onsets|starts|louder|quieter)|radio |light |high same')
RUN = 1600
TAP = lambda key, ms, at='': [f'during NAME {at}tap {key} {ms}']
SOUND = {'bass': 0, 'lead': 1, 'stab': 2, 'pad': 3}
def to(sound): return [line for _ in range(SOUND[sound]) for line in ('tap PATCH', 'wait 40')] + (['wait 60'] if SOUND[sound] else [])
def take(pad, notes): return [f'tap {pad}', 'wait 440', *notes, f'tap {pad}', 'wait 440']
HITS = lambda key: ['repeat 4', f'tap {key} 200', 'wait 300', 'end']
FAST = ['repeat 16', 'tap L7', 'wait 65', 'end']
OWN = ['mc off', 'wait 5000']
BACK = ['mc on', 'wait 3200']
PLAY = {
    'bass': ([], 1400, TAP('U13', 600), []), 'lead': (to('lead'), 1400, TAP('U13', 600), []), 'lead long': (to('lead'), 1600, TAP('U13', 1300), []),
    'lead short': (to('lead'), 2400, TAP('U13', 150), []), 'lead click': (to('lead'), 4000, TAP('U13', 60), []), 'lead start': (to('lead'), 90, TAP('U13', 80), []),
    'two notes': (to('lead'), 1400, ['during NAME tap U13 1300', 'during NAME at 300 tap U20 1000'], []),
    'held': (to('pad') + ['down U13', 'wait 1500'], 2000, [], ['up U13']), 'held long': (to('pad') + ['down U13', 'wait 1500'], 4400, [], ['up U13']),
    'drum': ([], 1000, TAP('L3', 60), []), 'kick': ([], 1000, TAP('L1', 60), []), 'after a click': ([], 1500, [], []),
    'chord held': ([], 2000, [], []), 'key held': ([], 2000, [], []), 'drum held': ([], 2000, [], []), 'open drum held': ([], 2000, [], []), 'chord let go': ([], 1000, [], []), 'drum let go': ([], 1000, [], []),
    'beat': (['given dry', 'given beat'], 2000, [], []), 'beat long': (['given dry', 'given beat'], 4400, [], []), 'bass loop': (['given bass-alone'], 2000, [], []),
    'stab loop': (to('stab') + take('PAD1', HITS('U13')), 2000, [], []), 'lead loop': (to('lead') + take('PAD1', HITS('U13')), 2000, [], []), 'pad loop': (['given pad-loop'], 2000, [], []), 'sixteenths': (take('PAD1', FAST), 2000, [], []),
    'own beat long': (OWN + ['given dry', 'given beat'] + BACK, 4400, [], []), 'own bass loop': (OWN + ['given bass-alone'] + BACK, 2000, [], []),
    'own stab loop': (OWN + to('stab') + take('PAD1', HITS('U13')) + BACK, 2000, [], []), 'own sixteenths': (OWN + take('PAD1', FAST) + BACK, 2000, [], []),
    **{f'loop {n}': (take(f'PAD{n}', HITS('U1')), 2000, [], []) for n in range(1, 5)}, 'message': ([], 0, [], []),
}
KEYED = re.compile(r'lead key (U\d+)')
def of(play): return (to('lead'), 1000, TAP(KEYED.fullmatch(play)[1], 500), []) if KEYED.fullmatch(play) else PLAY[play]
HELD = {'chord held': ['down U13', 'down U16', 'down U20'], 'key held': ['down U13'], 'drum held': ['down L7'], 'open drum held': ['down L11'], 'chord let go': ['down U13', 'down U16', 'down U20'], 'drum let go': ['down L7']}
BUTTON = {'knob-bank': 'KB', 'fader-bank': 'FB', 'note-repeat': 'REP', 'scale': 'SCALE', 'chord': 'CHORD', 'globe': 'GLOBE', 'patch': 'PATCH', 'para': 'PARA', 'fx': 'FX', 'seq': 'SEQ', 'arp': 'ARP'}
FLAT = ['down KB', 'wait 60']
ANY = {'F1': 'ARP', 'F2': 'CHORD', 'F3': 'FX', 'F4': 'SCALE'}

def opened(row, control, flat, far, play):
    hold = row.split('@')[1].split(':')[0] if '@' in row else ''
    bare = ['wait 100'] if not flat or play not in LOOPS else ['down FB', 'wait 100', 'down KB', 'wait 400']
    shut = [] if len(bare) == 1 else ['up KB', 'up FB']
    if not hold or hold.startswith('after-a'): return bare if not hold else ['wait 100'], shut if not hold else []
    if hold.startswith('any-of'): return [f'down {ANY[control]}', 'given hold'], [f'up {ANY[control]}']
    if hold == 'fader-bank-+-drum-key': return ['down FB', 'given hold', 'tap L3', 'wait 200'], ['up FB']
    if hold == 'fader-bank-+-kick': return ['down FB', 'given hold', 'tap L1', 'wait 200'], ['up FB']
    if hold.startswith('pad-held'): return (['down FB', 'given hold', 'tap PAD1', 'wait 100', *FLAT], ['up KB', 'up FB']) if flat else (['down PAD1', 'wait 500'], ['up PAD1'])
    if hold == 'fader-bank-+-pad-held': return ['down FB', 'wait 100', 'down PAD1', 'wait 150'] + (FLAT if flat else []), (['up KB'] if flat else []) + ['up PAD1', 'up FB']
    if hold == 'knob-bank-+-fader-bank': return ['down FB', 'wait 100', 'down KB', 'wait 400'], ['up KB', 'up FB']
    if hold == 'fader-bank' and control[0] == 'F': return ['down FB', 'given hold', f'tap PAD{control[1]}', 'wait 100'] + (FLAT if flat and not far else []), (['up KB'] if flat and not far else []) + ['up FB']
    if hold == 'seq': return ['down SEQ', 'given hold', 'tap PAD1', 'wait 100'], ['up SEQ']
    return [f'down {BUTTON[hold]}', 'given hold'], [f'up {BUTTON[hold]}']

LOOPS = {name for name in PLAY if 'loop' in name or 'beat' in name or 'sixteenths' in name}
split = lambda text: [] if text == '-' else [one.strip() for one in text.split(';')]
value = lambda control, text: [] if text == '-' else [f'knob {control} shows {text}' if text[0] == '"' else f'knob {control} is {text}']

def listened(name, play):
    ms, during = of(play)[1:3]
    if not ms: return []
    held = HELD.get(play, [])
    go = [f'up {line.split()[1]}' for line in held]
    if 'let go' in play: return held + ['wait 500'] + go + ['wait 600', f'listen {name} {ms}', *[f'tap {line.split()[1]}' for line in held[:1]], 'wait 600']
    return (held + ['wait 600'] if held else []) + [f'listen {name} {ms}'] + [line.replace('NAME', name) for line in during] + (go + ['wait 400'] if held else [])

AWAY = {('k3@seq', 'K3'): ['turn K3 -60 over 1200', 'turn K3 60 over 600']}

def turned(control, way, far, over=0):
    if control[0] == 'F': return [f'fader {control} {600 if way == "low" else 500}', f'fader {control} {0 if way == "low" else 1023}', 'wait 200']
    if over: return [f'turn {control} {-over // 10 if way == "low" else over // 10} over {over}', 'wait 250']
    return [f'turn {control} {-12 if way == "low" else 24} over 400', 'wait 200'] if far else [f'turn {control} {-100 if way == "low" else 130} over {RUN if way == "low" else 2080}', 'wait 250']

def called(row, control, at): return re.sub('-+', '-', re.sub('[^a-z0-9]+', '-', f"each-{control.lower()}-{'at-' + row.split('@')[1] if '@' in row else 'bare'}-{'mc' if at.startswith('M') else 's'}")).strip('-')

def judged(text): return [one for one in split(text) if not one.startswith('light ')]

def built(line):
    row, control, at, name, low, high, rest, before, play, heard, lights, after = line
    knob, far = control[0] in 'KF', play == 'message' and at.startswith('M')
    flat = after == 'repeats' and play in LOOPS or '@seq' in row and after == 'repeats'
    first, last = of(play)[0], of(play)[3]
    prelude = split(before) if play in LOOPS else first
    prelude = prelude + (first if play in LOOPS else split(before))
    down, up = opened(row, control, flat, far, play)
    whole = 2 * of(play)[1] + 400 if '@seq' in row and flat else 0
    title, about = called(row, control, at), [f'covers {row}', f'in {at}']
    seen = [f'light {one}' for one in split(lights)]
    inside = [one for one in split(heard) if one.startswith('light ')]
    if far:
        sent = split(heard)
        act = turned(control, 'low', True) + turned(control, 'high', True) if knob else [f'down {control}', 'wait 200']
        end = up if knob else [f'up {control}', 'wait 100'] + [one.replace('plays', 'releases') for one in sent if after == 'while down'] + up
        return [[f'case {title}', *about, *prelude, 'wait 300', 'clear', *down, *([f'knob {control} named "{name}"'] if name != '-' else []), *act, *sent, *end]]
    here = [f'knob {control} named "{name}"'] if knob and name != '-' else []
    rested = [] if low == '-' and high == '-' and rest == '-' else value(control, rest)
    calm = ['screen noted'] if 'PAD1' not in ' '.join(down) and '@' in row and 'after-a' not in row else []
    lines = [f'case {title}', *about, *prelude, *listened('rest', play)]
    loops = play in LOOPS
    if knob and after == 'returns':
        lines += [*down, *here, *rested, *calm, *turned(control, 'low', far), *value(control, low), *(['screen changes within 2000 ms'] if calm and rest != low else []), *listened('low', play), *turned(control, 'high', far), *value(control, high), *listened('high', play), *up, 'wait 600',
                  *([] if control[0] == 'F' else [f'knob {control} is {rest}' if rest[0] != '"' and rest != '-' else f'knob {control} shows {rest}' if rest != '-' else 'wait 100']), *listened('after', play), 'after same as rest']
    elif knob:
        lines += [*down, *here, *rested, *turned(control, 'low', far, whole), *value(control, low), *up, 'wait 400', *listened('low', play), *down, *calm, *turned(control, 'high', far, whole), *value(control, high), *(['screen changes within 2000 ms'] if calm else []),
                  *inside, *(['wait 800'] if inside else []), *up, 'wait 400', *seen, *(['wait 800'] if seen else []), *listened('high', play), *down, *(['knob ' + control + ' is 95'] if after == 'stays 95' else value(control, high)), *up]
    elif after == 'while down':
        press = ['tap U13 60', 'wait 100'] if play == 'after a click' else []
        lines += [*down, *press, f'down {control}', 'wait 200' if press else 'wait 60', *listened('high', play), f'up {control}', *up, 'wait 600', *listened('after', play), *([] if press else ['after same as rest'])]
    else:
        lines += [*down, *calm, f'tap {control}', *(['screen changes within 2000 ms'] if calm and len(calm) and control[0] == 'L' and '@patch' not in row else []), 'wait 200', *up, 'wait 400', *seen, *(['wait 800'] if seen else []), *listened('high', play)]
    cases = [lines + last + judged(heard)]
    if after == 'repeats':
        loop = play if loops else 'bass loop' if 'drum' not in play and play != 'kick' else 'beat'
        down, up = opened(row, control, False, far, loop)
        away = AWAY.get((row, control), [f'fader {control} 700', f'fader {control} 100'] if control[0] == 'F' else [f'turn {control} 60 over 1200'])
        if '@fader-bank-+-drum-key' in row: down = [one.replace('L3', 'L1') for one in down]
        cases.append([f'case {title}-again', *about, *PLAY[loop][0], 'wait 1000', *down, *away, 'wait 2500', f'knob {control} is moving', *up, 'wait 300', 'listen one 2000', 'listen two 2000', 'two sound', 'two same as one'])
    return cases

def read(here):
    lines = [line.split('\t') for line in (here / 'turns.tsv').read_text().splitlines()]
    assert lines[0] == HEAD and all(len(line) == len(HEAD) for line in lines), 'turns.tsv: ' + ' '.join(HEAD)
    return lines[1:]

def sounded(here):
    return dict(line.split('\t') for line in (here / 'sounds.tsv').read_text().splitlines())

def generated(here):
    picked = sounded(here)
    cases = [case for line in read(here) if line[8] != 'by hand' for case in built(line)]
    for case in cases:
        name = case[0].split()[1]
        if name in picked: case.insert(3, 'given ' + picked.pop(name))
    assert not picked, 'sounds.tsv: no such case: ' + ' '.join(picked)
    return '\n\n'.join('\n'.join(case) for case in cases) + '\n'

def missing(here, rows, parts_of):
    lines, bad = read(here), []
    have = {(row, control, setup) for row, control, at, *_ in lines for setup in at.split()}
    for name, control, side in rows:
        for part in parts_of(control):
            for setup in {'S': 'SK', 'M': 'MA', 'both': 'SKMA'}[side]:
                if (name, part, setup) not in have: bad.append(f'turns.tsv: nothing says how {part} of {name} is tested in {setup}')
    known = {(name, part) for name, control, _ in rows for part in parts_of(control)}
    for line in lines:
        row, control, at, name, low, high, rest, before, play, heard, lights, after = line
        about = f'turns.tsv: {control} of {row} in {at}'
        if (row, control) not in known: bad.append(about + ': no such control in map.tsv')
        if play == 'by hand':
            text = '\n'.join(path.read_text() for path in here.glob('*.case'))
            block = next((one for one in re.split(r'\n\s*\n', text) if one.startswith(f'case {heard}\n')), '')
            if row not in (block.split('\n') + [''])[1].split(): bad.append(f'{about}: no case {heard} for this row')
            continue
        if play not in PLAY and not KEYED.fullmatch(play): bad.append(f'{about}: how it is played: {play}')
        if after not in AFTER: bad.append(f'{about}: what happens on release: {after}')
        if not any(AUDIBLE.match(one) for one in split(heard)): bad.append(f'{about}: no measure of its effect')
        if control[0] == 'K' and play != 'message' and low == '-' and not any('has key' in one or 'silent' in one for one in split(heard)) and name in ('', '-'): bad.append(f'{about}: no range')
        said = dict(AFTERS)[row] if row in dict(AFTERS) else ''
        word = {'stays': 'stay', 'stays 95': 'stay', 'repeats': 'repeat', 'returns': 'returns', 'while down': 'down', 'at once': 'once'}[after] if after in AFTER else ''
        if word and word not in said and not (after == 'at once' and 'low-octave' in row) and not (after == 'while down' and row.endswith('fx')): bad.append(f'{about}: {after}, but map.tsv says {said}')
    return bad

AFTERS = []
if __name__ == '__main__':
    here = pathlib.Path(sys.argv[1])
    if '--write' in sys.argv: (here / 'each.case').write_text(generated(here))
