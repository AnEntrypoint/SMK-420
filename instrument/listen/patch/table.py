#!/usr/bin/env python3
import json, pathlib, sys

here = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(here))
sys.dont_write_bytecode = True
import more

sound = here.parents[1] / 'sound'
TONE = ['sine', 'saw', 'pulse', 'duty', 'sub', 'noise', 'bite', 'open']
WHOLE = {'width', 'mono', 'sync', 'restart', 'sub_down', 'wave', 'role', 'delay'}
PAIRS = {'mouth': ('mouth_low', 'mouth_high'), 'mouth_to': ('mouth_to_low', 'mouth_to_high')}
KINDS = {'bass': 'SND_BASS', 'lead': 'SND_LEAD', 'stab': 'SND_STAB', 'pad': 'SND_PAD'}
HOMES = 4
DRAFT = '--draft' in sys.argv
SWEET_KNOBS = ('reverb', 'delay', 'filter', 'resonance', 'drive', 'shape', 'length', 'width', 'motion', 'envelope', 'bite', 'sub_noise')
SWEET = json.loads((here / 'sweet.json').read_text()) if (here / 'sweet.json').exists() else {}
ENERGY = json.loads((here / 'energy.json').read_text()) if (here / 'energy.json').exists() else {}
MOVED = ('open', 'duty', 'pitch', 'shape', 'level', 'pan', 'bite', 'width')
MOUTH = ('VOWEL', 'MOUTH_LOW', 'MOUTH_HIGH', 'MOUTH_TO_LOW', 'MOUTH_TO_HIGH', 'MOTION_MOUTH', 'MOUTH_TIME')
LONG_WORDS = {'INTERVAL', 'BEND_TIME', 'SQUELCH_TIME', 'WANDER_SPEED', 'MOUTH_TO_LOW', 'MOUTH_TO_HIGH', 'MOUTH_TIME', 'OPEN_DECAY'}


def real(value):
    text = f'{float(value):.6g}'
    return (text if '.' in text or 'e' in text else text + '.0') + 'f'


def fields(values):
    said = []
    for name, value in values.items():
        if name == 'kind' or not value:
            continue
        said.append(f'.{name} = {int(value)}' if name in WHOLE else f'.{name} = {real(value)}')
    return said


def patch_of(kind, patch):
    rest = {k: v for k, v in patch.items() if k not in TONE and k not in sum(PAIRS.values(), ())}
    said = ['.tone = {' + ', '.join(real(patch.get(k, 0)) for k in TONE) + '}', f'.kind = {KINDS[kind]}'] + fields(rest)
    for name, ends in PAIRS.items():
        if any(patch.get(end) for end in ends):
            said.append(f'.{name} = {{' + ', '.join(real(patch.get(end, 0)) for end in ends) + '}')
    return '{' + ', '.join(said) + '}'


def look_of(name, entry, first):
    look = entry.get('listed', entry).get('look')
    if not look and not DRAFT:
        sys.exit(f'table: {name} has no look, run look.py --write')
    return '{' + ', '.join(str(round((look or first['look'])[k] * 255)) for k in ('bright', 'long', 'moving')) + '}'


def short(name):
    if len(name) > more.LETTERS:
        sys.exit(f'table: {name} has more than {more.LETTERS} letters')
    return json.dumps(name, ensure_ascii=False)


def sweet_of(name):
    zones = SWEET.get(name, {})
    return '{' + ', '.join(str(zones[k][0] * 16 + zones[k][1] - 1 if k in zones and zones[k][1] > zones[k][0] + 1 else 0) for k in SWEET_KNOBS) + '}'


def bank_of(entry):
    if entry.get('stands_in'):
        return '{0}'
    p = entry['patch']
    has = lambda *names: any(p.get(n) for n in names)
    moves = has('motion') and has(*(f'motion_{n}' for n in MOVED)) or p.get('vowel') and has('motion_mouth')
    faders = ['ATTACK', 'RELEASE', 'OPEN_ATTACK', 'OPEN_DECAY'] if entry['kind'] == 'pad' else ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE']
    wanted = [(MOUTH, p.get('vowel')), (['GLIDE'], p.get('mono') and p.get('glide')), (['BITE'], p.get('bite')), (['SQUELCH', 'SQUELCH_TIME'], p.get('squelch')), (['BEND_TIME'], p.get('bend')),
              (['PUFF'], p.get('puff')), (['WIDTH'], p.get('width', 1) > 1), (['INTERVAL'], p.get('width', 1) > 1 and p.get('interval')), (['MOTION', 'BEATS' if p.get('beats') else 'SPEED'], moves),
              (['STRIKE'], p.get('bite')), (['GROW'], moves and p.get('grow')), (['BAND'], p.get('band')), (['UNEVEN'], has('strum', 'uneven')), (['WANDER', 'WANDER_SPEED'], p.get('wander')), (['DIRT'], p.get('dirt')),
              (['PRESS', 'TRACK', 'ENVELOPE', 'VARY', 'OPEN_DECAY', 'OPEN_ATTACK', 'BAND', 'SQUELCH', 'PUFF', 'DIRT'], True)]
    knobs = []
    for jobs, is_there in wanted:
        knobs += [j for j in jobs if is_there and j not in knobs and j not in faders]
    knobs = knobs[:8]
    both = lambda n: knobs[n] in LONG_WORDS and knobs[n + 4] in LONG_WORDS
    for n in range(4):
        for m in range(4):
            if both(n) and knobs[m] not in LONG_WORDS and knobs[m + 4] not in LONG_WORDS:
                knobs[n + 4], knobs[m + 4] = knobs[m + 4], knobs[n + 4]
    return '{' + ', '.join(f'J_{job}' for job in entry.get('bank', knobs + faders)) + '}'


def rows(name, lines):
    return f'#define {name}' + ''.join(f' \\\n    {line},' for line in lines) + '\n'


def home_of(listed, place):
    return 1 + more.FAMILIES.index(listed['family'].lower()) * HOMES + listed[place]


def drums_of(name, entry, first):
    drums, about = [], entry.get('listed', {}).get('drums', {})
    for drum, values in entry['drums'].items():
        lasts = about[drum]['lasts'] if about else entry.get('lasts', {}).get(drum)
        if lasts is None and not DRAFT:
            sys.exit(f'table: {name} has no lengths of its drums, run look.py --write')
        own = about.get(drum) or {'kind': entry['stuff'][drum], 'name': entry['names'][drum]}
        said = fields(values) + [f".stuff = SND_STUFF_{own['kind']}", f".lasts = {round((first['drums'][drum]['lasts'] if lasts is None else lasts) * 255)}", f".name = {short(own['name'])}"]
        drums.append(f'[SND_{drum}] = {{' + ', '.join(said) + '}')
    if len(drums) != 12:
        sys.exit(f'table: {name} has {len(drums)} drums')
    return '{' + ', '.join(drums) + '}'


def written():
    sounds, kits, sweet, banks, energy = ({turn: [] for turn in more.TURNS} for _ in range(5))
    for listed, row in more.pads('sounds', DRAFT):
        for turn, (name, entry) in zip(more.TURNS, row):
            if entry['kind'] != listed['kind']:
                sys.exit(f"table: {name} is a {entry['kind']} in its family file and a {listed['kind']} in the list")
            sounds[turn].append(f"{{{short(name)}, {patch_of(entry['kind'], entry['patch'])}, {listed['number'] + (turn - 1) * more.A_TURN}, {home_of(listed, 'place_in_kind')}, {look_of(name, entry, listed)}}}")
            sweet[turn].append(sweet_of(name))
            energy[turn].append('{%d, %d}' % tuple(ENERGY.get(name, (0, 0))))
            banks[turn].append(bank_of(entry))
    for listed, row in more.pads('kits', DRAFT):
        for turn, (name, entry) in zip(more.TURNS, row):
            kits[turn].append({'name': short(name), 'number': str(listed['number'] + (turn - 1) * more.A_TURN), 'home': str(home_of(listed, 'place')), 'look': look_of(name, entry, listed),
                               'start': '{%d, %d}' % (entry.get('rumble', 0), entry.get('pump', 0)), 'echo': '{%d, %d, %d}' % tuple(entry.get('echo', (0, 0, 0))),
                               'spring': '{%d, %d}' % tuple(entry.get('spring', (0, 0))), 'drums': drums_of(name, entry, listed)})
    joined = lambda of, turns: sum((of[turn] for turn in turns), [])
    all_kits = joined(kits, more.TURNS)
    text = '/* SPDX-License-Identifier: GPL-3.0-only OR MIT\n * Copyright (C) 2026 lanmower */\n#pragma once\n\n'
    text += f'enum {{ SND_PASSED_KITS = {len(all_kits)}, SND_PASSED_COUNT = {len(sounds[1])} }};\n' + rows('SND_PASSED_SOUNDS', sounds[1]) + rows('SND_PASSED_MORE', joined(sounds, more.TURNS[1:]))
    text += rows('SND_PASSED_SWEET', joined(sweet, more.TURNS)) + rows('SND_PASSED_ENERGY', joined(energy, more.TURNS)) + rows('SND_PASSED_BANKS', joined(banks, more.TURNS[1:]))
    for part in ('name', 'number', 'home', 'look', 'start', 'echo', 'spring', 'drums'):
        text += rows(f'SND_PASSED_KIT_{part.upper()}', [kit[part] for kit in all_kits])
    return text, len(sounds[1]) * 4, len(all_kits)


text, sounds, kits = written()
target = sound / 'passed.h'
if '--check' in sys.argv:
    if not target.exists() or target.read_text() != text:
        sys.exit('table: passed.h is not what list.json, the family files, more.json and more_kits.json say, run python3 instrument/listen/patch/table.py')
else:
    target.write_text(text)
print(f'table: {sounds} sounds and {kits} kits' + (', a draft' if DRAFT else ''))
