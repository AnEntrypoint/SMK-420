import pathlib, re

REQUIRED_RESTORED = ['SID', 'DRUM', 'FM6', 'SLICE', 'CZ', 'Prophet', 'PHASE', 'VOICE', 'TRIO', 'WHEEL', 'PHYS', 'NOISE']
def own_parameters(here):
    root = here.parent
    snd = root / 'sound'
    tone_body = re.search(r'typedef struct \{(.*?)\}\s*snd_tone_t;', (snd / 'patch.h').read_text(), re.S).group(1)
    tone = [re.sub(r'\[.*?\]', '', n).strip().replace('float', '', 1).strip() for n in tone_body.split(';')[0].split(',')]
    body = re.search(r'typedef struct \{(.*?)\}\s*snd_patch_t;', (snd / 'patch.h').read_text(), re.S).group(1)
    body = re.sub(r'typedef struct \{.*?\}\s*snd_tone_t;', '', body, flags=re.S)
    fields = ['tone.' + t for t in tone]
    for decl in body.split(';'):
        decl = decl.strip()
        if not decl: continue
        parts = decl.split(None, 1)
        if len(parts) < 2: continue
        for name in parts[1].split(','):
            m = re.match(r'([A-Za-z_]\w*(?:\[\d+\])?)', name.strip())
            if m: fields.append(m.group(1))
    return fields

def restored_present(here, engine):
    return (here.parent / 'engines' / engine.lower()).exists()

def check(here):
    bad, ways, seen = [], set(), set()
    table = [line.split('\t') for line in (here / 'map.tsv').read_text().splitlines()[1:]]
    for row in table:
        ways.add(row[10])
    rows = [line.split('\t') for line in (here / 'reach.tsv').read_text().splitlines()]
    if rows[0] != ['engine', 'parameter', 'way', 'fixed']:
        return ['reach.tsv: engine, parameter, way, fixed']
    for row in rows[1:]:
        if len(row) != 4:
            bad.append('reach.tsv: four columns: ' + '\t'.join(row))
            continue
        engine, parameter, way, fixed = row
        key = (engine, parameter)
        if not engine or not parameter:
            bad.append('reach.tsv: engine and parameter are needed: ' + '\t'.join(row))
        if key in seen:
            bad.append(f'reach.tsv: twice: {engine}/{parameter}')
        seen.add(key)
        if bool(way) == bool(fixed):
            bad.append(f'reach.tsv: {engine}/{parameter} needs a panel way or a fixed reason, not both or neither')
        for part in [p.strip() for p in way.split(';') if p.strip()]:
            if part not in ways:
                bad.append(f'reach.tsv: {engine}/{parameter}: no such panel way: {part}')
    own = own_parameters(here)
    for parameter in own:
        if ('own', parameter) not in seen:
            bad.append(f'reach.tsv: own engine parameter missing: {parameter}')
    for engine, parameter in sorted(seen):
        if engine == 'own' and parameter not in own:
            bad.append(f'reach.tsv: own engine has no parameter: {parameter}')
    for engine in REQUIRED_RESTORED:
        mine = [r for r in rows[1:] if len(r) == 4 and r[0] == engine]
        if not mine and restored_present(here, engine):
            bad.append(f'reach.tsv: restored engine {engine} has no reach rows')
    return bad

if __name__ == '__main__':
    import sys
    here = pathlib.Path(sys.argv[1]).resolve()
    bad = check(here)
    print('\n'.join(bad) or f'reach: {len(own_parameters(here))} own parameters listed, {len(REQUIRED_RESTORED)} restored engines required')
    sys.exit(bool(bad))
