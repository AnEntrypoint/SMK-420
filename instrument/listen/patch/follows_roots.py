import math

from guide import hz, rest, peak, ms, percent, octaves, beat_hz, db, fall


def lands(semitones, seconds):
    return ms(seconds) * max(0, math.log10(max(abs(semitones), 1e-6) * 100 / 5)) / 3


def bend_lands(p):
    return lands(p['bend'], p['bend_time'])


def drop_lands(d):
    near = 2 ** (5 / 1200) - 1
    return max(ms(t) * max(0, math.log10(max(x, 1e-6) / near)) / 3 for x, t in ((d['drop'], d['drop_time']), (d['snap'], 0.012)))


def begins(d):
    return hz(d['note']) * (1 + d['drop'] + d['snap'])


def under(d, limit):
    at = 0
    while at < 1000 and hz(d['note']) * (1 + d['drop'] * 10 ** (-0.003 * at / d['drop_time']) + d['snap'] * 10 ** (-0.003 * at / 0.012)) > limit:
        at += 0.1
    return at


def lasts(d):
    return ms(d['decay']) * (1 + math.log10(1 + d['hold']) / 3)


def corner(d, end=0):
    top = hz(d['air'])
    whole = [top * 2 ** (i / 48) for i in range(-240, 120)]
    gain = []
    for f in whole:
        s = complex(0, math.tan(math.pi * min(f, 21500) / 44100) / math.tan(math.pi * top / 44100))
        q = s * s + d['air_width'] * s + 1
        gain.append(abs(d['air_high'] * (1 - 1 / q) + d['air_width'] * (1 - 2 * d['air_high']) * s / q))
    loud = [f for f, g in zip(whole, gain) if g > max(gain) * 10 ** -0.15]
    return loud[-1 if end else 0]


def apart(ratio):
    return round(abs(12 * math.log2(ratio)), 1)


def softest(p, strength=100 / 127):
    return -db((0.35 + 0.65 * strength * (1 - 0.6 * p['uneven'])) / (0.35 + 0.65 * strength))


def strikes(p, soft=40, hard=120):
    at = lambda v: (1 - p['press']) * (0.6 + 0.4 * v / 127) + p['press'] * 1.2 * v / 127
    return p['contour'] * (at(hard) - at(soft))


def no(page, reason, *settings):
    return [(page, s, reason) for s in settings]


PEAKS = {'CELLS': 6.1, 'EDGE': 7.8}
BLOCK = 'the envelopes step once a block of 0.73 ms, so 1 ms is the shortest true attack here'
MOUTH = ('formants-and-vowels',)
FORMANTS_NOT = [
    *no(*MOUTH, 'the patch has no one control that moves all peaks together, the four places are set one by one', 'Size shift of all peaks'),
    *no(*MOUTH, 'an effect behind the voice and not in the patch: the DELAY knob', 'Delay mix on the voice'),
    *no(*MOUTH, 'the instrument reduces the rate only in COLOUR on the track, never in a patch', 'Rate reduction mixed in for a robot'),
    *no(*MOUTH, 'the voice has two formants and no third', 'Third peak')]
PITCH = {
    'Onset blip on a pluck or bell': 'for a pluck that starts sharp, this sound bends in another way', 'Rise into a lead note': 'no short rise into the note here',
    'Slow scoop': 'the bend here is not a slow scoop under a long note', 'Bend at the start of a bass': 'not a bass',
    'Whoop or siren': 'the bend here is no siren', 'Squelch or zap depth': 'no zap', 'Split of a kick sweep': 'not a kick',
    'Octave effect on a one-shot': 'the bend here is no octave effect', 'Attack transient as its own sine': 'the voice has one pitch for all its waves, no sine of its own for the front',
    'Dive of a detuned stack': 'no detuned stack that dives', 'Punch on a saw lead': 'no saw lead with a punch'}
LFO = {
    'Drift rate, pads': 'not a pad', 'Movement inside a note': 'the movement here is the drift of a pad', 'Rhythmic movement': 'the movement is free and no rhythm',
    'Sweeps and drawn paths': 'no drawn path', 'Gate rate': 'no gate in the patch, that is the GATE knob', 'Fade-in of the depth': 'no fade-in',
    'Depth of a slow LFO on cutoff': 'the movement does not touch the cutoff', 'Edge of a volume gate': 'no gate in the patch, the knob rounds its edges by itself'}
ENVELOPES = {
    'Attack, bass and pluck': 'this sound begins softly', 'Attack and release, pad': 'not a pad', 'Attack, played or soft bass': 'not a bass',
    'Filter attack for a bass that opens late': 'not a bass', 'Decay of a rolling 16th': 'no rolling sixteenths in this family', 'Bite envelope on cutoff': 'a patch has one envelope for all brightness, no second one beside it',
    'Decay, stab': 'not a stab', 'Release, short notes': 'no short note', 'Swell on cutoff, drive and resonance': 'the brightness falls here and does not swell',
    'Late layer (fundamental after breath, body after click)': 'all waves of the voice start together, no layer can come later'}
DUB = {
    'Rests': 'how the line is played, not the patch', 'Chorus mix, lows excluded': 'optional on the page; the patch has one voice and no chorus, and the effect knobs are left to the hand'}


def page(name, known, rows, more=None):
    told = known | (more or {})
    return [(name, s, why) for s, why in told.items() if s not in {r[1] for r in rows if r[0] == name}]


def mouth(journey):
    M = 'formants-and-vowels'
    return [
        (M, 'Lower peak', lambda p: hz(p['mouth_low']), (230, 1000), (180, 1200)),
        (M, 'Lower peak', lambda p: hz(p['mouth_to_low']), (230, 1000), (180, 1200)),
        (M, 'Upper peak', lambda p: hz(p['mouth_high']), (520, 3300), (400, 4000)),
        (M, 'Upper peak', lambda p: hz(p['mouth_to_high']), (520, 3300), (400, 4000)),
        (M, 'Amount of formant', lambda p: percent(p['vowel']), (40, 85), (15, 100)),
        (M, 'Q of each peak (centre divided by width)', lambda p: 1 / 0.12, (6, 12), (3, 30)),
        journey]


SPEECH = ('formants-and-vowels', 'Time from vowel to vowel, speech', lambda p: p['mouth_time'], (0.1, 1), (0.04, 2))
SLOW = ('formants-and-vowels', 'Time from vowel to vowel, pad', lambda p: p['mouth_time'], (3, 20), (2, 60))
NOT_PAD = ('formants-and-vowels', 'Time from vowel to vowel, pad', 'not a pad')
NOT_SPEECH = ('formants-and-vowels', 'Time from vowel to vowel, speech', 'a pad, its time is checked in the row for pads')
STRUCK = ('formants-and-vowels', 'Glide of a singing lead', 'a struck key and no singer: every stroke starts anew on its own pitch')
POLY = ('formants-and-vowels', 'Glide of a singing lead', 'a sound of several notes at once, and the engine glides only with one voice')

ROUND = [
    ('dub-bass', 'Level attack', lambda p: ms(p['attack']), (5, 10), (2, 30)),
    ('dub-bass', 'Base cutoff', lambda p: rest(p, 33), (100, 250), (60, 500)),
    ('dub-bass', 'Glide', lambda p: ms(p['glide']), (60, 100), (30, 250)),
    ('dub-bass', 'Final width', lambda p: percent(p['spread']), (0, 0), (0, 15)),
    ('envelopes', 'Attack, played or soft bass', lambda p: ms(p['attack']), (5, 20), (2, 60)),
    ('envelopes', 'Filter attack for a bass that opens late', lambda p: ms(p['open_attack']), (60, 150), (30, 250)),
    ('envelopes', 'Release, short notes', lambda p: ms(p['release']), (5, 20), (3, 60), 'a long held note that is cut clean: between the 5 to 20 ms of a short note and the 60 to 120 ms of a dub bass'),
    ('fm-basics', 'Tuning of modulators to the carrier', lambda p: 12 * math.log2(p['ratio']), (0, 0), (-36, 24))]
PLUMB = [
    ('bass-filter-envelope', 'Attack', lambda p: ms(p['open_attack']), (0, 0), (0, 1), BLOCK),
    ('bass-filter-envelope', 'Body decay', lambda p: percent(p['open_decay'] / (0.4 * 60 / 125)), (75, 100), (40, 120)),
    ('bass-filter-envelope', 'Depth on the cutoff, body / bite', lambda p: p['contour'], (36, 36), (24, 60)),
    ('bass-filter-envelope', 'Sustain of the filter', lambda p: percent(p['open_sustain']), (15, 20), (0, 60)),
    ('bass-filter-envelope', 'Key tracking', lambda p: percent(p['track']), (100, 100), (50, 100)),
    ('bass-filter-envelope', 'Base cutoff', lambda p: rest(p, 33), (80, 100), (27.5, 220)),
    ('bass-filter-envelope', 'Velocity to depth', lambda p: strikes(p), (6, 12), (0, 24), 'strength is how hard the knuckle knocks, the thing of this sound: half of the depth, where the page on velocity asks for 40 to 100 %'),
    ('pitch-envelopes', 'Bend at the start of a bass', bend_lands, (15, 100), (0.5, 160))]
SQUARE = {
    'Clip ceiling': 'no clipper with a ceiling in a patch, the filter bends its input softly', 'Octave of the added square under a saw': 'pulse and saw share one pitch here, no square an octave lower'}
HOLLOW = [
    ('square-saw-bass', 'Share of square', lambda p: percent(p['pulse'] / (p['pulse'] + p['saw'])), (70, 70), (40, 100), 'a plain square is the job: the empty pipe is the missing even harmonics, and a saw brings them back'),
    ('square-saw-bass', 'Phase randomness', lambda p: 0 if p['restart'] else 100, (0, 0), (0, 0)),
    ('square-saw-bass', 'Resonance', lambda p: percent(p['resonance']), (0, 10), (0, 25)),
    ('square-saw-bass', 'Filter sustain', lambda p: percent(p['open_sustain']), (10, 40), (0, 60)),
    ('square-saw-bass', 'Pulse width', lambda p: percent(p['duty']), (50, 50), (35, 50)),
    ('square-saw-bass', 'Pulse width', lambda p: percent(p['duty'] - 0.3 * p['motion'] * p['motion_duty']), (50, 50), (35, 50), 'the narrowest moment of the slow movement, the note itself stands on 50 %'),
    ('square-saw-bass', 'Drive for grit', lambda p: percent(p.get('dirt', 0)), (20, 40), (0, 60), 'the job is a plain dry square, its edge comes from 6 dB into the filter'),
    ('pitch-envelopes', 'Bend at the start of a bass', bend_lands, (15, 100), (0.5, 160)),
    ('pitch-envelopes', 'Octave effect on a one-shot', lambda p: p['bend'], (12, 24), (12, 36))]
SLIDER = [
    ('square-saw-bass', 'Share of square', lambda p: percent(p['pulse'] / (p['pulse'] + p['saw'])), (70, 70), (40, 100)),
    ('square-saw-bass', 'Phase randomness', lambda p: 0 if p['restart'] else 100, (0, 0), (0, 0)),
    ('square-saw-bass', 'Resonance', lambda p: percent(p['resonance']), (0, 10), (0, 25)),
    ('square-saw-bass', 'Filter sustain', lambda p: percent(p['open_sustain']), (10, 40), (0, 60)),
    ('square-saw-bass', 'Pulse width', lambda p: percent(p['duty']), (50, 50), (35, 50), 'the ragged wave needs its second harmonic; at 43 % the lowest tone already stood 13.4 dB over its neighbours, more than the 12 dB allowed'),
    ('square-saw-bass', 'Pulse width', lambda p: percent(p['duty'] - 0.3 * p['motion'] * p['motion_duty']), (50, 50), (35, 50), 'the narrowest of the widths that the steps draw'),
    ('square-saw-bass', 'Drive for grit', lambda p: percent(p.get('dirt', 0)), (20, 40), (0, 60), 'the roughness comes from 8 dB into the filter, a clipper behind it would hide the steps'),
    ('random-per-note', 'Clock of the steps', lambda p: p['beats'] / 4, (1 / 16, 1 / 16), (1 / 32, 1 / 2)),
    ('random-per-note', 'Spread on cutoff', lambda p: 2 * p['motion'] * p['motion_open'], (18, 36), (4, 60)),
    ('random-per-note', 'Difference between equal strikes', lambda p: 8 * p['vary'], (2, 5), (1, 12)),
    ('random-per-note', 'Amount of full random', lambda p: 100 if p['wave'] == 4 else 0, (100, 100), (0, 150)),
    ('glide-and-legato', 'Glide of a bass drop', lambda p: ms(p['glide']), (175, 175), (100, 400), 'the slide over a beat is the thing of this sound and it is mostly an octave, for which the page gives a progressive bass 380 ms')]
GLIDES = {
    'Glide as articulation': 'notes that do not touch do not glide here', 'Glide in a lead or acid line': 'not a lead', 'Glide of an atmospheric lead or chord': 'not a lead and no chord',
    'Pitch bend range, small gestures': 'the wheel belongs to the keyboard and not to the patch', 'Bend of one voice in a held chord': 'one voice', 'Slow drawn bend for a rise': 'automation, not the patch',
    'Overlap of tied notes': 'how it is played', 'Glide in a progressive bass': 'another style; the slide is checked as a drop over a beat', 'Pitch wheel for eastern and psychedelic lines': 'the wheel belongs to the keyboard and not to the patch'}
SIREN = [
    ('pitch-envelopes', 'Whoop or siren', bend_lands, (200, 600), (80, 2000)),
    ('lfo-shapes', 'Movement inside a note', lambda p: p['speed'], (4, 7), (0.05, 12)),
    ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8))]
CELLS = [
    *mouth(SPEECH),
    ('resonance', 'Acid and squelch', lambda p: percent(p['resonance']), (65, 85), (40, 98), 'two formants already speak; a stronger peak would be a third one over them, and the squelch lifts it to about 87 % at the start of each stroke'),
    ('resonance', 'Extra resonance by its own envelope', lambda p: percent(p['squelch']), (25, 50), (10, 70)),
    ('resonance', 'Extra resonance by its own envelope', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500)),
    ('resonance', 'Highest peak in a finished sound', lambda p: PEAKS['CELLS'], (0, 12), (0, 18), 'measured'),
    ('pitch-envelopes', 'Onset blip on a pluck or bell', lambda p: p['bend'], (1, 3), (0.3, 5)),
    ('pitch-envelopes', 'Onset blip on a pluck or bell', bend_lands, (5, 15), (2, 30))]
RESONANT = {
    'Rolling bass': 'not a bass', 'Colour on a pad or deep stab': 'not a pad', 'Acid and squelch': 'a pad and no line', 'High-pass in front of a fold or drive': 'the voice has no high-pass',
    'High-pass behind the drive': 'the voice has no high-pass', 'Phaser-type filter for a robotic lead': 'the voice has no phaser filter', 'Ping from noise': 'the filter is fed by waves and does not ping',
    'Filter as the oscillator of a kick': 'not a kick'}
PLUCK = [
    ('bells-and-mallets', 'Modulator ratio, bell', lambda p: p['ratio'], (3.5, 7.1), (1.4, 14)),
    ('bells-and-mallets', 'FM envelope decay', lambda p: ms(p['open_decay']), (200, 800), (10, 3000)),
    ('bells-and-mallets', 'FM amount at the hit', lambda p: 5 * p['bite'] * 1.45 * (100 / 127) ** 2, (1.5, 4), (0.3, 8)),
    ('bells-and-mallets', 'Upper partials against the fundamental', lambda p: -4.3, (-15, -6), (-30, 0), 'measured in the first 60 ms of the hardest stroke, 13 dB under it after 150 ms: the wrong ring at the front is the thing of this sound'),
    ('bells-and-mallets', 'Fundamental sustain', lambda p: percent(p['sustain']), (5, 20), (0, 40)),
    ('bells-and-mallets', 'Release', lambda p: p['release'], (1, 3), (0.2, 10)),
    ('bells-and-mallets', 'Pitch blip on the attack', lambda p: p['bend'], (1, 3), (0, 5)),
    ('bells-and-mallets', 'Pitch blip on the attack', bend_lands, (5, 15), (0, 1000)),
    ('bells-and-mallets', 'Register', lambda p: 62, (60, 84), (36, 96)),
    ('lfo-shapes', 'Movement inside a note', lambda p: p['speed'], (0.3, 2), (0.05, 12)),
    ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8)),
    ('lfo-shapes', 'Depth of a slow LFO on cutoff', lambda p: p['motion'] * p['motion_open'], (4, 12), (1, 72))]
BUBBLE = [
    *mouth(SPEECH),
    ('pitch-envelopes', 'Rise into a lead note', bend_lands, (30, 80), (10, 200)),
    ('envelopes', 'Attack, bass and pluck', lambda p: ms(p['attack']), (0, 0), (0, 3), BLOCK),
    ('envelopes', 'Decay, stab', lambda p: ms(p['decay']), (100, 500), (50, 1200)),
    ('envelopes', 'Release, short notes', lambda p: ms(p['release']), (5, 20), (3, 60))]
DEAD_STOP = [
    ('envelopes', 'Attack, bass and pluck', lambda p: ms(p['attack']), (0, 0), (0, 3), BLOCK),
    ('envelopes', 'Decay, stab', lambda p: ms(p['decay']), (100, 500), (50, 1200)),
    ('envelopes', 'Release, short notes', lambda p: ms(p['release']), (5, 20), (3, 60)),
    ('envelopes', 'Swell on cutoff, drive and resonance', lambda p: p['open_attack'], (0.5, 1), (0.2, 3), 'held for one step of about 0.2 s, and the light must reach its top at the cut: that is the thing of this sound'),
    ('lfo-shapes', 'Movement inside a note', lambda p: p['speed'], (4, 7), (0.05, 12)),
    ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8), 'the note is over after 0.2 s, a fade-in would leave it without any movement')]
LAST_CHORD = [
    ('evolving-pad', 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'the chord hangs for about 2 s, and the page allows at most a third of the chord'),
    ('evolving-pad', 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
    ('evolving-pad', 'Movement rate', lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5)),
    ('evolving-pad', 'Table or tone movement depth', lambda p: percent(p['motion'] * p['motion_duty']), (15, 40), (5, 80)),
    ('evolving-pad', 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35)),
    ('evolving-pad', 'Fade-in of the movement', lambda p: p['grow'], (0.5, 2), (0, 8)),
    ('evolving-pad', 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
    ('staggered-voice-pad', 'Gap between notes', lambda p: ms(p['strum']), (20, 60), (5, 200)),
    ('staggered-voice-pad', 'Unevenness of voices', lambda p: percent(p['uneven']), (30, 60), (15, 80)),
    ('staggered-voice-pad', 'Level spread', softest, (2, 5), (1, 10)),
    ('staggered-voice-pad', 'Fixed tuning offset per voice', lambda p: 0 if p['restart'] else 3, (0, 3), (0, 5))]
EVOLVING = {
    'Overtone sine level': 'no sine of its own on the 2nd or 3rd harmonic, the sine of the patch lies on the note', 'Low cut': 'belongs to the mix, a patch has no low cut', 'Reverb mix': 'the REVERB knob, not the patch'}
STAGGERED = {
    'Glide, differing per voice': 'the engine glides only with one voice', 'LFO start': 'each note starts its movement at its own moment: no number, see steps',
    'Bend of the last note': 'how it is played', 'Release while bending': 'belongs to the bend of the last note, how it is played'}
CHOP = [
    ('dub-chords', 'Decay', lambda p: ms(p['decay']), (150, 350), (60, 1000)),
    ('dub-chords', 'Cutoff', lambda p: rest(p, 64), (500, 1500), (250, 4000)),
    ('dub-chords', 'Resonance', lambda p: percent(p['resonance']), (20, 45), (0, 70)),
    ('dub-chords', 'Unevenness of the chord notes (level, filter and start differ, see staggered-voice-pad)', lambda p: percent(p['uneven']), (35, 60), (0, 70)),
    ('fm-basics', 'Index, bell or pluck at the hit', lambda p: 5 * p['bite'] * 1.45 * (100 / 127) ** 2, (1.5, 4), (0.3, 8)),
    ('fm-basics', 'Envelope on the amount, pluck', lambda p: ms(p['open_decay']), (30, 150), (5, 800)),
    ('fm-basics', 'Constant amount in the body from velocity', lambda p: percent(p['open_sustain']), (0, 15), (0, 30)),
    ('fm-basics', 'Tuning of modulators to the carrier', lambda p: 12 * math.log2(p['ratio']), (0, 12), (-36, 24), 'three times the note is the quint drawbar of an organ: a whole number, so every partial stays on the harmonic row')]
FM = {
    'Index, clear lead': 'not a lead', 'Index, bell or pluck at the hit': 'no pluck: the depth rises and is held', 'Index, noise and forest tones': 'no noise and no forest tone', 'Modulator below the carrier, leads': 'not a lead',
    'Envelope on the amount, pluck': 'no pluck: the depth rises and is held', 'Constant amount in the body from velocity': 'for a pluck whose depth falls; here the depth is held, which step 5 of the page allows',
    'Feedback on an operator': 'the engine has no feedback of an operator', 'Phase modulation amount against frequency modulation': 'the engine only has phase modulation',
    'Phase modulation by an LFO (a repeating curve) at the speed of the note': 'the slow movement of the engine ends at 40 Hz and does not follow the key',
    'Depth control in percent, sine sources': 'the same depth is given as an index in radians, which the page prefers'}
DUBBED = {
    'Delay time': 'the echo of the kit and the set, not the patch', 'Delay feedback': 'the echo of the set, not the patch', 'Low cut in the delay loop': 'the echo of the kit thins each repeat, not the patch',
    'Reverb rise for a blooming stab': 'a variant that blooms; this stab stays dry in the patch'}
WEATHER = [
    ('noise-as-a-source', 'Resonance for a tuned ping', lambda p: percent(p['resonance']), (70, 90), (50, 98), 'a wide wind and no ping, for which the page asks less'),
    ('drone', 'Pitch', lambda p: hz(45), (40, 110), (30, 220)),
    ('drone', 'Overtone sweep', lambda p: 120 / 60 / p['beats'], (0.05, 0.3), (0.01, 6), 'one gust a bar is the job, 0.35 Hz at 85 and 0.5 Hz at 120 BPM'),
    ('drone', 'Peak Q', lambda p: 1 / 0.12, (4, 10), (2, 20)),
    ('drone', 'Beating between copies', lambda p: p['detune'], (3, 8), (1, 20)),
    ('drone', 'Pitch drift', lambda p: 100 * p['motion'] * p['motion_pitch'], (0, 10), (0, 100)),
    *mouth(SLOW)]
NOISE = {
    'Exciter burst decay': 'the noise is a stream or a layer and no burst', 'Filter for pings and zaps': 'no ping and no zap', 'Resonance for a tuned ping': 'no ping', 'Random step rate': 'no random steps', 'Cutoff centre for random pings': 'no random pings',
    'Slow sweep over random steps': 'no random steps to sweep over', 'Noise layer under a tone': 'the noise is the sound itself, the tone is the quiet part', 'Noise share that follows the opening envelope': 'the noise is the sound itself and must stay for the whole note',
    'Loop length of recorded noise': 'a voice makes its noise fresh, nothing is looped', 'Low cut after it': 'belongs to the mix, a patch has no low cut'}
DRONE = {'Stretch of a recording': 'no recording', 'Level': 'belongs to the mix'}
REED = [
    ('bowed-and-blown-tones', 'Onset of the fundamental', lambda p: ms(p['attack']), (200, 750), (20, 1500), 'a short horn tune over the groove; the page shortens it for fast phrases and its horn section speaks after 40 to 120 ms'),
    ('bowed-and-blown-tones', 'Breath level', lambda p: -23.4, (-25, -15), (-40, -6), 'measured'),
    ('bowed-and-blown-tones', 'Glide', lambda p: ms(p['glide']), (40, 120), (10, 400)),
    ('bowed-and-blown-tones', 'Slow drift of colour', lambda p: p['wander_speed'], (0.1, 0.5), (0.02, 1.5)),
    ('bowed-and-blown-tones', 'Pitch and level flutter', lambda p: 100 * p['motion'] * p['motion_pitch'], (2, 6), (0, 15)),
    ('bowed-and-blown-tones', 'Pitch and level flutter', lambda p: -db(1 - p['motion_level'] * p['motion']), (0.5, 1.5), (0, 3)),
    ('bowed-and-blown-tones', 'Pitch and level flutter', lambda p: p['speed'], (0.7, 1), (0.3, 3)),
    ('bowed-and-blown-tones', 'Register, reed', lambda p: 62, (48, 72), (36, 84)),
    ('pitch-envelopes', 'Rise into a lead note', bend_lands, (30, 80), (10, 200))]
BLOWN = {
    'Bow zigzag rate': 'blown and not bowed', 'Bow fade-in': 'blown and not bowed', 'Harmonics in the tone layer': 'one narrow pulse makes the whole reed, tone and breath are not split by harmonics'}
HAZE = [
    ('envelopes', 'Attack and release, pad', lambda p: p['attack'], (2.5, 4), (0.2, 8), 'the chord lasts about 2.5 s before the drop and must have arrived in its first third'),
    ('envelopes', 'Attack and release, pad', lambda p: p['release'], (2.5, 4), (0.2, 8), 'the chord stops and leaves the hole for the drop: that is the thing of this sound'),
    ('envelopes', 'Swell on cutoff, drive and resonance', lambda p: p['open_attack'], (0.5, 1), (0.2, 3)),
    ('noise-as-a-source', 'Noise layer under a tone', lambda p: 20.6, (12, 24), (6, 36), 'measured'),
    ('noise-as-a-source', 'Noise share that follows the opening envelope', lambda p: percent(p['puff']), (50, 100), (20, 100)),
    ('lfo-shapes', 'Drift rate, pads', lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5)),
    ('lfo-shapes', 'Fade-in of the depth', lambda p: p['grow'], (0.5, 2), (0, 8)),
    ('lfo-shapes', 'Depth of a slow LFO on cutoff', lambda p: p['motion'] * p['motion_open'], (4, 12), (1, 72))]
THROWN = [
    ('dub-chords', 'Decay', lambda p: ms(p['decay']), (150, 350), (60, 1000)),
    ('dub-chords', 'Cutoff', lambda p: rest(p, 65), (500, 1500), (250, 4000)),
    ('dub-chords', 'Resonance', lambda p: percent(p['resonance']), (20, 45), (0, 70), 'a pulse through one resonance is the method: the peak is the wood that is knocked, and it closes before the echo repeats it'),
    ('dub-chords', 'Unevenness of the chord notes (level, filter and start differ, see staggered-voice-pad)', lambda p: percent(p['uneven']), (35, 60), (0, 70)),
    ('envelopes', 'Attack, bass and pluck', lambda p: ms(p['attack']), (0, 0), (0, 3), 'dub-chords asks 1 to 5 ms for the chord, 3 ms serve both pages'),
    ('envelopes', 'Decay, stab', lambda p: ms(p['decay']), (100, 500), (50, 1200)),
    ('envelopes', 'Release, short notes', lambda p: ms(p['release']), (5, 20), (3, 60), 'dub-chords asks 60 to 200 ms for the chord, 60 ms serve both pages')]
EDGE = [
    ('evolving-pad', 'Amp attack', lambda p: p['attack'], (2.5, 4), (0.3, 10), 'held for about 3 s, and the page allows at most a third of the chord'),
    ('evolving-pad', 'Amp release', lambda p: p['release'], (2.5, 4), (1, 12)),
    ('evolving-pad', 'Movement rate', lambda p: p['speed'], (0.03, 0.2), (0.005, 0.5)),
    ('evolving-pad', 'Table or tone movement depth', lambda p: percent(p['motion'] * p['motion_duty']), (15, 40), (5, 80)),
    ('evolving-pad', 'Unison detune', lambda p: p['detune'], (8, 18), (3, 35)),
    ('evolving-pad', 'Fade-in of the movement', lambda p: p['grow'], (5, 7), (0, 8)),
    ('evolving-pad', 'Filter opening time', lambda p: p['open_attack'], (0.8, 2.2), (0.2, 10)),
    ('resonance', 'Colour on a pad or deep stab', lambda p: percent(p['resonance']), (10, 30), (0, 45), 'the band at the edge of feeding back is the thing of this sound'),
    ('resonance', 'Extra resonance by its own envelope', lambda p: percent(p['squelch']), (25, 50), (10, 70)),
    ('resonance', 'Extra resonance by its own envelope', lambda p: ms(p['squelch_time']), (50, 300), (6, 1500), 'the page takes long ones for a fade: the tone falls back from the edge while it swells'),
    ('resonance', 'Highest peak in a finished sound', lambda p: PEAKS['EDGE'], (0, 12), (0, 18), 'measured'),
    *mouth(SLOW)]

CLICK = 'the click is raw noise that is gone after 12 ms, fixed in the engine'
FRONT = 'the body begins at the zero of its sine and has no attack of its own'
GOA = {'Fall of an extra click sine': 'a drum has one sine and no second one for the click'}
TAILS = {'Dip after the click': 'the level of a drum falls in one curve after its hold, no dip can be drawn'}
SNARES = {
    'Dip in the noise layer after the hit': 'the noise has one rise and one fall, no dip can be drawn', 'Transposition of the tonal part of a found hit': 'no recording'}
HATS = {
    'Resonance at the high-pass': 'the noise filter is a band with a width (Q about 1 to 1.7) and no resonance that could be raised to a whistle', 'Random step on tone and pan': 'not clocked: every hit draws its own tone, ring and noise (vary)',
    'Pan spread': 'a drum has a fixed place in the picture, no new one for each hit', 'Level against the kick': 'set by strength and the kit mixer; at equal strength all kits keep about one loudness for each drum',
    'Narrow dip in an open hat': 'an EQ of the mix, a drum has none', 'Lateness of every second sixteenth': 'the swing of the pattern'}
SYNTH = {
    'Resonance for a ping from noise': 'the ring is made by FM and not by a filter', 'FM offset for a clang': 'wood and skin, no clang', 'FM decay': 'the ring falls with the body and has no time of its own',
    'Random step for blip patterns': 'no blip pattern', 'Low cut': 'belongs to the mix, a drum has no low cut'}
PHYSICAL = {
    'Number of modes': 'no bank of modes: one FM pair makes the partials', 'Slow counter bend': 'the pitch of a drum falls once, no second bend against it', 'Stretch of the partials of a plain wave used as skin': 'only for a plain wave; here the ratio of the FM pair spreads the partials'}
FMS = {'Hits in one random print': 'a way of working, no value of a drum'}


def kicks(name, drum, excuses):
    G = 'goa-and-soft-kicks'
    return [(G, s, v, a, b, *([excuses[s]] if s in excuses else [])) for s, v, a, b in (
        ('Start of the sweep', lambda d: begins(d[drum]), (250, 900), (120, 2000)),
        ('Time to the resting pitch', lambda d: drop_lands(d[drum]), (80, 140), (50, 220)),
        ('Tail length', lambda d: lasts(d[drum]), (180, 320), (120, 500)),
        ('Attack of the body', lambda d: 0, (1, 4), (0, 10)),
        ('Soft saturation', lambda d: db(d[drum]['push']), (1, 3), (0, 8)))]


def snare(drum, size, excuses):
    S = 'snare-synthesis'
    return [(S, s.strip(), v, a, b, *([excuses[s]] if s in excuses else [])) for s, v, a, b in (
        ('Body pitch', lambda d: round(begins(d[drum])), (250, 250), (180, 350)),
        ('Body pitch ', lambda d: hz(d[drum]['note']), (150, 150), (90, 200)),
        ('Time of the fall', lambda d: drop_lands(d[drum]), (20, 50), (8, 120)),
        ('Body length', lambda d: lasts(d[drum]), (80, 160), (40, 300)),
        ('Click length', lambda d: 12, (2, 8), (0.5, 20)),
        ('High-pass on the noise layers', lambda d: corner(d[drum]), (300, 800), (150, 2000)),
        ('Attack of the wash', lambda d: ms(d[drum]['air_attack']), (5, 15), (0, 40)),
        ('Total length', lambda d: ms(d[drum]['air_decay']), (150, 300), (80, 700)),
        ('Drive over the sum', lambda d: db(d[drum]['push']), (3, 9), (0, 24)),
        ('Differences between hits', lambda d: size, (0, 3), (0, 3)))]


def hats(likeness, jump, excuses):
    H = 'hi-hats-and-noise'
    return [(H, s.strip(), v, a, b, *([excuses[s]] if s in excuses else [])) for s, v, a, b in (
        ('High-pass', lambda d: corner(d['CLOSED_HAT']), (6000, 9000), (2000, 12000)),
        ('High-pass ', lambda d: corner(d['OPEN_HAT']), (6000, 9000), (2000, 12000)),
        ('Closed decay', lambda d: ms(d['CLOSED_HAT']['air_decay']), (20, 60), (5, 120)),
        ('Open decay', lambda d: ms(d['OPEN_HAT']['air_decay']), (150, 350), (100, 800)),
        ('Level spread', lambda d: jump, (1, 3), (0, 12)),
        ('Likeness of neighbouring hits', lambda d: likeness, (-1, 0.95), (-1, 0.95)))]


def sticks(rows):
    Y = 'synth-percussion'
    told = []
    for drum, pitch, excuses, level in rows:
        for s, v, a, b in (
                ('Fundamental', lambda d, n=drum: hz(d[n]['note']), (150, 900), (70, 3000)),
                ('Decay of the tone', lambda d, n=drum: lasts(d[n]), (30, 150), (8, 500)),
                ('Pitch drop', lambda d, n=drum: fall(d[n]), (3, 24), (0, 48)),
                ('Pitch drop ', lambda d, n=drum: drop_lands(d[n]), (5, 40), (2, 120)),
                ('Overtone ratio', lambda d, n=drum: d[n]['ratio'], (1.5, 3.2), (1.2, 8)),
                ('Level under the main drums', lambda d, x=level: x, (-10, -6), (-20, -3))):
            told.append((Y, s.strip(), v, a, b, *([excuses[s]] if s in excuses else [])))
    return told


def skins(rows):
    P = 'physical-drums'
    told = []
    for drum, strength, strike, excuses in rows:
        for s, v, a, b in (
                ('Exciter decay', lambda d, n=drum: ms(d[n]['air_decay']), (2, 15), (0.5, 80)),
                ('Ring of the fundamental', lambda d, n=drum: lasts(d[n]), (200, 700), (40, 3000)),
                ('Fast pitch fall', lambda d, n=drum: fall(d[n]), (5, 12), (1, 36)),
                ('Fast pitch fall ', lambda d, n=drum: drop_lands(d[n]), (10, 30), (4, 80)),
                ('Strength on high partials', lambda d, x=strength: x, (6, 15), (0, 30)),
                ('What a hard hit changes', lambda d, n=drum: 3 if d[n]['follow'] else 0, (3, 3), (1, 3)),
                ('Dry strike beside the resonator', lambda d, x=strike: x, (-12, -6), (-40, 0))):
            told.append((P, s.strip(), v, a, b, *([excuses[s]] if s in excuses else [])))
    return told


def toms(rows):
    F = 'fm-percussion'
    told = []
    for drum, near, excuses in rows:
        for s, v, a, b in (
                ('FM offset for a clang', lambda d, n=drum: apart(d[n]['ratio']), (near, near), (1, 40)),
                ('FM depth at the strike', lambda d, n=drum: d[n]['ring'], (2, 6), (0.5, 15)),
                ('Decay of the FM depth', lambda d, n=drum: lasts(d[n]), (5, 60), (4, 400)),
                ('Decay of the level', lambda d, n=drum: lasts(d[n]), (80, 250), (30, 600)),
                ('Pitch fall', lambda d, n=drum: fall(d[n]), (5, 24), (0, 48)),
                ('Pitch fall ', lambda d, n=drum: drop_lands(d[n]), (10, 60), (5, 200)),
                ('Body pitch', lambda d, n=drum: hz(d[n]['note']), (80, 400), (50, 2000))):
            if near or s != 'FM offset for a clang':
                told.append((F, s.strip(), v, a, b, *([excuses[s]] if s in excuses else [])))
    return told


def pages(*told):
    return [line for name, known, rows, more in told for line in page(name, known, rows, more)]


FILTERED = {
    'Bite decay': 'one envelope on the cutoff; the bite is the knock of the pitch, checked on pitch-envelopes', 'Slow attack for an opening note': 'a struck note that closes, not one that opens',
    'Smoothing of drawn curves': 'no drawn curves, the envelope is a formula'}
RANDOM = {
    'Spread on FM amount': 'no FM in this sound', 'Spread on pitch (effects only)': 'for effects only, and this is a bass', 'Chance that a note plays': 'how the line is written',
    'Slow wander inside a held note': 'the held note changes by steps of a sixteenth, which is the thing of this sound; a wander would blur their edges'}
GOA_KIT = {**GOA, 'Low-pass on the front': CLICK + ' and has no filter'}


def kit(names, rows, told, steps):
    return {'pages': names, 'rows': rows, 'not_here': pages(*[(n, k, rows, None) for n, k in told]), 'steps': steps}


def over(value):
    return [('goa-and-soft-kicks', 'Peak of the kick over the bass', lambda d: value, (1, 3), (0, 5), 'measured')]


SNARE_RANGE = {'Body pitch ': 'four kits, four snares of different size: no drum may be a copy of another kit\'s', 'Click length': CLICK, 'Differences between hits': 'measured'}
HAT_RANGE = {'Level spread': 'measured', 'Likeness of neighbouring hits': 'measured', 'Closed decay': 'a sixteenth lasts 119 to 183 ms at the tempos of this family, and at 60 ms the front of the hat had to stand 4 to 8 dB higher for the same loudness'}
DULL = {'High-pass': 'a dull hat is the job of this kit; the page goes lower for old-school hats', 'High-pass ': 'a dull hat is the job of this kit; the page goes lower for old-school hats'}

ONE = [
    *kicks('ONE DROP', 'KICK', {'Attack of the body': FRONT}),
    *kicks('ONE DROP', 'KICK_SHORT', {'Attack of the body': FRONT}),
    ('goa-and-soft-kicks', 'Low-pass on the front', lambda d: corner(d['KICK_SHORT'], 1), (2000, 5000), (800, 10000)),
    *over(1.6),
    *snare('SNARE', 0.4, SNARE_RANGE),
    *hats(0.52, 2.2, HAT_RANGE),
    *skins([
        ('LOW_PERC', 7.0, -17.8, {'Strength on high partials': 'measured', 'Dry strike beside the resonator': 'measured; a hand on a skin, and 6 dB more would lift the peak of the drum 4 dB over the kick'}),
        ('TOM', 7.3, -18.3, {'Strength on high partials': 'measured', 'Dry strike beside the resonator': 'measured; a felt beater, and 6 dB more would lift the peak of the drum 4 dB over the kick'}),
        ('HIGH_PERC', 10.1, -13.2, {'Strength on high partials': 'measured', 'Dry strike beside the resonator': 'measured'})]),
    ('physical-drums', 'Second hit, open and muted', lambda d: percent(d['HIGH_PERC']['other_decay']), (30, 60), (20, 100)),
    ('physical-drums', 'Second hit, open and muted', lambda d: abs(d['HIGH_PERC']['other_note']), (1, 3), (0, 7)),
    *sticks([('RIM', 0, {'Level under the main drums': 'measured'}, -7.4)])]
STEP = [
    ('kick-synthesis', 'Resting pitch', lambda d: hz(d['KICK']['note']), (43, 55), (38, 65)),
    ('kick-synthesis', 'Resting pitch', lambda d: hz(d['KICK_SHORT']['note']), (43, 55), (38, 65), 'the second, lighter kick stands 1.5 semitones over the heavy one, or both are one drum'),
    *[('kick-synthesis', s, v, a, b, *e) for n in ('KICK', 'KICK_SHORT') for s, v, a, b, *e in (
        ('Start of the sweep', lambda d, n=n: begins(d[n]), (250, 800), (150, 16000)),
        ('Time to fall under 200 Hz', lambda d, n=n: under(d[n], 200), (12, 25), (5, 50), 'a round kick begins at about 400 Hz and so has little way to 200: for 12 ms this one-curve fall would have to start above 700 Hz and rest after more than 60 ms'),
        ('Time to the resting pitch', lambda d, n=n: drop_lands(d[n]), (40, 60), (30, 160)),
        ('Level attack of the body', lambda d: 0, (0, 2), (0, 8)),
        ('Click or original transient on top', lambda d: 12, (3, 10), (0, 25), CLICK),
        ('Unevenness from hit to hit', lambda d, n=n: d[n]['vary'], (0, 0), (0, 0)))],
    ('kick-synthesis', 'Total length at 140 to 148 BPM', lambda d: lasts(d['KICK']), (100, 190), (70, 260), 'the page speaks of 140 to 148 BPM and a rolling bass and allows 260 ms without one: here 125 BPM, a heavy kick and a bass off the beat'),
    ('kick-synthesis', 'Total length at 140 to 148 BPM', lambda d: lasts(d['KICK_SHORT']), (100, 190), (70, 260)),
    *snare('SNARE', 0.3, SNARE_RANGE | {'Body pitch': 'a tight snare that cracks, higher than the other three', 'High-pass on the noise layers': 'a tight bright snare over a heavy kick, its weight is in the body at 177 Hz'}),
    *snare('RIDE', 0.5, SNARE_RANGE | {'Body pitch': 'the long one of the two snares, its weight is the tail', 'High-pass on the noise layers': 'the wash must stay over the bass, which plays on under it', 'Total length': 'the long snare of the kit: its name and its job'}),
    *hats(0.93, 2.1, HAT_RANGE),
    *sticks([
        ('RIM', 0, {'Level under the main drums': 'measured'}, -8.0),
        ('HIGH_PERC', 0, {'Level under the main drums': 'measured'}, -6.5),
        ('LOW_PERC', 0, {'Level under the main drums': 'measured', 'Fundamental': 'the low tom of a hall, just over the kick', 'Decay of the tone': 'a tom of a large room rings longer than a blip, the pattern leaves it the space', 'Pitch drop ': 'a large skin falls slower than a small one'}, -6.0),
        ('TOM', 0, {'Level under the main drums': 'measured; this tom stands in for a snare and is one of the main drums', 'Decay of the tone': 'a tom and no blip'}, -5.1)]),
    ('synth-percussion', 'FM offset for a clang', lambda d: apart(d['RIM']['ratio']), (18, 18), (1, 40)),
    ('synth-percussion', 'FM decay', lambda d: lasts(d['RIM']), (20, 80), (5, 400))]
TOMS = {
    'FM depth at the strike': 'plain machine toms; the page calls less than 0.5 a plain tom, and this is a trace more', 'Decay of the FM depth': 'the ring of a drum falls with its body and has no time of its own',
    'Decay of the level': 'three toms at 85 BPM that are heard to fall, they fill a gap of the pattern', 'Pitch fall ': 'the audible fall is the job of these toms; the page asks long falls to be shallow, and they are'}
SMALL = [
    *kicks('SMALL BOX', 'KICK', {'Attack of the body': FRONT, 'Soft saturation': 'a small machine with weight: the harmonics carry it on small speakers'}),
    *kicks('SMALL BOX', 'KICK_SHORT', {'Attack of the body': FRONT, 'Soft saturation': 'the hard, dry one of the two kicks', 'Tail length': 'the dry kick of the pair', 'Time to the resting pitch': 'the dry kick of the pair: tight on purpose'}),
    *over(1.6),
    *snare('SNARE', 0.5, SNARE_RANGE | {'Body pitch': 'a small box: its snare is small', 'High-pass on the noise layers': 'a noise snare of a small machine, thin on purpose', 'Total length': 'slow music takes more on the page: at 85 BPM its 300 ms at 140 are 494, and the noise is the whole snare here'}),
    *hats(0.65, 1.5, HAT_RANGE | DULL),
    *toms([('LOW_PERC', 0, TOMS), ('TOM', 0, TOMS), ('HIGH_PERC', 0, TOMS)])]
WORN = [
    *kicks('WORN TAPE', 'KICK', {'Attack of the body': FRONT}),
    *kicks('WORN TAPE', 'KICK_SHORT', {'Attack of the body': FRONT, 'Start of the sweep': 'a thud: a push and no beat is its name', 'Time to the resting pitch': 'a thud must not be heard to fall', 'Tail length': 'the short one of the two kicks'}),
    *over(2.4),
    *snare('SNARE', 0.7, SNARE_RANGE | {'High-pass on the noise layers': 'paper: thin on purpose, everything in this kit is narrow'}),
    *hats(0.47, 2.1, HAT_RANGE | DULL),
    *toms([
        ('LOW_PERC', 18, {'Decay of the FM depth': TOMS['Decay of the FM depth'], 'Decay of the level': 'a tom under the tick, at 82 BPM there is room for it'}),
        ('SECOND', 6, {'FM depth at the strike': 'a low knock out of a worn machine, nearly a plain sine', 'Decay of the FM depth': TOMS['Decay of the FM depth'], 'Decay of the level': 'a low knock at 82 BPM, there is room for it'}),
        ('TOM', 6, {'FM depth at the strike': 'the fall is the sound, a brighter stick would hide it', 'Decay of the FM depth': TOMS['Decay of the FM depth'], 'Decay of the level': 'the falling tom is the lead of this kit, it must be heard to fall', 'Pitch fall ': 'the audible fall is the job of this drum'}),
        ('HIGH_PERC', 6, {'FM depth at the strike': 'dull tin on worn tape', 'Decay of the FM depth': TOMS['Decay of the FM depth'], 'Decay of the level': 'a sheet of tin rings', 'Pitch fall': 'a sheet of tin hardly bends', 'Pitch fall ': 'a sheet of tin hardly bends', 'Body pitch': 'a small piece of tin stands higher than a skin'})])]


def sound(names, rows, told, steps, extra=()):
    return {'pages': names, 'rows': rows, 'not_here': [*pages(*[(n, k, rows, None) for n, k in told]), *extra], 'steps': steps}


FOLLOWS = {
    'ROUND': sound(['dub-bass', 'envelopes', 'fm-basics'], ROUND, [
        ('dub-bass', DUB | {'Filter attack': 'the filter stands still over this sine; what opens is the FM depth, and its time is checked on envelopes as a bass that opens late', 'Pluck layer level': 'the noise of a voice follows the same slow opening and would come after the note; the variant "Deep, plain" of the page is a sine without a pluck'}),
        ('envelopes', ENVELOPES | {'Swell on cutoff, drive and resonance': 'for a swell of half a second and more, the opening here is a fifth of that'}), ('fm-basics', FM)], [
        'dub-bass, variant "Deep, plain": a sine with 2 to 4 dB of drive; the patch has 3.5 dB',
        'dub-bass: the level sinks slowly to 60 %; the patch now sinks to 80 %, since it is the held one of the four',
        'dub-bass: start at the same point of the wave; every note restarts',
        'dub-bass: glide only when notes overlap; the engine does just that, but an overlapped note is struck again (glide-and-legato, "Hard version")']),
    'PLUMB': sound(['bass-filter-envelope', 'pitch-envelopes'], PLUMB, [('bass-filter-envelope', FILTERED), ('pitch-envelopes', PITCH)], [
        'bass-filter-envelope: soft notes are darker, not only quieter; strength moves half of the depth',
        'pitch-envelopes: an attack falls 12 to 48 semitones in 5 to 40 ms and ends on the note; 13 semitones, on the note after 32 ms',
        'bass-filter-envelope: the filter is a ladder of 24 dB, the page prefers 18 and allows 24']),
    'HOLLOW': sound(['square-saw-bass', 'pitch-envelopes'], HOLLOW, [('square-saw-bass', SQUARE), ('pitch-envelopes', PITCH)], [
        'square-saw-bass: the filter follows the note fully; it now does',
        'square-saw-bass: base cutoff 80 to 150 Hz (estimate); the patch rests at 208 Hz on its middle note, since at 147 and 185 Hz the ENVELOPE knob moved the level by more than the 14 dB the gate allows',
        'square-saw-bass: opened by 2 to 3 octaves; 24 semitones']),
    'SLIDER': sound(['square-saw-bass', 'random-per-note', 'glide-and-legato'], SLIDER, [('square-saw-bass', SQUARE), ('random-per-note', RANDOM), ('glide-and-legato', GLIDES)], [
        'square-saw-bass: the filter follows the note fully; it now does',
        'square-saw-bass: base cutoff 80 to 150 Hz (estimate); this bass is the open, rough one and rests at 466 Hz on its middle note, from where the steps close and open it',
        'random-per-note: never the pitch or phase of a bass; only width and cutoff are drawn',
        'glide-and-legato, "Hard version": an overlapped note slides and is struck again']),
    'SIREN': sound(['pitch-envelopes', 'lfo-shapes'], SIREN, [('pitch-envelopes', PITCH), ('lfo-shapes', LFO)], [
        'pitch-envelopes: a whoop has 24 semitones; the patch rises by 23',
        'pitch-envelopes: strength sets the depth, and 6 to 18 dB of drive behind a swept sine; both are there, 6.8 dB',
        'lfo-shapes: as vibrato 10 to 40 cents deep; now 40, it was 72']),
    'CELLS': sound(['formants-and-vowels', 'resonance', 'pitch-envelopes'], CELLS, [('resonance', RESONANT), ('pitch-envelopes', PITCH)], [
        'formants-and-vowels: the peaks do not follow the key; fixed in the engine',
        'formants-and-vowels: the upper peak moves by more than 4 semitones and not in step with the lower one; 15 against 11'], [*FORMANTS_NOT, NOT_PAD, STRUCK]),
    'PLUCK': sound(['bells-and-mallets', 'lfo-shapes'], PLUCK, [('lfo-shapes', LFO)], [
        'bells-and-mallets: no partial under the played note; the sine an octave below is now on the note itself',
        'bells-and-mallets: strength scales the depth of the FM with a bent curve; the engine squares it',
        'bells-and-mallets: less FM on high notes; the engine has no such tracking and only holds back what would fold']),
    'BUBBLE': sound(['formants-and-vowels', 'pitch-envelopes', 'envelopes'], BUBBLE, [('pitch-envelopes', PITCH), ('envelopes', ENVELOPES)], [
        'pitch-envelopes: a scoop starts 2 to 7 semitones below; 2.8',
        'envelopes: brightness is over before the level; 100 against 500 ms'], [*FORMANTS_NOT, NOT_PAD, POLY]),
    'DEAD STOP': sound(['envelopes', 'lfo-shapes'], DEAD_STOP, [('envelopes', ENVELOPES), ('lfo-shapes', LFO)], [
        'lfo-shapes: as vibrato 10 to 40 cents deep; now 10, it was 7',
        'envelopes: a release of 2 ms can click at the end of a note; now 5 ms, still a dead stop']),
    'LAST CHORD': sound(['evolving-pad', 'staggered-voice-pad'], LAST_CHORD, [('evolving-pad', EVOLVING), ('staggered-voice-pad', STAGGERED)], [
        'staggered-voice-pad: every note starts its movement anew, so each has its own place in the cycle; it does',
        'staggered-voice-pad: strum the chord lowest first; the order is that of the keys, the strum works for chords from one key',
        'evolving-pad: 300 to 600 Hz at rest and half key tracking; 508 Hz on the middle note, 50 %',
        'evolving-pad: opens to 1.5 to 3 kHz (estimate); the patch stops at about 1.1 kHz, since this chord hangs dark while the rest fades',
        'evolving-pad: 5 to 9 voices; a voice here has two, more cost what the chip cannot give a chord']),
    'CHOP': sound(['dub-chords', 'fm-basics'], CHOP, [('dub-chords', DUBBED), ('fm-basics', FM)], [
        'dub-chords: attack 1 to 5 ms, sustain 0 to 15 %, release 60 to 200 ms; 2 ms, 15 %, 60 ms',
        'dub-chords: opened by 1 to 2 octaves in 100 to 400 ms; 20 semitones in 120 ms',
        'dub-chords, variant "Organ dub": an octave apart, slow motion, 35 to 50 % uneven; octave, 35 %',
        'fm-ratios-and-operators: 1.5, 3 and 5 times for organs; 3']),
    'WEATHER': sound(['noise-as-a-source', 'drone', 'formants-and-vowels'], WEATHER, [('noise-as-a-source', NOISE), ('drone', DRONE)], [
        'drone: a second copy 3 to 8 cents away; there was none, now 6',
        'drone: two movements with other periods; gusts of a bar, a wander of 0.5 Hz and a vowel of 20 s'], [*FORMANTS_NOT, NOT_SPEECH, POLY]),
    'REED': sound(['bowed-and-blown-tones', 'pitch-envelopes'], REED, [('bowed-and-blown-tones', BLOWN), ('pitch-envelopes', PITCH)], [
        'bowed-and-blown-tones: one voice, legato, a tied note is not blown anew; the patch glides and does not restart',
        'bowed-and-blown-tones: the breath speaks before the tone; the engine starts both together, so this cannot be followed',
        'pitch-envelopes: a scoop starts 2 to 7 semitones below; 2']),
    'HAZE': sound(['envelopes', 'noise-as-a-source', 'lfo-shapes'], HAZE, [('envelopes', ENVELOPES | {'Release, short notes': 'a pad, its release is checked in the row for pads'}), ('noise-as-a-source', NOISE), ('lfo-shapes', LFO)], [
        'noise-as-a-source: the cuff of noise rises with the opening; before, it stood still at one level',
        'evolving-pad was not taken: it asks for a release of 1 s and more and for chords of 4 bars, this chord must stop dead']),
    'THROWN': sound(['dub-chords', 'envelopes'], THROWN, [('dub-chords', DUBBED), ('envelopes', ENVELOPES)], [
        'dub-chords: sustain 0 to 15 %; 0',
        'dub-chords: opened by 1 to 2 octaves in 100 to 400 ms; 26 semitones, about 22 of them at a firm stroke, in 110 ms',
        'envelopes: brightness is over before the level; 110 against 350 ms']),
    'EDGE': sound(['evolving-pad', 'resonance', 'formants-and-vowels'], EDGE, [('evolving-pad', EVOLVING), ('resonance', RESONANT)], [
        'evolving-pad: half key tracking; 50 %',
        'evolving-pad: keep resonance under 20 %; not followed, the band at the edge is what this pad is'], [*FORMANTS_NOT, NOT_SPEECH, POLY]),
    'ONE DROP': kit(['goa-and-soft-kicks', 'snare-synthesis', 'hi-hats-and-noise', 'physical-drums', 'synth-percussion'], ONE, [
        ('goa-and-soft-kicks', GOA), ('snare-synthesis', SNARES), ('hi-hats-and-noise', HATS), ('physical-drums', PHYSICAL), ('synth-percussion', SYNTH)], [
        'goa-and-soft-kicks, variant "Dub kick": start 150 to 300 Hz, tail 250 to 400 ms, hardly a click; 260 Hz, 320 ms, click 0.1',
        'physical-drums: the partials of a skin lie at 1, 1.6, 2.1 times; the FM pairs stand at 1.59, 2.2 and 1.83',
        'the shaker and the fly cymbal have no page of their own and stayed as they were']),
    'STEPPERS': kit(['kick-synthesis', 'snare-synthesis', 'hi-hats-and-noise', 'synth-percussion'], STEP, [
        ('kick-synthesis', TAILS), ('snare-synthesis', SNARES), ('hi-hats-and-noise', HATS), ('synth-percussion', SYNTH)], [
        'kick-synthesis: the last part of the pitch stands still; on the note after 59 ms of 259',
        'hi-hats-and-noise, variant "Metal hat": 4 to 6 tones in no simple ratio with noise under them; 6 tones',
        'the tambourine has no page of its own and stayed as it was']),
    'SMALL BOX': kit(['goa-and-soft-kicks', 'snare-synthesis', 'hi-hats-and-noise', 'fm-percussion'], SMALL, [
        ('goa-and-soft-kicks', GOA_KIT), ('snare-synthesis', SNARES), ('hi-hats-and-noise', HATS), ('fm-percussion', FMS | {'FM offset for a clang': 'for a clang; step 2 of the page takes whole octaves for a tuned hit, and these toms are tuned'})], [
        'fm-percussion: a falling sine is the skin; three of them, 98, 131 and 185 Hz',
        'blip, tick and bit cymbal have no page of their own and stayed as they were']),
    'WORN TAPE': kit(['goa-and-soft-kicks', 'snare-synthesis', 'hi-hats-and-noise', 'fm-percussion'], WORN, [
        ('goa-and-soft-kicks', GOA_KIT), ('snare-synthesis', SNARES), ('hi-hats-and-noise', HATS), ('fm-percussion', FMS)], [
        'physical-drums: every second hit 1 to 3 semitones away and shorter; the falling tom keeps its two hits, 3.2 semitones apart',
        'tick, wood ping and hiss puff have no page of their own and stayed as they were']),
}
