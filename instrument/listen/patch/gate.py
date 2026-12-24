import collections
import importlib
import os
import pathlib
import sys

import numpy as np
from scipy import signal

here = pathlib.Path(__file__).resolve().parent
FOLDER = pathlib.Path(os.environ.get('PATCHES', here / 'families'))
sys.path[:0] = [str(here), str(FOLDER), str(here.parent)]
import check
from bench import KNOB, MIDDLE, PART, RATE, TOP, Groove, apart, even, measured, print_of, render

FAMILIES = ('psy', 'psydub', 'roots', 'deep')
KINDS = ('bass', 'lead', 'stab', 'pad')
DIALS = ('filter', 'resonance', 'shape', 'length', 'width', 'motion', 'rate_of_motion', 'envelope', 'bite', 'sub_noise')
AIR = {'bass': -30, 'lead': -12, 'stab': -14, 'pad': -14}
HOLD = {'bass': 0.4, 'lead': 0.5, 'stab': 0.4, 'pad': 3.0}
LEVEL = -20.0
READY = 2
HIGH_PASS_FROM = 0.72


def level(sound):
    return float(10 * np.log10((sound ** 2).mean() + 1e-12))


def loudest(sound, seconds=0.2):
    step = round(seconds * RATE)
    return float(max(level(sound[i:i + step]) for i in range(0, max(1, len(sound) - step), step // 2)))


def groove(name, sound, bpm=120):
    g = Groove('gate-' + name.replace(' ', '-'), bpm)
    g.voice(PART[sound['kind']], sound['patch'])
    if 'moves' in sound:
        g.moves(PART[sound['kind']], sound['moves'])
    return g


def notes(name, sound, played, beats, **dials):
    g = groove(name, sound)
    if dials:
        g.set(PART[sound['kind']], **dials)
    for beat, length, note, velocity in played:
        g.notes(PART[sound['kind']], [(READY + beat, length, note, velocity)])
    return render(g, READY + beats, sound['kind'], tail=2)[READY * RATE // 2:]


def cut(sound, beat, beats, bpm=120):
    return sound[round(beat * 60 / bpm * RATE):round((beat + beats) * 60 / bpm * RATE)]


def differ(a, b):
    sides = [np.repeat(x[:, :1] - x[:, 1:], 2, axis=1) / 2 for x in (a, b)]
    wide = max(level(s) - level(x) for s, x in zip(sides, (a, b))) > -25
    return max(apart(print_of(even(a)), print_of(even(b))), apart(print_of(sides[0]), print_of(sides[1])) if wide else 0, abs((level(sides[0]) - level(a)) - (level(sides[1]) - level(b))) / 3 if wide else 0)


def turning(sound):
    f, _, z = signal.stft(sound.mean(1), RATE, nperseg=2048, noverlap=2048 - 480)
    edges = 80 * 2 ** (np.arange(21) / 3)
    power = np.array([(np.abs(z[(f >= a) & (f < b)]) ** 2).sum(0) for a, b in zip(edges, edges[1:])]) + 1e-12
    lines = np.maximum(10 * np.log10(power), 10 * np.log10(power.sum(0).max()) - 40)
    lines = signal.detrend(lines, axis=1) * np.hanning(lines.shape[1])
    return np.abs(np.fft.rfft(lines, 400, axis=1))[:, 2:80] / lines.shape[1] * 4


def held_reach(name, sound, dial):
    track, middle, g = PART[sound['kind']], sound.get('note', sum(sound['range']) // 2), groove(name, sound)
    for i, place in enumerate((0.1, 0.1, 0.9, 0.9)):
        g.set(track, READY + i * 8 - 0.5, **{dial: TOP * place})
        g.notes(track, [(READY + i * 8, 6, middle, 100)])
    heard = render(g, READY + 32, sound['kind'], tail=1)[READY * RATE // 2:]
    a, b, c, d = (turning(cut(heard, i * 8 + 1, 5)) for i in range(4))
    size = lambda x: float(np.sqrt((x ** 2).sum(1)).max())
    return round(size((c + d - a - b) / 2), 2), round(max(size(a - b), size(c - d)), 2)


def chance_reach(name, sound, dial):
    middle, hold = sound.get('note', sum(sound['range']) // 2), sound.get('hold', HOLD[sound['kind']])
    found = []
    for place in (0.02, 0.98):
        heard = notes(name, sound, [(i, min(0.8, 2 * hold), middle, 100) for i in range(12)], 12, **{dial: TOP * place})
        prints = [print_of(cut(heard, i, 1)) for i in range(1, 12)]
        found.append(float(np.mean([apart(a, b) for a, b in zip(prints, prints[1:])])))
    return round(abs(found[1] - found[0]), 2)


def eighths(sound):
    f, power = signal.welch(sound.mean(1), RATE, nperseg=16384)
    edges = 40 * 2 ** (np.arange(0, 70) / 8)
    return edges, 10 * np.log10(np.array([power[(f >= a) & (f < b)].mean() if ((f >= a) & (f < b)).any() else 0 for a, b in zip(edges, edges[1:])]) + 1e-16)


def judged(name, sound):
    kind, wrong, found = sound['kind'], [], {}
    low, high = sound['range']
    middle, hold = sound.get('note', (low + high) // 2), sound.get('hold', HOLD[sound['kind']])
    gap = max(2.0, 2 * hold + 1)

    three = notes(name, sound, [(i * gap, 2 * hold, middle, v) for i, v in enumerate((40, 80, 120))], 3 * gap)
    soft, _, hard = (cut(three, i * gap, gap) for i in range(3))
    found['tone soft to hard'] = apart(print_of(even(soft)), print_of(even(hard)))
    found['level soft to hard'] = round(loudest(hard) - loudest(soft), 1)
    if found['tone soft to hard'] < 1.5:
        wrong.append('soft playing has the same colour as hard')
    if not (2.5 if found['tone soft to hard'] >= 2.5 else 4) <= found['level soft to hard'] <= 20:
        wrong.append('strength changes the level by %.1f dB' % found['level soft to hard'])

    eight = notes(name, sound, [(i, 0.5, middle, 96) for i in range(8)], 8)
    prints = [print_of(cut(eight, i, 1)) for i in range(2, 8)]
    found['equal notes apart'] = round(float(np.mean([apart(a, b) for a, b in zip(prints, prints[1:])])), 2)
    if not sound.get('same') and found['equal notes apart'] < 0.3:
        wrong.append('equal notes are equal sounds')

    places = list(range(low, high + 1, 3))
    ladder = notes(name, sound, [(i * gap, 2 * hold, n, 96) for i, n in enumerate(places)], len(places) * gap)
    heard = [cut(ladder, i * gap, gap) for i in range(len(places))]
    deep_down = kind == 'bass' or low < 50
    levels = [loudest(h) if deep_down else loudest(signal.sosfilt(signal.butter(1, 200, 'high', fs=RATE, output='sos'), h, axis=0)) for h in heard]
    found['level over the range'] = [round(v - np.median(levels), 1) for v in levels]
    if max(levels) - min(levels) > sound.get('even', 6 if deep_down else 4):
        wrong.append('loudness over the range moves by %.1f dB' % (max(levels) - min(levels)))

    whole = measured(np.concatenate(heard))
    found['level'], found['bands'], found['peak'] = whole['momentary'], whole['bands'], whole['peak']
    if whole['bands'][5] > AIR[kind] and not sound.get('bright'):
        wrong.append('too much above 6 kHz: %.1f dB' % whole['bands'][5])
    if whole['bands'][4] > max(whole['bands'][:4]) and not sound.get('bright'):
        wrong.append('2 to 6 kHz is the loudest band')
    joined = np.concatenate(heard)
    sos = signal.butter(12, 110, 'low', fs=RATE, output='sos')
    deep, side = signal.sosfilt(sos, joined.mean(1)), signal.sosfilt(sos, (joined[:, 0] - joined[:, 1]) / 2)
    found['side below 120 Hz'] = round(float(level(side) - level(deep)), 1)
    if found['side below 120 Hz'] > -20 and level(deep) > level(joined) - 25:
        wrong.append('low end is not mono')
    edges, spectrum = eighths(heard[len(heard) // 2])
    top = int(spectrum.argmax())
    around = np.concatenate([spectrum[max(0, top - 9):max(0, top - 1)], spectrum[top + 2:top + 10]])
    found['sticks out'] = round(float(spectrum[top] - around.max(initial=-160)), 1)
    if found['sticks out'] > 12 and not sound.get('rings'):
        wrong.append('one tone at %d Hz sticks out' % edges[top])

    starts = [i * gap + e for i in range(len(places)) for e in (0, 2 * hold)]
    bad = check.clicks(ladder, [s * 0.5 for s in starts], rate=RATE)
    if bad:
        wrong.append('clicks at %s' % bad[:4])
    if level(ladder[-RATE // 4:]) > -65 and not sound.get('long'):
        wrong.append('does not end')

    for dial in sound.get('dials', DIALS):
        g = groove(name, sound)
        track = PART[kind]
        beats = 16
        for i in range(beats):
            g.notes(track, [(READY + i, 0.75 if kind != 'pad' else 0.95, middle, 96)])
        for i in range(beats * 8):
            g.set(track, READY + i / 8, **{dial: TOP * i / (beats * 8 - 1)})
        swept = render(g, READY + beats, kind, tail=1)[READY * RATE // 2:]
        steps = [loudest(cut(swept, i, 1), 0.1) for i in range(int(beats * HIGH_PASS_FROM) if dial == 'filter' else beats)]
        most = max(abs(b - a) for a, b in zip(steps, steps[1:]))
        reach = round(float(differ(cut(swept, 1, 1), cut(swept, 14 if dial != 'filter' else 10, 1))), 1)
        found['dial ' + dial] = [round(float(most), 1), round(float(max(steps) - min(steps)), 1), reach]
        jump, cover = (12, 30) if dial == 'filter' else (sound.get('jumps', {}).get(dial, 6), 14)
        if most > jump or max(steps) - min(steps) > cover:
            wrong.append(f'{dial} jumps {most:.1f} dB, covers {max(steps) - min(steps):.1f} dB of level')
        if reach < 1.5 and dial in ('motion', 'rate_of_motion'):
            far, chance = held_reach(name, sound, dial)
            found['held ' + dial] = [far, chance]
            found['notes ' + dial] = chance_reach(name, sound, dial)
            reach = 1.5 if far > max(1.0, 1.3 * chance) or found['notes ' + dial] >= 1.0 else reach
        if reach < 1.5:
            wrong.append(f'{dial} does nothing')
    return wrong, found


def picture(name, sound):
    middle, hold = sound.get('note', sum(sound['range']) // 2), sound.get('hold', HOLD[sound['kind']])
    return print_of(even(notes(name, sound, [(0, 2 * hold, middle, 100), (4 * hold + 1, 0.2, middle, 70)], 4 * hold + 3)))


def variety(sounds):
    lines = []
    for family in FAMILIES:
        own = [s for s in sounds.values() if s['family'] == family]
        methods = collections.Counter(s['method'] for s in own)
        most = max(1, 16 // 3)
        for method, count in methods.items():
            if count > most:
                lines.append(f'{family}: {count} sounds made by {method}, at most {most}')
        if len(own) >= 8 and len({s['moves_by'] for s in own}) < 4:
            lines.append(f'{family}: fewer than four ways of moving')
    return lines


def main():
    asked = sys.argv[1:]
    sounds = {}
    for family in FAMILIES:
        if (FOLDER / f'{family}.py').exists():
            for name, sound in importlib.import_module(family).SOUNDS.items():
                sounds[name] = sound | {'family': family}
    chosen = {n: s for n, s in sounds.items() if not asked or n in asked or s['family'] in asked}
    pictures = {n: picture(n, s) for n, s in sounds.items()}
    bad = 0
    for name, sound in chosen.items():
        wrong, found = judged(name, sound)
        near = sorted((apart(pictures[name], pictures[n]), n) for n in sounds if n != name)
        for distance, other in near:
            if distance < (5 if sounds[other]['kind'] == sound['kind'] else 4 if sounds[other]['family'] == sound['family'] else 0):
                wrong.append(f'only {distance} from {other}')
        bad += bool(wrong)
        print(f"{sound['family']} {name}: {'; '.join(wrong) or 'ok'}")
        print('   ', found, 'nearest', near[:2])
    lines = variety(sounds)
    print('\n'.join([f'{bad} of {len(chosen)} do not pass', *lines]))
    return bad > 0 or bool(lines)


if __name__ == '__main__':
    sys.exit(main())
