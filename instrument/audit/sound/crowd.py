# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import re
import subprocess
import sys

import numpy as np

from nearer import HERE, KINDS, MORE, RATE, ROOT, SIZE, WINDOW

NOTES = (48, 60, 72, 84)


def build(work, given):
    commit, _, stays = given.partition(':')
    tree = work / given.replace(':', '-')
    subprocess.run(f'rm -rf {tree}; mkdir -p {tree}; git -C {ROOT} archive {commit} instrument/sound | tar -x --strip-components=2 -C {tree}', shell=True, check=True)
    places = [('rig.h', 'enum { ROOM = 570,', 'audit_all = 0;\n    enum { ROOM = 570,'), ('rig.h', '    for (uint32_t i = 0; i < 6; i++) {\n        uint32_t t = FIRST', '    audit_all = all;\n    for (uint32_t i = 0; i < 3; i++) if (r->part[FIRST[i]].halved) audit_all -= whole[FIRST[i]] - half[FIRST[i]];\n    if (!audit_rule) all = 0;\n    for (uint32_t i = 0; i < 6; i++) {\n        uint32_t t = FIRST'),
              ('voice.h', 'uint8_t halved = n == SND_BLOCK', 'uint8_t halved = p == audit_part ? (uint8_t)audit_rate : n == SND_BLOCK')]
    for name, old, new in places:
        text = (tree / name).read_text()
        assert text.count(old) == 1, (name, old, text.count(old))
        (tree / name).write_text(text.replace(old, new))
    if stays:
        text = (tree / 'rig.h').read_text()
        text, found = re.subn(r'STAYS = \d+', f'STAYS = {stays}', text)
        assert found == 1
        (tree / 'rig.h').write_text(text)
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-ffp-contract=off', *([] if 'excess;' in (tree / 'voice.h').read_text() else ['-DEXCESS(part)=0.0f']), '-I', tree, '-o', tree / 'crowd', HERE / 'crowd.c', '-lm'], check=True)
    return tree / 'crowd'


def lines(program, words, slow, add=0.0):
    done = subprocess.run([program, 'tone', *map(str, words), str(slow), str(add)], capture_output=True, check=True)
    x = np.frombuffer(done.stdout, np.float32).reshape(-1, 2).astype(float).sum(1)[:SIZE * slow]
    window = np.interp(np.arange(SIZE * slow) / slow, np.arange(SIZE), WINDOW)
    heard = np.abs(np.fft.rfft(x * window))[:SIZE // 2]
    halved, excess, name = done.stderr.decode().split(' ', 2)
    return heard / heard.max(), int(halved), name, float(excess)


def folds(program):
    styles = int(subprocess.run([program, 'styles'], capture_output=True, check=True).stdout)
    for what, top in (('of sounds which as they are go to half rate only by the rule, their movement taken out', None), ('with the cutoff 9 semitones over the limit, where a struck sound may still go', 5.9), ('15 over, where a held sound may stay when its filter opens', 11.9)):
        red, both, rows = 0, 0, []
        for kind in (1, 2, 3):
            for style in range(styles):
                for note in NOTES:
                    if top is None:
                        alone, asked = map(float, subprocess.run([program, 'real', str(kind), str(style), str(note)], capture_output=True, check=True).stdout.split())
                        if asked < alone + 0.05:
                            continue
                    ruled, halved, name, excess = lines(program, (kind, style, note, 1), 1)
                    if not halved:
                        continue
                    add = 0.0 if top is None else top - excess
                    if top is not None:
                        ruled, halved, name, excess = lines(program, (kind, style, note, 1), 1, add)
                        if not halved or excess < top - 1:
                            continue
                    full = lines(program, (kind, style, note, 0), 1, add)[0]
                    true = lines(program, (kind, style, note, 0), 8, add)[0]
                    true = np.max([np.roll(true, k) for k in range(-6, 7)], axis=0)
                    hertz = np.arange(len(true)) * RATE / SIZE
                    own = 440 * 2 ** ((note - 69) / 12) * RATE / 44100
                    away = np.abs(hertz / own - np.round(hertz / own)) * own >= 6
                    loud = []
                    for now in (full, ruled):
                        more = np.where(away & (hertz > 25) & (hertz < 16000) & (now > 2 * true), now, 0)
                        loud.append((20 * np.log10(more.max() + 1e-12), hertz[more.argmax()]))
                    over = loud[1][0] - max(-60, loud[0][0] + MORE)
                    red += over > 0
                    both += min(x[0] for x in loud) > -60
                    rows.append((over, f'{name} {KINDS[kind]} note {note}: {loud[1][0]:.1f} dB at {loud[1][1]:.0f} Hz at half rate, {loud[0][0]:.1f} at full rate'))
        print(f'FOLDS {what}: {len(rows)} plays that the rule puts at half rate, {red} fold above -60 dB and {MORE} dB more than at full rate; {both} above -60 dB at both')
        for over, text in sorted(rows, reverse=True)[:12]:
            print(f'  {over:+5.1f} dB to the limit: {text}', flush=True)


def main(work, *commits):
    work = pathlib.Path(work)
    for given in commits:
        program = build(work, given)
        said = subprocess.run([program], capture_output=True, text=True, check=True).stdout.splitlines()
        tracks = [x for x in said if x.startswith('TRACK')]
        print(f'\n== {given}')
        for pattern in ('held', 'struck', 'mixed'):
            for side in ('under', 'over'):
                cases = [x for x in said if re.match(rf'CASE \d+ {pattern} {side}', x)]
                here = [x for x in tracks if re.match(rf'TRACK \d+ {pattern} {side}', x)]
                turns = [int(re.search(r'turns (\d+)', x)[1]) for x in here]
                extra = [t - int(re.search(r'plain (\d+)', x)[1]) for t, x in zip(turns, here)]
                steps = sum(int(re.search(r'over 3 dB (\d+)', x)[1]) for x in here)
                print(f'{pattern}, just {side} the room: {len(cases)} cases, {sum("none" in x for x in cases)} without such a count, {len(here)} tracks; changes of rate in eight bars at most {max(turns, default=0)}, more than without the rule at most {max(extra, default=0)}, in {sum(e > 0 for e in extra)} tracks; steps over 3 dB {steps}')
                for x in sorted((x for x in here if 'half 0%' not in x and int(re.search(r'turns (\d+)', x)[1]) != int(re.search(r'plain (\d+)', x)[1])), key=lambda x: -int(re.search(r'turns (\d+)', x)[1]))[:8]:
                    print('  ' + x[6:])
        for x in [x for x in said if x.startswith('CASE') and ' over ' in x and 'none' not in x][:6]:
            print('  ' + x)
        steps = sorted((x for x in said if x.startswith('STEP')), key=lambda x: -float(re.search(r': (-?[\d.]+) dB', x)[1]))
        print(f'steps over 3 dB: {len(steps)}')
        for x in steps[:12]:
            print('  ' + x)
        if given == commits[0]:
            folds(program)
    return 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
