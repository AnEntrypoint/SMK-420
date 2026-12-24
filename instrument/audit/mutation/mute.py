import collections, pathlib, re, sys

how, place = sys.argv[1], pathlib.Path(sys.argv[2])
LINE = re.compile(r'^\w+ (?:(?:has|lacks) drum L\d+|dips by \S+ after drum L\d+|onsets .*|repeats every .*)')
BREAKS = {
    'right': [],
    'kick': [('instrument/sound/rig.h', '    snd_drum_hit_from(&r->drums, drum, velocity,', '    if (!(r->drums.kicks >> drum % SND_DRUMS & 1u)) snd_drum_hit_from(&r->drums, drum, velocity,')],
    'bass': [('instrument/controls/instrument.h', '    if (velocity) snd_part_on_later(&i->rig->part[part],', '    if (velocity && part != SOUND_BASS) snd_part_on_later(&i->rig->part[part],')],
}


def kind(line):
    if ' lacks ' in line:
        return 'asks for silence'
    if re.search(r'drum L1\b', line):
        return 'names the kick'
    if 'drum L' in line:
        return 'names another drum'
    if 'of key' in line or 'key U' in line:
        return 'names a key'
    return 'names nothing'


def lines_of(folder):
    out, name = collections.defaultdict(list), None
    for file in sorted(folder.glob('*.case')):
        if file.name == 'given.case':
            continue
        for line in file.read_text().splitlines():
            if line.startswith('case '):
                name = line[5:].strip()
            elif name and LINE.match(line.strip()):
                out[name].append(line.strip())
    return out


def told(file):
    out, now = {}, None
    for line in file.read_text().splitlines():
        head = re.match(r'(ok|FAIL|left|\?\?\?\?)\s+(\S+) (\[.*?\])', line)
        if head:
            now = (head[2], head[3])
            out[now] = ({'ok': 'right', '????': 'not known'}.get(head[1], 'wrong'), [])
        elif now and re.match(r'\s+\d+ ms  ', line):
            out[now][1].append(re.sub(r'^\s+\d+ ms  ', '', line))
    return out


def compare():
    lines = lines_of(pathlib.Path(sys.argv[3]))
    runs = {name: told(place / f'{name}.said') for name in BREAKS}
    sound = [c for c, (ok, _) in runs['right'].items() if ok == 'right']
    print(f'{len(runs["right"])} cases with such a line, {len(sound)} right on the unbroken build')
    for mute in ('kick', 'bass'):
        count, of, doubt = collections.Counter(), collections.Counter(), collections.Counter()
        stay, unsure = [], []
        for case in sound:
            ok, wrong = runs[mute].get(case, (None, []))
            assert ok is not None, case
            for line in lines[case[0]]:
                of[kind(line)] += 1
                said = [w[len(line) + 2:] for w in wrong if w.startswith(line + ':')]
                doubt[kind(line)] += bool(said) and all(w.startswith('not known') for w in said)
                count[kind(line)] += not said
                if not said:
                    print(f'{mute} mute, line stays right: {case[0]} {case[1]}: {line} ({kind(line)})')
            if ok == 'right':
                stay.append(case)
            if ok == 'not known':
                unsure.append(case)
        print(f'{mute.upper()} MUTE: {len(stay)} of {len(sound)} cases stay right:', ', '.join(f'{a} {b}' for a, b in stay))
        print(f'{mute.upper()} MUTE: {len(unsure)} not known:', ', '.join(f'{a} {b}' for a, b in unsure))
        named = [c for c in sound if any(kind(l) == 'names the kick' for l in lines[c[0]])]
        print(f'{mute.upper()} MUTE: of {len(named)} cases that name the kick {sum(c in stay for c in named)} stay right, {sum(c in unsure for c in named)} not known')
        for k in of:
            print(f'{mute.upper()} MUTE: lines, {k}: {count[k]} of {of[k]} stay right, {doubt[k]} not known')


if how == 'names':
    print('\n'.join(lines_of(place)))
elif how == 'apply':
    for name, old, new in BREAKS[sys.argv[3]]:
        file = place / name
        text = file.read_text()
        assert text.count(old) == 1, (name, text.count(old))
        file.write_text(text.replace(old, new))
elif how == 'player':
    file = place / 'crates/smk37-live/src/cases.rs'
    old = 'fn place_of_what_is_known(order: &Order) -> Option<PathBuf> {\n'
    text = file.read_text()
    assert text.count(old) == 1
    file.write_text(text.replace(old, old + '    if let Ok(given) = std::env::var("KNOWN") { return Some(PathBuf::from(given).join("known")); }\n'))
else:
    compare()
