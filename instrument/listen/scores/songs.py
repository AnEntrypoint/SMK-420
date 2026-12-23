import random

BARS = 16


def every(bars, beats, length, note, velocity=100):
    return [(bar * 4 + b, length, note, velocity) for bar in bars for b in beats]


def shaped(seed, notes, spread=10):
    chance = random.Random(seed)
    return [(b, l, n, max(1, min(127, v + chance.randint(-spread, spread)))) for b, l, n, v in notes]


FOUR = [0, 1, 2, 3]
SIXTEENTHS = [i / 4 for i in range(16)]


def techno():
    kicks = [b for b in range(16) if b != 12]
    rumble = [(bar * 4 + beat + s, 0.22, 29, v) for bar in range(16) for beat in FOUR for s, v in ((0.25, 80), (0.5, 104), (0.75, 92))]
    line = [(0, 41), (0.75, 41), (1.5, 44), (2.25, 41), (2.75, 48), (3.5, 39)]
    stab = [(bar * 4 + b, 0.2, n, 96) for bar in range(4, 16) for b in ((0.75, 2.5) if bar % 2 else (0.75, 1.5, 3.25)) for n in (53, 56, 60, 63)]
    return {'bpm': 135, 'key': 'F minor', 'parts': {
        'kick': every(kicks, FOUR, 0.2, 36, 120),
        'bass': rumble,
        'line': shaped(1, [(bar * 4 + b, 0.18, n + (12 if bar % 4 == 3 and b > 2 else 0), 96) for bar in range(2, 16) for b, n in line]),
        'hat': shaped(2, every(range(2, 16), SIXTEENTHS, 0.08, 42, 70)),
        'open': every(range(4, 16), [0.5, 1.5, 2.5, 3.5], 0.2, 46, 96),
        'clap': every(range(4, 16), [1, 3], 0.2, 39, 100),
        'perc': shaped(3, every(range(8, 16), [0.75, 1.75, 2.25, 3.5], 0.1, 37, 72)),
        'chord': stab,
        'pad': [(32, 15.5, n, 70) for n in (53, 60, 63, 67)] + [(48, 15.5, n, 70) for n in (49, 56, 60, 65)]}}


def psytrance():
    bass = [(bar * 4 + beat + s, 0.17, 28 + (3 if bar in (7, 15) and beat == 3 else 0), v)
            for bar in range(16) if bar != 12 for beat in FOUR for s, v in ((0.25, 96), (0.5, 104), (0.75, 100))]
    acid = [40, 52, 40, 43, 40, 55, 41, 40, 47, 40, 52, 41, 40, 43, 53, 50]
    return {'bpm': 145, 'key': 'E phrygian', 'parts': {
        'kick': every([b for b in range(16) if b != 12], FOUR, 0.2, 36, 124),
        'bass': bass,
        'line': shaped(4, [(bar * 4 + i / 4, 0.15, n + (12 if bar % 4 == 3 and i % 5 == 4 else 0), 118 if i % 3 == 0 else 84) for bar in range(4, 16) for i, n in enumerate(acid)], 6),
        'zap': [(bar * 4 + b, 0.3, n, 110) for bar in range(6, 16) for b, n in (((1.75, 76), (3.25, 64)) if bar % 2 else ((2.75, 71),))],
        'hat': shaped(5, every(range(2, 16), SIXTEENTHS, 0.06, 42, 64)),
        'open': every(range(2, 16), [0.5, 1.5, 2.5, 3.5], 0.15, 46, 100),
        'clap': every(range(4, 16), [1, 3], 0.2, 39, 96),
        'pad': [(32, 15.5, n, 64) for n in (52, 59, 64, 67)] + [(48, 15.5, n, 64) for n in (53, 60, 64, 69)]}}


def dub_techno():
    hits = [(0.75, 100), (3.5, 84)]
    voicings = [(50, 57, 60, 65), (50, 57, 60, 64)]
    bass = [(0.5, 26, 0.4), (1.75, 26, 0.2), (2.5, 29, 0.4), (3.75, 24, 0.2)]
    return {'bpm': 122, 'key': 'D minor', 'parts': {
        'kick': every(range(16), FOUR, 0.2, 36, 108),
        'bass': [(bar * 4 + b, l, n, 100) for bar in range(2, 16) for b, n, l in bass],
        'chord': [(bar * 4 + b, 0.22, n, v) for bar in range(16) for b, v in hits[: 1 + bar % 2] for n in voicings[bar // 4 % 2]],
        'hat': shaped(6, every(range(4, 16), [0.25, 0.5, 0.75, 1.25, 1.5, 1.75, 2.25, 2.5, 2.75, 3.25, 3.5, 3.75], 0.06, 42, 56)),
        'open': every(range(6, 16), [0.5, 1.5, 2.5, 3.5], 0.15, 46, 74),
        'perc': shaped(7, every(range(8, 16), [1, 2.75], 0.1, 37, 76)),
        'pad': [(start, 31.5, n, 56) for start in (0, 32) for n in (50, 57, 65)]}}


def psydub():
    riddim = [(0, 31, 0.7), (1, 31, 0.2), (1.5, 34, 0.4), (2.5, 29, 0.4), (3.25, 31, 0.5)]
    lead = [(0.5, 67, 0.4), (1.25, 70, 0.2), (1.5, 74, 0.9), (4.75, 72, 0.4), (5.5, 70, 0.4), (6.25, 67, 1.2)]
    return {'bpm': 95, 'key': 'G minor', 'parts': {
        'kick': every(range(16), [0, 2.5], 0.2, 36, 116),
        'snare': every(range(2, 16), [2], 0.2, 38, 108),
        'bass': [(bar * 4 + b, l, n, 108) for bar in range(16) for b, n, l in riddim],
        'chord': [(bar * 4 + b, 0.18, n, 92) for bar in range(2, 16) for b in (1, 3) for n in ((55, 58, 62) if bar % 4 < 2 else (53, 57, 60))],
        'line': [(bar * 4 + b, l, n, 92) for bar in (4, 6, 8, 10, 12, 14) for b, n, l in lead],
        'zap': [(bar * 4 + 3.5, 0.4, 79 if bar % 4 == 1 else 62, 110) for bar in range(3, 16, 2)],
        'hat': shaped(8, every(range(2, 16), [0.5, 0.75, 1.5, 1.75, 2.5, 3, 3.5, 3.75], 0.06, 42, 66)),
        'perc': shaped(9, every(range(4, 16), [0.75, 1.75, 3.25], 0.1, 37, 74)),
        'pad': [(start, 15.5, n, 60) for start, chord in ((0, (43, 55, 62, 65)), (16, (43, 55, 58, 65)), (32, (41, 53, 60, 65)), (48, (43, 55, 62, 70))) for n in chord]}}


SINGLES = {
    'kick': [(b, 0.25, 36, 120) for b in (0, 2, 4, 6)],
    'hat': [(b, 0.1, 42, v) for b, v in ((0, 110), (1, 70), (2, 110), (3, 50))] + [(b, 0.5, 46, 110) for b in (4, 6)],
    'bass': [(0, 1.5, 29, 110), (2, 0.2, 29, 110), (2.5, 0.2, 29, 110), (3, 0.2, 41, 110), (4, 3, 24, 110)],
    'lead': [(0, 0.9, 65, 100), (1, 0.9, 68, 100), (2, 1.8, 72, 110), (4, 3.5, 77, 110)],
    'chord': [(b, l, n, 100) for b, l in ((0, 0.25), (2, 2)) for n in (50, 57, 60, 65)] + [(4.5, 3, n, 100) for n in (48, 55, 58, 63)]}
SINGLES_BPM = 120
SINGLES_BEATS = 8


def sweep():
    line = [36, 36, 48, 36, 39, 36, 46, 48, 36, 51, 36, 34, 36, 48, 43, 36]
    return {'bpm': 130, 'parts': {'line': [(bar * 4 + i / 4, 0.18, n, 100) for bar in range(8) for i, n in enumerate(line)]}}
