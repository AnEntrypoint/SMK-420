import pathlib, re, shutil, subprocess, sys, time

HERE = pathlib.Path(__file__).resolve().parent
TREE, WORK = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve()
MODEL = (HERE / 'jobs_model.cpp').read_text()
wrong = []
shutil.rmtree(WORK, ignore_errors=True)
WORK.mkdir(parents=True)
shutil.copytree(TREE / 'instrument', WORK / 'instrument')
SOUND = WORK / 'instrument/sound'
src = (SOUND / 'jobs.h').read_text()
CROWDS = ['-DCROWDS'] if 'static void snd_rig_crowd(' in (SOUND / 'rig.h').read_text() else []


def part(first, last):
    a = src.index(first)
    return src[a:src.index(last, a)]


body = part('static inline void snd_mark(', 'static void snd_job_run(') + part('typedef struct { uint32_t claimed, owned, done; } snd_own_t;', 'static uint32_t snd_jobs_run(') + part('static void snd_jobs_rest(', 'static uint32_t snd_jobs_lost(')


def swapped(old, new):
    assert body.count(old) == 1, (body.count(old), old)
    return body.replace(old, new)


claim = 'snd_mark(&mine->claimed, own->claimed | 1u << job);\n    SND_FENCE();'
sealed = 'return (w ^ s) == SND_JOB_SEAL && !(w & ~SND_JOB_ALL);'
wait = 'if (snd_marked(&other->owned, &owned) && owned >> job & 1u) break;'
loop = 'for (uint32_t tries = 0; tries < 256u; tries++) {'
did = 'own->done |= 1u << job;\n    SND_FENCE();'
arrive = 'SND_ARRIVE();\n'
STARTS = 'static void snd_jobs_early(' in src
variants = {
 'as written': body,
 'RED no fence after the claim': swapped(claim, claim.replace('\n    SND_FENCE();', '')),
 'RED no seal': swapped(sealed, 'return !(w & ~SND_JOB_ALL);'),
 'RED core 0 takes it without waiting': swapped(wait, 'own->claimed |= 1u << job; own->owned |= 1u << job; return job;'),
 'RED core 0 gives way at once as core 1': swapped(loop, 'for (uint32_t tries = 0; tries < 0u; tries++) {'),
 'RED core 0 does not look at owned': swapped(wait, ''),
 'RED no fence before done': swapped(did, did.replace('\n    SND_FENCE();', '')),
 'the fence after reading done left out': swapped(arrive, ''),
}
if STARTS:
    heard = '    SND_FENCE();\n    snd_mark(&j->go, 1);'
    cleared = 'snd_mark(&j->hand[core].done, 0); }\n    SND_FENCE();'
    variants |= {
     'RED core 1 ignores go': swapped('waits = go ? 0u :', 'waits = 1 ? 0u :'),
     'RED no fence before go': swapped(heard, '    snd_mark(&j->go, 1);'),
     'RED go is not cleared at the early start': swapped('    snd_mark(&j->go, 0);\n', ''),
     'RED no fence after the marks are cleared': swapped(cleared, cleared.replace('\n    SND_FENCE();', '')),
    }


def build(what, shape, ends):
    text = variants[what]
    text = text.replace('tries < 256u', 'tries < 2u' if ends else 'tries < ~0u')
    p = WORK / 'model.cpp'; p.write_text(MODEL.replace('BODY\n', text + '\n'))
    d = subprocess.run(['g++', '-O2', '-w', '-std=c++17', '-fno-strict-aliasing', f'-DSHAPE={shape}', f'-DENDS={int(ends)}', f'-DSTARTS={int(STARTS)}', f'-DLOOKS={2 if "look at owned" in what else 4}', '-o', WORK / 'model', p], text=True, capture_output=True)
    if d.returncode: print(d.stderr[-3000:]); sys.exit(1)


def go(what, shape, ends, flags, red=False, most=60000000):
    build(what, shape, ends)
    t = time.time()
    try: d = subprocess.run([WORK / 'model', f'{what} [{shape} {flags} {"2 tries" if ends else "waits"}]', flags, str(most)], text=True, capture_output=True, timeout=2400)
    except subprocess.TimeoutExpired: wrong.append(f'{what} {shape} {flags}: over time'); return
    print(d.stdout.strip()[:3000], f'({time.time() - t:.0f} s)', flush=True)
    if d.returncode not in (0, 1) or (red is not None and d.returncode != int(red)):
        wrong.append(f'{what} {shape} {flags}: code {d.returncode}')


def compiled(name, *command):
    d = subprocess.run(['gcc', '-std=gnu11', '-O1', '-w', *map(str, command)], text=True, capture_output=True)
    if d.returncode:
        sys.exit(f'{name}: {d.stderr[-3000:]}')


def threads(name, red):
    text = (SOUND / 'jobs_test.c').read_text()
    if red:
        assert '__ATOMIC_SEQ_CST' in text
        (SOUND / 'jobs_test.c').write_text(text.replace('__ATOMIC_SEQ_CST', '__ATOMIC_RELAXED'))
    compiled(name, '-g', '-fsanitize=thread', '-o', WORK / 'threads', SOUND / 'jobs_test.c', '-lm', '-lpthread')
    (SOUND / 'jobs_test.c').write_text(text)
    for _ in range(40):
        d = subprocess.run([WORK / 'threads'], text=True, errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1500)
        if 'unexpected memory mapping' not in d.stdout:
            break
    races = d.stdout.count('WARNING: ThreadSanitizer')
    print(f'threads, {name}: code {d.returncode}, {races} races', d.stdout[-250:].strip(), sep='\n', flush=True)
    if (races != 0) != red or (not red and d.returncode):
        wrong.append(f'threads, {name}')


def pairs(name, red, file=None, old=None, new=None, only=None, flags=()):
    text = file and (SOUND / file).read_text()
    if file:
        assert text.count(old) == 1, old
        (SOUND / file).write_text(text.replace(old, new))
    test = (SOUND / 'jobs_test.c').read_text()
    (SOUND / 'pairs.c').write_text((HERE / 'pairs.c').read_text().replace('TESTHEAD', test[:test.index('static void work(')]))
    compiled(name, *flags, *CROWDS, '-fsanitize=thread', '--param', 'tsan-instrument-func-entry-exit=0', '-c', '-o', WORK / 'pairs.o', SOUND / 'pairs.c')
    subprocess.run(['gcc', '-o', WORK / 'pairs', WORK / 'pairs.o', '-lm'], check=True)
    d = subprocess.run([WORK / 'pairs'], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=1500)
    print(f'pairs, {name}: code {d.returncode}', d.stdout if len(d.stdout) < 2500 else d.stdout[:1200] + '...\n' + d.stdout[-900:], sep='\n', flush=True)
    if only is not None and not (f'position {1 - only}: ' in d.stdout and [int(line.split()[-3]) > 0 for line in d.stdout.splitlines() if line.endswith('byte clashes')] == [only == 0, only == 1]):
        wrong.append(f'pairs, {name}: not only in position {only}')
    if d.returncode != int(red):
        wrong.append(f'pairs, {name}')
    if file:
        (SOUND / file).write_text(text)


def planted(text, function, old, new):
    found = list(re.finditer(rf'^[^\n;]*\b{function}\([^\n;]*\)\n\{{\n.*?^\}}\n', text, re.M | re.S))
    if len(found) != 1:
        sys.exit(f'{function}: {len(found)} functions of this name instead of one')
    body = found[0][0]
    if body.count(old) != 1:
        sys.exit(f'{function}: {body.count(old)} places instead of one: {old}')
    return text[:found[0].start()] + body.replace(old, new) + text[found[0].end():]


def repairs(name, bit, file=None, function=None, old=None, new=None, words=('short',), only=None):
    text = file and (SOUND / file).read_text()
    if file:
        (SOUND / file).write_text(planted(text, function, old, new))
    test = (SOUND / 'jobs_test.c').read_text()
    (SOUND / 'pairs.c').write_text((HERE / 'pairs.c').read_text().replace('TESTHEAD', test[:test.index('static void work(')]))
    shutil.copy(HERE / 'repairs.c', SOUND / 'repairs.c')
    compiled(name, '-D_GNU_SOURCE', *CROWDS, '-fsanitize=thread', '--param', 'tsan-instrument-func-entry-exit=0', '-c', '-o', WORK / 'repairs.o', SOUND / 'repairs.c')
    subprocess.run(['gcc', '-o', WORK / 'repairs', WORK / 'repairs.o', '-lm'], check=True)
    t = time.time()
    d = subprocess.run([WORK / 'repairs', *(words if file or bit is None else [])], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=5000)
    most = 1500 if file else 10000000
    print(f'repairs, {name}: code {d.returncode} ({time.time() - t:.0f} s)', d.stdout if len(d.stdout) < 2 * most else d.stdout[:most] + '...\n' + d.stdout[-1700:], sep='\n', flush=True)
    if (d.returncode & bit != bit) if file else d.returncode:
        wrong.append(f'repairs, {name}')
    if only and (only in plain or only not in d.stdout):
        wrong.append(f'repairs, {name}: {only} is not the difference')
    print(f'{name}: {only}', only in d.stdout, 'as written', only in plain, flush=True) if only else None
    if file:
        (SOUND / file).write_text(text)
    return d.stdout


def starts():
    if not STARTS:
        sys.exit('no early start in this source')
    for what, shape, flags in (('core 1 ignores go', 4, 'p'), ('core 1 ignores go', 4, 't'), ('no fence before go', 4, 'p'), ('go is not cleared at the early start', 4, 'p'), ('go is not cleared at the early start', 4, 't'), ('no fence after the marks are cleared', 4, 'p')):
        go(f'RED {what}', shape, True, flags, True)
    for shape, every in ((4, ('pg', 'tg', 'pMg', 'tMg', 'pcg', 'tc', 'pcM', 'pcu', 'pcuM')), (5, ('pg', 'pM', 'pc', 'pcM')), (55, ('pg', 'pM', 'pc')), (6, ('p', 'pM', 'pc'))):
        for flags in every:
            go('as written', shape, True, flags)
    go('as written', 4, False, 'pg')
    go('as written', 5, False, 'pg')


if sys.argv[3:] == ['starts']:
    starts()
    print('unexpected:', wrong or 'nothing')
    sys.exit(bool(wrong))
if sys.argv[3:] == ['flips']:
    repairs('single bits', None, words=('flips', '4000'))
    print('unexpected:', wrong or 'nothing')
    sys.exit(bool(wrong))
if sys.argv[3:] == ['repairs']:
    plain = repairs('as written', 0)
    repairs('a repair clears a voice of the next track', 3, 'voice.h', 'snd_part_heal', '__builtin_memset(p->voices, 0, p->count * sizeof *p->voices);', '__builtin_memset(p->voices, 0, (p->count + (p->count < 5u)) * sizeof *p->voices);')
    repairs('a repair clears the bus of the next track', 3, 'rig.h', 'snd_rig_heal_track', 'page->bus[t].left[i] = page->bus[t].right[i] = 0.0f;', 'page->bus[t].left[i] = page->bus[t].right[i] = page->bus[(t + 1u) % SND_TRACKS].left[i] = 0.0f;')
    repairs('a repair clears the benches of both cores', 3, 'rig.h', 'snd_rig_heal_track', '    if (t == SND_TRACK_DRUMS) snd_drums_heal(&r->drums);', '    __builtin_memset(r->bench, 0, sizeof r->bench);\n    if (t == SND_TRACK_DRUMS) snd_drums_heal(&r->drums);')
    repairs('the drums are never repaired', 4, 'rig.h', 'snd_rig_heal_track', '    snd_page_t *page = snd_rig_front(r);\n', '    snd_page_t *page = snd_rig_front(r);\n    if (t == SND_TRACK_DRUMS) return;\n')
    repairs('the drive does not begin afresh', 16, 'drive.h', 'snd_drive_steps', 'd->lean[0] = d->lean[1] = d->tone[0] = d->tone[1] = d->low[0][0] = d->low[0][1] = d->low[1][0] = d->low[1][1] = 0.0f;', '', only='NOT HARMLESS: lead drive.low[0][0], not a number')
    print('unexpected:', wrong or 'nothing')
    sys.exit(bool(wrong))
pairs('as written', False)
pairs('one bench for both cores', True, 'rig.h', 'snd_bench_t *b = &r->bench[core];', 'snd_bench_t *b = &r->bench[0];')
pairs('one group buffer for both cores', True, 'drums.h', 'float *to = d->group[core][g];', 'float *to = d->group[0][g];')
pairs('the effects read page 1 always', True, 'rig.h', 'snd_rig_effects_of(r, &r->page[~r->front & 1u]); }', 'snd_rig_effects_of(r, &r->page[1]); }', only=1)
pairs('no block is closed', 4, flags=('-DUNCLOSED',))
if (SOUND / 'shapes.h').exists():
    pairs('a piece moves the gains of the volume effects', True, 'rig.h', '    float *mid = b->heap[split][0], *side = b->heap[split][1];\n', '    float *mid = b->heap[split][0], *side = b->heap[split][1];\n    for (uint32_t l = 0; l < SND_SHAPED; l++) snd_rig_shape_step(r, l, 700.0f, 3840.0f, 1.4f);\n')
if sys.argv[3:] == ['bytes']:
    print('unexpected:', wrong or 'nothing')
    sys.exit(bool(wrong))
threads('as written', False)
threads('marks without an order', True)
if len(sys.argv) > 3:
    LONG = ()
else:
    LONG = (4, 5, 55)
for shape in LONG:
    for flags in ('pg', 'tg', 'pm', 'pc', 'tc', 'pcm', 'pcu'):
        go('as written', shape, True, flags)
    go('as written', shape, False, 'pg')
for flags in ('p', 'pc', 'pm') if LONG else ():
    go('as written', 6, True, flags)
for what, flags in (('RED no fence after the claim', 'p'), ('RED no fence after the claim', 't'), ('RED no seal', 'pm'), ('RED core 0 takes it without waiting', 'p'), ('RED core 0 takes it without waiting', 't'), ('RED no fence before done', 'p'), ('RED no fence before done', 'pc')):
    go(what, 4, True, flags, True)
go('RED core 0 gives way at once as core 1', 4, False, 'pg', True)
go('RED core 0 does not look at owned', 4, False, 'pg', True)
go('RED no seal', 4, True, 'pg', None)
go('the fence after reading done left out', 4, True, 'pg', None)
print('unexpected:', wrong or 'nothing')
sys.exit(bool(wrong))
