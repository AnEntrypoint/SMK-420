# SPDX-License-Identifier: GPL-3.0-only
import concurrent.futures
import pathlib
import subprocess
import sys

from nearer import DRUMS, HERE, HITS, JOBS, KINDS, ROOT, STYLES, UNSEEN, build, compare

FAULTS = [
    ('all notes 20 cents sharp', 'fast.h', 'return 440.0f * snd_pow2', 'return 445.1f * snd_pow2', 'tuned'),
    ('corners of the waves not rounded', 'voice.h', 'drop * snd_corner(here, step, over) : snd_corner', '0.0f : snd_corner', 'folded'),
    ('a stolen voice stops at once', 'voice.h', '        v->rest[0] += v->last[0];', '', 'clicks'),
    ('hiss without its strays', 'drums.h', '            if (strays) {', '            if (0) {', 'hiss'),
    ('parts 3 dB louder', 'voice.h', '        io[i] = kept;', '        io[i] = 1.41f * kept;', None),
    ('envelopes held at half', 'voice.h', 'rate[SND_RATE_DECAY], patch->sustain,', 'rate[SND_RATE_DECAY], 0.5f * patch->sustain,', None),
]
PLAYS = [(f'{STYLES[s]} {KINDS[k]}', ('sound', k, s, 36 if k == 0 else 67, HITS), 1024) for k in range(4) for s in range(6)] + [(name, ('drum', 0, d, HITS, 100), 2048) for d, name in enumerate(DRUMS)]


def over(pool, before, after):
    return {name for name, said in pool.map(lambda play: compare(*play, [before, after]), PLAYS) if said[0][0]}


def judged(work, commit, fault):
    name, file, old, new, test = fault
    if not test:
        return None
    tree = work / 'judged'
    subprocess.run(f'rm -rf {tree}; mkdir -p {tree}/instrument/audit; git -C {ROOT} archive {commit} instrument/sound instrument/controls instrument/screen firmware/src | tar -x -C {tree}; cp -r {HERE} {tree}/instrument/audit/sound', shell=True, check=True)
    said = []
    for broken in (False, True):
        if broken:
            path = tree / 'instrument/sound' / file
            path.write_text(path.read_text().replace(old, new))
        subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-ffp-contract=off', '-I', tree / 'firmware/src', '-I', tree / 'instrument/controls', '-o', tree / 'quality', tree / 'instrument/audit/sound/quality.c', '-lm', '-pthread'], check=True)
        lines = [x for x in subprocess.run([tree / 'quality', test], capture_output=True, text=True).stdout.splitlines() if x.startswith(('  ok', '  FAIL'))]
        said.append({i for i, x in enumerate(lines) if x.startswith('  FAIL')})
    return bool(said[1] - said[0])


def main(work, commit):
    work, wrong = pathlib.Path(work), 0
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        full = build(work, commit + '=')
        usual = over(pool, full, build(work, commit))
        print(f'{len(usual)} of {len(PLAYS)} plays differ from full rate without a planted fault: ' + ', '.join(sorted(usual)))
        for i, fault in enumerate(FAULTS):
            place = [fault[1:4]]
            here, there = build(work, commit, place, f'-{i}'), build(work, commit + '=', place, f'-{i}')
            one, both, own = over(pool, full, here) - usual, over(pool, there, here) - usual, judged(work, commit, fault)
            word = 'nobody' if own is None else f'quality.c {fault[4]}' if own else f'NOT EVEN quality.c {fault[4]}'
            wrong += own is False
            print(f'{fault[0]}: in one rendering {len(one)} more plays differ, in both {len(both)}{"" if one else ", so this comparison never sees it"}; seen by {word}', flush=True)
    print(UNSEEN)
    return int(wrong > 0)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:3]))
