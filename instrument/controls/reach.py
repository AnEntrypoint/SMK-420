import pathlib, re, sys

here = pathlib.Path(__file__).resolve().parent
ENUMS = {'voice.h': ['snd_control', 'snd_setting', 'snd_moved', 'snd_source'], 'patch.h': ['snd_wave', 'snd_kind'], 'rig.h': ['snd_track_control', 'snd_shared_control', 'snd_throw'], 'drums.h': ['snd_drum_control']}
COUNTS = {'SND_CONTROLS', 'SND_WAVES', 'SND_MOVED', 'SND_KINDS', 'SND_SOURCES', 'SND_TRACK_CONTROLS', 'SND_SHARED_CONTROLS', 'SND_THROWS', 'SND_DRUM_CONTROLS'}


def parameters():
    found = []
    for name, enums in ENUMS.items():
        text = (here.parent / 'sound' / name).read_text()
        for enum in enums:
            body = re.search(r'enum ' + enum + r'\s*\{([^}]*)\}', text)
            if not body:
                sys.exit(f'reach: enum {enum} is not in {name}')
            found += [word.split('=')[0].strip() for word in body[1].split(',') if word.strip()]
    return [name for name in found if name not in COUNTS]


def forgotten(names, panel, fixed):
    wrong = []
    for name in names:
        used = re.search(r'\b' + name + r'\b', panel) is not None
        if not used and name not in fixed:
            wrong.append(f'{name}: the panel does not reach it and fixed.txt does not name it')
        if used and name in fixed:
            wrong.append(f'{name}: named as fixed, but the panel uses it')
    return wrong + [f'{name}: in fixed.txt, but the engine has no such parameter' for name in fixed if name not in names]


names = parameters()
panel = '\n'.join(path.read_text() for path in sorted(here.glob('*.h')))
fixed = dict(line.split('|', 1) for line in (here / 'fixed.txt').read_text().splitlines() if line)
wrong = forgotten(names, panel, fixed)
print('\n'.join(wrong) or f'reach: {len(names)} parameters of the engine, {len(names) - len(fixed)} on the panel, {len(fixed)} fixed')
blind = [name for name in names if name not in fixed and not forgotten([name], re.sub(r'\b' + name + r'\b', '', panel), {})]
if blind:
    print('reach: does not notice a missing', ' '.join(blind))
sys.exit(bool(wrong or blind))
