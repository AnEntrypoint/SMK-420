import itertools
import sys

import numpy as np

import gate
import more
from bench import BASS, DRUM, RATE, Groove, apart, even, measured, print_of, render
from gate import cut, level, loudest

DRUM_NAMES = [n[4:] for n in DRUM if n != 'SND_DRUMS']
QUIET = {'CLOSED_HAT', 'OPEN_HAT', 'SHAKER', 'RIDE'}


NOISY = 0.15


def dressed(name, kit, bpm=120):
    g = Groove('kit-' + name.replace(' ', '-'), bpm)
    for drum, fields in kit['drums'].items():
        g.body(drum, fields)
    return g


def struck(name, kit, drum, velocities=(100,), gap=2):
    g = dressed(name, kit)
    for i, v in enumerate(velocities):
        g.tap(drum, i * gap + 0.5, v)
    return render(g, len(velocities) * gap + 1, drum, tail=1)


def noisy(head):
    spectrum = np.abs(np.fft.rfft(head * np.hanning(len(head)))) ** 2 + 1e-15
    at = np.fft.rfftfreq(len(head), 1 / RATE)
    middle = spectrum[(at > 700) & (at < 5000)]
    return float(np.exp(np.log(middle).mean()) / middle.mean())


def bursts(sound):
    mono = np.asarray(sound, float)
    mono = mono.mean(axis=int(np.argmin(mono.shape))) if mono.ndim > 1 else mono
    n = int(0.08 * RATE)
    head = mono[:n]
    if noisy(head) < NOISY:
        return 0
    spectrum = np.fft.rfft(head)
    spectrum[np.fft.rfftfreq(len(head), 1 / RATE) < 500] = 0
    window = np.hanning(int(0.004 * RATE))
    curve = 10 * np.log10(np.convolve(np.fft.irfft(spectrum, len(head)) ** 2, window / window.sum(), 'same') + 1e-12)
    curve = curve[::max(1, RATE // 2000)]
    count, top, bottom, rising, limit = 0, -120.0, -120.0, True, curve.max() - 15
    for v in curve:
        if rising:
            top = max(top, v)
            if v < top - 5:
                count, rising, bottom = count + (top > limit), False, v
        else:
            bottom = min(bottom, v)
            if v > bottom + 5:
                rising, top = True, v
    return count + (rising and top > limit)


SILENT = 1e-5


def judged(name, kit):
    wrong, found, prints = [], {}, {}
    missing = set(DRUM_NAMES) - set(kit['drums'])
    if missing:
        wrong.append('missing ' + ', '.join(sorted(missing)))
    for drum in kit['drums']:
        if kit.get('names', {}).get(drum) == 'Empty':
            peak = float(np.max(np.abs(struck(name, kit, drum, (40, 80, 120, 100)))))
            if peak > SILENT:
                wrong.append(f'{drum} is named Empty and makes sound: peak {peak:.2g}')
            found[drum] = {'peak': peak}
            continue
        hits = struck(name, kit, drum, (40, 80, 120, 100, 100, 100))
        parts = [cut(hits, i * 2 + 0.5, 1.9) for i in range(6)]
        prints[drum] = print_of(parts[3])
        found[drum] = {'level': round(loudest(parts[3], 0.05), 1), 'soft to hard': round(loudest(parts[2], 0.05) - loudest(parts[0], 0.05), 1),
                       'tone soft to hard': apart(print_of(even(parts[0])), print_of(even(parts[2]))), 'equal hits apart': apart(print_of(parts[3]), print_of(parts[4]))}
        found[drum]['bursts'] = min(bursts(parts[i]) for i in (2, 3, 4, 5))
        equal = [loudest(parts[i], 0.05) for i in (3, 4, 5)]
        found[drum]['equal hit level jump'] = round(max(equal) - min(equal), 1)
        if max(equal) - min(equal) > 3:
            wrong.append(f'{drum} equal hits jump {found[drum]["equal hit level jump"]:.1f} dB of level')
        if found[drum]['bursts'] >= 3:
            wrong.append(f'{drum} has {found[drum]["bursts"]} bursts and reads as a hand clap')
        if found[drum]['soft to hard'] < 6:
            wrong.append(f'{drum} hardly answers to strength')
        if found[drum]['equal hits apart'] < 0.3 and drum not in ('KICK', 'KICK_SHORT'):
            wrong.append(f'{drum} is the same at every hit')
    kick = found.get('KICK', {}).get('level', 0)
    for drum, f in found.items():
        if 'level' not in f:
            continue
        under = kick - f['level']
        if not (4 if drum in QUIET else -1) <= under <= 24:
            wrong.append(f'{drum} lies {under:.1f} dB under the kick')
    for a, b in itertools.combinations(prints, 2):
        if apart(prints[a], prints[b]) < 4:
            wrong.append(f'{a} and {b} are nearly one sound')
    return wrong, found, prints


def together(family, kits, sounds):
    wrong = []
    basses = {n: s for n, s in sounds.items() if s['kind'] == 'bass'}
    for (k, kit), (b, bass) in itertools.product(kits.items(), basses.items()):
        g = dressed(k, kit, kit.get('bpm', 120))
        g.voice(BASS, bass['patch'])
        low = bass.get('note', sum(bass['range']) // 2)
        for i in range(16):
            g.tap('KICK', i, 110)
            g.notes(BASS, [(i + 0.5, 0.4, low, 100)])
        both, drum, tone = render(g, 16), render(g, 16, 'KICK'), render(g, 16, 'bass')
        gap = loudest(drum) - loudest(tone)
        lost = level(both) - 10 * np.log10(10 ** (level(drum) / 10) + 10 ** (level(tone) / 10))
        if not -2 <= gap <= 6 or lost < -1.5:
            wrong.append(f'{family}: {k} with {b}: bass {gap:.1f} dB under the kick, {lost:.1f} dB lost together')
    return wrong


def main():
    asked, bad, all_prints = sys.argv[1:], 0, {}
    all_kits, all_sounds = more.every('kits'), more.every('sounds')
    for family in gate.FAMILIES:
        kits = {n: k for n, k in all_kits.items() if k['family'] == family}
        chosen = {n: k for n, k in kits.items() if not asked or n in asked or family in asked}
        for name, kit in kits.items():
            if name not in chosen:
                all_prints |= {(name, d): print_of(cut(struck(name, kit, d), 0.5, 1.9)) for d in kit['drums'] if kit.get('names', {}).get(d) != 'Empty'}
                continue
            wrong, found, prints = judged(name, kit)
            for (other, drum), p in all_prints.items():
                if drum in prints and apart(p, prints[drum]) < 1.5 and drum not in kit.get('shared', ()):
                    wrong.append(f'{drum} is a copy of the one in {other}')
            all_prints |= {(name, d): p for d, p in prints.items()}
            bad += bool(wrong)
            print(f"{family} {name}: {'; '.join(wrong) or 'ok'}")
            print('   ', found)
        for line in together(family, chosen, {n: s for n, s in all_sounds.items() if s['family'] == family}):
            bad += 1
            print(line)
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
