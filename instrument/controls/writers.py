import pathlib, re, sys

root = pathlib.Path(__file__).resolve().parents[2]
unit = {name: (root / 'firmware/src' / name).read_text() for name in ('smk.c', 'instrument.c', 'ota.c', 'midi_ble.c', 'midi_ble.h', 'usb.c', 'usb_audio.c', 'lcd.c')}
unit |= {str(path.relative_to(root)): path.read_text() for part in ('controls', 'screen', 'sound') for path in sorted((root / 'instrument' / part).glob('*.h'))}
ALLOWED = {
    'fl_erase4k': {('smk.c', 'ota_erase'), ('smk.c', 'places_erase')},
    'fl_write': {('smk.c', 'ota_prog'), ('smk.c', 'places_write')},
    'fl_erase4k_ram': set(),
    'fl_prog_ram': set(),
    'places_erase': {('smk.c', '')},
    'places_write': {('smk.c', '')},
    'places_put': {('smk.c', 'store_turn'), ('instrument/controls/store.h', 'store_writes')},
    'places_empty': {('instrument/controls/store.h', 'store_writes')},
    'store_writes': {('smk.c', 'store_turn')},
    'store_turn': {('smk.c', 'fm1_main')},
}


def uses(files, name):
    found = set()
    for file, text in files.items():
        inside = ''
        for line in text.splitlines():
            head = re.match(r'\w[\w *()]*?[ *](\w+)\(([^;{]*)\)\s*(\{.*)?$', line)
            if head:
                inside, line = head[1], head[3] or ''
            elif re.match(r'\w.*;$', line) and '=' not in line:
                continue
            if re.search(r'\b' + name + r'\b', line):
                found.add((file, inside))
            if line.endswith('}') and (head or line == '}'):
                inside = ''
    return found


def wrong(files):
    told = []
    for name, allowed in ALLOWED.items():
        for file, inside in sorted(uses(files, name) - allowed):
            told.append(f'{file}: {inside or "outside a function"} uses {name}')
        for file, inside in sorted(allowed - uses(files, name)):
            told.append(f'{file}: {inside or "the table"} no longer uses {name}')
    if len(re.findall(r'\bstore_may = (?!0;)', files['smk.c'])) != 1:
        told.append('smk.c: writing is allowed in more than one place or in none')
    if len(re.findall(r'state = STORE_WRITES\b', '\n'.join(files.values()))) != 1:
        told.append('more than one way into STORE_WRITES')
    return told


found = wrong(unit)
print('\n'.join(found) or 'writers: STORE, the pairing and the update, nothing else erases or writes')
planted = {**unit, 'usb.c': unit['usb.c'] + '\nstatic void other(void)\n{\n    (void)fl_erase4k(0, 0);\n}\n'}
second = {**unit, 'midi_ble.c': unit['midi_ble.c'] + '\nstatic void other(void)\n{\n    store_writes(0, 0, 0);\n}\n'}
blind = not wrong(planted) or not wrong(second)
if blind:
    print('writers: does not notice another writer')
sys.exit(bool(found or blind))
