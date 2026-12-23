# SPDX-License-Identifier: GPL-3.0-only
import concurrent.futures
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
WINDOW = sum(c * np.cos(2 * np.pi * k * np.arange(SIZE) / SIZE) for k, c in enumerate((0.35875, -0.48829, 0.14128, -0.01168)))


def build(work, commit):
    red, commit = commit.endswith('!'), commit.rstrip('!')
    if subprocess.run(['git', '-C', ROOT, 'cat-file', '-e', commit + '^{commit}'], capture_output=True).returncode:
        subprocess.run(['git', '-C', ROOT, 'fetch', '-q', '--depth', '1', 'origin', commit], check=True)
    folder = work / (commit[:12] + ('-red' if red else ''))
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run(f'git -C {ROOT} archive {commit} instrument/sound | tar -x --strip-components=2 -C {folder}', shell=True, check=True)
    if red:
        path = folder / 'voice.h'
        text = path.read_text()
        assert 'gain * before' in text
        path.write_text(text.replace('gain * before', '0.0f * gain * before'))
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-ffp-contract=off', *(['-DRED'] if red else []), '-I', folder, '-o', folder / 'play', HERE / 'play.c', '-lm'], check=True)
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


def lines(program, words):
    return np.abs(np.fft.rfft(played(program, words).sum(1)[:SIZE] * WINDOW))


def folded(words, programs):
    first, said = lines(programs[0], words), []
    fundamental = 440 * 2 ** ((words[3] - 69) / 12) * RATE / 44100
    for program in programs[1:]:
        now = lines(program, words)
        top, found = max(now.max(), 1e-9), []
        peaks = np.flatnonzero((now[1:-1] > now[:-2]) & (now[1:-1] >= now[2:]) & (now[1:-1] > top * 1e-3)) + 1
        for bin_ in peaks:
            hertz = bin_ * RATE / SIZE
            was = first[max(bin_ - 6, 0):bin_ + 7].max() / first.max()
            own = abs(hertz / fundamental - round(hertz / fundamental)) * fundamental < 3
            if hertz > 25 and now[bin_] / top > 2 * was:
                found.append((20 * np.log10(now[bin_] / top), hertz, 20 * np.log10(was + 1e-12), own))
        said.append(sorted(found, reverse=True))
    return words, said


def main(work, commits):
    work = pathlib.Path(work)
    programs = [build(work, commit) for commit in commits]
    jobs = [(f'{STYLES[k]} {name}', ('drum', k, d, HITS, 0), 2048) for k in range(6) for d, name in enumerate(DRUMS)]
    jobs += [(f'{STYLES[s]} {KINDS[k]} note {note}', ('sound', k, s, note, HITS), 1024) for k in range(4) for s in range(6) for note in ((28, 36, 48) if k == 0 else (55, 67, 79))]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        control = list(pool.map(lambda j: compare(*j, [programs[0], programs[0]]), jobs[:2]))
        print('the same against itself:', max(s[0][1] for _, s in control))
        for title, chosen in (('drums', jobs[:72]), ('sounds', jobs[72:])):
            results = list(pool.map(lambda j: compare(*j, programs), chosen))
            for i, commit in enumerate(commits[1:]):
                bad = [(name, said[i]) for name, said in results if said[i][0]]
                print(f'\n{title}, {commit[:7] + commit[40:]} against {commits[0][:7]}: {len(bad)} of {len(results)} over')
                for name, (over, _, _) in bad:
                    print(f'  {name}: ' + ', '.join(over))
        cases = [('tone', k, s, note, shape, resonance, cut) for k in (2, 3) for s in range(6) for note in (84, 90, 96, 102, 108) for shape in (8192, 16383) for resonance in (0, 12000, 16383) for cut in (0, 90, 104, 110, 118, 134)]
        results = list(pool.map(lambda c: folded(c, programs), cases))
        for i, commit in enumerate(commits[1:]):
            bad = [(words, said[i]) for words, said in results if said[i]]
            strange = [(words, [f for f in found if not f[3]]) for words, found in bad]
            strange = sorted(((w, f) for w, f in strange if f), key=lambda x: -x[1][0][0])
            print(f'\ntones that {commits[0][:7]} lacks, above -60 dB, {commit[:7] + commit[40:]}: {len(bad)} of {len(results)} plays, {len(strange)} with tones that are no overtone')
            for (_, k, s, note, shape, resonance, cut), found in strange[:60]:
                print(f'  {STYLES[s]} {KINDS[k]} note {note} shape {shape} resonance {resonance} cutoff {cut}: ' + ', '.join(f'{hertz:.0f} Hz {db:.1f} dB (before {was:.1f})' for db, hertz, was, _ in found[:4]))
            for kind in (2, 3):
                for resonance in (0, 12000, 16383):
                    worst = max((f[0][0] for w, f in strange if w[1] == kind and w[5] == resonance), default=None)
                    print(f'    {KINDS[kind]}, resonance {resonance}: ' + ('none' if worst is None else f'worst {worst:.1f} dB'))
    print('done')


main(sys.argv[1], sys.argv[2:])
