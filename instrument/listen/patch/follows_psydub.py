import math

from guide import hz, rest, peak, ms, percent, octaves, beat_hz, db, fall

BAR = 75


def force(p, strength=100):
    return 1 - p['press'] + p['press'] * 1.45 * (strength / 127) ** 2


def index(p, strength=100):
    return 5 * p['bite'] * force(p, strength)


def held(p):
    low = p['open_sustain']
    return (1 - p['strike']) * (0.4 + 0.6 * low) + p['strike'] * low


def opening(p, strength=100):
    v = strength / 127
    return (1 - p['press']) * (0.6 + 0.4 * v) + p['press'] * 1.2 * v


def by_strength(share):
    return 100 * (1 - share(40) / share(127))


def between(p):
    places = (-0.08, 0.5, -0.5, 0.31, -0.33, 0.17, -0.19)[:p['width']]
    return p['detune'] * (max(places) - min(places))


def turn(p):
    return beat_hz(p['beats'], BAR) if p.get('beats') else p['speed']


def dirt(p):
    return db(1 + 7 * p.get('dirt', 0) ** 2)


def first(d):
    return hz(d['note']) * (1 + d['drop'] + d['snap'])


def pitch(d, t):
    return hz(d['note']) * (1 + d['drop'] * 10 ** (-3 * t / d['drop_time']) + d['snap'] * 10 ** (-3 * t / 0.012))


def settled(d):
    return 1000 * max(t / 2000 for t in range(2000) if abs(12 * math.log2(pitch(d, t / 2000) / hz(d['note']))) > 0.5)


def under(d, level):
    return next(t / 2 for t in range(4000) if pitch(d, t / 2000) < level)


def length(d):
    return 1000 * d['decay'] * (3 + math.log10(1 + d['hold'])) / 3


def quick(d):
    return 12 * math.log2((1 + d['drop'] + d['snap']) / (1 + d['drop']))


def counter(d):
    return -12 * math.log2(1 + d['drop'])


def lower_edge(d):
    half = d['air_width'] / 2
    return hz(d['air']) * (math.sqrt(1 + half * half) - half)


def ringing(d):
    return 100 * (1 - d['air_width'] / math.sqrt(2))


def answer(d):
    struck = [1 - d['follow'] + d['follow'] * 1.45 * (v / 127) ** 2 for v in (40, 120)]
    return db(struck[1] / struck[0])


def strayed(d):
    return -db(1 - 0.3 * d['vary'])


CHORDS = 'a third of a chord of one bar at 75 BPM (3.2 s) is 1.07 s, the page asks for no more; '

DUB = {
    'Pluck layer level': 'the instrument plays no samples; the FM and the filter at the strike stand for the finger',
    'Rests': 'how it is played, not the patch',
    'Chorus mix, lows excluded': 'the instrument has no chorus; this voice is one oscillator stack in the middle',
}
MOUTH = {
    'Time from vowel to vowel, pad': 'a bass that speaks, not a pad',
    'Size shift of all peaks': 'a hand control; the patch stands at the size of the page, shift 0',
    'Delay mix on the voice': 'the echo is an effect of the desk',
    'Rate reduction mixed in for a robot': 'the instrument has no rate reduction in the voice, and this is a singer and no robot',
    'Third peak': 'the mouth has two peaks; the page lets the third be left out',
}
FMBASS = {'Feedback': 'the oscillator has no feedback input'}
SHAPES = {
    'Attack, bass and pluck': 'not a pluck; judged as a played, soft bass',
    'Attack and release, pad': 'a bass',
    'Decay of a rolling 16th': 'held notes, no roll',
    'Bite envelope on cutoff': 'one envelope opens the filter and the FM, and here it opens slowly; a bite is what this bass leaves out',
    'Decay, stab': 'a bass',
    'Release, short notes': 'notes of up to two beats; the 100 ms release is the letting go the sound is named for',
    'Swell on cutoff, drive and resonance': 'the page means 0.5 to 1 s for a pad or brass swell; the opening of this bass is judged by its own row',
    'Late layer (fundamental after breath, body after click)': 'one level envelope, no layers',
}
BENDS = {
    'Onset blip on a pluck or bell': 'not a pluck or bell',
    'Rise into a lead note': 'another gesture of the page; this sound is judged by its own row',
    'Slow scoop': 'another gesture of the page; this sound is judged by its own row',
    'Bend at the start of a bass': 'not a bass',
    'Whoop or siren': 'another gesture of the page; this sound is judged by its own row',
    'Squelch or zap depth': 'no squelch or zap',
    'Split of a kick sweep': 'a kick',
    'Octave effect on a one-shot': 'another gesture of the page; this sound is judged by its own row',
    'Attack transient as its own sine': 'needs a second sine with its own envelope, which the voice does not have',
    'Dive of a detuned stack': 'a fall over bars, no detuned stack here',
    'Punch on a saw lead': 'no saw lead with a punch',
}
BLOWN = {
    'Bow zigzag rate': 'blown, not bowed',
    'Bow fade-in': 'blown, not bowed',
    'Pitch and level flutter': 'the player shakes on purpose: a late vibrato stands in place of the flutter and is judged by lfo-shapes',
}
HISS = {
    'Exciter burst decay': 'the noise is a stream and strikes no resonator',
    'Filter for pings and zaps': 'neither ping nor zap; the one filter of the voice falls by 24 dB per octave',
    'Resonance for a tuned ping': 'the noise is a layer, not a ping',
    'Random step rate': 'no random pings',
    'Cutoff centre for random pings': 'no random pings',
    'Slow sweep over random steps': 'no random pings',
    'Loop length of recorded noise': 'the noise is made on the spot and has no loop',
    'Low cut after it': 'the voice has no high-pass; low cuts belong to the mix',
}
TURNS = {
    'Drift rate, pads': 'not a pad',
    'Movement inside a note': 'a pad, judged by its drift rate',
    'Rhythmic movement': 'the movement is no rhythm',
    'Sweeps and drawn paths': 'no drawn path',
    'Gate rate': 'no gate',
    'Edge of a volume gate': 'no gate',
}
ACID = {
    'Imitated slide by a pitch curve': 'the slide is a real one',
    'Delay': 'the echo is an effect of the desk',
    'Low cut when a bass plays': 'belongs to the mix',
    'Second envelope for accents': 'the voice has one filter envelope; strength itself opens it further',
    'Soft dip against bite': 'belongs to the mix',
}
CHANCE = {
    'Clock of the steps': 'the new value comes with each note, not from a clock',
    'Spread on cutoff': 'the page means a random line on one note; here equal notes stay relatives, see the difference between equal strikes',
    'Spread on FM amount': 'the page means a random line on one note; here it goes with the small difference between equal strikes',
    'Spread on pitch (effects only)': 'effects only; the pitch stands still',
    'Chance that a note plays': 'how it is played, not the patch',
}
ZAPS = {
    'Pitch fall, laser': 'it rises, a whoop and no laser',
    'Fall time, laser': 'it rises, a whoop and no laser; the time stands under pitch-envelopes',
    'Octave-jump zap, depth': 'one smooth rise, no steps of octaves',
    'Resonance on noise': 'plain tones, no noise',
    'Echo time as a tone': 'the echo is an effect of the desk',
    'Low cut': 'the voice has no high-pass, the cut belongs to the mix; measured, what lies below 150 Hz is 31 dB under the whole',
    'Zaps in a phrase': 'how it is played, not the patch',
}
DUBBED = {
    'Delay time': 'the echo is an effect of the desk',
    'Delay feedback': 'the echo is an effect of the desk',
    'Low cut in the delay loop': 'the echo is an effect of the desk',
    'Reverb rise for a blooming stab': 'the reverb is an effect of the desk, and this stab is cut clean and does not bloom',
}
TOUCH = {
    'Accent, normal, ghost (0 to 127)': 'how it is played, not the patch',
    'Fundamental of the first bass note after the kick': 'not a bass',
    'Level of a ghost 16th in a half roll': 'how it is played, not the patch',
    'Pitch blip opened by velocity': 'the string is struck without a pitch blip',
    'Velocity to ring time (comb feedback)': 'the voice has no comb; strength does not reach the decay',
}
PEAKS = {
    'Rolling bass': 'a stab',
    'Acid and squelch': 'a deep stab; the swell of the peak has its own row',
    'High-pass in front of a fold or drive': 'the voice has no high-pass',
    'High-pass behind the drive': 'the voice has no high-pass',
    'Phaser-type filter for a robotic lead': 'not a phaser filter',
    'Ping from noise': 'no noise in it',
    'Filter as the oscillator of a kick': 'not a kick',
}
PAD = {
    'Overtone sine level': 'the voice has no separate sines on the 2nd and 3rd harmonic',
    'Low cut': 'the voice has no high-pass; the cut belongs to the mix',
    'Reverb mix': 'the reverb is an effect of the desk',
}


def missing(page, all_of, *judged):
    return [(page, setting, why) for setting, why in all_of.items() if setting not in judged]


def one_way(excuse=''):
    return ('random-per-note', 'Amount of full random', lambda p: 100.0 if p['vary'] > 0 else 0.0, (100, 100), (0, 150), excuse)


def equals():
    return [
        ('random-per-note', 'Difference between equal strikes', lambda p: 8 * p['vary'], (2, 5), (1, 12)),
        ('random-per-note', 'Difference between equal strikes', lambda p: -db(1 - 0.2 * p['vary']), (0, 3), (0, 6)),
        one_way(),
    ]


def wanders():
    return [
        ('random-per-note', 'Slow wander inside a held note', lambda p: p['wander'], (1, 9), (0.5, 34)),
        ('random-per-note', 'Slow wander inside a held note', lambda p: p['wander_speed'], (0.3, 2), (0.3, 2)),
    ]


def dubbed(note, uneven='Unevenness of the chord notes (level, filter and start differ, see staggered-voice-pad)'):
    return [
        ('dub-chords', 'Decay', lambda p: ms(p['decay']), (150, 350), (60, 1000)),
        ('dub-chords', 'Cutoff', lambda p: rest(p, note), (500, 1500), (250, 4000)),
        ('dub-chords', 'Resonance', lambda p: percent(p['resonance']), (20, 45), (0, 70)),
        ('dub-chords', uneven, lambda p: 0 if p['mono'] else percent(p['uneven']), (35, 60), (0, 70)),
    ]


def padded(moves, attack, why, depth=lambda p: percent(p['motion_shape'] * p['motion'])):
    return [
        ('evolving-pad', 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), CHORDS + why),
        ('evolving-pad', 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
        *moves,
        ('evolving-pad', 'Table or tone movement depth', depth, (15, 40), (5, 80)),
        ('evolving-pad', 'Unison detune', between, (8, 18), (3, 35)),
        ('evolving-pad', 'Fade-in of the movement', lambda p: p['grow'], (0.5, 2), (0, 8)),
        ('evolving-pad', 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
    ]


SLOW = [
    ('evolving-pad', 'Movement rate', turn, (0.03, 0.2), (0.005, 0.5)),
    ('evolving-pad', 'Movement rate', lambda p: p['wander_speed'], (0.03, 0.2), (0.005, 0.5)),
]
BREATHES = [
    ('lfo-shapes', 'Drift rate, pads', turn, (0.03, 0.2), (0.005, 0.5)),
    ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8)),
    ('lfo-shapes', 'Depth of a slow LFO on cutoff', lambda p: p['motion_open'] * p['motion'], (4, 12), (1, 72)),
]
SHAKES = [
    ('lfo-shapes', 'Movement inside a note', turn, (4, 7), (0.05, 12)),
    ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8)),
    ('lfo-shapes', 'Depth of a slow LFO on cutoff', lambda p: p['motion_open'] * p['motion'], (4, 12), (1, 72)),
]

KNOCK = 'every strike carries its tick on a fixed curve of 12 ms to a thousandth; 20 dB down after 4 ms'
SUNG = 'fixed in the instrument: a drum body opens at once, the page finds no harm but a click, and the soft kick has hardly any'


def kick(tail, light=None):
    return [
        ('goa-and-soft-kicks', 'Start of the sweep', lambda d: first(d['KICK']), (250, 900), (120, 2000)),
        ('goa-and-soft-kicks', 'Time to the resting pitch', lambda d: settled(d['KICK']), (80, 140), (50, 220)),
        ('goa-and-soft-kicks', 'Tail length', lambda d: length(d['KICK']), (180, 320), (120, 500), tail),
        ('goa-and-soft-kicks', 'Attack of the body', lambda d: 0.0, (1, 4), (0, 10), SUNG),
        ('goa-and-soft-kicks', 'Soft saturation', lambda d: db(d['KICK']['push']), (1, 3), (0, 8)),
        ('kick-synthesis', 'Resting pitch', lambda d: hz(d['KICK']['note']), (43, 55), (38, 65)),
        ('kick-synthesis', 'Start of the sweep', lambda d: first(d['KICK']), (250, 800), (150, 16000)),
        ('kick-synthesis', 'Time to fall under 200 Hz', lambda d: under(d['KICK'], 200), (12, 25), (5, 50), light or ''),
        ('kick-synthesis', 'Time to the resting pitch', lambda d: settled(d['KICK']), (40, 60), (30, 160), 'the soft kick of goa-and-soft-kicks wants 80 to 140 ms'),
        ('kick-synthesis', 'Level attack of the body', lambda d: 0.0, (0, 2), (0, 8)),
        ('kick-synthesis', 'Click or original transient on top', lambda d: 12.0 if d['KICK']['click'] else 0.0, (3, 10), (0, 25), KNOCK),
        ('kick-synthesis', 'Unevenness from hit to hit', lambda d: d['KICK']['vary'], (0, 0), (0, 0)),
    ]


def second_kick():
    return [
        ('kick-synthesis', 'Resting pitch', lambda d: hz(d['KICK_SHORT']['note']), (43, 55), (38, 65)),
        ('kick-synthesis', 'Start of the sweep', lambda d: first(d['KICK_SHORT']), (250, 800), (150, 16000)),
        ('kick-synthesis', 'Time to the resting pitch', lambda d: settled(d['KICK_SHORT']), (40, 60), (30, 160)),
        ('kick-synthesis', 'Unevenness from hit to hit', lambda d: d['KICK_SHORT']['vary'], (0, 0), (0, 0)),
    ]


KICKS = [
    ('goa-and-soft-kicks', 'Low-pass on the front', 'the tick has no filter of its own; on these kicks it lies far under the body'),
    ('goa-and-soft-kicks', 'Fall of an extra click sine', 'one sine for each drum'),
    ('goa-and-soft-kicks', 'Peak of the kick over the bass', 'belongs to the mix; kits.py holds every bass between 2 dB over and 6 dB under every kick'),
    ('kick-synthesis', 'Total length at 140 to 148 BPM', 'these kits stand at 69 to 86 BPM without a rolling bass; the tail is judged by goa-and-soft-kicks'),
    ('kick-synthesis', 'Dip after the click', 'the drum has one level curve without points; a soft kick wants no dip or a shallow one'),
]


def hats(closed, opened, jump):
    return [
        ('hi-hats-and-noise', 'High-pass', lambda d: hz(d['CLOSED_HAT']['air']), (6000, 9000), (2000, 12000)),
        ('hi-hats-and-noise', 'High-pass', lambda d: hz(d['OPEN_HAT']['air']), (6000, 9000), (2000, 12000)),
        ('hi-hats-and-noise', 'Resonance at the high-pass', lambda d: ringing(d['CLOSED_HAT']), (10, 25), (0, 50)),
        ('hi-hats-and-noise', 'Resonance at the high-pass', lambda d: ringing(d['OPEN_HAT']), (10, 25), (0, 50)),
        ('hi-hats-and-noise', 'Closed decay', lambda d: ms(d['CLOSED_HAT']['air_decay']), (20, 60), (5, 120)),
        ('hi-hats-and-noise', 'Open decay', lambda d: ms(d['OPEN_HAT']['air_decay']), (150, 350), (100, 800)),
        ('hi-hats-and-noise', 'Level spread', lambda d: strayed(d['CLOSED_HAT']), (1, 3), (0, 12)),
        ('hi-hats-and-noise', 'Level spread', lambda d: strayed(d['OPEN_HAT']), (1, 3), (0, 12)),
        ('hi-hats-and-noise', 'Likeness of neighbouring hits', lambda d: jump, (0, 0.95), (0, 0.95), 'measured'),
        ('hi-hats-and-noise', 'Level against the kick', lambda d: closed, (-14, -8), (-24, -5), 'measured; kits.py lets no hat lie more than 24 dB under the kick over 50 ms, and at -8 dB of peak this short burst would'),
        ('hi-hats-and-noise', 'Level against the kick', lambda d: opened, (-14, -8), (-24, -5), 'measured; the jingles would fall under the closed hat, which kits.py keeps up'),
    ]


HATS = [
    ('hi-hats-and-noise', 'Random step on tone and pan', 'every hit takes a new value by itself; the drum has no step clock and no random place'),
    ('hi-hats-and-noise', 'Pan spread', 'each drum has one fixed place, the instrument has no random place'),
    ('hi-hats-and-noise', 'Narrow dip in an open hat', 'belongs to the mix'),
    ('hi-hats-and-noise', 'Lateness of every second sixteenth', 'how it is played, not the kit'),
]


def snare(pitch_why, total_why, apart, ends=150):
    return [
        ('snare-synthesis', 'Body pitch', lambda d: round(first(d['SNARE'])), (250, 250), (180, 350), pitch_why),
        ('snare-synthesis', 'Body pitch', lambda d: round(hz(d['SNARE']['note'])), (150, 150), (90, 200), pitch_why),
        ('snare-synthesis', 'Time of the fall', lambda d: settled(d['SNARE']), (20, 50), (8, 120)),
        ('snare-synthesis', 'Body length', lambda d: length(d['SNARE']), (80, 160), (40, 300)),
        ('snare-synthesis', 'Click length', lambda d: 12.0, (2, 8), (0.5, 20), KNOCK),
        ('snare-synthesis', 'High-pass on the noise layers', lambda d: lower_edge(d['SNARE']), (300, 800), (150, 2000)),
        ('snare-synthesis', 'Attack of the wash', lambda d: ms(d['SNARE']['air_attack']), (5, 15), (0, 40)),
        ('snare-synthesis', 'Total length', lambda d: max(ms(d['SNARE']['air_decay']), length(d['SNARE'])), (150, 300), (80, 700), total_why),
        ('snare-synthesis', 'Drive over the sum', lambda d: db(d['SNARE']['push']), (3, 9), (0, 24)),
        ('snare-synthesis', 'Differences between hits', lambda d: apart, (0, 3), (0, 3), 'measured'),
    ]


SNARES = [
    ('snare-synthesis', 'Dip in the noise layer after the hit', 'the noise has one rise and one fall, no dip can be drawn'),
    ('snare-synthesis', 'Transposition of the tonal part of a found hit', 'made from a tone and noise, not from a found hit'),
]


def skin(drum, glides=True, glide_why='', ring_why='', pair_why='the open and muted pair is left to the low hand, so that the kit has one and not three drums that change by themselves'):
    rows = [
        ('physical-drums', 'Exciter decay', lambda d: 12.0, (2, 15), (0.5, 80)),
        ('physical-drums', 'Ring of the fundamental', lambda d: length(d[drum]), (200, 700), (40, 3000), ring_why),
        ('physical-drums', 'Fast pitch fall', lambda d: quick(d[drum]), (5, 12), (1, 36)),
        ('physical-drums', 'Strength on high partials', lambda d: answer(d[drum]), (6, 15), (0, 30)),
        ('physical-drums', 'What a hard hit changes', lambda d: 3 if d[drum]['follow'] > 0 else 0, (3, 3), (1, 3)),
        ('physical-drums', 'Dry strike beside the resonator', lambda d: db(0.5 * d[drum]['click']), (-12, -6), (-40, 0)),
        ('physical-drums', 'Second hit, open and muted', lambda d: percent(d[drum]['other_decay'] or 1), (30, 60), (20, 100), pair_why),
    ]
    if glides:
        rows += [('physical-drums', 'Slow counter bend', lambda d: counter(d[drum]), (1, 3), (0, 7), glide_why),
                 ('physical-drums', 'Slow counter bend', lambda d: ms(d[drum]['drop_time']), (150, 500), (0, 1000))]
    return rows


SKINS = [
    ('physical-drums', 'Number of modes', 'the body is a sine bent by a second one (FM), not a bank of modes'),
    ('physical-drums', 'Stretch of the partials of a plain wave used as skin', 'no stretched wave; the partials come from the FM ratio'),
]


def wood(drum, under_kick, decay_why='', note_why=''):
    return [
        ('synth-percussion', 'Fundamental', lambda d: hz(d[drum]['note']), (150, 900), (70, 3000), note_why),
        ('synth-percussion', 'Decay of the tone', lambda d: length(d[drum]), (30, 150), (8, 500), decay_why),
        ('synth-percussion', 'Pitch drop', lambda d: fall(d[drum]), (3, 24), (0, 48)),
        ('synth-percussion', 'Pitch drop', lambda d: settled(d[drum]), (5, 40), (2, 120)),
        ('synth-percussion', 'Overtone ratio', lambda d: d[drum]['ratio'], (1.5, 3.2), (1.2, 8)),
        ('synth-percussion', 'Level under the main drums', lambda d: under_kick, (-10, -6), (-20, -3), 'measured'),
    ]


WOODS = [
    ('synth-percussion', 'Resonance for a ping from noise', 'struck tone, no ping from noise'),
    ('synth-percussion', 'FM offset for a clang', 'wood and no clang; the ratio of the FM is judged as the overtone ratio'),
    ('synth-percussion', 'FM decay', 'the FM of a drum falls with its level, so it lasts as long as the tone and is judged there'),
    ('synth-percussion', 'Random step for blip patterns', 'how it is played, not the kit'),
    ('synth-percussion', 'Low cut', 'the drum has no high-pass and nothing under its own fundamental; the cut belongs to the mix'),
]

RIDES = 'RIDE and SHAKER: the guide has no page for a cymbal or a shaker, so they are not judged'

FOLLOWS = {
    'ROUND SINGER': {
        'pages': ['dub-bass', 'formants-and-vowels'],
        'rows': [
            ('dub-bass', 'Level attack', lambda p: ms(p['attack']), (5, 10), (2, 30)),
            ('dub-bass', 'Filter attack', lambda p: ms(p['open_attack']), (10, 20), (3, 80)),
            ('dub-bass', 'Base cutoff', lambda p: rest(p, 38), (100, 250), (60, 500)),
            ('dub-bass', 'Glide', lambda p: ms(p['glide']), (60, 100), (30, 250)),
            ('dub-bass', 'Final width', lambda p: percent(0.7 * p['spread'] * (1 - p['vowel'])), (0, 0), (0, 15)),
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            ('formants-and-vowels', 'Time from vowel to vowel, speech', lambda p: p['mouth_time'], (0.1, 1), (0.04, 2)),
            ('formants-and-vowels', 'Q of each peak (centre divided by width)', lambda p: 1 / 0.12, (6, 12), (3, 30)),
            ('formants-and-vowels', 'Glide of a singing lead', lambda p: ms(p['glide']), (120, 120), (40, 500), 'a bass and no lead: dub-bass wants 60 to 100 ms'),
        ],
        'not_here': missing('dub-bass', DUB) + missing('formants-and-vowels', MOUTH),
        'steps': [
            'dub-bass 3, level decay about 500 ms to 60 %: the level now sinks from full to 70 % in 1.2 s, slower than the page, because this bass carries the tune in held notes',
            'dub-bass 6, 2 to 4 dB of drive: push 1.3 is 2.3 dB',
            'dub-bass 1, same start point of the wave: a tied note may not restart here or the slide would be struck again, so the wave runs free between notes',
            'formants 5, no key tracking of the peaks: the mouth stands still while the note moves',
            'formants, bass without weight: a sine sub an octave below goes round the mouth',
        ],
    },
    'DEEP REST': {
        'pages': ['fm-bass', 'envelopes'],
        'rows': [
            ('fm-bass', 'Modulator ratio', lambda p: p['ratio'], (1, 2), (0.5, 4), 'measured limit of gate.py: at 2 the fundamental at 61 Hz stands 15.7 dB over its neighbours (12 allowed), at 1 the sound is 4.5 from ROUND (5 needed); 3 is whole and stays in tune'),
            ('fm-bass', 'Modulation index at the peak', index, (2, 4), (0.5, 10)),
            ('fm-bass', 'Modulation decay', lambda p: ms(p['open_decay']), (30, 80), (10, 300), 'the thing of this sound is a bloom: it has to be heard to sink again under a note of two beats'),
            ('fm-bass', 'Sustained modulation', lambda p: percent(held(p)), (0, 10), (0, 60), 'measured limit of gate.py: without it the fundamental stands 13.8 dB over its neighbours (12 allowed); and a hollow tone held for two beats is the job'),
            ('fm-bass', 'Pitch blip', lambda p: p['bend'], (1, 3), (0, 7), 'it blooms from a soft front and is not struck; the page finds no harm at this end'),
            ('fm-bass', 'Phase randomness', lambda p: 0 if p['restart'] else 100, (0, 0), (0, 5)),
            ('envelopes', 'Attack, played or soft bass', lambda p: ms(p['attack']), (5, 20), (2, 60)),
            ('envelopes', 'Filter attack for a bass that opens late', lambda p: ms(p['open_attack']), (60, 150), (30, 250)),
        ],
        'not_here': missing('fm-bass', FMBASS) + missing('envelopes', SHAPES),
        'steps': [
            'fm-bass, clean floor: a plain sine on the root lies beside the FM pair, now always in step with it',
            'fm-bass 7, 2 to 6 dB of soft clipping: push 1.6 is 4.1 dB',
            'fm-bass 5, strength opens the depth: press 0.8',
        ],
    },
    'LOW TIDE': {
        'pages': ['dub-bass', 'pitch-envelopes'],
        'rows': [
            ('dub-bass', 'Level attack', lambda p: ms(p['attack']), (5, 10), (2, 30)),
            ('dub-bass', 'Filter attack', lambda p: ms(p['open_attack']), (10, 20), (3, 80), 'the dark mouth that opens is the thing of this sound; measured: at 20 ms it is only 4.2 from HOLLOW (5 needed), at 50 ms 5.1'),
            ('dub-bass', 'Base cutoff', lambda p: rest(p, 33), (100, 250), (60, 500)),
            ('dub-bass', 'Glide', lambda p: ms(p['glide']), (60, 100), (30, 250)),
            ('dub-bass', 'Final width', lambda p: percent(0.7 * p['spread']), (0, 0), (0, 15)),
            ('pitch-envelopes', 'Bend at the start of a bass', lambda p: ms(p['bend_time']), (15, 100), (0.5, 160), 'the slow slide into the note is the thing of this sound; slow tempo carries more, and 0.16 s is the end of the range'),
        ],
        'not_here': missing('dub-bass', DUB) + missing('pitch-envelopes', BENDS, 'Bend at the start of a bass'),
        'steps': [
            'pitch-envelopes 4, scoop from 2 to 7 semitones below: it starts 2 below and is within a quarter tone after 30 ms',
            'dub-bass 3, filter decay 300 to 600 ms: 600 ms; sustain 30 %: 50 %, because the mouth stays open while it waits',
            'dub-bass 3, level sustain 60 %, release 60 to 120 ms: 60 %, 90 ms',
            'dub-bass 6, 2 to 4 dB of drive: none was added, it would bring the sound nearer to HOLLOW',
        ],
    },
    'FALLING': {
        'pages': ['fm-bass', 'pitch-envelopes'],
        'rows': [
            ('fm-bass', 'Modulator ratio', lambda p: p['ratio'], (1, 2), (0.5, 4)),
            ('fm-bass', 'Modulation index at the peak', index, (2, 4), (0.5, 10)),
            ('fm-bass', 'Modulation decay', lambda p: ms(p['open_decay']), (30, 80), (10, 300)),
            ('fm-bass', 'Sustained modulation', lambda p: percent(held(p)), (0, 10), (0, 60), 'measured limit of gate.py: at 8 % the fundamental at 67 Hz stands 21 dB over its neighbours (12 allowed), and nothing of the note is left on small speakers'),
            ('fm-bass', 'Phase randomness', lambda p: 0 if p['restart'] else 100, (0, 0), (0, 5)),
            ('pitch-envelopes', 'Bend at the start of a bass', lambda p: ms(p['bend_time']), (15, 100), (0.5, 160)),
        ],
        'not_here': missing('fm-bass', FMBASS) + [('fm-bass', 'Pitch blip', 'the fall of a third is no blip but the gesture of the sound; judged by pitch-envelopes')]
        + missing('pitch-envelopes', BENDS, 'Bend at the start of a bass'),
        'steps': [
            'pitch-envelopes, the curve must end on the note: it is within a quarter tone after 30 ms and ends on it',
            'fm-bass 3, sustain 60 % for a held bass: 65 %',
            'fm-bass 7, 2 to 6 dB of soft clipping: push 1.4 is 2.9 dB',
        ],
    },
    'SCOOPED': {
        'pages': ['bowed-and-blown-tones', 'noise-as-a-source', 'pitch-envelopes', 'lfo-shapes'],
        'rows': [
            ('bowed-and-blown-tones', 'Onset of the fundamental', lambda p: ms(p['attack']), (200, 750), (20, 1500), 'breath and tone share one level envelope: a slower one would hold back the breath, which the page wants at once'),
            ('bowed-and-blown-tones', 'Breath level', lambda p: -16.0, (-25, -15), (-40, -6), 'measured'),
            ('bowed-and-blown-tones', 'Glide', lambda p: ms(p['glide']), (40, 120), (10, 400)),
            ('bowed-and-blown-tones', 'Slow drift of colour', lambda p: p['wander_speed'], (0.1, 0.5), (0.02, 1.5)),
            ('bowed-and-blown-tones', 'Register, reed', lambda p: 72, (48, 72), (36, 84)),
            ('bowed-and-blown-tones', 'Harmonics in the tone layer', lambda p: 2, (1, 2), (1, 8), 'measured: two partials within 20 dB, as the page has it for a flute'),
            ('noise-as-a-source', 'Resonance for a tuned ping', lambda p: percent(p['resonance']), (70, 90), (50, 98)),
            ('noise-as-a-source', 'Noise layer under a tone', lambda p: 16.0, (12, 24), (6, 36), 'measured'),
            ('noise-as-a-source', 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
            ('pitch-envelopes', 'Slow scoop', lambda p: ms(p['bend_time']), (420, 420), (150, 700)),
            *SHAKES,
        ],
        'not_here': missing('bowed-and-blown-tones', BLOWN) + missing('noise-as-a-source', HISS, 'Resonance for a tuned ping')
        + missing('pitch-envelopes', BENDS, 'Slow scoop') + missing('lfo-shapes', TURNS, 'Movement inside a note'),
        'steps': [
            'lfo-shapes, vibrato of 10 to 40 cents at 4 to 7 Hz: 33 cents at 5.1 Hz, late',
            'pitch-envelopes, 2 to 7 semitones below: 2.2',
            'bowed 4, only a new phrase gets the blown start: the voice strikes a tied note again, which the patch cannot split between breath and tone',
        ],
    },
    'DUB REED': {
        'pages': ['bowed-and-blown-tones', 'pitch-envelopes', 'lfo-shapes'],
        'rows': [
            ('bowed-and-blown-tones', 'Onset of the fundamental', lambda p: ms(p['attack']), (200, 750), (20, 1500), 'a tongued reed that answers the bass in short phrases; breath and tone share one level envelope, a slower one would hold back the breath'),
            ('bowed-and-blown-tones', 'Breath level', lambda p: -24.1, (-25, -15), (-40, -6), 'measured'),
            ('bowed-and-blown-tones', 'Glide', lambda p: ms(p['glide']), (40, 120), (10, 400)),
            ('bowed-and-blown-tones', 'Slow drift of colour', lambda p: p['wander_speed'], (0.1, 0.5), (0.02, 1.5)),
            ('bowed-and-blown-tones', 'Register, reed', lambda p: 67, (48, 72), (36, 84)),
            ('bowed-and-blown-tones', 'Harmonics in the tone layer', lambda p: 3, (4, 4), (1, 8), 'measured: three partials within 20 dB at 392 Hz; the fourth lies 32 dB down, and the band that makes the reed nasal is a good part of that'),
            ('pitch-envelopes', 'Slow scoop', lambda p: ms(p['bend_time']), (420, 420), (150, 700)),
            *SHAKES,
        ],
        'not_here': missing('bowed-and-blown-tones', BLOWN) + missing('pitch-envelopes', BENDS, 'Slow scoop') + missing('lfo-shapes', TURNS, 'Movement inside a note'),
        'steps': [
            'lfo-shapes, vibrato of 10 to 40 cents at 4 to 7 Hz: 40 cents at 4 Hz, late',
            'pitch-envelopes, 2 to 7 semitones below: 2.5',
        ],
    },
    'DELAY WHIP': {
        'pages': ['acid-lead', 'random-per-note'],
        'rows': [
            ('acid-lead', 'Rest cutoff', lambda p: rest(p, 62), (200, 500), (80, 1500), 'measured limit of gate.py: at 480 Hz the envelope dial jumps 7.8 dB (6 allowed); the page lets it go up with the register'),
            ('acid-lead', 'Resonance', lambda p: percent(p['resonance']), (65, 85), (40, 98)),
            ('acid-lead', 'Envelope depth on cutoff', lambda p: octaves(p['contour'] * opening(p)), (2, 4), (1, 6)),
            ('acid-lead', 'Envelope decay', lambda p: ms(p['open_decay']), (340, 340), (40, 1000)),
            ('acid-lead', 'Resonance swell', lambda p: percent(p['squelch']), (25, 50), (0, 70)),
            ('acid-lead', 'Resonance swell', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500)),
            ('acid-lead', 'Slide time', lambda p: ms(p['glide']), (50, 90), (20, 220)),
            ('acid-lead', 'Drive after the filter', dirt, (6, 18), (0, 30)),
            *equals(), *wanders(),
        ],
        'not_here': missing('acid-lead', ACID) + missing('random-per-note', CHANCE),
        'steps': ['acid-lead 3, attack 0: the throat opens over 70 ms, because a mouth that opens and closes is the thing of this sound'],
    },
    'CHIRP': {
        'pages': ['zaps', 'pitch-envelopes'],
        'rows': [
            ('zaps', 'Whoop, siren type', lambda p: abs(p['bend']), (24, 24), (12, 36)),
            ('zaps', 'Step rate of random blips', lambda p: p.get('beats', 0) / 4, (1 / 16, 1 / 16), (1 / 32, 1 / 8), 'the sound is gone after about two sixteenths: on 1/16 it would have one hook and nothing to say after the leap'),
            ('pitch-envelopes', 'Whoop or siren', lambda p: ms(p['bend_time']), (200, 600), (80, 2000)),
        ],
        'not_here': missing('zaps', ZAPS) + missing('pitch-envelopes', BENDS, 'Whoop or siren'),
        'steps': [
            'zaps, a new random value and always locked to the clock: the hooks ran free at 23 Hz and now step with the tempo',
            'zaps 3, attack 0 to 2 ms: 4 ms, because it starts two octaves down on a plain tone and must not click',
        ],
    },
    'DUB ORGAN': {
        'pages': ['dub-chords', 'random-per-note'],
        'rows': [*dubbed(55), *equals(), *wanders()],
        'not_here': missing('dub-chords', DUBBED) + missing('random-per-note', CHANCE),
        'steps': [
            'dub-chords 2: attack 3 ms, sustain 15 %, release 60 ms; 3: the filter opens by 1.7 octaves and falls in 180 ms',
            'dub-chords, organ dub: two pulses an octave apart, uneven by half',
        ],
    },
    'CLAV COMP': {
        'pages': ['fm-pluck', 'velocity-and-ghost-notes'],
        'rows': [
            ('fm-pluck', 'Ratio', lambda p: p['ratio'], (4, 4), (0.25, 14)),
            ('fm-pluck', 'Index at the hit', index, (1, 2.5), (0.3, 5)),
            ('fm-pluck', 'Decay of the modulation', lambda p: ms(p['open_decay']), (50, 110), (3, 250)),
            ('fm-pluck', 'Level decay', lambda p: ms(p['decay']), (90, 180), (40, 2000)),
            ('fm-pluck', 'Filter decay against level decay', lambda p: percent(p['open_decay'] / p['decay']), (60, 60), (30, 90)),
            ('fm-pluck', 'Velocity to depth', lambda p: by_strength(lambda v: force(p, v)), (40, 80), (0, 100)),
            ('velocity-and-ghost-notes', 'Velocity to level', lambda p: 2.9, (4, 8), (0, 14), 'measured; the page asks for about 2.5 dB when the tone answers clearly, and it does: 3.7 between strength 40 and 120'),
            ('velocity-and-ghost-notes', 'Velocity to envelope depth on cutoff or FM', lambda p: by_strength(lambda v: opening(p, v)), (40, 100), (20, 100)),
            ('velocity-and-ghost-notes', 'Strength to a noise or grit layer', lambda p: by_strength(lambda v: 0.35 + 0.65 * v / 127), (40, 40), (20, 80), 'the noise of the pick follows strength only through the level, and that law is fixed in the instrument'),
        ],
        'not_here': missing('velocity-and-ghost-notes', TOUCH),
        'steps': [
            'fm-pluck, ratio: of its two sweet values 4 is taken, which adds only odd harmonics, as a string does that is picked up near its middle; 1/2 would put a tone an octave under every chord note',
            'fm-pluck, no clank that stays: the FM now falls to a tenth on its way',
            'fm-pluck 5, little resonance: 40 % where it had 55 %, because the nasal string is this sound',
            'fm-pluck 4, sustain 0: 20 % is kept, gate.py measures a jump of 13 dB on the filter dial without it',
        ],
    },
    'ORGAN BUBBLE': {
        'pages': ['dub-chords', 'resonance'],
        'rows': [
            *dubbed(52),
            ('resonance', 'Colour on a pad or deep stab', lambda p: percent(p['resonance']), (10, 30), (0, 45)),
            ('resonance', 'Extra resonance by its own envelope', lambda p: percent(p['squelch']), (25, 50), (10, 70)),
            ('resonance', 'Extra resonance by its own envelope', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500)),
            ('resonance', 'Highest peak in a finished sound', lambda p: 7.7, (0, 12), (0, 18), 'measured'),
        ],
        'not_here': missing('dub-chords', DUBBED) + missing('resonance', PEAKS),
        'steps': ['dub-chords 2: sustain 15 %, release 60 ms; attack 10 ms where the page has 1 to 5, because the bubble is blown and not struck'],
    },
    'SKANK': {
        'pages': ['dub-chords', 'random-per-note'],
        'rows': [*dubbed(62), *equals(), *wanders()],
        'not_here': missing('dub-chords', DUBBED) + missing('random-per-note', CHANCE),
        'steps': [
            'dub-chords 1, a chord: it was a one-voice patch that played only the last key of a chord, now every key sounds',
            'dub-chords 2: attack 5 ms, sustain 15 %; release 50 ms where the page has 60 to 200, because it is cut clean',
        ],
    },
    'DEEP BANK': {
        'pages': ['evolving-pad', 'lfo-shapes'],
        'rows': padded(SLOW, 1, 'measured limit of gate.py: from 1.5 s on the envelope dial jumps 6.3 dB (6 allowed)') + BREATHES,
        'not_here': missing('evolving-pad', PAD) + missing('lfo-shapes', TURNS, 'Drift rate, pads'),
        'steps': [
            'evolving-pad, below 120 Hz the sides at least 20 dB under the middle: measured 21 dB',
            'evolving-pad, no two movements alike: one turn in 8 beats (0.16 Hz at 75 BPM) and a wander at 0.11 Hz',
            'evolving-pad 5, half key tracking, 300 to 600 Hz at rest: track 0.5, 480 Hz at note 43',
        ],
    },
    'STEPPING': {
        'pages': ['evolving-pad', 'random-per-note'],
        'rows': padded(
            [('evolving-pad', 'Movement rate', lambda p: p['wander_speed'], (0.03, 0.2), (0.005, 0.5), 'random-per-note wants the wander inside a held note at 0.3 to 2 Hz, and the steps lie over it')],
            1, 'each key has to speak soon enough for its steps to be heard', lambda p: percent(p['motion_bite'] * p['motion'])) + [
            ('random-per-note', 'Clock of the steps', lambda p: p.get('beats', 0) / 4, (1 / 16, 1 / 16), (1 / 32, 1 / 2), 'slow steps are the job of this pad: a half note is the slow end of the page'),
            ('random-per-note', 'Spread on cutoff', lambda p: 2 * p['motion_open'] * p['motion'], (18, 36), (4, 60)),
            ('random-per-note', 'Spread on FM amount', lambda p: percent(p['motion_bite'] * p['motion']), (25, 50), (5, 80)),
            *equals(), *wanders()],
        'not_here': missing('evolving-pad', PAD) + missing('random-per-note', CHANCE, 'Clock of the steps', 'Spread on cutoff', 'Spread on FM amount'),
        'steps': ['random-per-note 3, keep the pitch fixed: the steps no longer move the pitch by 34 cents', 'random-per-note, a source for each voice: every key has its own steps'],
    },
    'DUB VEIL': {
        'pages': ['evolving-pad', 'noise-as-a-source'],
        'rows': padded(SLOW, 0.5, 'measured limit of gate.py: from 0.8 s on the envelope dial jumps 6.7 dB (6 allowed)') + [
            ('noise-as-a-source', 'Noise layer under a tone', lambda p: 18.5, (12, 24), (6, 36), 'measured'),
            ('noise-as-a-source', 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
        ],
        'not_here': missing('evolving-pad', PAD) + missing('noise-as-a-source', HISS),
        'steps': ['noise-as-a-source, the layer is missed when muted: it lay 37 dB under the chord and could not be heard, now 18.5 dB'],
    },
    'ORGAN BED': {
        'pages': ['evolving-pad', 'lfo-shapes'],
        'rows': padded(SLOW, 0.8, 'measured limit of gate.py: at 2.5 s the envelope dial covers 14.5 dB (14 allowed)') + BREATHES,
        'not_here': missing('evolving-pad', PAD) + missing('lfo-shapes', TURNS, 'Drift rate, pads'),
        'steps': ['evolving-pad, the tone keeps changing: the stops themselves (the mix of the waves) now open and close, before only the filter did'],
    },
    'SWUNG': {
        'pages': ['goa-and-soft-kicks', 'kick-synthesis', 'snare-synthesis', 'hi-hats-and-noise', 'physical-drums', 'synth-percussion'],
        'rows': kick('the long kick is the job of this kit, at 79 BPM (a beat is 760 ms)') + second_kick()
        + snare('', 'at 79 BPM; the page has 300 ms at 140 BPM and gives slower music more', 1.3)
        + hats(-5.6, -8.3, 0.11)
        + skin('LOW_PERC', True, 'the gliding hand is named for its glide; 7 semitones is where the page stops')
        + skin('TOM')
        + wood('RIM', -9.1) + wood('HIGH_PERC', -8.9),
        'not_here': KICKS + SNARES + HATS + SKINS + WOODS,
        'steps': [RIDES, 'snare 2, the body low for the first 5 to 10 ms: a drum body opens at once, so the tone stays at 55 % of the mix instead'],
    },
    'TRIPLETS': {
        'pages': ['goa-and-soft-kicks', 'kick-synthesis', 'snare-synthesis', 'hi-hats-and-noise', 'physical-drums', 'synth-percussion'],
        'rows': kick('', 'light fall: the dub kick of goa-and-soft-kicks starts low and is under 200 Hz sooner')
        + snare('a small, high stick among hand drums: for such a snare the page puts the end near 200 Hz', '', 0.3)
        + hats(-5.6, -5.6, 0.52)
        + skin('LOW_PERC', True, 'the hand that bends up is named for its bend')
        + skin('TOM', True, 'the gliding hand is named for its glide')
        + skin('HIGH_PERC', False) + skin('KICK_SHORT', False)
        + wood('RIM', -9.6),
        'not_here': KICKS + SNARES + HATS + SKINS + WOODS,
        'steps': [RIDES, 'KICK_SHORT is the heel of a hand on a skin, so physical-drums judges it', 'physical-drums, whole multiples read as a plucked string: the FM of the low and the high hand stood at exactly 2, now at 1.59 as on a skin'],
    },
    'HALF TIME': {
        'pages': ['goa-and-soft-kicks', 'kick-synthesis', 'hi-hats-and-noise', 'synth-percussion', 'pitch-envelopes'],
        'rows': kick('deep kick with much space after it, half time at 74 BPM (a beat is 810 ms)') + second_kick()
        + hats(-5.2, -8.3, 0.08)
        + wood('RIM', -9.0) + wood('HIGH_PERC', -7.6) + wood('LOW_PERC', -6.0, '', 'the low tick stands between the kick and the wood')
        + [('pitch-envelopes', 'Whoop or siren', lambda d: ms(d['SNARE']['drop_time']), (200, 600), (80, 2000)),
           ('pitch-envelopes', 'Whoop or siren', lambda d: ms(d['TOM']['drop_time']), (200, 600), (80, 2000))],
        'not_here': KICKS + HATS + WOODS + missing('pitch-envelopes', BENDS, 'Whoop or siren'),
        'steps': [RIDES, 'SNARE and TOM are falling wood and a falling tom: one long fall is the sound, so pitch-envelopes judges them; its usual depth of 24 semitones is now the depth of both'],
    },
    'DUB FLOOR': {
        'pages': ['goa-and-soft-kicks', 'kick-synthesis', 'snare-synthesis', 'hi-hats-and-noise', 'physical-drums', 'synth-percussion'],
        'rows': kick('the dub kick of the page: tail 250 to 400 ms', 'the dub kick of goa-and-soft-kicks starts at 150 to 300 Hz and is under 200 Hz sooner') + second_kick()
        + snare('', '', 0.4)
        + hats(-5.6, -8.8, 0.07)
        + skin('LOW_PERC') + skin('TOM') + skin('HIGH_PERC', False)
        + wood('RIM', -9.6),
        'not_here': KICKS + SNARES + HATS + SKINS + WOODS,
        'steps': [RIDES],
    },
}
