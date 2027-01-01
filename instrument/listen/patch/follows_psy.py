import math

from guide import beat_hz, db, fall, hz, ms, octaves, peak, percent, rest

FULL = 84
LADDER = 24
MOUTH_Q = 1 / 0.12


def force(p, strength=100):
    return 1 - p['press'] + p['press'] * 1.45 * (strength / 127) ** 2


def opening(p, strength=100):
    return (1 - p['press']) * (0.6 + 0.4 * strength / 127) + p['press'] * 1.2 * strength / 127


def until(seconds, start, near):
    return ms(seconds * math.log10(start / near) / 3)


def closed(p):
    return until(p['open_decay'], p['contour'] * (1 - p['open_sustain']), 1)


def landed(p):
    return until(p['bend_time'], abs(p['bend']), 0.5)


def velocity(p):
    return p['contour'] * (opening(p, 120) - opening(p, 40))


def swing(p):
    return 2 * p['motion'] * abs(p['motion_open'])


def scatter(p):
    return 8 * p['vary'] + (swing(p) if p['wave'] == 4 else 0)


def less(p):
    return -db(1 - 0.2 * p['vary'])


def index(p):
    return 5 * p['bite'] * force(p)


def share(p):
    return percent(swing(p) / FULL)


def spoken(p):
    return ms(p['mouth_time'])


def flat(d):
    return d['decay'] * math.log10(1 + d['hold']) / 3


def length(d):
    return ms(flat(d) + d['decay'])


def still(d):
    return until(d['drop_time'], abs(d['drop']), 0.0293)


def under(d, limit=200):
    for tenth in range(5000):
        t = tenth / 10000
        if hz(d['note']) * (1 + d['drop'] * 10 ** (-3 * t / d['drop_time']) + d['snap'] * 10 ** (-3 * t / 0.012)) < limit:
            return tenth / 10
    return 500


def start(d):
    return hz(d['note']) * (1 + d['drop'] + d['snap'])


def edge(d):
    half = d['air_width'] / 2
    return hz(d['air']) * (math.sqrt(1 + half * half) - half)


def sharp(d):
    return percent(1 - d['air_width'] / math.sqrt(2))


def apart(d):
    return round(12 * math.log2(d['ratio']), 1)


def stick(d):
    return db(0.5 * d['click'] * 0.577 / 0.707)


def partials(d):
    low, high = (1 - d['follow'] + d['follow'] * 1.45 * (v / 127) ** 2 for v in (40, 120))
    return db(high / low)


def out(page, reason, *settings):
    return [(page, setting, reason) for setting in settings]


BEND = 'bendy-bass'
CURVE = 'bass-filter-envelope'
ROLL = 'rolling-psytrance-bass'
VOWEL = 'formants-and-vowels'
CHANCE = 'random-per-note'
PEAK = 'resonance'
SQUELCH = 'filter-squelch'
PAD = 'evolving-pad'
NOISE = 'noise-as-a-source'
WIND = 'animal-and-nature-sounds'
KICK = 'kick-synthesis'
TAIL = 'kick-tail-and-tuning'
SOFT = 'goa-and-soft-kicks'
HATS = 'hi-hats-and-noise'
SNARE = 'snare-synthesis'
SYNTH = 'synth-percussion'
SKINS = 'physical-drums'
FMS = 'fm-percussion'

FIRST = 'the engine cannot rise faster than 0.5 ms; this is its shortest'


def bass_curve(attack):
    return out(CURVE, 'belongs to the opening note of the variants, this one bites at once', 'Slow attack for an opening note') + out(CURVE, 'the instrument has envelopes and no drawn curves', 'Smoothing of drawn curves')


def bend_rest():
    return (out(BEND, 'another variant of the page: a low one-shot with its own sweep', 'Pitch sweep of a womp, a low one-shot with a falling start', 'Reverb pre-delay on a womp')
            + out(BEND, 'another variant of the page: a tempo ramp of two octaves for a break', 'Dive by a synced ramp'))


def vowel_rest():
    return (out(VOWEL, 'this voice says its word inside a note, it is no pad', 'Time from vowel to vowel, pad')
            + out(VOWEL, 'no control moves both places together; the two notes of the mouth are the size', 'Size shift of all peaks')
            + out(VOWEL, 'the echo is a send of the desk', 'Delay mix on the voice')
            + out(VOWEL, 'asked for a robot only; this is a throat, the crush of the desk is there for that', 'Rate reduction mixed in for a robot'))


def peak_rest(*kept):
    every = {'Rolling bass': 'not a rolling bass', 'Colour on a pad or deep stab': 'not a pad or a deep stab', 'High-pass in front of a fold or drive': 'the voice has no high-pass',
             'High-pass behind the drive': 'the voice has no high-pass', 'Phaser-type filter for a robotic lead': 'the filter is a ladder, no phaser', 'Ping from noise': 'the source is a wave, no noise',
             'Filter as the oscillator of a kick': 'not a kick', 'Extra resonance by its own envelope': 'the whistle has to stay, so its resonance stands still', 'Acid and squelch': ''}
    return [(PEAK, setting, reason) for setting, reason in every.items() if setting not in kept]


def noise_rest(*more):
    return (out(NOISE, 'the noise sounds on, it does not strike a resonator', 'Exciter burst decay')
            + out(NOISE, 'about pings with a new cutoff each step; this is one long breath', 'Random step rate', 'Cutoff centre for random pings', 'Slow sweep over random steps')
            + out(NOISE, 'the noise is the sound itself and lies under no tone', 'Noise layer under a tone')
            + out(NOISE, 'the noise is made anew for every sample and is no loop', 'Loop length of recorded noise') + list(more))


def pad_rest(overtone):
    return (out(PAD, overtone, 'Overtone sine level') + out(PAD, 'the low cut is the FILTER dial or the desk; the lowest note of its range lies above 145 Hz', 'Low cut') + out(PAD, 'the reverb is a send of the desk', 'Reverb mix'))


FOLLOWS = {
    'OFF BEAT': {
        'pages': ['acid-bass', CURVE],
        'rows': [
            ('acid-bass', 'Resonance', lambda p: percent(p['resonance']), (50, 70), (30, 90)),
            ('acid-bass', 'Base cutoff', lambda p: rest(p, 32), (200, 500), (80, 1500)),
            ('acid-bass', 'Envelope depth', lambda p: p['contour'], (24, 36), (12, 60)),
            ('acid-bass', 'Decay', lambda p: ms(p['open_decay']), (150, 250), (50, 600)),
            ('acid-bass', 'Slide time', lambda p: ms(p['glide']), (60, 60), (30, 120)),
            ('acid-bass', 'Drive behind the filter', lambda p: db(p['push']), (6, 12), (0, 24), 'the drive sits inside the ladder, in front of its poles'),
            ('acid-bass', 'Square an octave below the saw', lambda p: 0, (20, 20), (0, 50), 'an octave under G sharp 1 is 26 Hz, which no speaker plays; a sine at the note itself carries the weight'),
            (CURVE, 'Attack', lambda p: ms(p['attack']), (0, 0), (0, 1), FIRST),
            (CURVE, 'Body decay', lambda p: percent(closed(p) / (0.33 * 60000 / 138)), (75, 100), (40, 120)),
            (CURVE, 'Depth on the cutoff, body / bite', lambda p: p['contour'], (36, 36), (24, 60)),
            (CURVE, 'Sustain of the filter', lambda p: percent(p['open_sustain']), (15, 20), (0, 60), 'acid-bass asks for sustain 0, and the throat has to shut'),
            (CURVE, 'Key tracking', lambda p: percent(p['track']), (100, 100), (50, 100)),
            (CURVE, 'Base cutoff', lambda p: 12 * math.log2(rest(p, 32) / hz(32)), (0, 0), (-12, 24), 'acid-bass wants the base at 200 Hz or more, two octaves above this note'),
            (CURVE, 'Velocity to depth', velocity, (6, 12), (0, 24), 'from strength 40 to 120'),
        ],
        'not_here': out('acid-bass', 'drawn by the player, the sound stands on one note', 'Range of a painted slide') + out('acid-bass', 'the FILTER dial of the track does it over bars', 'Slow sweep of the cutoff')
        + out('acid-bass', 'the echo is a send of the desk', 'Delay') + out('acid-bass', 'it is the only bass and has no sub beside it', 'Low cut above a sub')
        + out(CURVE, 'there is one filter envelope a voice; the quick second fall is the pitch, 5 semitones in 30 ms', 'Bite decay') + bass_curve(0),
        'steps': ['acid step 1 asks for a glide only between overlapping notes: the voice is mono and glides only while the last note still sounds',
                  'curve fault "dull on high notes": the cutoff now follows the key fully'],
    },
    'BUNGEE': {
        'pages': [BEND, PEAK],
        'rows': [
            (BEND, 'Bend size, bass answer', lambda p: abs(p['bend']), (12, 12), (2, 24)),
            (BEND, 'Bend time of a bass note', landed, (15, 100), (5, 450), 'until half a semitone is left'),
            (BEND, 'Glide between two long notes', lambda p: ms(p['glide']), (175, 175), (30, 400)),
            (BEND, 'Filter attack', lambda p: ms(p['open_attack']), (10, 30), (0, 100)),
            (BEND, 'Filter decay and sustain on the copy', lambda p: ms(p['open_decay']), (200, 400), (100, 1000)),
            (BEND, 'Filter decay and sustain on the copy', lambda p: percent(p['open_sustain']), (20, 40), (0, 70)),
            (BEND, 'Fine bends inside held notes', lambda p: p['motion'] * p['motion_pitch'], (0.3, 2), (0.1, 3)),
            (PEAK, 'Acid and squelch', lambda p: percent(p['resonance']), (65, 85), (40, 98)),
            (PEAK, 'Extra resonance by its own envelope', lambda p: percent(p['squelch']), (25, 50), (10, 70)),
            (PEAK, 'Extra resonance by its own envelope', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500)),
            (PEAK, 'Highest peak in a finished sound', lambda p: 11.3, (0, 12), (0, 18), 'measured by gate.py, "sticks out"'),
        ],
        'not_here': bend_rest() + out(BEND, 'the player decides by strength: at 40 the bend is 2 semitones, at 100 nearly the whole 12', 'Share of bent notes') + peak_rest('Acid and squelch', 'Extra resonance by its own envelope'),
        'steps': ['step 6 and the fault "thin during the bend": the cutoff follows the key fully and a sine at the note stands beside the filter',
                  'the variant Rubber gives its resonance: 35 % higher at the start, back in 180 ms', 'step 7: the bend has landed after 92 ms of a note of 195 ms'],
    },
    'THREE EDGES': {
        'pages': [ROLL, CURVE],
        'rows': [
            (ROLL, 'Root, lowest harmonic', lambda p: hz(31), (40, 55), (37, 73)),
            (ROLL, 'Phase randomness', lambda p: 0 if p['restart'] else 100, (0, 0), (0, 3)),
            (ROLL, 'Low-pass slope', lambda p: LADDER, (18, 18), (12, 24), 'the instrument has one ladder of 24 dB; it rests a fifth open against the thud the page warns of'),
            (ROLL, 'Resonance', lambda p: percent(p['resonance']), (0, 0), (0, 15)),
            (ROLL, 'Attack of level and filter', lambda p: ms(max(p['attack'], p['open_attack'])), (0, 0), (0, 1), FIRST),
            (ROLL, 'Body decay (envelope A)', closed, (85, 100), (45, 105), 'until one semitone over its rest'),
            (ROLL, 'Filter depth, body / bite', lambda p: p['contour'], (36, 36), (24, 60), 'one envelope does the work of body and bite, 36 and 18, and half an octave more against the steeper ladder'),
            (ROLL, 'Body sustain', lambda p: percent(p['open_sustain']), (15, 20), (0, 50)),
            (ROLL, 'Side level below 120 Hz', lambda p: 90, (20, 200), (15, 200), 'measured, dB under the middle'),
            (CURVE, 'Attack', lambda p: ms(p['attack']), (0, 0), (0, 1), FIRST),
            (CURVE, 'Body decay', lambda p: percent(closed(p) / (15000 / 145)), (75, 100), (40, 120)),
            (CURVE, 'Depth on the cutoff, body / bite', lambda p: p['contour'], (36, 36), (24, 60), 'one envelope does the work of body and bite, 36 and 18, and half an octave more against the steeper ladder'),
            (CURVE, 'Sustain of the filter', lambda p: percent(p['open_sustain']), (15, 20), (0, 60)),
            (CURVE, 'Key tracking', lambda p: percent(p['track']), (100, 100), (50, 100)),
            (CURVE, 'Base cutoff', lambda p: hz(p['cutoff'] + p['track'] * (31 - 48) + p['motion'] * p['motion_open']), (80, 90), (24.5, 196), 'with the slow turn of the motion at its start'),
            (CURVE, 'Velocity to depth', velocity, (6, 12), (0, 24), 'at this depth the engine alone gives 15, which no number of the patch takes away'),
        ],
        'not_here': out(ROLL, 'there is one filter envelope a voice; its steep start is the bite', 'Bite decay (envelope B)') + out(ROLL, 'the level is an envelope, no drawn curve: it falls 11 dB in a sixteenth and the key ends it', 'Level curve length')
        + out(ROLL, 'played; the release of 20 ms is the one the page gives', 'Drawn note length with a normal envelope')
        + out(CURVE, 'there is one filter envelope a voice; its steep start is the bite', 'Bite decay') + bass_curve(0),
        'steps': ['right "every note is the same picture": the random darkening of a note went from 8 to 2.4 semitones, which the bench needs to tell two notes apart',
                  'step 3: the root is G, 49 Hz', 'a sine at the note beside the filter keeps the floor when the saw has closed'],
    },
    'ELASTIC': {
        'pages': [BEND, CHANCE],
        'rows': [
            (BEND, 'Bend size, bass answer', lambda p: abs(p['bend']), (12, 12), (2, 24), 'the page calls 7 the melodic size, fifth to root; the octave belongs to BUNGEE'),
            (BEND, 'Bend time of a bass note', landed, (15, 100), (5, 450), 'until half a semitone is left'),
            (BEND, 'Glide between two long notes', lambda p: ms(p['glide']), (175, 175), (30, 400)),
            (BEND, 'Filter attack', lambda p: ms(p['open_attack']), (10, 30), (0, 100)),
            (BEND, 'Filter decay and sustain on the copy', lambda p: ms(p['open_decay']), (200, 400), (100, 1000)),
            (BEND, 'Filter decay and sustain on the copy', lambda p: percent(p['open_sustain']), (20, 40), (0, 70)),
            (CHANCE, 'Spread on cutoff', scatter, (18, 36), (4, 60)),
            (CHANCE, 'Difference between equal strikes', less, (0, 3), (0, 6), 'in level'),
            (CHANCE, 'Amount of full random', lambda p: 100, (100, 100), (0, 150), 'every note draws a new value'),
        ],
        'not_here': bend_rest() + out(BEND, 'the player decides by strength: at 40 the bend is 1.6 semitones', 'Share of bent notes') + out(BEND, 'random-per-note keeps chance off the pitch of a bass, so the last trace of it is gone', 'Fine bends inside held notes')
        + out(CHANCE, 'the notes themselves are the clock: a new value at each start', 'Clock of the steps') + out(CHANCE, 'a saw and a square, no FM', 'Spread on FM amount')
        + out(CHANCE, 'for effects only, never on a bass', 'Spread on pitch (effects only)') + out(CHANCE, 'set where the pattern is made', 'Chance that a note plays')
        + out(CHANCE, 'the value stands still inside the note, which the page calls phrasing', 'Slow wander inside a held note'),
        'steps': ['variant Rising warp: starts 7 semitones under the note', 'step 6: the cutoff follows the key fully'],
    },
    'TALKER': {
        'pages': [VOWEL],
        'rows': [
            (VOWEL, 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200), 'the y'),
            (VOWEL, 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200), 'the o'),
            (VOWEL, 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000), 'the y'),
            (VOWEL, 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000), 'the o'),
            (VOWEL, 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            (VOWEL, 'Time from vowel to vowel, speech', spoken, (100, 1000), (40, 2000)),
            (VOWEL, 'Q of each peak (centre divided by width)', lambda p: MOUTH_Q, (6, 12), (3, 30), 'fixed in the engine'),
            (VOWEL, 'Glide of a singing lead', lambda p: ms(p['glide']), (120, 120), (40, 500)),
            (VOWEL, 'Third peak', lambda p: hz(p['cutoff'] + p['track'] * (52 - 48) + p['contour'] * p['open_sustain']), (2240, 3010), (2000, 3500), 'the peak of the ladder behind the mouth'),
        ],
        'not_here': vowel_rest(),
        'steps': ['step 3: from I (270 and 2290 Hz) to O (570 and 840 Hz), on the way it passes an open a: yaow', 'fault "a wah": both peaks went up together by 20 and 22 semitones, now the lower rises by 13 and the upper falls by 17',
                  'step 5: the peaks do not follow the key'],
    },
    'GLISS': {
        'pages': ['drone', PEAK],
        'rows': [
            ('drone', 'Pitch', lambda p: hz(38), (40, 110), (30, 220)),
            ('drone', 'Overtone sweep', lambda p: p['speed'], (0.05, 0.3), (0.01, 6), 'the page gives 1 to 6 Hz for a tube played with the mouth; this is the shake of a throat singer'),
            ('drone', 'Overtone sweep', lambda p: rest(p, 38), (300, 1500), (300, 1500), 'Hz, where the whistle starts'),
            ('drone', 'Overtone sweep', lambda p: peak(p, 38), (300, 1500), (300, 1500), 'Hz, where it stays'),
            ('drone', 'Peak Q', lambda p: 9.3, (4, 10), (2, 20), 'worked out from the ladder at a resonance of 0.65'),
            ('drone', 'Beating between copies', lambda p: 0.58 * p['detune'], (3, 8), (1, 20)),
            ('drone', 'Pitch drift', lambda p: 100 * p['motion'] * p['motion_pitch'], (0, 10), (0, 100), 'cents'),
            (PEAK, 'Acid and squelch', lambda p: percent(p['resonance']), (65, 85), (40, 98)),
            (PEAK, 'Highest peak in a finished sound', lambda p: 10.6, (0, 12), (0, 18), 'measured by gate.py, "sticks out"'),
        ],
        'not_here': out('drone', 'the source is a pulse, no recording', 'Stretch of a recording') + out('drone', 'set on the desk', 'Level') + peak_rest('Acid and squelch'),
        'steps': ['drone step 3: one peak moves through the overtones, from 570 to 1290 Hz', 'the pitch swung by 3 semitones both ways nearly five times a second; a drone holds its note, so that is now a tenth of a semitone',
                  'right "a tuner shows the root"', 'drone fault "only one thing moves": a second copy beats slowly beside the first'],
    },
    'CHATTER': {
        'pages': [VOWEL, CHANCE],
        'rows': [
            (VOWEL, 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200), 'the a'),
            (VOWEL, 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200), 'the i'),
            (VOWEL, 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000), 'the a'),
            (VOWEL, 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000), 'the i'),
            (VOWEL, 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            (VOWEL, 'Time from vowel to vowel, speech', spoken, (100, 1000), (40, 2000)),
            (VOWEL, 'Time from vowel to vowel, speech', lambda p: 500 / beat_hz(p['beats'], 140), (100, 1000), (40, 2000), 'the gabble: one syllable in each sixteenth is what the sound is'),
            (VOWEL, 'Q of each peak (centre divided by width)', lambda p: MOUTH_Q, (6, 12), (3, 30), 'fixed in the engine'),
            (VOWEL, 'Glide of a singing lead', lambda p: ms(p['glide']), (120, 120), (40, 500), 'a syllable lasts 90 ms here and would never arrive'),
            (CHANCE, 'Spread on cutoff', scatter, (18, 36), (4, 60), 'the vowel carries the change; with random vowels and 19 semitones the loudness over the range moved by 6.9 dB, measured'),
            (CHANCE, 'Difference between equal strikes', less, (0, 3), (0, 6), 'in level'),
            (CHANCE, 'Amount of full random', lambda p: 100, (100, 100), (0, 150), 'every note draws a new value'),
        ],
        'not_here': vowel_rest() + out(VOWEL, 'the ladder behind the mouth is a moving band near 1 kHz and no third peak', 'Third peak')
        + out(CHANCE, 'the notes themselves are the clock: a new value at each start', 'Clock of the steps') + out(CHANCE, 'a saw, no FM', 'Spread on FM amount') + out(CHANCE, 'the line is played', 'Spread on pitch (effects only)')
        + out(CHANCE, 'set where the pattern is made', 'Chance that a note plays') + out(CHANCE, 'the mouth itself moves inside the note, in time and not by chance', 'Slow wander inside a held note'),
        'steps': ['step 3: from A to I, both 5 semitones up, the page\'s dwarf: small aliens', 'fault "a wah": both peaks went up by 12 semitones, now the lower falls by 17 and the upper rises by 12',
                  'step 5: the peaks do not follow the key'],
    },
    'STRUCK': {
        'pages': [SYNTH],
        'rows': [
            (SYNTH, 'Fundamental', lambda p: hz(80), (150, 900), (70, 3000)),
            (SYNTH, 'Decay of the tone', lambda p: ms(p['decay']), (30, 150), (8, 500), 'with 150 ms the LENGTH dial covers 14.8 dB against the 14 of gate.py, measured'),
            (SYNTH, 'Pitch drop', lambda p: p['bend'], (3, 24), (0, 48)),
            (SYNTH, 'Pitch drop', landed, (5, 40), (2, 120), 'ms, until half a semitone is left'),
            (SYNTH, 'Overtone ratio', lambda p: 2 ** (p['interval'] / 12), (1.5, 3.2), (1.2, 8)),
            (SYNTH, 'FM offset for a clang', lambda p: round(12 * math.log2(p['ratio']), 1), (18, 18), (1, 40), 'the page names 6, 11 and 18'),
            (SYNTH, 'FM decay', lambda p: ms(p['open_decay']), (20, 80), (5, 400), 'the same envelope closes the filter; with 80 ms the ENVELOPE dial jumped 9.4 dB, measured'),
        ],
        'not_here': out(SYNTH, 'two sines ring here, no filter struck by noise', 'Resonance for a ping from noise') + out(SYNTH, 'the line is played; what chance does here is the place of the filter, new on each hit', 'Random step for blip patterns')
        + out(SYNTH, 'nothing to cut: below 150 Hz lies 38 dB less, measured', 'Low cut') + out(SYNTH, 'set on the desk', 'Level under the main drums'),
        'steps': ['step 6: the filter takes a new place on each hit', 'hard hits bring the FM at 18 semitones: the iron inside', 'fault "sounds like a beep": a drop of 4 semitones in place of 1.5'],
    },
    'SIDESTEP': {
        'pages': ['fm-pluck'],
        'rows': [
            ('fm-pluck', 'Ratio', lambda p: p['ratio'], (4, 4), (0.25, 14), 'a whole number would be a string or a bell; 2.76 is the bar of metal it remembers'),
            ('fm-pluck', 'Index at the hit', index, (1, 2.5), (0.3, 5)),
            ('fm-pluck', 'Decay of the modulation', lambda p: ms(p['open_decay']), (50, 110), (3, 250), 'the stab'),
            ('fm-pluck', 'Level decay', lambda p: ms(p['decay']), (300, 800), (40, 2000), 'the long one, for the tail'),
            ('fm-pluck', 'Filter decay against level decay', lambda p: percent(p['open_decay'] / p['decay']), (60, 60), (30, 90), 'one envelope moves the FM and the filter, and the FM has to be gone in 110 ms'),
            ('fm-pluck', 'Velocity to depth', lambda p: percent(p['press']), (40, 80), (0, 100)),
        ],
        'not_here': [],
        'steps': ['fault "a clank that stays": the FM rests at 8 % and no longer at 12', 'step 7: the blip is 1 semitone in 15 ms, it was 4', 'step 1: every note starts at the same phase', 'the release of 450 ms is the dark tail of its sentence and longer than the 20 to 60 ms of step 4'],
    },
    'BLOB': {
        'pages': [SQUELCH, VOWEL],
        'rows': [
            (SQUELCH, 'Played note', lambda p: 55, (24, 48), (12, 60), 'G3: it is the low-mid voice between bass and lead, an octave lower it meets the bass'),
            (SQUELCH, 'Resonance', lambda p: percent(p['resonance']), (30, 60), (15, 90), 'the page gives a band-pass of 24 dB more'),
            (SQUELCH, 'Pitch envelope', lambda p: p['bend'], (12, 36), (0, 60)),
            (SQUELCH, 'Filter travel', lambda p: octaves(p['contour']), (2, 4), (1, 6)),
            (SQUELCH, 'Decay', lambda p: ms(p['decay']), (120, 350), (50, 1000), 'level'),
            (SQUELCH, 'Decay', lambda p: ms(p['open_decay']), (120, 350), (50, 1000), 'filter'),
            (SQUELCH, 'Resonance swell in place of a high fixed value', lambda p: percent(p['squelch']), (25, 50), (10, 70)),
            (SQUELCH, 'Resonance swell in place of a high fixed value', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500)),
            (SQUELCH, 'Drive behind it', lambda p: db(p['push']), (3, 9), (0, 20), 'the drive sits inside the ladder'),
            (VOWEL, 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200), 'the u'),
            (VOWEL, 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200), 'the a'),
            (VOWEL, 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000), 'the u'),
            (VOWEL, 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000), 'the a'),
            (VOWEL, 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            (VOWEL, 'Time from vowel to vowel, speech', spoken, (100, 1000), (40, 2000)),
            (VOWEL, 'Q of each peak (centre divided by width)', lambda p: MOUTH_Q, (6, 12), (3, 30), 'fixed in the engine'),
        ],
        'not_here': out(SQUELCH, 'the voice has no high-pass; its ladder stands at 80 % band-pass, the page\'s variant "One source for pitch and filter"', 'High-pass slope')
        + out(SQUELCH, 'how it is played', 'Pitch of the notes', 'Slot in the bar') + out(SQUELCH, 'the band-pass leaves 38 dB less below 150 Hz, measured; more is the FILTER dial', 'Low cut')
        + vowel_rest() + out(VOWEL, 'it may be played as a chord and has no glide', 'Glide of a singing lead') + out(VOWEL, 'the ladder behind the mouth is the moving band itself', 'Third peak'),
        'steps': ['step 3: pitch falls by an octave while the band rises, which turns the sound inside out; before both rose', 'vowels: from U to A and back, before both peaks fell together by 12 semitones, a wah'],
    },
    'INHALE': {
        'pages': ['reverse-and-swell', NOISE],
        'rows': [
            ('reverse-and-swell', 'Swell attack, synth', lambda p: ms(p['attack']), (500, 1000), (200, 4000), 'the gap between two kicks holds 230 ms, a longer breath would never be full'),
            ('reverse-and-swell', 'Overhang past the beat', lambda p: ms(p['release']), (0, 0), (0, 20), 'it is cut off, 12 ms keep the cut from clicking'),
            (NOISE, 'Filter for pings and zaps', lambda p: LADDER, (24, 24), (12, 48), 'the ladder at 85 % band-pass: four poles'),
            (NOISE, 'Resonance for a tuned ping', lambda p: percent(p['resonance']), (70, 90), (50, 98), 'the page wants less for wide wind sounds, and a breath is one'),
            (NOISE, 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
        ],
        'not_here': out('reverse-and-swell', 'how long it is held, and where', 'Length before a section', 'Length before a snare') + out('reverse-and-swell', 'nothing is reversed, so there is no attack of its own to cut', 'Cut before its own attack', 'Source release for a reverse')
        + out('reverse-and-swell', 'the reverb is a send of the desk', 'Reverb rise on a stab') + out('reverse-and-swell', 'set on the desk', 'Level against the hit')
        + noise_rest(*out(NOISE, 'the band stands at 3 to 6 kHz and leaves 20 dB less below 150 Hz, measured', 'Low cut after it')),
        'steps': ['right "only one attack is heard, the real one": level and noise rise together over 200 ms'],
    },
    'SLOW BLOCK': {
        'pages': [PAD, 'staggered-voice-pad', 'fm-basics'],
        'rows': [
            (PAD, 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'the page allows a third of the chord, and a chord lasts 1.7 s here'),
            (PAD, 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12), 'every change has to put the lamp out'),
            (PAD, 'Movement rate', lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5)),
            (PAD, 'Table or tone movement depth', share, (15, 40), (5, 80), 'of the way of the filter'),
            (PAD, 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35)),
            (PAD, 'Fade-in of the movement', lambda p: p['grow'], (0.5, 2), (0, 8)),
            (PAD, 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
            ('staggered-voice-pad', 'Gap between notes', lambda p: ms(p['strum']), (20, 60), (5, 200)),
            ('staggered-voice-pad', 'Unevenness of voices', lambda p: percent(p['uneven']), (30, 60), (15, 80)),
            ('staggered-voice-pad', 'Level spread', lambda p: -db((0.35 + 0.65 * (1 - 0.6 * p['uneven']) * 100 / 127) / (0.35 + 0.65 * 100 / 127)), (2, 5), (1, 10)),
            ('staggered-voice-pad', 'LFO start', lambda p: p['restart'], (1, 1), (0, 1), '1: each note starts its own turn'),
            ('staggered-voice-pad', 'Fixed tuning offset per voice', lambda p: 0 if p['restart'] else 3, (0, 3), (0, 5)),
            ('fm-basics', 'Index, clear lead', index, (1.5, 4), (0.5, 8), 'at the top of the swell'),
            ('fm-basics', 'Tuning of modulators to the carrier', lambda p: 12 * math.log2(p['ratio']), (12, 12), (-36, 24), 'an octave'),
            ('fm-basics', 'Depth control in percent, sine sources', lambda p: percent(p['bite']), (50, 80), (10, 100)),
        ],
        'not_here': pad_rest('the voice has one sine, and the FM bends it')
        + out('staggered-voice-pad', 'every note has a voice of its own and does not slide', 'Glide, differing per voice') + out('staggered-voice-pad', 'for the variant that sinks; the wheel does it', 'Bend of the last note', 'Release while bending')
        + out('fm-basics', 'not a pluck: the FM grows over two seconds', 'Index, bell or pluck at the hit', 'Envelope on the amount, pluck', 'Constant amount in the body from velocity') + out('fm-basics', 'not a forest tone', 'Index, noise and forest tones')
        + out('fm-basics', 'not a growling lead; the modulator stands above for the light', 'Modulator below the carrier, leads') + out('fm-basics', 'the operators have no feedback', 'Feedback on an operator')
        + out('fm-basics', 'the instrument has phase modulation only', 'Phase modulation amount against frequency modulation') + out('fm-basics', 'the slow wave does not reach the phase', 'Phase modulation by an LFO (a repeating curve) at the speed of the note'),
        'steps': ['its method says FM, but the sine that carries it was at 0 and none was heard: now it is 0.3 under a saw of 0.8', 'the five voices of a note lay up to 2.5 semitones to each side, "chord quality is lost": now 16 cents',
                  'fault "cutoff does not follow the note": from -30 % to 50 %', 'fault "fatiguing": resonance under 20 %'],
    },
    'SWEEP': {
        'pages': ['downlifters-and-sweeps', NOISE],
        'rows': [
            ('downlifters-and-sweeps', 'Length', lambda p: p['beats'] / 4, (1, 2), (0.25, 8)),
            ('downlifters-and-sweeps', 'Cutoff travel', lambda p: hz(p['cutoff'] + p['track'] * 14 + p['contour'] * opening(p) + p['motion'] * p['motion_open']), (150, 10000), (60, 15000), 'Hz at the top'),
            ('downlifters-and-sweeps', 'Cutoff travel', lambda p: hz(p['cutoff'] + p['track'] * 14 + p['contour'] * p['open_sustain'] * opening(p) - p['motion'] * p['motion_open']), (150, 10000), (60, 15000), 'Hz at the end'),
            ('downlifters-and-sweeps', 'Wobble rate, start to end', lambda p: p['wander_speed'], (1, 12), (0.3, 30)),
            ('downlifters-and-sweeps', 'Wobble depth, start to end', lambda p: p['wander'], (8, 24), (3, 36)),
            ('downlifters-and-sweeps', 'Resonance', lambda p: percent(p['resonance']), (40, 70), (20, 85)),
            (NOISE, 'Filter for pings and zaps', lambda p: LADDER, (24, 24), (12, 48), 'the ladder at 80 % band-pass: four poles'),
            (NOISE, 'Resonance for a tuned ping', lambda p: percent(p['resonance']), (70, 90), (50, 98)),
            (NOISE, 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
        ],
        'not_here': out('downlifters-and-sweeps', 'for the version drawn by hand; here two falls and a random wobble', 'Zigzags in the drawn version') + out('downlifters-and-sweeps', 'the reverb is a send of the desk', 'Reverb')
        + out('downlifters-and-sweeps', 'the FILTER dial of the desk does it', 'Slow filter sweep on a group') + noise_rest(*out(NOISE, 'the fall ends at 220 Hz and leaves 39 dB less below 150 Hz, measured', 'Low cut after it')),
        'steps': ['it is called a fall and its slow wave rose by 21 semitones in each bar: the wave is turned round and falls by 54 over two bars', 'step 3 "steep first": envelope and wave fall together, the envelope faster',
                  'step 2: 3.5 dB of drive', 'the wobble keeps one speed, a second wave that slows down is not there'],
    },
    'WASH': {
        'pages': [PAD, WIND],
        'rows': [
            (PAD, 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'the page allows a third of the chord, and a chord lasts 3.4 s here'),
            (PAD, 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
            (PAD, 'Movement rate', lambda p: beat_hz(p['beats'], 140), (0.03, 0.2), (0.005, 0.5)),
            (PAD, 'Table or tone movement depth', share, (15, 40), (5, 80), 'of the way of the filter'),
            (PAD, 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35)),
            (PAD, 'Fade-in of the movement', lambda p: p['grow'], (0.5, 2), (0, 8)),
            (PAD, 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
            (WIND, 'Wind cutoff', lambda p: hz(p['cutoff'] + p['track'] * 14 + p['contour'] * p['open_sustain'] * opening(p) - p['motion'] * p['motion_open']), (300, 1000), (150, 3000), 'Hz at the bottom'),
            (WIND, 'Wind cutoff', lambda p: hz(p['cutoff'] + p['track'] * 14 + p['contour'] * opening(p) + p['motion'] * p['motion_open']), (300, 1000), (150, 3000), 'Hz at the top; the wires hum above 1 kHz and have to be heard'),
        ],
        'not_here': pad_rest('the sine of the voice carries the hum of the wires through FM at 3 times the note')
        + out(WIND, 'wind, no frog', 'Croak click rate', 'Croak body', 'Loop length for a playable croak') + out(WIND, 'wind, no water', 'Drop, pitch rise', 'Drops on an eighth grid') + out(WIND, 'set on the desk', 'Bird bed level', 'Bed ducking, turned down by the kick'),
        'steps': ['wind step 7: band-pass with a Q of 2 to 5, worked out 3.8 at a resonance of 0.45', 'fault "fatiguing": the band moved 34 semitones in each two bars, now 20 in four', 'pad fault "cutoff follows fully": from 80 % to 50 %',
                  'the drift of the wires is 8 cents, the page\'s variant gives 3 to 10; it was 30'],
    },
    'REED GATE': {
        'pages': [CHANCE, 'envelopes'],
        'rows': [
            (CHANCE, 'Spread on cutoff', scatter, (18, 36), (4, 60)),
            (CHANCE, 'Difference between equal strikes', less, (0, 3), (0, 6), 'in level'),
            (CHANCE, 'Amount of full random', lambda p: 100, (100, 100), (0, 150), 'every note draws a new value'),
            ('envelopes', 'Attack, bass and pluck', lambda p: ms(p['attack']), (0, 0), (0, 3), 'a reed speaks with air first; 3 ms is as soft as the page lets a pluck be'),
            ('envelopes', 'Decay, stab', lambda p: ms(p['decay']), (100, 500), (50, 1200)),
            ('envelopes', 'Release, short notes', lambda p: ms(p['release']), (5, 20), (3, 60)),
        ],
        'not_here': out(CHANCE, 'the notes themselves are the clock: a new value at each start', 'Clock of the steps') + out(CHANCE, 'a pulse, no FM; its width takes the chance', 'Spread on FM amount') + out(CHANCE, 'the line is played', 'Spread on pitch (effects only)')
        + out(CHANCE, 'set where the pattern is made', 'Chance that a note plays') + out(CHANCE, 'the value stands still inside the note, which the page calls phrasing', 'Slow wander inside a held note')
        + out('envelopes', 'not a pad', 'Attack and release, pad') + out('envelopes', 'not a bass', 'Attack, played or soft bass', 'Filter attack for a bass that opens late', 'Decay of a rolling 16th')
        + out('envelopes', 'there is one filter envelope a voice', 'Bite envelope on cutoff') + out('envelopes', 'not a swell', 'Swell on cutoff, drive and resonance') + out('envelopes', 'the voice has one layer', 'Late layer (fundamental after breath, body after click)'),
        'steps': ['envelopes step 2: brightness has an envelope of its own, shorter than the level: 300 against 450 ms', 'the gate opened in 40 ms and closed in 100: that was a small swell and no gate', 'chance step 3: cutoff and pulse width move together, pitch stays'],
    },
    'TICK': {
        'pages': ['forest-bubble-line', 'pitch-envelopes'],
        'rows': [
            ('forest-bubble-line', 'Key follow of a ringing filter', lambda p: percent(p['track']), (100, 100), (100, 100)),
            ('forest-bubble-line', 'Slew, rise / fall', lambda p: ms(p['glide']), (5, 20), (0, 300), 'up'),
            ('forest-bubble-line', 'Slew, rise / fall', lambda p: ms(p['glide']), (30, 90), (0, 300), 'down; there is one glide for both ways, and a fall of 30 ms would eat a note of 50'),
            ('forest-bubble-line', 'Level length per step', lambda p: ms(p['decay']), (40, 120), (15, 2000)),
            ('pitch-envelopes', 'Rise into a lead note', landed, (30, 80), (10, 200), 'until half a semitone is left'),
        ],
        'not_here': out('forest-bubble-line', 'the notes are played or come from the arpeggio, the sound draws none by chance', 'Step clock', 'Width of the random pitch', 'Allowed notes', 'Slow random on the slew times', 'Chance that a step sounds', 'Steps in a gate pattern', 'Second random stage, free')
        + out('forest-bubble-line', 'the band-pass leaves 34 dB less below 60 Hz and 38 dB less from there to 150 Hz, measured; more is the FILTER dial', 'Low cut') + out('forest-bubble-line', 'the reverb is a send of the desk', 'Reverb')
        + out('pitch-envelopes', 'the bubble comes from below, it has no blip from above', 'Onset blip on a pluck or bell', 'Attack transient as its own sine') + out('pitch-envelopes', 'a tick of 50 ms has no time for it', 'Slow scoop', 'Whoop or siren')
        + out('pitch-envelopes', 'not a bass', 'Bend at the start of a bass') + out('pitch-envelopes', 'a gesture of two octaves and more; this one stays in key', 'Squelch or zap depth', 'Octave effect on a one-shot') + out('pitch-envelopes', 'not a kick', 'Split of a kick sweep')
        + out('pitch-envelopes', 'the instrument bends a note once and not a whole stack over bars', 'Dive of a detuned stack') + out('pitch-envelopes', 'falls from above; this one climbs', 'Punch on a saw lead'),
        'steps': ['forest step 2: at the strike the filter whistles on the played note, on every key; before it ran half as fast as the keys', 'pitch step 4: a scoop of 5 semitones, the page gives 2 to 7; it was 3 and over in 13 ms'],
    },
}


def kick_rows(name, tail):
    pick = lambda value: lambda d: value(d[name])
    return [
        (KICK, 'Resting pitch', pick(lambda d: hz(d['note'])), (43, 55), (38, 65)),
        (KICK, 'Start of the sweep', pick(start), (250, 800), (150, 16000), 'the round one; the click on top allows the lower start'),
        (KICK, 'Time to fall under 200 Hz', pick(under), (12, 25), (5, 50)),
        (KICK, 'Time to the resting pitch', pick(still), (40, 90), (30, 160)),
        tail,
        (KICK, 'Level attack of the body', lambda d: 0, (0, 2), (0, 8), 'the body has no attack of its own'),
        (KICK, 'Click or original transient on top', lambda d: 12, (3, 10), (0, 25), 'ms to a thousandth, fixed in the engine; after 4 ms it is 20 dB down'),
        (KICK, 'Unevenness from hit to hit', lambda d: d[name].get('vary', 0), (0, 0), (0, 0), 'the noise of the click is new each time, the body is not'),
    ]


KICK_OUT = out(KICK, 'the level is a hold and a fall, no drawn curve with a dip', 'Dip after the click')


def hat_rows(closed, opened, spread, place, loud, alike):
    rows = []
    for drum, note in (('CLOSED_HAT', closed), ('OPEN_HAT', opened)):
        pick = lambda value, drum=drum: lambda d: value(d[drum])
        rows += [
            (HATS, 'High-pass', pick(lambda d: hz(d['air'])), (6000, 9000), (2000, 12000), *note.get('air', (drum,))),
            (HATS, 'Resonance at the high-pass', pick(sharp), (10, 25), (0, 50), *note.get('sharp', (drum,))),
        ]
    rows += [
        (HATS, 'Closed decay', lambda d: ms(d['CLOSED_HAT']['air_decay']), (20, 60), (5, 120)),
        (HATS, 'Open decay', lambda d: ms(d['OPEN_HAT']['air_decay']), (150, 350), (100, 800)),
        (HATS, 'Level spread', lambda d: spread, (1, 3), (0, 12), 'measured between six equal closed hats' + ('' if spread >= 1 else '; the dust of the noise changes more than the level')),
        (HATS, 'Pan spread', lambda d: percent(abs(d['CLOSED_HAT']['side'])), (5, 15), (0, 40), 'closed'),
        (HATS, 'Pan spread', lambda d: percent(abs(d['OPEN_HAT']['side'])), (5, 15), (0, 40), 'open'),
        (HATS, 'Likeness of neighbouring hits', lambda d: alike, (0, 0.95), (0, 0.95), 'measured'),
        (HATS, 'Level against the kick', lambda d: loud[0], (-14, -8), (-24, -5), 'closed, peak, measured' + ('' if -14 <= loud[0] <= -8 else '; lower and kits.py finds it more than 24 dB under the kick')),
        (HATS, 'Level against the kick', lambda d: loud[1], (-14, -8), (-24, -5), 'open, peak, measured' + ('' if -14 <= loud[1] <= -8 else '; a few tenths over')),
    ]
    return rows


HATS_OUT = (out(HATS, 'chance moves the level of each hit and a new piece of noise; the filter and the place of a drum stand still', 'Random step on tone and pan') + out(HATS, 'a cut of the desk', 'Narrow dip in an open hat') + out(HATS, 'played, or the SWING of the clock', 'Lateness of every second sixteenth'))


def snare_rows(top, low, thin, attack, body, whole, spread):
    pick = lambda value: lambda d: value(d['SNARE'])
    return [
        (SNARE, 'Body pitch', pick(lambda d: round(start(d))), (250, 250), (180, 350), *top),
        (SNARE, 'Body pitch', pick(lambda d: round(hz(d['note']))), (150, 150), (90, 200), *low),
        (SNARE, 'Time of the fall', pick(still), (20, 50), (8, 120)),
        (SNARE, 'Body length', pick(lambda d: ms(d['decay'])), (80, 160), (40, 300), *body),
        (SNARE, 'Click length', lambda d: 12, (2, 8), (0.5, 20), 'ms to a thousandth, fixed in the engine; after 4 ms it is 20 dB down'),
        (SNARE, 'High-pass on the noise layers', pick(edge), (300, 800), (150, 2000), *thin),
        (SNARE, 'Attack of the wash', pick(lambda d: ms(d.get('air_attack', 0))), (5, 15), (0, 40), *attack),
        (SNARE, 'Total length', pick(lambda d: ms(max(d['air_decay'], d['decay']))), (150, 300), (80, 700), *whole),
        (SNARE, 'Drive over the sum', pick(lambda d: db(d['push'])), (3, 9), (0, 24), 'on the body only'),
        (SNARE, 'Differences between hits', lambda d: spread, (0, 3), (0, 3), 'measured, dB'),
    ]


SNARE_OUT = out(SNARE, 'one noise and one fall; click and wash are kept apart by the attack of the wash', 'Dip in the noise layer after the hit') + out(SNARE, 'nothing is sampled', 'Transposition of the tonal part of a found hit')


def each(page, setting, value, sweet, widest, drums):
    return [(page, setting, (lambda d, drum=drum: value(d[drum])), sweet, widest, drum + (': ' + why if why else '')) for drum, why in drums]


FOLLOWS |= {
    'LONG KICK': {
        'pages': [KICK, TAIL, HATS, SNARE, SYNTH],
        'rows': kick_rows('KICK', (KICK, 'Total length at 140 to 148 BPM', lambda d: length(d['KICK']), (100, 190), (70, 260), 'long is its name; it ends inside the eighth of 217 ms, for a bass on the offbeat'))
        + [
            (TAIL, 'Tail frequency', lambda d: hz(d['KICK']['note']), (43, 55), (38, 65)),
            (TAIL, 'Shape of the end', lambda d: ms(d['KICK']['decay']), (20, 40), (8, 80)),
            (TAIL, 'Key follow of the click', lambda d: 0, (0, 0), (0, 20), 'the click is noise and has no key'),
        ]
        + hat_rows({}, {}, 1.2, 0, (-6.9, -8.4), 0.14)
        + snare_rows(('',), ('',), ('',), ('',), ('',), ('',), 0.6)
        + each(SYNTH, 'Fundamental', lambda d: hz(d['note']), (150, 900), (70, 3000), (('LOW_PERC', ''), ('RIM', ''), ('TOM', ''), ('RIDE', ''), ('HIGH_PERC', 'the click that moves sideways stands above the other')))
        + each(SYNTH, 'Decay of the tone', length, (30, 150), (8, 500), (('LOW_PERC', ''), ('RIM', ''), ('HIGH_PERC', ''), ('TOM', ''), ('RIDE', '')))
        + each(SYNTH, 'Pitch drop', lambda d: abs(fall(d)), (3, 24), (0, 48), (('LOW_PERC', ''), ('RIM', ''), ('HIGH_PERC', ''), ('TOM', ''), ('RIDE', 'upwards')))
        + each(SYNTH, 'Pitch drop', still, (5, 40), (2, 120), (('LOW_PERC', 'ms'), ('RIM', 'ms'), ('HIGH_PERC', 'ms'), ('TOM', 'ms'), ('RIDE', 'ms')))
        + each(SYNTH, 'Overtone ratio', lambda d: d['ratio'], (1.5, 3.2), (1.2, 8), (('LOW_PERC', ''), ('RIM', ''), ('TOM', ''), ('RIDE', ''), ('HIGH_PERC', 'higher is thinner: a click, no wood')))
        + each(SYNTH, 'Resonance for a ping from noise', sharp, (70, 90), (50, 98), (('RIM', ''),))
        + each(SYNTH, 'FM offset for a clang', apart, (11, 11), (1, 40), (('TOM', 'the page names 6, 11 and 18'),))
        + each(SYNTH, 'FM decay', lambda d: ms(d['decay']), (20, 80), (5, 400), (('TOM', ''), ('RIM', '')))
        + [(SYNTH, 'Level under the main drums', lambda d: -11.7, (-10, -6), (-20, -3), 'RIM, measured over 50 ms; the page is about the ear and a dry click is heard by its front')],
        'not_here': KICK_OUT + out(TAIL, 'the key is the player\'s: the TUNE dial sets it', 'Tail note', 'Correction of the pitch curve for phase') + out(TAIL, 'no sub and no rolling bass: this is the page\'s variant "Half a beat of tail", up to an eighth, for an offbeat bass', 'End of the tail with a sub on the kick', 'End of the tail with a rolling bass')
        + out(TAIL, 'set on the desk; kits.py finds no loss between this kick and any bass of the family', 'Peak of kick plus bass against the kick alone') + out(TAIL, 'nothing is looped', 'Start of the fall in a looped tail')
        + HATS_OUT + SNARE_OUT + out(SYNTH, 'the pattern is played', 'Random step for blip patterns') + out(SYNTH, 'the lowest of them stands at 340 Hz', 'Low cut'),
        'steps': ['tail step 2: the pitch stands still from 60 ms on', 'synth fault "sounds like a beep": knock, click and beep had no drop or less than 1.5 semitones', 'the snare had no fall and its body lay at 262 Hz: now 250 to 150 Hz, quiet under the noise',
                  'hats: the two differ in length only, from one kind of noise; the open one stood at 2.5 kHz'],
    },
    'BREATH': {
        'pages': [SOFT, HATS, SNARE, SKINS, FMS, SYNTH],
        'rows': [
            (SOFT, 'Start of the sweep', lambda d: start(d['KICK']), (250, 900), (120, 2000)),
            (SOFT, 'Time to the resting pitch', lambda d: still(d['KICK']), (80, 140), (50, 220)),
            (SOFT, 'Tail length', lambda d: length(d['KICK']), (180, 320), (120, 500)),
            (SOFT, 'Attack of the body', lambda d: 0, (1, 4), (0, 10), 'the body of a drum has no attack in the engine; the click was lowered by a third for it'),
            (SOFT, 'Soft saturation', lambda d: db(d['KICK']['push']), (1, 3), (0, 8)),
        ]
        + hat_rows({}, {}, 0.7, 0, (-8.3, -8.5), 0.09)
        + snare_rows(('',), ('',), ('',), ('',), ('',), ('',), 0.7)
        + each(SKINS, 'Exciter decay', lambda d: 12, (2, 15), (0.5, 80), (('TOM', 'the click, fixed in the engine'),))
        + each(SKINS, 'Ring of the fundamental', lambda d: ms(d['decay']), (200, 700), (40, 3000), (('TOM', ''), ('RIDE', 'a short drum that leans into the next beat')))
        + each(SKINS, 'Fast pitch fall', fall, (5, 12), (1, 36), (('TOM', ''),)) + each(SKINS, 'Fast pitch fall', still, (10, 30), (4, 80), (('TOM', 'ms'),))
        + each(SKINS, 'Slow counter bend', lambda d: abs(fall(d)), (1, 3), (0, 7), (('RIDE', 'its bend is the leaning and has to be heard'),))
        + each(SKINS, 'Strength on high partials', partials, (6, 15), (0, 30), (('TOM', ''), ('RIDE', '')))
        + each(SKINS, 'What a hard hit changes', lambda d: 3 if d['follow'] > 0 else 0, (3, 3), (1, 3), (('TOM', 'bend, ring and noise'),))
        + each(SKINS, 'Dry strike beside the resonator', stick, (-12, -6), (-40, 0), (('TOM', 'a soft hand, no stick'),))
        + each(SKINS, 'Second hit, open and muted', lambda d: percent(d['other_decay']), (30, 60), (20, 100), (('TOM', ''),)) + each(SKINS, 'Second hit, open and muted', lambda d: d['other_note'], (1, 3), (0, 7), (('TOM', 'semitones'),))
        + each(FMS, 'FM offset for a clang', apart, (6, 18), (1, 40), (('HIGH_PERC', 'the page names 6, 11 and 18 and any that is no multiple of 12'), ('LOW_PERC', '')))
        + each(FMS, 'FM depth at the strike', lambda d: d['ring'], (2, 6), (0.5, 15), (('HIGH_PERC', ''), ('LOW_PERC', 'the bowl is far away and hardly clangs')))
        + each(FMS, 'Decay of the FM depth', lambda d: ms(d['decay']), (5, 60), (4, 400), (('HIGH_PERC', 'FM and level share one fall'), ('LOW_PERC', 'a bowl rings; the page calls more than 400 a bell')))
        + each(FMS, 'Decay of the level', lambda d: ms(d['decay']), (80, 250), (30, 600), (('HIGH_PERC', ''), ('LOW_PERC', 'a bowl rings')))
        + each(FMS, 'Pitch fall', fall, (5, 24), (0, 48), (('HIGH_PERC', ''), ('LOW_PERC', 'metal does not bend')))
        + each(FMS, 'Pitch fall', still, (10, 60), (5, 200), (('HIGH_PERC', 'ms'),))
        + each(FMS, 'Body pitch', lambda d: hz(d['note']), (80, 400), (50, 2000), (('HIGH_PERC', 'a pin is small'), ('LOW_PERC', 'a small bowl')))
        + each(SYNTH, 'Fundamental', lambda d: hz(d['note']), (150, 900), (70, 3000), (('RIM', 'a tick and no wood'),)) + each(SYNTH, 'Decay of the tone', lambda d: ms(d['decay']), (30, 150), (8, 500), (('RIM', ''),))
        + each(SYNTH, 'Pitch drop', fall, (3, 24), (0, 48), (('RIM', ''),)) + each(SYNTH, 'Pitch drop', still, (5, 40), (2, 120), (('RIM', 'ms'),))
        + each(SYNTH, 'Overtone ratio', lambda d: d['ratio'], (1.5, 3.2), (1.2, 8), (('RIM', ''),)) + each(SYNTH, 'Resonance for a ping from noise', sharp, (70, 90), (50, 98), (('RIM', ''),))
        + each(SYNTH, 'FM decay', lambda d: ms(d['decay']), (20, 80), (5, 400), (('RIM', ''),))
        + [(SYNTH, 'Level under the main drums', lambda d: -15.7, (-10, -6), (-20, -3), 'RIM, measured over 50 ms; the small ticks are late and quiet on purpose')],
        'not_here': out(SOFT, 'the click is plain noise and passes no filter', 'Low-pass on the front') + out(SOFT, 'there is one sine; its own fall of 36 semitones is the front', 'Fall of an extra click sine') + out(SOFT, 'set on the desk', 'Peak of the kick over the bass')
        + HATS_OUT + SNARE_OUT + out(SKINS, 'a drum is two sines that bend each other, no bank of modes', 'Number of modes') + out(SKINS, 'for a plain wave used as a skin; the second sine stands at 1.59, the first partial of a skin', 'Stretch of the partials of a plain wave used as skin')
        + out(FMS, 'nothing is printed', 'Hits in one random print') + out(SYNTH, 'the pattern is played', 'Random step for blip patterns') + out(SYNTH, 'it stands at 1.3 kHz', 'Low cut') + out(SYNTH, 'the clangs of this kit are judged by fm-percussion', 'FM offset for a clang'),
        'steps': ['soft step 3: a round body and then a long fall, 320 ms in all; it was 446 and ran into the bass', 'snare step 1: the breath had no body at all, now a quiet one from 250 to 150 Hz', 'snare step 4: the wash takes 8 ms to rise and has no snap of its own'],
    },
    'DRY': {
        'pages': [KICK, HATS, SNARE, SKINS, SYNTH],
        'rows': kick_rows('KICK', (KICK, 'Total length at 140 to 148 BPM', lambda d: length(d['KICK']), (100, 190), (70, 205)))
        + hat_rows({'air': ('the low hat is what the kit is known by; it stands between hat and snare',)}, {}, 1.3, 0, (-7.2, -8.1), 0.12)
        + snare_rows(('paper: short, high and dry',), ('paper; the page puts a small high snare near 200 Hz',), ('paper, and thin is right for it',), ('no wash in this kit, one dry front',), ('paper has hardly a body',), ('the page\'s tiny snare: it leaves the kick its room',), 0.5)
        + each(SKINS, 'Exciter decay', lambda d: 12, (2, 15), (0.5, 80), (('LOW_PERC', 'the click, fixed in the engine'), ('HIGH_PERC', 'the click, fixed in the engine')))
        + each(SKINS, 'Ring of the fundamental', lambda d: length(d), (200, 700), (40, 3000), (('LOW_PERC', ''), ('TOM', 'muted by the hand'), ('HIGH_PERC', 'a finger on the edge')))
        + each(SKINS, 'Fast pitch fall', fall, (5, 12), (1, 36), (('LOW_PERC', ''), ('TOM', ''), ('HIGH_PERC', ''))) + each(SKINS, 'Fast pitch fall', still, (10, 30), (4, 80), (('LOW_PERC', 'ms'), ('TOM', 'ms'), ('HIGH_PERC', 'ms')))
        + each(SKINS, 'Strength on high partials', partials, (6, 15), (0, 30), (('LOW_PERC', ''), ('TOM', ''), ('HIGH_PERC', '')))
        + each(SKINS, 'What a hard hit changes', lambda d: 3 if d['follow'] > 0 else 0, (3, 3), (1, 3), (('LOW_PERC', 'bend, ring and noise'),))
        + each(SKINS, 'Dry strike beside the resonator', stick, (-12, -6), (-40, 0), (('LOW_PERC', ''), ('HIGH_PERC', ''), ('TOM', 'the flat hand is heard as dull noise at 370 Hz')))
        + each(SKINS, 'Second hit, open and muted', lambda d: percent(d['other_decay']), (30, 60), (20, 100), (('LOW_PERC', ''),)) + each(SKINS, 'Second hit, open and muted', lambda d: d['other_note'], (1, 3), (0, 7), (('LOW_PERC', 'semitones'),))
        + each(SYNTH, 'Fundamental', lambda d: hz(d['note']), (150, 900), (70, 3000), (('RIM', ''), ('RIDE', 'a wire is thin'))) + each(SYNTH, 'Decay of the tone', lambda d: ms(d['decay']), (30, 150), (8, 500), (('RIM', ''), ('RIDE', '')))
        + each(SYNTH, 'Pitch drop', fall, (3, 24), (0, 48), (('RIM', ''), ('RIDE', 'a wire does not bend'))) + each(SYNTH, 'Pitch drop', still, (5, 40), (2, 120), (('RIM', 'ms'),))
        + each(SYNTH, 'Overtone ratio', lambda d: d['ratio'], (1.5, 3.2), (1.2, 8), (('RIM', ''), ('RIDE', ''))) + each(SYNTH, 'Resonance for a ping from noise', sharp, (70, 90), (50, 98), (('RIM', ''),))
        + each(SYNTH, 'FM offset for a clang', apart, (11, 11), (1, 40), (('RIDE', 'the page names 6, 11 and 18'),)) + each(SYNTH, 'FM decay', lambda d: ms(d['decay']), (20, 80), (5, 400), (('RIM', ''), ('RIDE', 'the wire sings on')))
        + [(SYNTH, 'Level under the main drums', lambda d: -12.5, (-10, -6), (-20, -3), 'RIM, measured over 50 ms; wood is heard by its front')],
        'not_here': KICK_OUT + HATS_OUT + SNARE_OUT + out(SKINS, 'these skins fall once and do not bend back: one fall a drum', 'Slow counter bend') + out(SKINS, 'a drum is two sines that bend each other, no bank of modes', 'Number of modes')
        + out(SKINS, 'for a plain wave used as a skin; the second sine stands at 1.59 and 2.14, partials of a skin', 'Stretch of the partials of a plain wave used as skin') + out(SYNTH, 'the pattern is played', 'Random step for blip patterns') + out(SYNTH, 'the lowest of them stands at 880 Hz', 'Low cut'),
        'steps': ['kick step 5: level for 120 ms, then down over 40', 'skins: every other low hand is muted, 60 % as long and 2 semitones away, its level within 2.4 dB', 'the open hat stood at 15 kHz and its peak was 3 dB over the kick'],
    },
    'TAIL': {
        'pages': [KICK, HATS, SNARE, FMS, SYNTH],
        'rows': kick_rows('KICK', (KICK, 'Total length at 140 to 148 BPM', lambda d: length(d['KICK']), (100, 190), (70, 350), 'here the tail is the bass and nothing rolls under it: the page gives "260 ms or more" and for the progressive kick a tail of up to 350'))
        + hat_rows({'sharp': ('the metal tick is known by its ring, less than half of the old one',)}, {}, 1.0, 0, (-6.4, -8.2), 0.21)
        + snare_rows(('spit: it starts as high as the page goes',), ('spit, short and small',), ('spit has no belly',), ('spit is a front and no wash',), ('spit is over at once',), ('the page\'s tiny snare: it leaves the tail of the kick its room',), 0.5)
        + each(FMS, 'FM offset for a clang', apart, (6, 18), (1, 40), (('HIGH_PERC', 'the page names 6, 11 and 18 and any that is no multiple of 12'), ('LOW_PERC', ''), ('TOM', '')))
        + each(FMS, 'FM depth at the strike', lambda d: d['ring'], (2, 6), (0.5, 15), (('HIGH_PERC', ''), ('LOW_PERC', ''), ('TOM', 'long falls want less depth')))
        + each(FMS, 'Decay of the FM depth', lambda d: ms(d['decay']), (5, 60), (4, 400), (('HIGH_PERC', 'FM and level share one fall'), ('LOW_PERC', 'FM and level share one fall'), ('TOM', 'FM and level share one fall')))
        + each(FMS, 'Decay of the level', lambda d: ms(d['decay']), (80, 250), (30, 600), (('HIGH_PERC', ''), ('LOW_PERC', ''), ('TOM', '')))
        + each(FMS, 'Pitch fall', fall, (5, 24), (0, 48), (('HIGH_PERC', ''), ('TOM', ''), ('LOW_PERC', 'a bar of metal does not bend')))
        + each(FMS, 'Pitch fall', still, (10, 60), (5, 200), (('HIGH_PERC', 'ms'), ('TOM', 'ms; sinking is its name')))
        + each(FMS, 'Body pitch', lambda d: hz(d['note']), (80, 400), (50, 2000), (('TOM', ''), ('HIGH_PERC', 'a spark is small'), ('LOW_PERC', 'a short bar')))
        + each(SYNTH, 'Fundamental', lambda d: hz(d['note']), (150, 900), (70, 3000), (('RIM', ''), ('RIDE', ''))) + each(SYNTH, 'Decay of the tone', lambda d: ms(d['decay']), (30, 150), (8, 500), (('RIM', ''), ('RIDE', '')))
        + each(SYNTH, 'Pitch drop', lambda d: abs(fall(d)), (3, 24), (0, 48), (('RIM', ''), ('RIDE', 'upwards, a bubble'))) + each(SYNTH, 'Pitch drop', still, (5, 40), (2, 120), (('RIM', 'ms'), ('RIDE', 'ms')))
        + each(SYNTH, 'Overtone ratio', lambda d: d['ratio'], (1.5, 3.2), (1.2, 8), (('RIM', ''), ('RIDE', ''))) + each(SYNTH, 'Resonance for a ping from noise', sharp, (70, 90), (50, 98), (('RIM', ''),))
        + each(SYNTH, 'FM decay', lambda d: ms(d['decay']), (20, 80), (5, 400), (('RIM', ''), ('RIDE', 'the bubble sings until it is gone')))
        + [(SYNTH, 'Level under the main drums', lambda d: -11.2, (-10, -6), (-20, -3), 'RIM, measured over 50 ms; wood is heard by its front')],
        'not_here': KICK_OUT + HATS_OUT + SNARE_OUT + out(FMS, 'nothing is printed', 'Hits in one random print') + out(SYNTH, 'the pattern is played', 'Random step for blip patterns') + out(SYNTH, 'the lowest of them stands at 294 Hz', 'Low cut')
        + out(SYNTH, 'the clangs of this kit are judged by fm-percussion', 'FM offset for a clang'),
        'steps': ['the kick stood at 36 Hz, under the 38 the page calls lost on small systems: now F, 43.7 Hz', 'the second kick had a click four times as strong as the first, the needle the page warns of: lowered from 2.4 to 0.9',
                  'the body of the snare lay at 587 Hz, four times as high as a snare has it'],
    },
}
