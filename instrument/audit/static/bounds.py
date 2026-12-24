import pathlib, re, shutil, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
TREE, WORK = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
CONTROLS = WORK / 'instrument/controls'


def replaced(text, old, new):
    if text.count(old) != 1:
        sys.exit(f'{text.count(old)} places instead of one: {old}')
    return text.replace(old, new)


def runs(name, source, flags):
    built = subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wno-unused-function', *flags, '-o', WORK / name, source, '-lm'], text=True, capture_output=True)
    if built.returncode:
        sys.exit(built.stderr[-3000:])
    print(f'== {name}', flush=True)
    code = subprocess.run([WORK / name], timeout=900).returncode
    if code not in (0, 1):
        sys.exit(f'{name} ended with {code}')
    return code


shutil.rmtree(WORK, ignore_errors=True)
WORK.mkdir(parents=True)
shutil.copytree(TREE / 'instrument', WORK / 'instrument')
store = (CONTROLS / 'store.h').read_text()
bar = 'e->chunk[bar] = (uint8_t)c;'
slot = 'b->line = (uint8_t)(slot - l->line);'
whole = bar in store
red = 0
if whole:
    store = replaced(store, bar, 'if (bar >= LINE_BARS) { outside++; last_bar = (int32_t)bar; } if (!e->bars || e->key != asked_key) elsewhere++; ' + bar)
    store = replaced(store, slot, slot + ' asked_key = (uint8_t)key;')
    (CONTROLS / 'store.h').write_text(store)
    hands = (CONTROLS / 'instrument.h').read_text()
    hit = 'if (part == KO_PART) { ko_note(i, tick, note, velocity); return; }'
    hands = replaced(hands, hit, 'struck += velocity != 0; ' + hit)
    (CONTROLS / 'instrument.h').write_text(hands.replace('enum {', 'static uint32_t outside, elsewhere, asked_key, struck; static int32_t last_bar;\nenum {', 1))
    test = (CONTROLS / 'store_test.c').read_text()
    (CONTROLS / 'bounds.c').write_text('#include <stddef.h>\n' + test[:test.index('int main(void)')] + (HERE / 'bounds.c').read_text())
    red = runs('bounds', CONTROLS / 'bounds.c', ['-m32', *(['-DHAS_PHRASE'] if 'static void phrase_closes(' in hands else [])])
else:
    print('moves of bars are not in this source: moves.py looks at the moves')
pays = re.search(r'^static void link_pays\(void\)\n.*?^}\n', (TREE / 'firmware/src/instrument.c').read_text(), re.M | re.S)[0]
stall = replaced((HERE / 'stall.c').read_text(), 'PAYS\n', pays)
cases = {'stall': pays, 'stall-red-rest-of-a-message': replaced(pays, 'if (kind >= 4u && kind <= 7u && leaves_out) continue;', '')}
link = (CONTROLS / 'link.h').read_text()
owes = 'static void link_flush(link_t *l, uint32_t now_ms)\n{\n    link_pays_owed(l);\n'
if owes in link:
    cases['stall-red-releases-are-not-paid'] = pays
for name, body in cases.items():
    (CONTROLS / f'{name}.c').write_text(stall.replace(pays, body))
    (CONTROLS / 'link.h').write_text(replaced(link, owes, owes.replace('    link_pays_owed(l);\n', '')) if name.endswith('not-paid') else link)
    code = runs(name, CONTROLS / f'{name}.c', [])
    red |= code if name == 'stall' else 0
    if name != 'stall' and not code:
        sys.exit(f'{name} stayed green')
sys.exit(red)
