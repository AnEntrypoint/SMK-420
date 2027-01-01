#!/usr/bin/env python3
import importlib.util, json, pathlib, sys

here = pathlib.Path(__file__).resolve().parent
sound = here.parents[1] / 'sound'
TONE = ['sine', 'saw', 'pulse', 'duty', 'sub', 'noise', 'bite', 'open']
WHOLE = {'width', 'mono', 'sync', 'restart', 'sub_down', 'wave', 'role', 'delay'}
PAIRS = {'mouth': ('mouth_low', 'mouth_high'), 'mouth_to': ('mouth_to_low', 'mouth_to_high')}
KINDS = {'bass': 'SND_BASS', 'lead': 'SND_LEAD', 'stab': 'SND_STAB', 'pad': 'SND_PAD'}
FAMILIES = ['PSY', 'PSYDUB', 'ROOTS', 'DEEP']
SOUND_HOME, KIT_HOME = 4, 4
WORDS, A_VERSION = ['SOFT', 'HARD', 'WILD'], 100
SWEET_KNOBS = ('reverb', 'delay', 'filter', 'resonance', 'drive', 'shape', 'length', 'width', 'motion', 'envelope', 'bite', 'sub_noise')
SWEET = json.loads((here / 'sweet.json').read_text()) if (here / 'sweet.json').exists() else {}


def family(name):
    path = here / 'families' / f'{name.lower()}.py'
    if not path.exists():
        return None
    spec = importlib.util.spec_from_file_location(f'family_{name}', path)
    module = importlib.util.module_from_spec(spec)
    sys.dont_write_bytecode = True
    spec.loader.exec_module(module)
    return module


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


def look_of(entry):
    return '{' + ', '.join(str(round(entry['look'][k] * 255)) for k in ('bright', 'long', 'moving')) + '}'


def short(name):
    if len(name) > 12:
        sys.exit(f'table: {name} has more than 12 letters')
    return json.dumps(name)


def sweet_of(name, word):
    zones = SWEET.get(name, {}).get(word, {})
    return '{' + ', '.join(str(zones[k][0] * 16 + zones[k][1] - 1 if k in zones and zones[k][1] > zones[k][0] + 1 else 0) for k in SWEET_KNOBS) + '}'


def rows(name, lines):
    return f'#define {name}' + ''.join(f' \\\n    {line},' for line in lines) + '\n'


def written():
    listed = json.loads((here / 'list.json').read_text())
    modules = {name: family(name) for name in FAMILIES}
    versions = json.loads((here / 'versions.json').read_text())
    ordered = [e['name'] for e in sorted((e for e in listed['sounds'] if e['state'] == 'passed'), key=lambda e: e['number'])]
    sounds, others, kits, other_kits = [], {word: [] for word in WORDS}, [], {word: [] for word in WORDS}
    for entry in sorted((e for e in listed['sounds'] if e['state'] == 'passed'), key=lambda e: e['number']):
        made = modules[entry['family']].SOUNDS[entry['name']]
        if made['kind'] != entry['kind']:
            sys.exit(f"table: {entry['name']} is a {made['kind']} in its family file and a {entry['kind']} in the list")
        home = 1 + FAMILIES.index(entry['family']) * SOUND_HOME + entry['place_in_kind']
        sounds.append(f"{{{short(entry['name'])}, {patch_of(made['kind'], made['patch'])}, {entry['number']}, {home}, {look_of(entry)}}}")
        for n, word in enumerate(WORDS):
            other = versions['sounds'].get(entry['name'], {}).get(word)
            if not other and '--draft' not in sys.argv:
                sys.exit(f"table: {entry['name']} has no {word} version")
            patch = made['patch'] | (other or {'patch': {}})['patch']
            others[word].append(f"{{{short(entry['name'])}, {patch_of(made['kind'], patch)}, {entry['number'] + (n + 1) * A_VERSION}, {home}, {look_of(entry)}}}")
    for entry in sorted((e for e in listed['kits'] if e['state'] == 'passed'), key=lambda e: e['number']):
        made = modules[entry['family']].KITS[entry['name']]
        drums = []
        for drum, values in made['drums'].items():
            about = entry['drums'][drum]
            said = fields(values) + [f".stuff = SND_STUFF_{about['kind']}", f".lasts = {round(about['lasts'] * 255)}", f".name = {short(about['name'])}"]
            drums.append(f'[SND_{drum}] = {{' + ', '.join(said) + '}')
        if len(drums) != 12:
            sys.exit(f"table: {entry['name']} has {len(drums)} drums")
        kits.append({'name': short(entry['name']), 'number': str(entry['number']), 'home': str(1 + FAMILIES.index(entry['family']) * KIT_HOME + entry['place']), 'look': look_of(entry),
                     'start': '{%d, %d}' % (made.get('rumble', 0), made.get('pump', 0)), 'echo': '{%d, %d, %d}' % tuple(made.get('echo', (0, 0, 0))), 'spring': '{%d, %d}' % tuple(made.get('spring', (0, 0))), 'drums': '{' + ', '.join(drums) + '}'})
        for n, word in enumerate(WORDS):
            other = versions['kits'].get(entry['name'], {}).get(word)
            if not other:
                continue
            drums = []
            for drum, values in made['drums'].items():
                about = entry['drums'][drum]
                said = fields(values | other['drums'].get(drum, {})) + [f".stuff = SND_STUFF_{about['kind']}", f".lasts = {round(about['lasts'] * 255)}", f".name = {short(about['name'])}"]
                drums.append(f'[SND_{drum}] = {{' + ', '.join(said) + '}')
            other_kits[word].append(kits[-1] | {'number': str(entry['number'] + (n + 1) * A_VERSION), 'drums': '{' + ', '.join(drums) + '}'})
    text = '/* SPDX-License-Identifier: GPL-3.0-only OR MIT\n * Copyright (C) 2026 lanmower */\n#pragma once\n\n'
    kits += sum(other_kits.values(), [])
    text += f'enum {{ SND_PASSED_KITS = {len(kits)}, SND_PASSED_COUNT = {len(sounds)} }};\n' + rows('SND_PASSED_SOUNDS', sounds) + rows('SND_PASSED_VERSIONS', sum(others.values(), []))
    text += rows('SND_PASSED_SWEET', [sweet_of(name, word) for word in ('PLAIN', *WORDS) for name in ordered])
    for part in ('name', 'number', 'home', 'look', 'start', 'echo', 'spring', 'drums'):
        text += rows(f'SND_PASSED_KIT_{part.upper()}', [kit[part] for kit in kits])
    return text, len(sounds), len(kits)


text, sounds, kits = written()
target = sound / 'passed.h'
if '--check' in sys.argv:
    if not target.exists() or target.read_text() != text:
        sys.exit('table: passed.h is not what list.json and the family files say, run python3 instrument/listen/patch/table.py')
else:
    target.write_text(text)
print(f'table: {sounds} sounds and {kits} kits have passed')
