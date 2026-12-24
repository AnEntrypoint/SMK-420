import collections, pathlib, re, shutil, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
TREE, WORK = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve()
wrong = []
shutil.rmtree(WORK, ignore_errors=True)
WORK.mkdir(parents=True)
shutil.copytree(TREE / 'instrument', WORK / 'instrument')
CONTROLS = WORK / 'instrument/controls'
test = (CONTROLS / 'store_test.c').read_text()
head = test[:test.index('static uint32_t loops_sum(')]
(CONTROLS / 'moves_all.c').write_text((HERE / 'moves.c').read_text().replace('TESTHEAD\n', head))
(WORK / 'count.c').write_text('''#include <stdio.h>
#include <string.h>
enum { MOST = 1 << 20 };
volatile unsigned long blocks_;
static unsigned int at, from[MOST], kept[3][MOST], counts[3];
void __sanitizer_cov_trace_pc(void) { blocks_++; if (at < MOST) from[at++] = (unsigned int)(unsigned long)__builtin_return_address(0); }
void trace_begin(void) { at = 0; }
void trace_keep(int which) { memcpy(kept[which], from, at * sizeof *from); counts[which] = at; }
void trace_print(int which) { char name[16]; sprintf(name, "trace%d", which); FILE *f = fopen(name, "w"); for (unsigned int n = 0; n < counts[which]; n++) fprintf(f, "%x\\n", kept[which][n]); fclose(f); }
''')
nodes = 'LINE_NODES' in (CONTROLS / 'lines.h').read_text()


def spent():
    for which, what in enumerate(('the hands and the block of the dearest burst', 'the dearest block after a burst', 'the dearest block of the long play')):
        path = WORK / f'trace{which}'
        if not path.exists() or not path.stat().st_size:
            continue
        times = collections.Counter(path.read_text().split())
        spots = list(times)
        told = subprocess.run(['addr2line', '-f', '-e', WORK / 'steps', *spots], text=True, capture_output=True).stdout.splitlines()
        by = collections.Counter()
        for spot, name in zip(spots, told[::2]):
            by[name] += times[spot]
        print(f'{what}: {sum(by.values())} pieces:', ', '.join(f'{name} {count}' for name, count in by.most_common(14)), flush=True)


hands = (CONTROLS / 'instrument.h').read_text()
SHAPE = [*(['-DM_MOMENT(n)=(n)'] if 'moment_call(instrument_t *i, uint32_t place)' in hands else ['-DM_MOMENT(n)=(&in.moment[n])']), *(['-DM_KEEPS'] if 'static void lines_keep(' in hands else [])] + (['-DM_NODES', '-DM_RUNS=line_runs'] if nodes else ['-DM_RUNS(e)=((e)->points!=0)'])
UB = ['-fsanitize=undefined', '-fno-sanitize=shift,alignment']


def builds(kind):
    plain = ['gcc', '-std=gnu11', '-O1', '-g', '-w', *SHAPE]
    source, out = CONTROLS / 'moves_all.c', WORK / kind
    steps = {
        'safe': [[*plain, '-m32', '-DM_SAFE', '-fsanitize=address', *UB, '-o', out, source, '-lm']],
        'look': [[*plain, '-DM_STEPS=0', '-fsanitize=thread', '--param', 'tsan-instrument-func-entry-exit=0', *UB, '-c', '-o', f'{out}.o', source], ['gcc', *UB, '-o', out, f'{out}.o', WORK / 'count.c', '-lm']],
        'words': [[*plain, '-DM_STEPS=0', '-fsanitize=thread', '--param', 'tsan-instrument-func-entry-exit=0', '-c', '-o', f'{out}.o', source], ['gcc', '-o', out, f'{out}.o', WORK / 'count.c', '-lm']],
        'steps': [[*plain, '-DM_STEPS=1', '-fno-pie', '-fsanitize-coverage=trace-pc', '-c', '-o', f'{out}.o', source], ['gcc', '-no-pie', '-o', out, f'{out}.o', WORK / 'count.c', '-lm']],
    }[kind]
    for step in steps:
        built = subprocess.run(list(map(str, step)), text=True, capture_output=True)
        if built.returncode:
            sys.exit(f'{kind}: {built.stderr[-4000:]}')


def runs(name, kind, words, red=False, plants=()):
    kept = {}
    for file, old, new in plants:
        path = CONTROLS / file
        kept[path] = kept.get(path, path.read_text())
        text, count = re.subn(old, lambda _: new, path.read_text())
        if count != 1:
            sys.exit(f'{name}: {count} places in {file}')
        path.write_text(text)
    builds(kind)
    for path, text in kept.items():
        path.write_text(text)
    try:
        done = subprocess.run([WORK / kind, *words], text=True, errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=2400, cwd=WORK)
        code, text = done.returncode, done.stdout
    except subprocess.TimeoutExpired as late:
        code, text = 'over time', (late.stdout or b'').decode(errors='replace') if isinstance(late.stdout, bytes) else late.stdout or ''
    told = sorted(set(re.sub(r'^.*/(instrument/)', r'\1', line) for line in text.splitlines() if 'runtime error' in line))
    rest = [line for line in text.splitlines() if 'runtime error' not in line]
    print(f'== {name}: code {code}, {len(told)} kinds of runtime error', *told[:25], *(rest if len(rest) < 90 else rest[:60] + ['...'] + rest[-25:]), sep='\n', flush=True)
    if (code != 0 or bool(told)) != red:
        wrong.append(name)


drop = r'line_(empties|flat)\(l, e\); e->state = LINE_FREE;'
if sys.argv[3:] == ['order']:
    runs('a take ends while the hand is on it', 'safe', ['order'])
    print('unexpected:', wrong or 'nothing')
    sys.exit(bool(wrong))
if sys.argv[3:4] == ['hands']:
    runs('hands on everything', 'safe', sys.argv[4:])
    print('unexpected:', wrong or 'nothing')
    sys.exit(bool(wrong))
if sys.argv[3:] != ['costs']:
    runs('hands on everything', 'safe', ['24'])
    if nodes:
        runs('a take ends while the hand is on it', 'safe', ['order'])
    runs('RED a dropped line keeps its points', 'safe', ['4'], True, [('lines.h', drop, 'e->state = LINE_FREE;')])
    if nodes:
        runs('RED a hand does not clear what it overtakes', 'safe', ['4'], True, [('lines.h', r'if \(alone \? before != since && since > passed : !since \|\| since > passed \+ 1u\) return 1;', 'return 1;')])
    runs('RED one change too many is kept', 'safe', ['4'], True, [('moves.h', r'i->changes == CHANGE_COUNT\)', 'i->changes > CHANGE_COUNT)')])
    runs('the screen is cut into', 'look', ['looks', '1500'])
    runs('RED the outline reads the loop itself', 'look', ['looks', '300'], True, [('../screen/level.h', r'const loop_t seen = scr_loop_now\(l, pad\), \*p = &seen;', 'const loop_t *p = &l->loop[pad];')])
    runs('a load is cut into', 'look', ['loads'])
    runs('RED the interrupt does not wait for the load', 'look', ['loads'], True, [('store.h', r'if \(b->state == BRING_READY\) \{', 'if (b->state == BRING_ASKED || b->state == BRING_READY) {')])
for kind, what in (('words', 'words read and written'), ('steps', 'pieces of the program')):
    if '-DM_KEEPS' in SHAPE:
        runs(f'96 moves kept by one key are called, in {what}', kind, ['called'])
spent()
runs('cost in words read and written', 'words', ['costs', '20'])
runs('cost in pieces of the program', 'steps', ['costs', '20'])
spent()
print('unexpected:', wrong or 'nothing')
sys.exit(bool(wrong))
