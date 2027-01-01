import math

from guide import db, fall, hz, ms, peak, percent, rest


def index(p, strength=100):
    hard = strength / 127
    return 5 * p['bite'] * (1 - p['press'] + p['press'] * 1.45 * hard * hard)


def bend(p, strength=100):
    hard = strength / 127
    return abs(p['bend']) * (1 - p['press'] + p['press'] * 1.45 * hard * hard)


def start(d):
    return hz(d['note']) * (1 + d['drop'] + d['snap'])


def under(d, goal):
    at = lambda t: hz(d['note']) * (1 + d['drop'] * 10 ** (-3 * t / d['drop_time']) + d['snap'] * 10 ** (-3 * t / 0.012))
    return ms(next(i / 1e5 for i in range(100000) if at(i / 1e5) <= goal))


def length(d):
    return ms(d['decay'] * (math.log10(1 + d['hold']) + 1) / 3)


def edge(d):
    top, width = d['air_high'], d['air_width']
    heard = lambda x: abs(complex(-top * x * x, width * (1 - 2 * top) * x) / complex(1 - x * x, width * x))
    places = [2 ** (i / 48) for i in range(-288, 289)]
    most = max(map(heard, places))
    return hz(d['air']) * next(x for x in places if heard(x) >= 0.7079 * most)


def ringing(d):
    return percent(1 - d['air_width'] / 2)


def spread(d):
    return -db(1 - 0.3 * d['vary'])


def steps(ratio):
    return 12 * math.log2(ratio)


PLAYED = 'how the line is written and played, not the patch'
MIX = 'belongs to the mix and its effects, the patch has no such control'
ECHO = 'echo and reverb are common effects of the instrument, not fields of the patch'


def out(page, reason, *settings):
    return [(page, setting, reason) for setting in settings]

SOFT = 'the highs of this family are soft and stand behind: lower than a bright hat, and over 2 kHz as the page allows for old sounds'
NO_GOA = out('goa-and-soft-kicks', 'the kick of this family has no click of its own to filter, its front is the sweep', 'Low-pass on the front') + out('goa-and-soft-kicks', MIX, 'Peak of the kick over the bass')
NO_KICK = out('kick-synthesis', 'the level curve of a drum is one hold and one fall, a dip cannot be drawn', 'Dip after the click')
NO_SKIN = out('physical-drums', 'the skin is one sine with side tones, no bank of modes; their ratio stands at the second partial of a skin', 'Number of modes', 'Stretch of the partials of a plain wave used as skin')
NO_HAT = (out('hi-hats-and-noise', 'the place of a drum in the room is fixed, nothing moves it from hit to hit', 'Pan spread')
          + out('hi-hats-and-noise', MIX, 'Narrow dip in an open hat') + out('hi-hats-and-noise', PLAYED, 'Lateness of every second sixteenth'))
NO_SNARE = (out('snare-synthesis', 'the noise of a drum has one rise and one fall, a dip cannot be drawn', 'Dip in the noise layer after the hit')
            + out('snare-synthesis', 'nothing is sampled here', 'Transposition of the tonal part of a found hit'))
NO_WOOD = (out('synth-percussion', 'struck wood is made with side tones here, no filter is pinged by noise', 'Resonance for a ping from noise')
           + out('synth-percussion', PLAYED, 'Random step for blip patterns') + out('synth-percussion', MIX, 'Low cut'))


def goa(name):
    return [
        ('goa-and-soft-kicks', 'Start of the sweep', lambda d: start(d[name]), (250, 900), (120, 2000)),
        ('goa-and-soft-kicks', 'Time to the resting pitch', lambda d: ms(d[name]['drop_time']), (80, 140), (50, 220)),
        ('goa-and-soft-kicks', 'Tail length', lambda d: length(d[name]), (180, 320), (120, 500)),
        ('goa-and-soft-kicks', 'Attack of the body', lambda d: 0, (1, 4), (0, 10), 'a drum of this engine has no fade-in of its tone; it starts where the sine passes zero, which the page gives as the soft start'),
        ('goa-and-soft-kicks', 'Soft saturation', lambda d: db(d[name]['push']), (1, 3), (0, 8)),
        ('goa-and-soft-kicks', 'Fall of an extra click sine', lambda d: fall(d[name]), (24, 48), (12, 48)),
    ]


def kick(name, low, high):
    return [
        ('kick-synthesis', 'Resting pitch', lambda d: hz(d[name]['note']), (43, 55), (38, 65)),
        ('kick-synthesis', 'Start of the sweep', lambda d: start(d[name]), (low, high), (150, 16000)),
        ('kick-synthesis', 'Time to fall under 200 Hz', lambda d: under(d[name], 200), (12, 25), (5, 50)),
        ('kick-synthesis', 'Time to the resting pitch', lambda d: ms(d[name]['drop_time']), (40, 90), (30, 160)),
        ('kick-synthesis', 'Level attack of the body', lambda d: 0, (0, 2), (0, 8)),
        ('kick-synthesis', 'Unevenness from hit to hit', lambda d: d[name]['vary'], (0, 0), (0, 0)),
    ]


def skins(*names):
    rows = []
    for name in names:
        rows += [
            ('physical-drums', 'Ring of the fundamental', lambda d, name=name: ms(d[name]['decay']), (200, 700), (40, 3000)),
            ('physical-drums', 'Fast pitch fall', lambda d, name=name: fall(d[name]), (5, 12), (1, 36)),
            ('physical-drums', 'Fast pitch fall', lambda d, name=name: ms(d[name]['drop_time']), (10, 30), (4, 80)),
            ('physical-drums', 'What a hard hit changes', lambda d, name=name: 3 if d[name]['follow'] else 1, (3, 3), (1, 3)),
        ]
    return rows


def wood(first, second, ringing_on=''):
    rows = []
    for name in (first, second):
        rows += [
            ('synth-percussion', 'Fundamental', lambda d, name=name: hz(d[name]['note']), (150, 900), (70, 3000)),
            ('synth-percussion', 'Decay of the tone', lambda d, name=name: ms(d[name]['decay']), (30, 150), (8, 500), ringing_on),
            ('synth-percussion', 'Pitch drop', lambda d, name=name: fall(d[name]), (3, 24), (0, 48)),
            ('synth-percussion', 'Pitch drop', lambda d, name=name: ms(d[name]['drop_time']), (5, 40), (2, 120)),
            ('synth-percussion', 'Overtone ratio', lambda d, name=name: d[name]['ratio'], (1.5, 3.2), (1.2, 8)),
        ]
    return rows


def hats(shut, free, shut_under, free_under, likeness, far='', long=''):
    peaks = 'measured as loudness over 50 ms under the kick; the single peak of so short a noise stands higher, up to 5 dB over the kick, and was so before'
    rows = [
        ('hi-hats-and-noise', 'High-pass', lambda d: edge(d[free]), (6000, 9000), (2000, 12000), SOFT),
        ('hi-hats-and-noise', 'Resonance at the high-pass', lambda d: ringing(d[free]), (10, 25), (0, 50)),
        ('hi-hats-and-noise', 'Open decay', lambda d: ms(d[free]['air_decay']), (150, 350), (100, 800), long),
        ('hi-hats-and-noise', 'Random step on tone and pan', lambda d: 1 / 16 if d[free]['vary'] else 1, (1 / 16, 1 / 16), (1 / 32, 1 / 4)),
        ('hi-hats-and-noise', 'Level spread', lambda d: spread(d[free]), (1, 3), (0, 12)),
        ('hi-hats-and-noise', 'Likeness of neighbouring hits', lambda d: likeness, (0, 0.95), (0, 0.95), 'measured: the highest correlation of eight equal hits'),
        ('hi-hats-and-noise', 'Level against the kick', lambda d: -free_under, (-14, -8), (-24, -5), f'{far}; {peaks}' if far else peaks),
    ]
    if shut == free:
        return rows + [('hi-hats-and-noise', 'Closed decay', lambda d: ms(d['CLOSED_HAT']['air_decay']), (20, 60), (5, 120))]
    return rows + [
        ('hi-hats-and-noise', 'High-pass', lambda d: edge(d[shut]), (6000, 9000), (2000, 12000), SOFT),
        ('hi-hats-and-noise', 'Resonance at the high-pass', lambda d: ringing(d[shut]), (10, 25), (0, 50)),
        ('hi-hats-and-noise', 'Closed decay', lambda d: ms(d[shut]['air_decay']), (20, 60), (5, 120)),
        ('hi-hats-and-noise', 'Level spread', lambda d: spread(d[shut]), (1, 3), (0, 12)),
        ('hi-hats-and-noise', 'Level against the kick', lambda d: -shut_under, (-14, -8), (-24, -5), peaks),
    ]


def snare(name, jump, thin=''):
    return [
        ('snare-synthesis', 'Body pitch', lambda d: start(d[name]), (150, 250), (180, 350)),
        ('snare-synthesis', 'Body pitch', lambda d: hz(d[name]['note']), (150, 250), (90, 200)),
        ('snare-synthesis', 'Time of the fall', lambda d: ms(d[name]['drop_time']), (20, 50), (8, 120)),
        ('snare-synthesis', 'Body length', lambda d: length(d[name]), (80, 160), (40, 300)),
        ('snare-synthesis', 'High-pass on the noise layers', lambda d: edge(d[name]), (300, 800), (150, 2000), thin),
        ('snare-synthesis', 'Attack of the wash', lambda d: ms(d[name]['air_attack']), (5, 15), (0, 40)),
        ('snare-synthesis', 'Total length', lambda d: ms(max(d[name]['air_decay'], d[name]['decay'])), (150, 300), (80, 700)),
        ('snare-synthesis', 'Drive over the sum', lambda d: db(d[name]['push']), (3, 9), (0, 24)),
        ('snare-synthesis', 'Differences between hits', lambda d: jump, (0, 3), (0, 3), 'measured: level steps between equal hits'),
    ]


FOLLOWS = {
    'SINGING': {
        'pages': ['formants-and-vowels', 'dub-bass'],
        'rows': [
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            ('formants-and-vowels', 'Time from vowel to vowel, speech', lambda p: p['mouth_time'], (0.1, 1), (0.04, 2)),
            ('formants-and-vowels', 'Q of each peak (centre divided by width)', lambda p: 1 / 0.12, (6, 12), (3, 30)),
            ('formants-and-vowels', 'Glide of a singing lead', lambda p: ms(p['glide']), (120, 120), (40, 500), 'it is a bass first: 100 ms is the slow end of what the dub bass page asks, slower smears the slide of short notes'),
            ('dub-bass', 'Level attack', lambda p: ms(p['attack']), (5, 10), (2, 30)),
            ('dub-bass', 'Filter attack', lambda p: ms(p['open_attack']), (10, 20), (3, 80), 'the thing of this sound is that it opens after the note has begun; 80 ms is the most the page allows'),
            ('dub-bass', 'Base cutoff', lambda p: rest(p, 41), (100, 250), (60, 500)),
            ('dub-bass', 'Glide', lambda p: ms(p['glide']), (60, 100), (30, 250)),
            ('dub-bass', 'Final width', lambda p: percent(p['spread'] * (p['width'] > 1)), (0, 0), (0, 15)),
        ],
        'not_here': out('formants-and-vowels', 'the vowel moves once in a bass note, it is no pad', 'Time from vowel to vowel, pad')
        + out('formants-and-vowels', 'the patch moves between two vowels, nothing shifts both peaks by one factor', 'Size shift of all peaks')
        + out('formants-and-vowels', ECHO, 'Delay mix on the voice')
        + out('formants-and-vowels', 'a robot voice; the rate reduction is a common effect', 'Rate reduction mixed in for a robot')
        + out('formants-and-vowels', 'the mouth of the engine has two peaks; the low-pass rests without resonance, as the dub bass page asks', 'Third peak')
        + out('dub-bass', 'the patch holds no samples; the short FM sine on the saw is the only pluck', 'Pluck layer level')
        + out('dub-bass', PLAYED, 'Rests')
        + out('dub-bass', 'no chorus in the patch; one voice, so nothing is mixed in', 'Chorus mix, lows excluded'),
        'steps': ['Light saturation of 2 to 4 dB: push 1.5 is 3.5 dB into the filter, the sine under it stays clean.',
                  'Level sustain 60 %, release 60 to 120 ms: 0.6 and 100 ms. The level sinks over 2.5 s and not 0.5 s, because the held note is meant to sing.',
                  'Envelope of 1 to 1.5 octaves: here 2.2, or the upper peak of the open vowel at 1.1 kHz stays shut.',
                  'Lowest peak above the fundamental, sine under it: 300 Hz over 87 Hz, sub 0.5.',
                  'Peaks without key tracking: the mouth of the engine never follows the note.'],
    },
    'GROUND': {
        'pages': ['fm-bass'],
        'rows': [
            ('fm-bass', 'Modulator ratio', lambda p: p['ratio'], (1, 2), (0.5, 4)),
            ('fm-bass', 'Modulation index at the peak', lambda p: index(p), (2, 4), (0.5, 10)),
            ('fm-bass', 'Modulation decay', lambda p: ms(p['open_decay']), (30, 80), (10, 300)),
            ('fm-bass', 'Sustained modulation', lambda p: percent(p['open_sustain']), (0, 10), (0, 60), 'measured: at 10 % one tone at 47 Hz stands 24 dB over its neighbours, at 30 % and the old sub 14, the gate allows 12; 35 % gives 10.4'),
            ('fm-bass', 'Pitch blip', lambda p: bend(p), (1, 3), (0, 7)),
            ('fm-bass', 'Pitch blip', lambda p: ms(p['bend_time']), (10, 20), (5, 40)),
            ('fm-bass', 'Phase randomness', lambda p: 100 * (1 - p['restart']), (0, 0), (0, 5)),
        ],
        'not_here': out('fm-bass', 'the folded sine has no way back into itself in this engine', 'Feedback'),
        'steps': ['Carrier at 40 to 80 Hz: the range 26 to 38 is 37 to 73 Hz.',
                  'Velocity opens depth and blip: press 0.5, index 1.4 at strength 40 and 3.1 at 127.',
                  'Soft clipping of 2 to 6 dB: push 1.4 is 2.9 dB.',
                  'Level decay 150 to 300 ms for a donk, sustain 60 % for a held bass: between the two, 1.4 s down to 20 %, because it must be gone before the next kick and still carry a longer note.'],
    },
    'TWO FLOORS': {
        'pages': ['bass-sub-and-harmonics', 'lfo-shapes'],
        'rows': [
            ('bass-sub-and-harmonics', 'Sub level, each wave normalised to full level', lambda p: round(p['sub'] / (p['sine'] + 0.6 * p['bite']), 2), (0.76, 0.76), (0.5, 1)),
            ('bass-sub-and-harmonics', 'Sub sustain against the upper bands', lambda p: 100, (30, 60), (0, 100), 'both floors share the one level curve, and the lower one is meant to stand still under the pulses'),
            ('bass-sub-and-harmonics', 'Width of the sub', lambda p: 99, (20, 200), (15, 200), 'measured: side 99 dB under the middle below 120 Hz'),
            ('bass-sub-and-harmonics', 'Width of the top', lambda p: percent(p['spread'] * (p['width'] > 1)), (30, 60), (0, 100), 'one voice, mono: the page itself calls the narrow end safe, and a second detuned voice would beat against the pulse'),
            ('bass-sub-and-harmonics', 'Saturation on the body', lambda p: db(p['push']), (2, 6), (0, 12)),
            ('lfo-shapes', 'Rhythmic movement', lambda p: p['beats'] / 4, (1 / 16, 1 / 2), (1 / 32, 4)),
            ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8), 'the pulse is the rhythm of this bass and has to be there in the first eighth'),
        ],
        'not_here': out('bass-sub-and-harmonics', 'the two band variant of the page: the upper floor is body and top in one', 'Body level')
        + out('bass-sub-and-harmonics', 'sixteenths of a fast roll; here the key holds the note and both floors', 'Length of the top band', 'Length of the sub')
        + out('bass-sub-and-harmonics', 'the odd and even variant needs two voices panned apart', 'Odd and even halves, level')
        + out('bass-sub-and-harmonics', 'the lower floor is a pure sine past the filter, there is nothing above it to cut', 'Steep low-pass on a separate sine sub')
        + out('lfo-shapes', 'the movement is a rhythm and no drift', 'Drift rate, pads', 'Movement inside a note')
        + out('lfo-shapes', 'one short pulse, no sweep over bars', 'Sweeps and drawn paths')
        + out('lfo-shapes', 'the level is not gated, only the bend of the sine pulses', 'Gate rate', 'Edge of a volume gate')
        + out('lfo-shapes', 'the movement goes to the bend and not to the cutoff', 'Depth of a slow LFO on cutoff'),
        'steps': ['Synced for anything heard as rhythm, started anew by each bass note: beats 0.5 in place of 4 Hz, restart 1.',
                  'Rising ramp for suction: wave 2, which is what breathing in backwards means.',
                  'Sub straight to the output, mono: the sub of the engine passes drive and filter.'],
    },
    'SKIN NOTE': {
        'pages': ['physical-drums', 'band-pass-ringing'],
        'rows': [
            ('physical-drums', 'Exciter decay', lambda p: ms(p['open_decay']) / 2, (2, 15), (0.5, 80)),
            ('physical-drums', 'Ring of the fundamental', lambda p: ms(p['decay']), (200, 700), (40, 3000)),
            ('physical-drums', 'Slow counter bend', lambda p: bend(p), (1, 3), (0, 7)),
            ('physical-drums', 'Slow counter bend', lambda p: ms(p['bend_time']), (150, 500), (0, 1000)),
            ('physical-drums', 'Strength on high partials', lambda p: 7.1, (6, 15), (0, 30), 'measured: the strike against the note in the first 30 ms, strength 40 to 120'),
            ('physical-drums', 'What a hard hit changes', lambda p: 3 if p['press'] and p['squelch'] and p['puff'] else 1, (3, 3), (1, 3)),
            ('band-pass-ringing', 'Slope', lambda p: 24, (24, 24), (12, 48)),
            ('band-pass-ringing', 'Resonance', lambda p: percent(p['resonance']), (70, 90), (50, 98)),
            ('band-pass-ringing', 'Cutoff range', lambda p: rest(p, 42), (300, 4000), (150, 8000)),
            ('band-pass-ringing', 'Cutoff range', lambda p: peak(p, 42), (300, 4000), (150, 8000)),
            ('band-pass-ringing', 'Length of a noise click as striker', lambda p: ms(p['open_decay']) / 2, (1, 1), (0.3, 20), 'the flat of a hand and not a stick: the page on real drums asks 2 to 15 ms for it'),
        ],
        'not_here': out('physical-drums', 'one ringing filter over a sine and a pulse, no bank of modes', 'Number of modes', 'Stretch of the partials of a plain wave used as skin')
        + out('physical-drums', 'the patch has one pitch curve, and the slow rise after the stroke uses it', 'Fast pitch fall')
        + out('physical-drums', 'the strike goes through the ringing filter, nothing runs beside it', 'Dry strike beside the resonator')
        + out('physical-drums', 'open and muted in turn exists only in the drums of a kit', 'Second hit, open and muted')
        + out('band-pass-ringing', 'struck by noise and not by a very low wave', 'Very low saw as striker', 'Rate of clicks', 'Harmonics removed at the bottom')
        + out('band-pass-ringing', 'a tuned drum that plays the bass, no stepped random', 'Random step on the striker\'s pitch', 'Random step on the cutoff')
        + out('band-pass-ringing', PLAYED, 'Share of silent steps'),
        'steps': ['Key tracking on for the tuned drum: track 1.',
                  'Resonance rest just under the edge and lifted over it by each hit: 0.7 and 0.3 more that falls in 0.4 s.',
                  'The filter is a low-pass and not a band-pass: the note under the ring is the bass.',
                  'No body, says the page, when the fundamental rings no longer than the rest: the ring falls in 15 ms, the note in 700.'],
    },
    'FAR HORN': {
        'pages': ['bowed-and-blown-tones', 'formants-and-vowels'],
        'rows': [
            ('bowed-and-blown-tones', 'Onset of the fundamental', lambda p: ms(p['attack']), (200, 750), (20, 1500)),
            ('bowed-and-blown-tones', 'Breath level', lambda p: -23.9, (-25, -15), (-40, -6), 'measured: noise against tone, 0.1 to 1 s after the start'),
            ('bowed-and-blown-tones', 'Glide', lambda p: ms(p['glide']), (40, 120), (10, 400)),
            ('bowed-and-blown-tones', 'Slow drift of colour', lambda p: p['wander_speed'], (0.1, 0.5), (0.02, 1.5)),
            ('bowed-and-blown-tones', 'Register, reed', lambda p: 52, (48, 72), (36, 84)),
            ('bowed-and-blown-tones', 'Harmonics in the tone layer', lambda p: 1 if p['sub'] else 8, (1, 2), (1, 8)),
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            ('formants-and-vowels', 'Time from vowel to vowel, speech', lambda p: p['mouth_time'], (0.1, 1), (0.04, 2)),
            ('formants-and-vowels', 'Q of each peak (centre divided by width)', lambda p: 1 / 0.12, (6, 12), (3, 30)),
            ('formants-and-vowels', 'Glide of a singing lead', lambda p: ms(p['glide']), (120, 120), (40, 500)),
        ],
        'not_here': out('bowed-and-blown-tones', 'blown and not bowed', 'Bow zigzag rate', 'Bow fade-in')
        + out('bowed-and-blown-tones', 'the patch has one motion, and it is the vibrato that comes after 1.3 s; a second, smaller flutter has no source', 'Pitch and level flutter')
        + out('formants-and-vowels', 'the mouth opens once in a note, it is no pad', 'Time from vowel to vowel, pad')
        + out('formants-and-vowels', 'the patch moves between two vowels, nothing shifts both peaks by one factor', 'Size shift of all peaks')
        + out('formants-and-vowels', ECHO, 'Delay mix on the voice')
        + out('formants-and-vowels', 'no robot; the rate reduction is a common effect', 'Rate reduction mixed in for a robot')
        + out('formants-and-vowels', 'the mouth of the engine has two peaks, and the resonance of the low-pass is the lip that closes them', 'Third peak'),
        'steps': ['Only a new phrase gets the blown start, tied notes do not: one voice, restart 0.',
                  'Hum, open, close: closed vowel 240 and 590 Hz to 700 and 1110 in 0.8 s, the low-pass opens in 0.25 s and sinks to half.',
                  'Pitch flutter of the page is 2 to 6 cents at 0.7 to 1 Hz; the late vibrato stays at 4.7 Hz and 15 cents, as the vowel pages give for a voice.'],
    },
    'OCTAVES': {
        'pages': ['envelopes', 'lfo-shapes'],
        'rows': [
            ('envelopes', 'Attack, bass and pluck', lambda p: ms(p['attack']), (0, 0), (0, 3), 'three waves and noise start together through a bending filter; the engine has no true 0, and 3 ms keep the front without a click'),
            ('envelopes', 'Late layer (fundamental after breath, body after click)', lambda p: ms(p['open_attack']), (200, 750), (2, 1000)),
            ('lfo-shapes', 'Movement inside a note', lambda p: p['speed'], (0.3, 2), (0.05, 12)),
            ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8)),
            ('lfo-shapes', 'Depth of a slow LFO on cutoff', lambda p: p['motion'] * p['motion_open'], (4, 12), (1, 72)),
        ],
        'not_here': out('envelopes', 'a lead', 'Attack and release, pad', 'Attack, played or soft bass', 'Filter attack for a bass that opens late', 'Decay of a rolling 16th', 'Decay, stab')
        + out('envelopes', 'the patch has one curve on the cutoff, and the late octave uses it', 'Bite envelope on cutoff', 'Swell on cutoff, drive and resonance')
        + out('envelopes', 'the 5 to 20 ms are for short notes on the grid; here the octave may fall away after the key', 'Release, short notes')
        + out('lfo-shapes', 'a lead note and no pad', 'Drift rate, pads')
        + out('lfo-shapes', 'the movement floats free of the tempo', 'Rhythmic movement', 'Sweeps and drawn paths')
        + out('lfo-shapes', 'the level is not gated', 'Gate rate', 'Edge of a volume gate'),
        'steps': ['Layers with different onsets: measured, the octave stands 13 dB under the note in the first 30 ms and 1 dB under it after 60 ms; before, it was there at once and louder than the note.',
                  'The filter rests at the note itself, so that the octave is shut out at the stroke, and the sine under it carries the front.',
                  'Restart on each note, so that every note lights up alike: restart 1.'],
    },
    'VOICE': {
        'pages': ['formants-and-vowels', 'choir-and-vocal-pad'],
        'rows': [
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000)),
            ('formants-and-vowels', 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
            ('formants-and-vowels', 'Time from vowel to vowel, pad', lambda p: p['mouth_time'], (3, 20), (2, 60)),
            ('formants-and-vowels', 'Q of each peak (centre divided by width)', lambda p: 1 / 0.12, (6, 12), (3, 30)),
            ('formants-and-vowels', 'Glide of a singing lead', lambda p: ms(p['glide']), (120, 120), (40, 500)),
            ('formants-and-vowels', 'Third peak', lambda p: hz(p['cutoff'] + 0.945 * p['contour'] * p['open_sustain']), (2240, 2440), (2000, 3500), 'held it stands at 2.2 kHz, the place for the closing oo; measured, 1.5 semitones higher lets the resonance dial jump 6.6 to 6.8 dB, the gate allows 6'),
            ('choir-and-vocal-pad', 'Lower peak', lambda p: hz(p['mouth_low']), (230, 700), (200, 1050)),
            ('choir-and-vocal-pad', 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 700), (200, 1050)),
            ('choir-and-vocal-pad', 'Upper peak', lambda p: hz(p['mouth_high']), (520, 1300), (500, 3300)),
            ('choir-and-vocal-pad', 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 1300), (500, 3300)),
            ('choir-and-vocal-pad', 'Peak mix', lambda p: percent(p['vowel']), (40, 85), (20, 100)),
            ('choir-and-vocal-pad', 'Vowel travel time in a pad', lambda p: p['mouth_time'], (3, 20), (0.8, 20)),
            ('choir-and-vocal-pad', 'Peak Q', lambda p: 1 / 0.12, (5, 12), (3, 20)),
            ('choir-and-vocal-pad', 'Vibrato', lambda p: p['speed'], (5, 5), (4, 6.5), 'a low chant trembles slower, and the step of the page gives 4.5 to 5.5 Hz; measured, 5 Hz lets the resonance dial jump 6.2 dB, the gate allows 6'),
            ('choir-and-vocal-pad', 'Vibrato', lambda p: 100 * p['motion'] * p['motion_pitch'], (10, 20), (5, 40)),
            ('choir-and-vocal-pad', 'Breath level', lambda p: -23.5, (-25, -25), (-35, -15), 'measured: noise against tone over the first second; one singer close by breathes a little louder than a choir'),
            ('choir-and-vocal-pad', 'Glide of a sung line', lambda p: ms(p['glide']), (120, 120), (60, 250)),
        ],
        'not_here': out('formants-and-vowels', 'the vowel takes the whole held note, it does not speak', 'Time from vowel to vowel, speech')
        + out('formants-and-vowels', 'the patch moves between two vowels, nothing shifts both peaks by one factor', 'Size shift of all peaks')
        + out('formants-and-vowels', ECHO, 'Delay mix on the voice')
        + out('formants-and-vowels', 'a human chant; the rate reduction is a common effect', 'Rate reduction mixed in for a robot')
        + out('choir-and-vocal-pad', 'the one singer variant of the page: one voice with glide', 'Voices', 'Opposite pan of two copies'),
        'steps': ['Key tracking of the peaks off or at most 30 %: the mouth does not follow, the third peak follows by 30 %.',
                  'Move the peaks by different distances: 14.6 semitones below, 8.5 above.',
                  'Third peak 6 to 12 dB under the first: measured about 20 dB under it; more resonance fails the gate at the resonance dial.'],
    },
    'TINE': {
        'pages': ['bells-and-mallets', 'fm-ratios-and-operators'],
        'rows': [
            ('bells-and-mallets', 'Modulator ratio, bell', lambda p: int(p['ratio'] * 256) / 256, (3.5, 7.1), (1.4, 14), 'the page names what lies below 3.5: an electric piano, which this sound is'),
            ('bells-and-mallets', 'FM envelope decay', lambda p: ms(p['open_decay']), (200, 800), (10, 3000)),
            ('bells-and-mallets', 'FM amount at the hit', lambda p: index(p), (1.5, 4), (0.3, 8)),
            ('bells-and-mallets', 'Upper partials against the fundamental', lambda p: -7.7, (-15, -6), (-30, 0), 'measured: all above the fundamental at full strength, first 100 ms'),
            ('bells-and-mallets', 'Fundamental sustain', lambda p: percent(p['sustain']), (5, 20), (0, 40)),
            ('bells-and-mallets', 'Release', lambda p: p['release'], (1, 3), (0.2, 10), 'the page calls the short end a damped bar; this is the muted piano, the felt falls back with the key'),
            ('bells-and-mallets', 'Pitch blip on the attack', lambda p: bend(p), (1, 3), (0, 5)),
            ('bells-and-mallets', 'Pitch blip on the attack', lambda p: ms(p['bend_time']), (5, 15), (0, 15)),
            ('bells-and-mallets', 'Register', lambda p: 60, (60, 84), (36, 96)),
            ('fm-ratios-and-operators', 'Modulator, real bell', lambda p: int(p['ratio'] * 256) / 256, (3.5, 7.1), (1.4, 14), 'an electric piano and no bell: three times the note, a hair flat'),
            ('fm-ratios-and-operators', 'Tiny detune of the modulator', lambda p: 1200 * math.log2(3 / (int(p['ratio'] * 256) / 256)), (0.5, 3), (0, 10)),
            ('fm-ratios-and-operators', 'Gap between the low tone and the metal', lambda p: 2, (1.5, 2.5), (1, 3), 'measured: at the strike the first strong partial is the fourth, two octaves up'),
            ('fm-ratios-and-operators', 'Number of operators', lambda p: 2, (2, 3), (2, 6)),
        ],
        'not_here': out('fm-ratios-and-operators', 'the modulator lies above the carrier; these places are for growls, saw stabs and metal edges', 'Modulator, growling lead', 'Modulator, plucked saw-like stab', 'Carrier against a low modulator')
        + out('fm-ratios-and-operators', 'four times is the soft bell; the piano stands at three', 'Modulator, soft bell pluck')
        + out('fm-ratios-and-operators', 'the modulator of the engine is always tied to the note', 'Free modulator in hertz', 'Random octave drop of the modulator'),
        'steps': ['FM sustain 0: strike 1, and 15 % of the opening is left, index 0.3.',
                  'A hair of error on purpose: 2.3 cents and not 7, so that the tone turns slowly and does not beat.',
                  'Strength on the FM depth and on the blip: press 0.8.'],
    },
    'WORN KEYS': {
        'pages': ['fm-basics', 'unison-and-detune'],
        'rows': [
            ('fm-basics', 'Index, bell or pluck at the hit', lambda p: index(p), (1.5, 4), (0.3, 8)),
            ('fm-basics', 'Index, bell or pluck at the hit', lambda p: index(p) * 0.4 * (1 - p['strike']), (0, 0.3), (0, 1)),
            ('fm-basics', 'Envelope on the amount, pluck', lambda p: ms(p['open_decay']), (30, 150), (5, 800), 'the strings of a piano keep their upper tones for most of the note, and hearing them come and go against each other is the thing of this sound'),
            ('fm-basics', 'Constant amount in the body from velocity', lambda p: percent(0.4 * (1 - p['strike'])), (0, 15), (0, 30)),
            ('fm-basics', 'Tuning of modulators to the carrier', lambda p: steps(p['ratio']), (-24, 24), (-36, 24)),
            ('unison-and-detune', 'Voices, lead or stab', lambda p: p['width'], (7, 7), (3, 16), 'three strings to a note, as the thing says; an odd number keeps the middle one in tune'),
            ('unison-and-detune', 'Outer detune, lead', lambda p: p['detune'] + 100 * p['interval'], (10, 20), (3, 45)),
            ('unison-and-detune', 'Beating of detuned sines', lambda p: hz(58) * (2 ** ((0.58 * p['detune'] + 100 * p['interval']) / 1200) - 1), (0.1, 3), (0.02, 8)),
        ],
        'not_here': out('fm-basics', 'a struck key and no held FM lead', 'Index, clear lead', 'Index, noise and forest tones', 'Modulator below the carrier, leads')
        + out('fm-basics', 'the engine has no feedback and no second kind of FM: phase modulation at the pitch of the note', 'Feedback on an operator', 'Phase modulation amount against frequency modulation', 'Phase modulation by an LFO (a repeating curve) at the speed of the note')
        + out('fm-basics', 'the patch gives the index itself, not a percent of an unknown scale', 'Depth control in percent, sine sources')
        + out('unison-and-detune', 'one small stack of three strings, no second stack and no octave cloud', 'Voices in a detuned pair of stacks', 'Voices with width only', 'Two oscillators, fixed offset', 'Quiet octave cloud', 'Voices when tone and not pitch is fanned out')
        + out('unison-and-detune', 'no bass layer, no saw in a line', 'Detune on a bass layer', 'Detune of a two-voice saw in a line on the grid', 'Voices of a clean detuned techno saw')
        + out('unison-and-detune', 'the fixed unevenness is for notes of a chord struck together by the chord pads and stays with the player here', 'Fixed differences between voices of a chord')
        + out('unison-and-detune', MIX, 'Low cut of the stack')
        + out('unison-and-detune', 'the strings are out of tune by a fixed amount, as worn strings are', 'Speed of a moving detune'),
        'steps': ['Keep one voice in tune and in the centre: the middle string stands 1 cent off, the others 14 up and 6 down.',
                  'The outer strings stood 32 cents apart before, past the 20 where a chord begins to sour.',
                  'The motion dial now has a target, the bend of the sine; at rest it is 0 as before.'],
    },
    'SHORT PAIR': {
        'pages': ['dub-chords', 'waveshaping-and-folding'],
        'rows': [
            ('dub-chords', 'Decay', lambda p: ms(p['decay']), (150, 350), (60, 1000)),
            ('dub-chords', 'Cutoff', lambda p: rest(p, 60), (500, 1500), (250, 4000)),
            ('dub-chords', 'Resonance', lambda p: percent(p['resonance']), (20, 45), (0, 70)),
            ('dub-chords', 'Unevenness of the chord notes (level, filter and start differ, see staggered-voice-pad)', lambda p: percent(p['uneven']), (35, 60), (0, 70)),
            ('waveshaping-and-folding', 'Drive for colour', lambda p: db(p['push']), (6, 12), (3, 20)),
            ('waveshaping-and-folding', 'Stages in series', lambda p: 1, (2, 3), (1, 4), 'the input of the filter is the one curve of a voice; the drive of the track is the second stage, and it is the player\'s'),
            ('waveshaping-and-folding', 'Output trim', lambda p: -2.3, (-1, 1), (-3, 3), 'measured: driven 2.3 dB quieter than undriven, because the curve takes the peaks; the level of the patch makes up for it'),
        ],
        'not_here': out('dub-chords', ECHO, 'Delay time', 'Delay feedback', 'Low cut in the delay loop', 'Reverb rise for a blooming stab')
        + out('waveshaping-and-folding', 'the voice clips softly and does not fold', 'Fold drive', 'Fold mix')
        + out('waveshaping-and-folding', 'two whole notes go into the curve, no single harmonic', 'One harmonic added to a sine before soft clip')
        + out('waveshaping-and-folding', 'the sub passes beside the curve, the filter stands behind it', 'Low cut before the curve, leads')
        + out('waveshaping-and-folding', 'the curve sits inside each voice; octaves are evened by the range test of the gate', 'Clip point to even out octaves')
        + out('waveshaping-and-folding', 'the dirt dial of the track, at rest in this patch', 'Clipped dirt on a synth voice')
        + out('waveshaping-and-folding', 'fixed inside the filter of the engine and taken out again behind it', 'Bias, an offset added before the curve'),
        'steps': ['The page lists difference tones of two voices as a fault; here they are the thing: measured, the third note two octaves under the pair rises from -40 to -23 dB with the drive.',
                  'Attack 1 to 5 ms, sustain 0, release 60 to 200 ms: 1.5 ms, 0, 120 ms.',
                  'Opened by 1 to 2 octaves in 100 to 400 ms: 1.8 octaves in 220 ms.'],
    },
    'WIDE STAB': {
        'pages': ['dub-chords', 'unison-and-detune'],
        'rows': [
            ('dub-chords', 'Decay', lambda p: ms(p['decay']), (150, 350), (60, 1000)),
            ('dub-chords', 'Cutoff', lambda p: rest(p, 59), (500, 1500), (250, 4000)),
            ('dub-chords', 'Resonance', lambda p: percent(p['resonance']), (20, 45), (0, 70)),
            ('dub-chords', 'Unevenness of the chord notes (level, filter and start differ, see staggered-voice-pad)', lambda p: percent(p['uneven']), (35, 60), (0, 70)),
            ('unison-and-detune', 'Voices, lead or stab', lambda p: p['width'], (7, 7), (3, 16), 'a chord of four such notes is 12 oscillators already, and the chip thins a stack to three under load; three keep a centre'),
            ('unison-and-detune', 'Outer detune, lead', lambda p: p['detune'], (10, 20), (3, 45)),
            ('unison-and-detune', 'Fixed differences between voices of a chord', lambda p: percent(p['uneven']), (30, 50), (0, 60)),
        ],
        'not_here': out('dub-chords', ECHO, 'Delay time', 'Delay feedback', 'Low cut in the delay loop', 'Reverb rise for a blooming stab')
        + out('unison-and-detune', 'one stack of three pulses over a sine, no second stack and no octave cloud', 'Voices in a detuned pair of stacks', 'Voices with width only', 'Two oscillators, fixed offset', 'Quiet octave cloud', 'Voices when tone and not pitch is fanned out')
        + out('unison-and-detune', 'no bass layer, no saw in a line, no bare sines', 'Detune on a bass layer', 'Detune of a two-voice saw in a line on the grid', 'Voices of a clean detuned techno saw', 'Beating of detuned sines')
        + out('unison-and-detune', MIX, 'Low cut of the stack')
        + out('unison-and-detune', 'the width moves and not the detune', 'Speed of a moving detune'),
        'steps': ['Attack 1 to 5 ms, sustain 0, release 60 to 200 ms: 3 ms, 0, 200 ms.',
                  'Opened by 1 to 2 octaves in 100 to 400 ms: 1.9 octaves in 350 ms.',
                  'Spread 60 to 100 %: 97 %. It is shorter now, so the width runs over its whole way while the note dies.'],
    },
    'SOFT PLUCK': {
        'pages': ['resonant-pluck-lead', 'noise-as-a-source'],
        'rows': [
            ('resonant-pluck-lead', 'Resonance swell in a filter version', lambda p: percent(p['squelch']), (25, 50), (10, 70)),
            ('resonant-pluck-lead', 'Resonance swell in a filter version', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500)),
            ('resonant-pluck-lead', 'Release', lambda p: p['release'], (0.5, 2), (0.1, 6)),
            ('noise-as-a-source', 'Noise layer under a tone', lambda p: 21, (12, 24), (6, 36), 'measured: noise 21 dB under the tone in the first 0.3 s'),
            ('noise-as-a-source', 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
        ],
        'not_here': out('resonant-pluck-lead', 'the filter version of the page: no comb and no click that strikes it', 'Exciter decay', 'Comb feedback', 'Comb key tracking', 'Tuning reference', 'Velocity to feedback')
        + out('resonant-pluck-lead', 'a muted string may carry the tune, so its pitch stays', 'Random oscillator pitch')
        + out('noise-as-a-source', 'the noise is the breath behind a tone and strikes nothing', 'Exciter burst decay', 'Filter for pings and zaps', 'Resonance for a tuned ping', 'Random step rate', 'Cutoff centre for random pings', 'Slow sweep over random steps')
        + out('noise-as-a-source', 'the noise is made while it sounds, there is no loop', 'Loop length of recorded noise')
        + out('noise-as-a-source', MIX, 'Low cut after it'),
        'steps': ['Strength opens the resonance, so hard notes ring more: press 0.7.',
                  'A free start phase set the saw against the sine under it by chance: the loudness moved by 3.9 dB over the range and, with the longer release, by 5.5. With restart 1 it is 1.3.',
                  'The string may ring, so its tone stands 21 dB over its neighbours, as before; the entry carries rings.'],
    },
    'STRINGS': {
        'pages': ['evolving-pad', 'bowed-and-blown-tones'],
        'rows': [
            ('evolving-pad', 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'a bow: the other page asks 0.2 to 0.75 s for the onset; measured, 0.75 s lets the shape dial jump 10 dB'),
            ('evolving-pad', 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
            ('evolving-pad', 'Movement rate', lambda p: p['wander_speed'], (0.03, 0.2), (0.005, 0.5)),
            ('evolving-pad', 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35)),
            ('evolving-pad', 'Fade-in of the movement', lambda p: p['grow'], (0.5, 2), (0, 8)),
            ('evolving-pad', 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
            ('bowed-and-blown-tones', 'Onset of the fundamental', lambda p: ms(p['attack']), (200, 750), (20, 1500)),
            ('bowed-and-blown-tones', 'Breath level', lambda p: -24.2, (-25, -15), (-40, -6), 'measured: noise against tone, 0.5 to 2 s'),
            ('bowed-and-blown-tones', 'Slow drift of colour', lambda p: p['wander_speed'], (0.1, 0.5), (0.02, 1.5)),
        ],
        'not_here': out('evolving-pad', 'no table and no moving pulse width; the colour is moved by the wandering cutoff', 'Table or tone movement depth')
        + out('evolving-pad', 'no free sines beside the pulses, the one sine is on the note', 'Overtone sine level')
        + out('evolving-pad', MIX, 'Low cut')
        + out('evolving-pad', ECHO, 'Reverb mix')
        + out('bowed-and-blown-tones', 'the patch has one motion, and it is the late tremble of the hand; nothing else could shake the noise', 'Bow zigzag rate', 'Bow fade-in')
        + out('bowed-and-blown-tones', 'the late tremble is a vibrato of 12 cents at 4.2 Hz and the one motion there is; no second source for a flutter', 'Pitch and level flutter')
        + out('bowed-and-blown-tones', 'chords, every note has a voice of its own', 'Glide')
        + out('bowed-and-blown-tones', 'strings and no reed or flute', 'Register, reed', 'Harmonics in the tone layer'),
        'steps': ['Key tracking 40 to 60 %: 50.',
                  'Resonance under 20 % is asked where a movement tires: 30 here, measured 18 to 25 lets the shape dial jump 7.6 to 8.6 dB, this sound is allowed 7.',
                  'Two movements with odd rates: cutoff 0.2 Hz at random, vibrato late.'],
    },
    'LOW ORGAN': {
        'pages': ['evolving-pad', 'resonance'],
        'rows': [
            ('evolving-pad', 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'a pipe speaks at once and then fills; it has to follow chord changes, slower it is a string bed'),
            ('evolving-pad', 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
            ('evolving-pad', 'Movement rate', lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5)),
            ('evolving-pad', 'Movement rate', lambda p: p['wander_speed'], (0.03, 0.2), (0.005, 0.5)),
            ('evolving-pad', 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35)),
            ('evolving-pad', 'Fade-in of the movement', lambda p: p['grow'], (0.5, 2), (0, 8)),
            ('evolving-pad', 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
            ('resonance', 'Colour on a pad or deep stab', lambda p: percent(p['resonance']), (10, 30), (0, 45)),
            ('resonance', 'Highest peak in a finished sound', lambda p: 2.2, (0, 12), (0, 18), 'measured: loudest eighth of an octave against its neighbours'),
        ],
        'not_here': out('evolving-pad', 'no table; the colour is moved by the cutoff', 'Table or tone movement depth')
        + out('evolving-pad', 'the octave is a full stop of the organ (measured as loud as the note) and no quiet overtone; the page names exactly that an organ stop', 'Overtone sine level')
        + out('evolving-pad', MIX, 'Low cut')
        + out('evolving-pad', ECHO, 'Reverb mix')
        + out('resonance', 'no bass, no acid, no ping, no kick', 'Rolling bass', 'Acid and squelch', 'Ping from noise', 'Filter as the oscillator of a kick')
        + out('resonance', 'one low-pass, no high-pass and no phaser in the voice', 'High-pass in front of a fold or drive', 'High-pass behind the drive', 'Phaser-type filter for a robotic lead')
        + out('resonance', 'the breath opens the cutoff alone', 'Extra resonance by its own envelope'),
        'steps': ['Key tracking 40 to 60 %: 40.',
                  'Rates in odd relations: 0.2 and 0.13 Hz.',
                  'Resonance under 20 %: 18, from 30.'],
    },
    'DUST': {
        'pages': ['staggered-voice-pad', 'noise-as-a-source'],
        'rows': [
            ('staggered-voice-pad', 'Gap between notes', lambda p: ms(p['strum']), (20, 60), (5, 200)),
            ('staggered-voice-pad', 'Unevenness of voices', lambda p: percent(p['uneven']), (30, 60), (15, 80)),
            ('staggered-voice-pad', 'Level spread', lambda p: db(0.35 + 0.65 * 0.787) - db(0.35 + 0.65 * 0.787 * (1 - 0.6 * p['uneven'])), (2, 5), (1, 10)),
            ('staggered-voice-pad', 'LFO start', lambda p: 1 - p['restart'], (1, 1), (0, 1)),
            ('staggered-voice-pad', 'Fixed tuning offset per voice', lambda p: 0 if p['restart'] else 3, (0, 3), (0, 5)),
            ('noise-as-a-source', 'Noise layer under a tone', lambda p: 13.2, (12, 24), (6, 36), 'measured: noise 13.2 dB under the tone, 0.3 to 2 s'),
            ('noise-as-a-source', 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
        ],
        'not_here': out('staggered-voice-pad', 'every note has a voice of its own and keeps its pitch', 'Glide, differing per voice')
        + out('staggered-voice-pad', PLAYED, 'Bend of the last note', 'Release while bending')
        + out('noise-as-a-source', 'the noise is the air the voices stand in and strikes nothing', 'Exciter burst decay', 'Filter for pings and zaps', 'Resonance for a tuned ping', 'Random step rate', 'Cutoff centre for random pings', 'Slow sweep over random steps')
        + out('noise-as-a-source', 'the noise is made while it sounds, there is no loop', 'Loop length of recorded noise')
        + out('noise-as-a-source', 'the patch has no low cut; half a band-pass (band 0.5) keeps the lows 35 dB down', 'Low cut after it'),
        'steps': ['Own envelope and filter for each note, a low-pass, attack and release slow: the engine has both for each voice; release 3 s.',
                  'Each note its own place in the cycle: restart 0, and the slow drift of the cutoff is drawn anew for each note, now at 0.2 Hz.',
                  'Strum and unevenness work where a chord is struck by one pad; single keys start when they are pressed.'],
    },
    'SLOW BUILD': {
        'pages': ['evolving-pad', 'resonance'],
        'rows': [
            ('evolving-pad', 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'its stroke follows the hand, and the climb of seven seconds needs a clear beginning; 0.3 s is the fastest the page calls a pad'),
            ('evolving-pad', 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
            ('evolving-pad', 'Movement rate', lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5), 'one climb for the whole note and no return: the slow turn is only there to hold its direction'),
            ('evolving-pad', 'Movement rate', lambda p: p['wander_speed'], (0.03, 0.2), (0.005, 0.5)),
            ('evolving-pad', 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35), 'measured: at 8 cents the envelope dial jumps 7 dB, the gate allows 6, at 7 it is 5.1; the ringing filter magnifies the beating'),
            ('evolving-pad', 'Fade-in of the movement', lambda p: p['grow'], (5, 7), (0, 8)),
            ('evolving-pad', 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10), 'only the stroke; the real opening is the climb of seven seconds behind it'),
            ('resonance', 'Acid and squelch', lambda p: percent(p['resonance']), (65, 85), (40, 98)),
            ('resonance', 'Highest peak in a finished sound', lambda p: 3.2, (0, 12), (0, 18), 'measured: loudest eighth of an octave against its neighbours'),
        ],
        'not_here': out('evolving-pad', 'no table; the peak of the filter is what moves', 'Table or tone movement depth')
        + out('evolving-pad', 'no free sines; the overtones are lit by the filter one after another', 'Overtone sine level')
        + out('evolving-pad', MIX, 'Low cut')
        + out('evolving-pad', ECHO, 'Reverb mix')
        + out('resonance', 'here the peak is the melody and not a colour; the page asks for a raised one wherever the movement is to be heard as a line', 'Colour on a pad or deep stab')
        + out('resonance', 'no bass, no ping, no kick', 'Rolling bass', 'Ping from noise', 'Filter as the oscillator of a kick')
        + out('resonance', 'one low-pass, no high-pass and no phaser in the voice', 'High-pass in front of a fold or drive', 'High-pass behind the drive', 'Phaser-type filter for a robotic lead')
        + out('resonance', 'the resonance stands still while the cutoff climbs', 'Extra resonance by its own envelope'),
        'steps': ['The overtone sweep variant of the page: one slow rise lights partial after partial and stays at the top.',
                  'Key tracking 40 to 60 % for a pad, 100 % to keep the peak on the same overtone: 100, because the steps of the climb are overtones of each note.',
                  'Resonance under 20 % is asked where a movement tires: here it moves once.'],
    },
    'WARM CLUB': {
        'pages': ['goa-and-soft-kicks', 'physical-drums', 'hi-hats-and-noise', 'snare-synthesis'],
        'rows': goa('KICK') + skins('LOW_PERC', 'HIGH_PERC', 'TOM') + [
            ('physical-drums', 'Exciter decay', lambda d: 12 if d['LOW_PERC']['click'] else 0, (2, 15), (0.5, 80)),
            ('physical-drums', 'Dry strike beside the resonator', lambda d: -32.2, (-12, -6), (-40, 0), 'measured peak against peak; a flat hand in a kit that has no clicks, and the click of the engine is unfiltered: louder it hisses'),
            ('physical-drums', 'Strength on high partials', lambda d: 7.9, (6, 15), (0, 30), 'measured on the low conga, strength 40 to 120; the high one 11.9, the tom 7.9'),
            ('physical-drums', 'Fast pitch fall', lambda d: fall(d['KICK_SHORT']), (5, 12), (1, 36)),
            ('physical-drums', 'Fast pitch fall', lambda d: ms(d['KICK_SHORT']['drop_time']), (10, 30), (4, 80)),
            ('physical-drums', 'Ring of the fundamental', lambda d: ms(d['KICK_SHORT']['decay']), (200, 700), (40, 3000), 'the muffled skin, as its name says: the page calls the short end dead wood'),
            ('physical-drums', 'Second hit, open and muted', lambda d: 100, (30, 60), (20, 100), 'equal strokes: a long and a short stroke in turn reads as a broken drum in the kit test, and the two congas answer each other already'),
        ] + hats('CLOSED_HAT', 'OPEN_HAT', 9.9, 11.5, 0.69) + snare('SNARE', 0.1),
        'not_here': NO_GOA + NO_SKIN + out('physical-drums', 'the one pitch curve of a drum is used for the fall at the stroke', 'Slow counter bend') + NO_HAT + NO_SNARE
        + out('snare-synthesis', 'a brush has no stick', 'Click length'),
        'steps': ['Under 120 Hz within 20 to 40 ms: the kick is there after 21 ms, before after 9.',
                  'A single hand hits both congas: ratios 1.59 and 1.6 are the second partial of a skin.',
                  'Low cut on everything: brush touch and rice no longer carry the tone at 261 Hz that a default had left under them.',
                  'Metal hat variant: open tin keeps metal 0.5 with noise; off breath is a longer, narrower wash and no hat of the beat.',
                  'The stick is wood and stays as it was: 0.6 semitones of fall, 140 ms.'],
    },
    'WOOD BLOCK': {
        'pages': ['kick-synthesis', 'synth-percussion', 'hi-hats-and-noise', 'physical-drums'],
        'rows': kick('KICK', 250, 800) + [
            ('kick-synthesis', 'Total length at 140 to 148 BPM', lambda d: length(d['KICK']), (100, 190), (70, 260), 'played at about 120 BPM without a rolling bass: for that the page gives up to 260 ms'),
            ('kick-synthesis', 'Click or original transient on top', lambda d: 12 if d['KICK']['click'] else 0, (3, 10), (0, 25), 'the click of the engine always lasts 12 ms; it lies 32 dB under the body'),
        ] + wood('RIM', 'SNARE') + [
            ('synth-percussion', 'Fundamental', lambda d: hz(d['LOW_PERC']['note']), (150, 900), (70, 3000)),
            ('synth-percussion', 'Fundamental', lambda d: hz(d['HIGH_PERC']['note']), (150, 900), (70, 3000), 'the small tick above the two sticks; lower it meets them'),
            ('synth-percussion', 'Fundamental', lambda d: hz(d['CLOSED_HAT']['note']), (150, 900), (70, 3000)),
            ('synth-percussion', 'Fundamental', lambda d: hz(d['OPEN_HAT']['note']), (150, 900), (70, 3000)),
            ('synth-percussion', 'Decay of the tone', lambda d: ms(d['HIGH_PERC']['decay']), (30, 150), (8, 500)),
            ('synth-percussion', 'Decay of the tone', lambda d: ms(d['CLOSED_HAT']['decay']), (30, 150), (8, 500)),
            ('synth-percussion', 'Decay of the tone', lambda d: ms(d['LOW_PERC']['decay']), (30, 150), (8, 500), 'a hollow log rings; it is the one long wood of the kit'),
            ('synth-percussion', 'Decay of the tone', lambda d: ms(d['OPEN_HAT']['decay']), (30, 150), (8, 500), 'the open stroke of the slit drum, against 110 ms of the closed one'),
            ('synth-percussion', 'Pitch drop', lambda d: fall(d['LOW_PERC']), (3, 24), (0, 48)),
            ('synth-percussion', 'Pitch drop', lambda d: fall(d['HIGH_PERC']), (3, 24), (0, 48)),
            ('synth-percussion', 'Overtone ratio', lambda d: d['LOW_PERC']['ratio'], (1.5, 3.2), (1.2, 8)),
            ('synth-percussion', 'Overtone ratio', lambda d: d['OPEN_HAT']['ratio'], (1.5, 3.2), (1.2, 8)),
            ('synth-percussion', 'FM offset for a clang', lambda d: steps(d['RIM']['ratio']), (6, 18), (1, 40)),
            ('synth-percussion', 'FM decay', lambda d: ms(d['RIM']['decay']) / 2, (20, 80), (5, 400)),
            ('synth-percussion', 'FM decay', lambda d: ms(d['LOW_PERC']['decay']) / 2, (20, 80), (5, 400), 'the side tones die twice as fast as the log and no faster: the engine has one level curve for both'),
            ('synth-percussion', 'Level under the main drums', lambda d: -9.7, (-10, -6), (-20, -3), 'measured: split bamboo under the kick; log -5.4, two sticks -10.6, mallet tap -15.5, slits -15.8 and -10.9'),
        ] + hats('RIDE', 'RIDE', 15.5, 15.5, 0.55, 'the far end: a dull hat behind four woods, it closes nothing') + skins('TOM') + [
            ('physical-drums', 'Exciter decay', lambda d: 12 if d['TOM']['click'] else 0, (2, 15), (0.5, 80)),
            ('physical-drums', 'Dry strike beside the resonator', lambda d: -25.5, (-12, -6), (-40, 0), 'measured peak against peak; a mallet on a barrel, and the click of the engine is unfiltered: louder it hisses'),
            ('physical-drums', 'Strength on high partials', lambda d: 6.1, (6, 15), (0, 30), 'measured, strength 40 to 120'),
            ('physical-drums', 'Second hit, open and muted', lambda d: 100, (30, 60), (20, 100), 'equal strokes: a long and a short stroke in turn reads as a broken drum in the kit test'),
        ],
        'not_here': NO_KICK + NO_WOOD + NO_HAT + NO_SKIN + out('physical-drums', 'the one pitch curve of a drum is used for the fall at the stroke', 'Slow counter bend'),
        'steps': ['A beep without pitch movement: two sticks, bamboo, log, mallet tap and the slits now fall 3.2 semitones in 30 ms, before 0.3 to 0.6.',
                  'Overtone at 1.5 and more: bamboo 1.6, before 1.37.',
                  'Soften the front by the sweep and not by a click: from 490 Hz, under 200 Hz after 12 ms, before after 1.',
                  'Low box and cane shaker were left as they were.'],
    },
    'SKIN': {
        'pages': ['goa-and-soft-kicks', 'physical-drums', 'hi-hats-and-noise', 'synth-percussion'],
        'rows': goa('KICK') + skins('OPEN_HAT') + [
            ('physical-drums', 'Ring of the fundamental', lambda d: ms(d['CLOSED_HAT']['decay']), (200, 700), (40, 3000)),
            ('physical-drums', 'Fast pitch fall', lambda d: fall(d['CLOSED_HAT']), (5, 12), (1, 36)),
            ('physical-drums', 'Ring of the fundamental', lambda d: ms(d['KICK_SHORT']['decay']), (200, 700), (40, 3000)),
            ('physical-drums', 'Fast pitch fall', lambda d: fall(d['KICK_SHORT']), (5, 12), (1, 36)),
            ('physical-drums', 'Fast pitch fall', lambda d: ms(d['KICK_SHORT']['drop_time']), (10, 30), (4, 80)),
            ('physical-drums', 'Ring of the fundamental', lambda d: ms(d['LOW_PERC']['decay']), (200, 700), (40, 3000)),
            ('physical-drums', 'Slow counter bend', lambda d: abs(fall(d['LOW_PERC'])), (1, 3), (0, 7)),
            ('physical-drums', 'Slow counter bend', lambda d: ms(d['LOW_PERC']['drop_time']), (150, 500), (0, 1000)),
            ('physical-drums', 'Ring of the fundamental', lambda d: ms(d['TOM']['decay']), (200, 700), (40, 3000)),
            ('physical-drums', 'Slow counter bend', lambda d: fall(d['TOM']), (1, 3), (0, 7), 'the falling drum answers the rising one; its fall is the gesture and has to be heard over the kick'),
            ('physical-drums', 'Slow counter bend', lambda d: ms(d['TOM']['drop_time']), (150, 500), (0, 1000)),
            ('physical-drums', 'Exciter decay', lambda d: ms(d['LOW_PERC']['air_decay']), (2, 15), (0.5, 80)),
            ('physical-drums', 'Dry strike beside the resonator', lambda d: -20.4, (-12, -6), (-40, 0), 'measured peak against peak on the open conga; the skins answer the kick from behind, louder strikes come forward'),
            ('physical-drums', 'Strength on high partials', lambda d: 7.1, (6, 15), (0, 30), 'measured on the open conga, strength 40 to 120; rising drum 6.8, falling drum 6.6, bass stroke 7.2'),
            ('physical-drums', 'Second hit, open and muted', lambda d: percent(d['CLOSED_HAT']['decay'] / d['OPEN_HAT']['decay']), (30, 60), (20, 100)),
            ('physical-drums', 'Second hit, open and muted', lambda d: d['CLOSED_HAT']['note'] - d['OPEN_HAT']['note'], (1, 3), (0, 7)),
        ] + hats('RIDE', 'RIDE', 19.1, 19.1, 0.59, 'the highs of this kit stand far behind, as its job says', 'a soft cymbal that is left to ring, one in a bar; the place of the open hat is an open conga here') + [
            ('synth-percussion', 'Fundamental', lambda d: hz(d['RIM']['note']), (150, 900), (70, 3000)),
            ('synth-percussion', 'Decay of the tone', lambda d: ms(d['RIM']['decay']), (30, 150), (8, 500)),
            ('synth-percussion', 'Pitch drop', lambda d: fall(d['RIM']), (3, 24), (0, 48)),
            ('synth-percussion', 'Pitch drop', lambda d: ms(d['RIM']['drop_time']), (5, 40), (2, 120)),
            ('synth-percussion', 'Overtone ratio', lambda d: d['RIM']['ratio'], (1.5, 3.2), (1.2, 8)),
            ('synth-percussion', 'FM offset for a clang', lambda d: steps(d['RIM']['ratio']), (6, 18), (1, 40)),
            ('synth-percussion', 'FM decay', lambda d: ms(d['RIM']['decay']) / 2, (20, 80), (5, 400)),
            ('synth-percussion', 'Level under the main drums', lambda d: -12.8, (-10, -6), (-20, -3), 'measured: the shell is the ghost of the skins and answers them softly; it was 12.5 before'),
        ],
        'not_here': NO_GOA + NO_SKIN + NO_HAT + NO_WOOD,
        'steps': ['Under 120 Hz within 20 to 40 ms: the kick is there after 21 ms, before after 2.',
                  'The second hit of the page is the pair of congas: the closed stroke stops the open one, is 1.2 semitones higher and lasts a third.',
                  'Partials of a skin: 1.59 and 1.6 for the congas and the rising drum; the falling drum stands on 2.3, the fourth.',
                  'Gourd, soft shaker and seeds are rattles; no page of the guide describes one. They were left as they were.'],
    },
    'SPARSE': {
        'pages': ['kick-synthesis', 'synth-percussion', 'hi-hats-and-noise', 'snare-synthesis'],
        'rows': kick('KICK', 250, 800) + [
            ('kick-synthesis', 'Total length at 140 to 148 BPM', lambda d: length(d['KICK']), (100, 190), (70, 260)),
            ('kick-synthesis', 'Click or original transient on top', lambda d: 12 if d['KICK']['click'] else 0, (3, 10), (0, 25), 'the page allows none; this kit is two or three high strokes and room, and the sweep from 590 Hz is the front'),
        ] + wood('RIM', 'LOW_PERC', 'the wood tongue is one of the two or three strokes of a bar and may ring into the room') + [
            ('synth-percussion', 'Fundamental', lambda d: hz(d['HIGH_PERC']['note']), (150, 900), (70, 3000)),
            ('synth-percussion', 'Decay of the tone', lambda d: ms(d['HIGH_PERC']['decay']), (30, 150), (8, 500), 'a drop that falls into an empty room, one in a bar'),
            ('synth-percussion', 'Pitch drop', lambda d: fall(d['HIGH_PERC']), (3, 24), (0, 48)),
            ('synth-percussion', 'Pitch drop', lambda d: ms(d['HIGH_PERC']['drop_time']), (5, 40), (2, 120), 'the fall is what gives it its name and has to be heard as one; 120 ms is the most the page allows'),
            ('synth-percussion', 'FM offset for a clang', lambda d: steps(d['RIM']['ratio']), (6, 18), (1, 40)),
            ('synth-percussion', 'FM decay', lambda d: ms(d['RIM']['decay']) / 2, (20, 80), (5, 400)),
            ('synth-percussion', 'Level under the main drums', lambda d: -7.8, (-10, -6), (-20, -3), 'measured: the wood tongue under the kick; empty room -10.4, falling drop -10.1'),
        ] + hats('CLOSED_HAT', 'OPEN_HAT', 10.1, 13.1, 0.65) + snare('SNARE', 0.1, 'a curtain of room noise and no snare; lower it would fill the empty middle this kit leaves open'),
        'not_here': NO_KICK + NO_WOOD + NO_HAT + NO_SNARE + out('snare-synthesis', 'a curtain of noise without a stick', 'Click length'),
        'steps': ['Without a click the sweep has to speak: from 590 Hz, under 200 Hz after 12 ms, before after 4.',
                  'Low cut on everything: one shake no longer carries the tone at 261 Hz that a default had left under it.',
                  'Curtain: a body from 250 to 151 Hz, before 135 to 131, so that it reads as one drum behind the noise.',
                  'Floor answer, skin tom and dark metal were left as they were.'],
    },
}
