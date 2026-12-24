# SPDX-License-Identifier: GPL-3.0-only
import concurrent.futures
import os
import pathlib
import subprocess
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
RATE = 24e6 / 544
KINDS = ['bass', 'lead', 'stab', 'pad']
STYLES = ['techno', 'psytrance', 'dub', 'broken', 'percussive', 'psydub']
DRUMS = ['kick', 'rim', 'snare', 'clap', 'short kick', 'low perc', 'closed hat', 'high perc', 'shaker', 'tom', 'open hat', 'ride']
HITS = 64
EDGES = 1000 * 2 ** ((np.arange(-14, 14) - 0.5) / 3)
SIZE = 65536
MORE = 3
JOBS = int(os.environ.get('JOBS', 1))
WINDOW = sum(c * np.cos(2 * np.pi * k * np.arange(SIZE) / SIZE) for k, c in enumerate((0.35875, -0.48829, 0.14128, -0.01168)))

WORST = [(2, 1, 81, 8192, 11468, 11500), (2, 1, 84, 8192, 11468, 11500), (2, 1, 81, 16383, 11468, 10300), (2, 0, 81, 16383, 11468, 10300), (2, 3, 81, 16383, 11468, 10300),
         (2, 0, 84, 16383, 11468, 10300), (2, 1, 84, 16383, 11468, 10300), (2, 3, 84, 16383, 11468, 10300), (2, 2, 90, 16383, 11468, 10300), (2, 2, 90, 8192, 4914, 11900),
         (2, 1, 87, 8192, 4914, 11900), (2, 0, 87, 16383, 4914, 10700), (2, 1, 87, 16383, 4914, 10700), (2, 3, 87, 16383, 4914, 10700), (2, 3, 90, 16383, 11468, 10300),
         (2, 0, 90, 16383, 11468, 10300), (2, 1, 90, 16383, 11468, 10300), (2, 2, 87, 8192, 11468, 11500), (2, 2, 84, 16383, 11468, 10300), (2, 2, 81, 16383, 11468, 10300),
         (3, 1, 90, 8192, 11468, 10800), (3, 3, 90, 8192, 11468, 10800), (3, 3, 90, 16383, 11468, 9000), (3, 1, 75, 8192, 11468, 10800), (3, 0, 84, 8192, 11468, 10800)]


FULL = [('voice.h', 'uint8_t halved = n == SND_BLOCK &&', 'uint8_t halved = 0 && n == SND_BLOCK &&'), ('drums.h', 'int slow = push ==', 'int slow = 0 && push ==')]
UNSEEN = '''the reference is made of the same sources at full rate: it shares, and so cannot show, a fault in what both renderings run
  not judged at all: loudness and balance, timbre, envelopes and patches, whether a sound is the one that was wanted
  judged only by quality.c on its own scale: tuning, folding of the full rate itself, offset, clicks, repeating hiss, not-a-number
  not covered by the switch: delay, reverb, returns and their raising, which run at half rate in both'''


def put(folder, places):
    for name, old, new in places:
        text = (folder / name).read_text()
        assert text.count(old) == 1, (name, old, text.count(old))
        (folder / name).write_text(text.replace(old, new))


def build(work, commit, faults=(), label=''):
    red, full, commit = commit.endswith('!'), commit.endswith('='), commit.rstrip('!=')
    here = commit == 'here'
    if not here and subprocess.run(['git', '-C', ROOT, 'cat-file', '-e', commit + '^{commit}'], capture_output=True).returncode:
        subprocess.run(['git', '-C', ROOT, 'fetch', '-q', '--depth', '1', 'origin', commit], check=True)
    folder = work / (commit[:12] + label + ('-red' if red else '-full' if full else ''))
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run(f'cp {ROOT}/instrument/sound/*.h {folder}' if here else f'git -C {ROOT} archive {commit} instrument/sound | tar -x --strip-components=2 -C {folder}', shell=True, check=True)
    put(folder, [*faults, *(FULL if full else [])])
    if red:
        path = folder / 'voice.h'
        text = path.read_text()
        assert 'gain * before' in text
        path.write_text(text.replace('gain * before', '0.0f * gain * before'))
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-ffp-contract=off', *(['-DRED'] if red else []), *(['-DSTRAY'] if 'strays' in (folder / 'drums.h').read_text() else []), *(['-DHALF'] if 'halved' in (folder / 'voice.h').read_text() else []), '-I', folder, '-o', folder / 'play', HERE / 'play.c', '-lm'], check=True)
    return folder / 'play'


def played(program, words):
    return np.frombuffer(subprocess.run([program, *map(str, words)], capture_output=True, check=True).stdout, np.float32).reshape(-1, 2).astype(float)


def hits(program, words, blocks):
    power = (np.abs(np.fft.rfft(played(program, words).reshape(HITS, blocks * 32, 2), axis=1)) ** 2).sum(2)
    hertz = np.fft.rfftfreq(blocks * 32, 1 / RATE)
    bands = np.array([power[:, (hertz >= low) & (hertz < high)].sum(1) for low, high in zip(EDGES, EDGES[1:])])
    return bands, power[:, hertz > 20].sum(1)


def apart(before, after):
    change = 10 * np.log10((after.mean(-1) + 1e-30) / (before.mean(-1) + 1e-30))
    doubt = 4.343 * np.sqrt((before.std(-1) / before.mean(-1).clip(1e-30)) ** 2 + (after.std(-1) / after.mean(-1).clip(1e-30)) ** 2) / np.sqrt(HITS - 1)
    return change, doubt


def compare(name, words, blocks, programs):
    (first, first_all), said = hits(programs[0], words, blocks), []
    for program in programs[1:]:
        bands, whole = hits(program, words, blocks)
        change, doubt = apart(first, bands)
        near = first.mean(1) > first.mean(1).max() * 1e-2
        level, level_doubt = apart(first_all, whole)
        over = [f'{np.sqrt(low * high):.0f} Hz {c:+.2f} (+-{2 * d:.2f})' for low, high, c, d, n in zip(EDGES, EDGES[1:], change, doubt, near) if n and abs(c) > 1]
        if abs(level) > 0.3:
            over.append(f'LEVEL {level:+.2f} (+-{2 * level_doubt:.2f})')
        said.append((over, np.abs(change[near]).max(), level))
    return name, said


def lines(program, words, slow=1):
    size = SIZE * slow
    window = np.interp(np.arange(size) / slow, np.arange(SIZE), WINDOW)
    heard = np.abs(np.fft.rfft(played(program, words).sum(1)[:size] * window))[:SIZE // 2]
    return heard / heard.max()


def folded(case, programs, half, usual=0):
    kind, style, note, shape, resonance = case
    halves = 'halved' in (half.parent / 'voice.h').read_text()
    cut = int(subprocess.run([half, 'edge', *map(str, case)], capture_output=True, check=True).stdout) if halves else 0
    cut = cut or usual
    if not cut:
        return case, cut, []
    true = lines(programs[0], ('tone', *case, cut, 1), 8)
    true = np.max([np.roll(true, k) for k in range(-6, 7)], axis=0)
    hertz = np.arange(len(true)) * RATE / SIZE
    fundamental = 440 * 2 ** ((note - 69) / 12) * RATE / 44100
    own = np.abs(hertz / fundamental - np.round(hertz / fundamental)) * fundamental < 6
    said = []
    for program in programs:
        now = lines(program, ('tone', *case, cut, 0))
        more = np.where(~own & (hertz > 25) & (hertz < 16000) & (now > 2 * true), now, 0)
        said.append((20 * np.log10(more.max() + 1e-12), hertz[more.argmax()], 10 * np.log10((more ** 2).sum() / (now ** 2).sum() + 1e-12)))
    return case, cut, said


def alike(kit, drum, program):
    x = played(program, ('drum', kit, drum, HITS, 100)).sum(1).reshape(HITS, -1)[:, :8192]
    x = x / (np.sqrt((x ** 2).sum(1, keepdims=True)) + 1e-12)
    near = (x[1:] * x[:-1]).sum(1)
    turned = np.fft.rfft(x, 16384, axis=1)
    far = np.abs(np.fft.irfft(turned[1:] * turned[:-1].conj(), axis=1)).max(1)
    return near.mean(), near.max(), int((near > 0.99).sum()), far.mean(), far.max()


def main(work, commits, tones=False):
    work = pathlib.Path(work)
    programs = [build(work, commit) for commit in commits]
    names = [commit[:7] + commit[40:] for commit in commits]
    if commits[0].endswith('='):
        print(UNSEEN)
    drums = [(k, d, f'{STYLES[k]} {name}') for k in range(6) for d, name in enumerate(DRUMS)]
    groups = [(f'drums at velocity {v}', [(name, ('drum', k, d, HITS, v), 2048) for k, d, name in drums]) for v in (30, 70, 100, 127)]
    groups.append(('drums within half a second after another kit', [(name, ('fresh', k, d, HITS, 100), 2048) for k, d, name in drums]))
    groups.append(('sounds', [(f'{STYLES[s]} {KINDS[k]} note {note}', ('sound', k, s, note, HITS), 1024) for k in range(4) for s in range(6) for note in ((28, 36, 48) if k == 0 else (55, 67, 79))]))
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        for title, chosen in [] if tones else groups:
            results = list(pool.map(lambda j: compare(*j, programs), chosen))
            for i, commit in enumerate(names[1:]):
                bad = [(name, said[i]) for name, said in results if said[i][0]]
                print(f'\n{title}, {commit} against {names[0]}: {len(bad)} of {len(results)} over')
                for name, (over, _, _) in bad if not commit.endswith('!') else bad[:3]:
                    print(f'  {name}: ' + ', '.join(over))
        print('' if tones else '\nneighbouring hits, likeness in place mean and most, pairs over 0.99, likeness anywhere mean and most')
        for kit, drum, name in [] if tones else drums:
            if DRUMS[drum] in ('snare', 'clap', 'closed hat', 'open hat', 'shaker', 'ride'):
                said = [alike(kit, drum, program) for program in programs if not str(program).endswith('-red/play')]
                worse = any(s[1] > said[0][1] + 0.2 or s[4] > said[0][4] + 0.2 for s in said[1:])
                print(f'  {"MORE ALIKE" if worse else "          "} {name:22}' + ' | '.join(f'{n} {s[0]:.2f} {s[1]:.2f} {s[2]:2} {s[3]:.2f} {s[4]:.2f}' for n, s in zip(names, said)))
        cases = [(k, s, note, shape, int(16383 * r)) for k in (2, 3) for s in range(6) for note in range(60, 91, 3) for shape in (8192, 16383) for r in (0.3, 0.7)]
        results = [x for x in pool.map(lambda c: folded(c, programs, programs[1]), cases) if x[2]]
        print(f'\nfolded tones over the same patch at eight times the rate, cutoff at the top of half rate in {names[1]}: {len(results)} of {len(cases)} plays stay at half rate')
        for i, name in enumerate(names):
            loud = [said[i][0] for _, _, said in results]
            print(f'  {name}: over -60 dB in {sum(x > -60 for x in loud)}, worst {max(loud):.1f} dB, all together at most {max(said[i][2] for _, _, said in results):.1f} dB; {MORE} dB over {names[0]} and over -60 dB in {sum(said[i][0] > max(-60, said[0][0] + MORE) for _, _, said in results)}')
        shared = [said[0] for _, _, said in results if said[0][0] > -60 and said[1][0] > -60]
        print(f'  over -60 dB in {names[0]} and {names[1]} alike, so no fault of {names[1]} alone but a fault all the same: {len(shared)} plays, worst {max((x[0] for x in shared), default=-200):.1f} dB')
        def over(said):
            return said[1][0] - max(-60, said[0][0] + MORE)

        red = sorted((x for x in results if over(x[2]) > 0), key=lambda x: -over(x[2]))
        print(f'\n{names[1]}: {len(red)} plays over the limit, by how much' + (', the first 60' if len(red) > 60 else ''))
        for (k, s, note, shape, resonance), cut, said in red[:60]:
            print(f'  {over(said):4.1f} dB over: {STYLES[s]} {KINDS[k]} note {note} shape {shape} resonance {resonance / 16383:.1f} cutoff {cut / 100}: ' + ' | '.join(f'{n} {x[1]:.0f} Hz {x[0]:.1f} dB' for n, x in zip(names, said)))
        print('\nthe loudest folded tones')
        for (k, s, note, shape, resonance), cut, said in [x for kind, most in ((2, 12), (3, 12)) for x in sorted((x for x in results if x[0][0] == kind), key=lambda x: -x[2][1][0])[:most]]:
            print(f'  {STYLES[s]} {KINDS[k]} note {note} shape {shape} resonance {resonance / 16383:.1f} cutoff {cut / 100}: ' + ' | '.join(f'{n} {x[1]:.0f} Hz {x[0]:.1f} dB, all {x[2]:.1f}' for n, x in zip(names, said)))
        for k in (2, 3):
            for s in range(6):
                these = [said for (kind, style, *_), _, said in results if (kind, style) == (k, s)]
                if these:
                    print(f'    {STYLES[s]} {KINDS[k]}: worst ' + ', '.join(f'{n} {max(t[i][0] for t in these):.1f}' for i, n in enumerate(names)))
    print('done')


def short(work, before, after):
    programs = [build(pathlib.Path(work), commit) for commit in (before, after)]
    bad = shared = 0
    if before.endswith('='):
        print(UNSEEN)
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        for (k, s, note, shape, resonance), cut, (old, new) in pool.map(lambda c: folded(c[:5], programs, programs[1], c[5]), WORST):
            wrong = new[0] > max(-60, old[0] + MORE)
            bad += wrong
            shared += new[0] > -60 and old[0] > -60
            print(f'{"FAIL" if wrong else "ok  "} {STYLES[s]} {KINDS[k]} note {note} shape {shape} resonance {resonance / 16383:.1f} cutoff {cut / 100}: {new[1]:.0f} Hz {new[0]:.1f} dB, before {old[1]:.0f} Hz {old[0]:.1f} dB', flush=True)
    print(f'{bad} of {len(WORST)} fold above -60 dB and {MORE} dB more than {before[:7]}{before[40:]}; {shared} fold above -60 dB in both')
    return int(bad > 0)


if __name__ == '__main__':
    if sys.argv[1] == 'short':
        sys.exit(short(*sys.argv[2:5]))
    elif sys.argv[1] == 'tones':
        main(sys.argv[2], sys.argv[3:], True)
    else:
        main(sys.argv[1], sys.argv[2:])
