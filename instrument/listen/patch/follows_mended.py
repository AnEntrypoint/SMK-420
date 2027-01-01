import math

from guide import db, hz, ms, percent

PAD = 'evolving-pad'
HATS = 'hi-hats-and-noise'


def soil(p):
    return db(1 + 7 * p.get('dirt', 0) ** 2)


def breeze(p, end):
    held = p['contour'] * p['open_sustain'] * (0.4 * (1 - p['press']) + 0.94 * p['press'])
    at = p['cutoff'] + p['track'] * (45 - 48) + held
    return hz(at + p['motion_open'] if end else at - p['motion_open'] - p['wander'])


def far(note):
    return lambda d: note


WHY = {
    ('THREE EDGES', 'rolling-psytrance-bass', 'Body sustain'): 'three edges of light have to stay above the sub: at 20 % the second and third were gone from a small speaker, measured',
    ('THREE EDGES', 'bass-filter-envelope', 'Sustain of the filter'): 'the same: at 20 % the second and third edge were gone',
    ('ELASTIC', 'bendy-bass', 'Glide between two long notes'): 'shorter than in BUNGEE, or the two become one sound',
    ('ELASTIC', 'bendy-bass', 'Filter attack'): 'rubber gives way slowly; at 30 ms it came within 5.2 of BUNGEE, 5 is the limit',
    ('ELASTIC', 'bendy-bass', 'Filter decay and sustain on the copy'): 'it stays open where BUNGEE closes',
    ('BREATH', 'snare-synthesis', 'Body pitch'): 'lower than its neighbour LONG KICK, or the two snares are one',
    ('DUB FLOOR', 'snare-synthesis', 'Body pitch'): 'higher than in SWUNG, or the two snares are one',
    ('FALLING', 'pitch-envelopes', 'Bend at the start of a bass'): 'the fall of a third is what is heard of this sound; half a semitone is left after 45 ms',
    ('DEEP BANK', PAD, 'Amp release'): 'low chords that follow each other would lie over each other for longer',
    ('DEEP BANK', PAD, 'Filter opening time'): 'a chord is held for 1.2 s and has to open inside it',
    ('ORGAN BED', PAD, 'Filter opening time'): 'an organ speaks at once; a chord is held for 1.2 s',
    ('LAST CHORD', PAD, 'Filter opening time'): 'the chord is let go after about a second and has to be open by then',
    ('STEPPERS', HATS, 'High-pass'): 'tones of metal reach lower than noise',
    ('WORN TAPE', 'goa-and-soft-kicks', 'Time to the resting pitch'): 'it sinks slowly as on worn tape, and stands apart from the kick of ONE DROP',
    ('WIDE STAB', 'dub-chords', 'Decay'): 'it runs further apart while it dies and needs the time; at 350 ms it was gone before its own note ended',
    ('SKIN', 'goa-and-soft-kicks', 'Tail length'): 'a skin is damped sooner than a synthetic kick',
    ('SPARSE', 'snare-synthesis', 'Total length'): 'a curtain that falls into an empty bar',
}
for kit in ('SWUNG', 'TRIPLETS', 'DUB FLOOR'):
    WHY[(kit, 'physical-drums', 'Dry strike beside the resonator')] = 'the click is plain white noise of 12 ms; louder it hisses the same on every drum, measured'

INSTEAD = {
    ('OFF BEAT', 'acid-bass', 'Drive behind the filter'): [(soil, (6, 12), (0, 24), 'more of it takes the answer to strength away: under 2 dB between soft and hard, measured')],
    ('BLOB', 'filter-squelch', 'Drive behind it'): [(soil, (3, 9), (0, 20))],
    ('SHORT PAIR', 'waveshaping-and-folding', 'Drive for colour'): [(soil, (6, 12), (3, 20), 'the input of the filter bends the pair first')],
    ('SHORT PAIR', 'waveshaping-and-folding', 'Stages in series'): [(lambda p: 1 + (p.get('dirt', 0) > 0), (2, 3), (1, 4))],
    ('SLOW BLOCK', 'staggered-voice-pad', 'LFO start'): [(lambda p: 1 - p['restart'], (1, 1), (0, 1), 'the notes of the block swing together; each in its own place made the FILTER and ENVELOPE dials jump, measured')],
    ('LOW TIDE', 'pitch-envelopes', 'Slow scoop'): [(lambda p: ms(p['bend_time']), (420, 420), (150, 700), 'the slide into the note is the thing of this sound; slower it would be late for the beat')],
    ('EDGE', 'resonance', 'Acid and squelch'): [(lambda p: percent(p['resonance'] / 0.9), (65, 85), (40, 98))],
    ('EDGE', 'resonance', 'Extra resonance by its own envelope'): [(lambda p: percent(p['squelch'] / 0.9), (25, 50), (10, 70), 'with more it whistles by itself at the start of the note'), (lambda p: ms(p['squelch_time']), (50, 300), (6, 1500), 'it falls back from the edge while it swells')],
    ('WEATHER', 'animal-and-nature-sounds', 'Wind cutoff'): [(lambda p: breeze(p, 1), (300, 1000), (150, 3000), 'the top of the gust'), (lambda p: breeze(p, 0), (300, 1000), (150, 3000), 'the bottom, with the slow drift at its end')],
    ('HAZE', PAD, 'Amp attack'): [(lambda p: p['attack'], (2.5, 4), (0.3, 10), 'a third of a chord of 2.5 s')],
    ('HAZE', PAD, 'Movement rate'): [(lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5))],
    ('HAZE', PAD, 'Unison detune'): [(lambda p: 0.58 * p['detune'] * (p['width'] > 1), (8, 18), (3, 35))],
    ('HAZE', PAD, 'Fade-in of the movement'): [(lambda p: p['grow'], (0.5, 2), (0, 8))],
    ('HAZE', PAD, 'Filter opening time'): [(lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10))],
}
PEAKS = {'LONG KICK': (-5.7, -8.0), 'BREATH': (-6.1, -7.6), 'DRY': (-6.2, -7.1), 'TAIL': (-5.1, -7.3), 'SWUNG': (-5.6, -8.3), 'TRIPLETS': (-5.4, -5.5), 'HALF TIME': (-5.4, -8.4), 'DUB FLOOR': (-5.6, -8.8),
         'ONE DROP': (-6.1, -5.9), 'STEPPERS': (-6.7, -5.5), 'SMALL BOX': (-6.2, -6.0), 'WORN TAPE': (-6.3, -6.0), 'WARM CLUB': (-5.9, -6.0), 'WOOD BLOCK': (-5.1, -5.9), 'SPARSE': (-5.6, -6.1)}
for kit, (shut, free) in PEAKS.items():
    INSTEAD[(kit, HATS, 'Level against the kick')] = [(far(v), (-14, -8), (-24, -5), f'measured peak of the {which} hat; softer it lies more than 24 dB under the kick in loudness, which kits.py refuses') for v, which in ((shut, 'closed'), (free, 'open'))]

NOT_HERE = {
    'HAZE': [(PAD, 'Amp release', 'the one setting that breaks the page: the chord has to stop dead and leave the hole for the drop, 0.4 s against 1 to 12'),
             (PAD, 'Table or tone movement depth', 'checked as the depth of the slow LFO'), (PAD, 'Overtone sine level', 'the patch has no sine above the note'), (PAD, 'Low cut', 'the voice has no high-pass'), (PAD, 'Reverb mix', 'the room belongs to the desk')],
    'EDGE': [('resonance', 'Colour on a pad or deep stab', 'the band at the edge of feeding back is the thing, so it is judged as a whistle and not as a colour')],
    'WEATHER': [('noise-as-a-source', 'Resonance for a tuned ping', 'a wind and no ping')]
    + [('animal-and-nature-sounds', s, 'a wind and no animal') for s in ('Croak click rate', 'Croak body', 'Loop length for a playable croak', 'Drop, pitch rise', 'Drops on an eighth grid')]
    + [('animal-and-nature-sounds', s, 'belongs to the mix') for s in ('Bird bed level', 'Bed ducking, turned down by the kick')],
    'LOW TIDE': [('pitch-envelopes', 'Bend at the start of a bass', 'judged as a slow scoop')],
    'SPARSE': [('snare-synthesis', s, 'a curtain of noise; the body under it is only a shadow') for s in ('Body pitch', 'Body length')],
    'SKIN': [(HATS, 'Level against the kick', 'the two places hold a closed and an open hand drum, no hats: they answer the kick')],
    'TWO FLOORS': [('bass-sub-and-harmonics', 'Saturation on the body', 'the drive of the voice stands before the filter and has no zero in common with the page; the upper floor is the harmonic')],
}


def mended(follows):
    for name, entry in follows.items():
        gone = {(p, s) for p, s, _ in NOT_HERE.get(name, [])}
        new = {(p, s): rows for (n, p, s), rows in INSTEAD.items() if n == name}
        kept = [r for r in entry['rows'] if r[:2] not in gone and r[:2] not in new]
        kept = [(*r[:5], WHY.get((name, *r[:2]), r[5] if len(r) > 5 else '')) for r in kept]
        entry['rows'] = kept + [(p, s, *row) for (p, s), rows in new.items() for row in rows]
        entry['not_here'] = [x for x in entry.get('not_here', []) if x[:2] not in new and x[:2] not in gone] + NOT_HERE.get(name, [])
        entry['pages'] = list(dict.fromkeys(entry['pages'] + [p for p, _ in [*new, *gone]]))
    return follows
