import ear
import songs
from melodee_nightly_kit import *

STEREO = {SPRD: 70}


def saw_bass(brightness=88, pluck=58, sub=99):
    return dx('PSY BASS', 5, 6,
              operator(sub, rates=(99, 40, 30, 78), levels=(99, 97, 94, 0)),
              operator(70, rates=(99, pluck, 40, 78), levels=(99, 60, 40, 0), velocity=2),
              operator(92, rates=(99, 48, 30, 80), levels=(99, 92, 88, 0)),
              operator(brightness, rates=(99, pluck, 40, 80), levels=(99, 76, 60, 0), velocity=3),
              operator(84, rates=(99, 58, 40, 80), levels=(99, 86, 76, 0)),
              operator(brightness - 4, 2, rates=(99, pluck + 6, 40, 80), levels=(99, 70, 50, 0), velocity=3))


def rumble():
    return dx('RUMBLE', 5, 4,
              operator(99, rates=(88, 50, 30, 62), levels=(99, 94, 90, 0)),
              operator(68, rates=(90, 58, 30, 62), levels=(99, 78, 70, 0), velocity=2),
              operator(78, rates=(88, 55, 30, 62), levels=(99, 88, 80, 0), detune=0),
              operator(76, 1, rates=(90, 62, 30, 62), levels=(99, 74, 60, 0), velocity=3),
              operator(0), operator(0))


def dub_sub():
    return dx('DUB SUB', 5, 3,
              operator(99, rates=(86, 38, 25, 66), levels=(99, 96, 92, 0)),
              operator(62, rates=(90, 52, 30, 66), levels=(99, 84, 70, 0), velocity=2),
              operator(74, 2, rates=(86, 48, 30, 66), levels=(99, 84, 70, 0)),
              operator(60, 1, rates=(90, 55, 30, 66), levels=(99, 80, 60, 0), velocity=2))


def stab(shine=80):
    return dx('STAB', 5, 5,
              operator(94, rates=(92, 52, 30, 46), levels=(99, 88, 82, 0), detune=-4, velocity=2),
              operator(shine, rates=(96, 56, 32, 50), levels=(99, 78, 70, 0), velocity=6),
              operator(94, rates=(90, 50, 30, 45), levels=(99, 88, 82, 0), detune=4, velocity=2),
              operator(shine - 6, 3, rates=(96, 60, 32, 50), levels=(99, 74, 62, 0), velocity=6),
              operator(86, 2, rates=(88, 54, 30, 44), levels=(99, 84, 76, 0), detune=2, velocity=3),
              operator(shine - 2, 1, rates=(96, 58, 32, 50), levels=(99, 76, 66, 0), velocity=6),
              lfo=(28, 0, 6, 0), sensitivity=1)


def glass_pad():
    return dx('GLASS PAD', 5, 4,
              operator(94, rates=(42, 40, 30, 38), levels=(99, 96, 94, 0), detune=-5),
              operator(66, rates=(34, 30, 30, 40), levels=(99, 90, 84, 0)),
              operator(94, rates=(40, 40, 30, 37), levels=(99, 96, 94, 0), detune=5),
              operator(62, 2, rates=(30, 28, 30, 40), levels=(99, 88, 80, 0)),
              operator(82, 2, rates=(36, 38, 30, 36), levels=(99, 94, 90, 0), detune=3),
              operator(60, 3, rates=(28, 28, 30, 40), levels=(99, 86, 78, 0)),
              lfo=(26, 0, 8, 0), sensitivity=1)


ACID = dict(SAW_A=1, PULSE_A=0, SAW_B=0, PULSE_B=1, TRI_B=0, PW_B=58, FREQ_A=0, FREQ_B=24, FINE_B=6, KEY_B=1, LOW_B=0, SYNC=0, LEVEL_A=110, LEVEL_B=74, NOISE=0,
            CUTOFF=40, RES=92, KEY_FILTER=1, FILTER_REV=1, ENV_FILTER=52, VEL_FILTER=1, VEL_AMP=0, ATK_F=0, ATK_A=0, DEC_F=50, DEC_A=66,
            SUS_F=0, SUS_A=70, REL_F=40, REL_A=36, RELEASE_ON=1, GLIDE=0, VINTAGE=0, BEND=12)
MACHINE = dict(SAW_A=0, PULSE_A=1, SAW_B=1, PULSE_B=0, TRI_B=0, PW_A=44, FREQ_A=0, FREQ_B=24, FINE_B=9, KEY_B=1, LOW_B=0, SYNC=0, LEVEL_A=100, LEVEL_B=100, NOISE=6,
               CUTOFF=44, RES=62, KEY_FILTER=1, FILTER_REV=0, ENV_FILTER=44, VEL_FILTER=1, VEL_AMP=0, ATK_F=0, ATK_A=0, DEC_F=48, DEC_A=60,
               SUS_F=8, SUS_A=40, REL_F=44, REL_A=44, RELEASE_ON=1, VINTAGE=20, POLY_B=18, POLY_FREQ=1)
DUB_CHORD = dict(SAW_A=1, PULSE_A=0, SAW_B=1, PULSE_B=1, TRI_B=0, PW_B=70, FREQ_A=0, FREQ_B=24, FINE_B=14, KEY_B=1, LOW_B=0, SYNC=0, LEVEL_A=100, LEVEL_B=92, NOISE=5,
                 CUTOFF=58, RES=44, KEY_FILTER=1, FILTER_REV=1, ENV_FILTER=40, VEL_FILTER=1, VEL_AMP=1, ATK_F=8, ATK_A=4, DEC_F=60, DEC_A=72,
                 SUS_F=0, SUS_A=30, REL_F=62, REL_A=64, RELEASE_ON=1, VINTAGE=40)
MELODY = dict(SAW_A=0, PULSE_A=1, SAW_B=0, PULSE_B=0, TRI_B=1, PW_A=52, FREQ_A=0, FREQ_B=24, FINE_B=8, KEY_B=1, LOW_B=0, SYNC=0, LEVEL_A=88, LEVEL_B=110, NOISE=3,
              CUTOFF=66, RES=40, KEY_FILTER=1, FILTER_REV=0, ENV_FILTER=30, VEL_FILTER=1, VEL_AMP=1, ATK_F=14, ATK_A=8, DEC_F=70, DEC_A=78,
              SUS_F=30, SUS_A=84, REL_F=66, REL_A=66, RELEASE_ON=1, LFO_TRI=1, LFO_RATE=86, LFO_INITIAL=16, WHEEL_PW_A=1, WHEEL_FREQ_B=1,
              VINTAGE=30, BEND=12)

LEVELS = {'techno': (100, 88, 84, 116), 'psytrance': (104, 90, 80, 116), 'dub-techno': (104, 74, 96, 112), 'psydub': (106, 92, 84, 112)}
CLICK, KNOCK = 75, 50
KITS = {
    'techno': ((64, 90, 62, 60, 100, 0, 104), dict(CLAP=104, HAT_C=88, HAT_O=92, TOM=84, RIM=84),
               {'KICK': (-2, 6, 30, 0), 'TOM_H': (-4, -52, 20, 0), 'CLAP': (-2, -8, 10, 0), 'HAT_C': (1, -10, 0, 0), 'HAT_O': (0, -16, 0, 0), 'RIM': (2, -10, 0, 0), 'CLAVE': (-6, -50, 0, 50)}),
    'psytrance': ((64, 100, 40, 64, 100, 0, 84), dict(CLAP=98, HAT_C=80, HAT_O=92, TOM=96, RIM=92),
                  {'KICK': (-3, -34, 40, 0), 'TOM_H': (0, -60, 30, 0), 'CLAP': (2, -18, 12, 0), 'HAT_C': (3, -26, 10, 0), 'HAT_O': (2, -26, 10, 0), 'CLAVE': (-2, -56, 0, 30)}),
    'dub-techno': ((64, 50, 56, 60, 100, 1, 50), dict(HAT_C=76, HAT_O=76, RIM=84),
                   {'KICK': (-5, -4, -20, 0), 'HAT_C': (-3, -20, -14, 0), 'HAT_O': (-3, -22, -14, 0), 'RIM': (-5, 0, -10, 0)}),
    'psydub': ((64, 64, 58, 72, 100, 0, 70), dict(SNARE=108, HAT_C=80, RIM=84),
               {'KICK': (0, -6, 6, 0), 'SNARE': (-3, -8, 16, 0), 'HAT_C': (0, -20, 0, 0), 'RIM': (5, -6, 0, 0)})}


def kit(t, name):
    shape, lanes, edits = KITS[name]
    t.drums(4, shape, {LEVEL: LEVELS[name][3]}, lanes, edits)


def layered_kick(kicks, *layers):
    return kicks + [(beat, length, note, velocity) for beat, length, _, _ in kicks for note, velocity in layers]


def begin(t, bpm):
    t.whole(CLOCK, 1)
    t.whole(BPM, bpm)


def ready(t, first, last):
    t.select(1)
    t.picture('stage')
    t.start()
    t.clock(last - first)


def finish(t, first, last, tail_ms=6000):
    t.picture('playing', last - first - 2)
    t.stop(last - first, tail_ms=tail_ms)
    return t


def quiet_before(notes, gaps):
    return [n for n in notes if not any(a <= n[0] < b for a, b in gaps)]


def echoed(notes, step=0.75, repeats=4, fall=0.62):
    out = list(notes)
    taken = {(round(b * 8), n) for b, l, n, v in notes}
    for beat, length, note, velocity in notes:
        for i in range(1, repeats + 1):
            at, loud = beat + i * step, round(velocity * fall ** i)
            if at < 64 and loud > 7 and (round(at * 8), note) not in taken:
                taken.add((round(at * 8), note))
                out.append((at, length, note, loud))
    return sorted(out)


def zapped(t, channel, zaps, first, last, spread):
    for beat, *_ in zaps:
        if first <= beat < last:
            for i in range(9):
                t.bend(channel, 8191 * (1 - i / 4), beat - first + i / spread)
            t.bend(channel, 0, beat - first + 0.45)


def techno(name='techno', tracks=(1, 2, 3, 4), first=0, last=64, **options):
    song = songs.techno()
    parts = song['parts']
    t = Melodee(name, song['bpm'], **options)
    begin(t, song['bpm'])
    level = LEVELS['techno']
    t.shared(1, (HARD, 127, 58, 74, 0), (REVERB, 127, 92, 70, 20), (ROOM, 127, 40, 60, 10), budget=32)
    t.fm(1, rumble(), {LEVEL: level[0], VOICE: MONO})
    t.ducked(1, 52)
    t.sends(1, 44, 0, 0)
    t.prophet(2, MACHINE, {LEVEL: level[1], VOICE: MONO})
    t.ducked(2, 26)
    t.sends(2, 34, 30, 40)
    t.fm(3, stab(), {LEVEL: level[2], **STEREO})
    t.ducked(3, 40)
    t.sends(3, 20, 70, 0)
    kit(t, 'techno')
    t.sends(4, 26, 0, 16)
    ready(t, first, last)
    if 1 in tracks:
        t.play(1, [n for n in parts['bass'] if not 48 <= n[0] < 52], first, last)
        t.sweeps(1, 74, ((0, 50), (16, 58), (32, 70), (48, 60), (64, 74)), first, last)
    if 2 in tracks:
        t.play(2, parts['line'], first, last)
        t.sweeps(2, 74, ((8, 44), (32, 64), (40, 58), (48, 84), (52, 60), (62, 88), (64, 66)), first, last)
        t.sweeps(2, 71, ((8, 60), (40, 66), (52, 84), (64, 70)), first, last)
    if 3 in tracks:
        t.play(3, parts['chord'], first, last)
        t.play(3, [(b, l, n, 34) for b, l, n, v in parts['pad']], first, last)
        t.sweeps(3, 74, ((16, 48), (32, 62), (48, 76), (52, 60), (64, 82)), first, last)
    if 4 in tracks:
        t.play(4, layered_kick(parts['kick'], (KNOCK, 96), (CLICK, 80)) + parts['hat'] + parts['open'] + parts['clap'] + parts['perc'], first, last)
        t.play(4, [(52, 1, 49, 74), (32, 1, 49, 60)], first, last)
    return finish(t, first, last)


def psytrance(name='psytrance', tracks=(1, 2, 3, 4), first=0, last=64, **options):
    song = songs.psytrance()
    parts = song['parts']
    t = Melodee(name, song['bpm'], **options)
    begin(t, song['bpm'])
    level = LEVELS['psytrance']
    t.shared(1, (SOFT, 127, 60, 84, 0), (REVERB, 127, 80, 60, 24), (PHASER, 127, 22, 74, 0), budget=32)
    t.fm(1, saw_bass(), {LEVEL: level[0], VOICE: MONO})
    t.sends(1, 24, 0, 0)
    t.prophet(2, ACID, {LEVEL: level[1], VOICE: MONO})
    t.sends(2, 50, 22, 30)
    t.fm(3, glass_pad(), {LEVEL: level[2], **STEREO})
    t.ducked(3, 48)
    t.sends(3, 0, 60, 60)
    kit(t, 'psytrance')
    t.sends(4, 14, 4, 0)
    ready(t, first, last)
    if 1 in tracks:
        t.play(1, parts['bass'], first, last)
        t.sweeps(1, 74, ((0, 52), (16, 60), (28, 70), (32, 58), (48, 72), (52, 60), (64, 74)), first, last)
    if 2 in tracks:
        zaps = parts['zap']
        t.play(2, quiet_before(parts['line'], [(b, b + 0.5) for b, *_ in zaps]) + zaps, first, last)
        zapped(t, 2, zaps, first, last, 28)
        t.sweeps(2, 74, ((16, 44), (32, 72), (40, 56), (48, 90), (52, 56), (63, 92), (64, 64)), first, last)
        t.sweeps(2, 71, ((16, 56), (48, 72), (64, 78)), first, last)
    if 3 in tracks:
        t.play(3, parts['pad'], first, last)
        t.sweeps(3, 74, ((32, 48), (48, 76), (64, 66)), first, last)
    if 4 in tracks:
        t.play(4, layered_kick(parts['kick'], (KNOCK, 110), (CLICK, 96)) + parts['hat'] + parts['open'] + parts['clap'], first, last)
        t.play(4, [(52, 1, 49, 70), (16, 1, 49, 56)], first, last)
    return finish(t, first, last)


def dub_techno(name='dub-techno', tracks=(1, 2, 3, 4), first=0, last=64, **options):
    song = songs.dub_techno()
    parts = song['parts']
    t = Melodee(name, song['bpm'], **options)
    begin(t, song['bpm'])
    level = LEVELS['dub-techno']
    t.shared(0, (TAPE, 90, 50, 70, 0), (PHASER, 54, 14, 60, 0), (REVERB, 84, 110, 84, 22), budget=32)
    t.fm(1, dub_sub(), {LEVEL: level[0], VOICE: MONO})
    t.ducked(1, 36)
    t.sends(1, 0, 0, 0)
    t.fm(2, glass_pad(), {LEVEL: level[1], **STEREO})
    t.ducked(2, 40)
    t.sends(2, 70, 0, 0)
    t.prophet(3, DUB_CHORD, {LEVEL: level[2], **STEREO})
    t.ducked(3, 20)
    t.sends(3, 84, 0, 0)
    kit(t, 'dub-techno')
    t.sends(4, 7, 0, 0)
    ready(t, first, last)
    if 1 in tracks:
        t.play(1, parts['bass'], first, last)
    if 2 in tracks:
        t.play(2, parts['pad'], first, last)
        t.sweeps(2, 74, ((0, 50), (32, 70), (48, 58), (64, 72)), first, last)
    if 3 in tracks:
        t.play(3, echoed(parts['chord']), first, last)
        t.sweeps(3, 74, ((0, 50), (16, 62), (32, 74), (40, 56), (56, 84), (64, 60)), first, last)
    if 4 in tracks:
        t.play(4, parts['kick'] + parts['hat'] + parts['open'] + parts['perc'], first, last)
    return finish(t, first, last, tail_ms=8000)


def psydub(name='psydub', tracks=(1, 2, 3, 4), first=0, last=64, **options):
    song = songs.psydub()
    parts = song['parts']
    t = Melodee(name, song['bpm'], **options)
    begin(t, song['bpm'])
    level = LEVELS['psydub']
    t.shared(0, (TAPE, 80, 50, 70, 0), (FLANGER, 40, 20, 60, 0), (REVERB, 76, 98, 76, 22), budget=32)
    t.fm(1, dub_sub(), {LEVEL: level[0], VOICE: MONO})
    t.sends(1, 0, 0, 0)
    t.prophet(2, MELODY, {LEVEL: level[1], VOICE: POLY, NOTE_FX: NOTE_ECHO, NOTE_MIX: 74, NOTE_RATE: 1, NOTE_CHAR: 52})
    t.sends(2, 60, 0, 0)
    t.fm(3, stab(78), {LEVEL: level[2], **STEREO})
    t.sends(3, 64, 0, 0)
    kit(t, 'psydub')
    t.sends(4, 9, 0, 0)
    ready(t, first, last)
    if 1 in tracks:
        t.play(1, parts['bass'], first, last)
        t.sweeps(1, 74, ((0, 54), (32, 70), (48, 60), (64, 76)), first, last)
    if 2 in tracks:
        t.play(2, parts['line'] + parts['zap'], first, last)
        zapped(t, 2, parts['zap'], first, last, 24)
        t.sweeps(2, 74, ((16, 54), (32, 72), (48, 60), (63, 84), (64, 64)), first, last)
    if 3 in tracks:
        t.play(3, echoed(parts['chord'], 0.75, 3, 0.55), first, last)
        t.sweeps(3, 74, ((8, 50), (32, 66), (48, 54), (64, 74)), first, last)
    if 4 in tracks:
        t.play(4, parts['kick'] + parts['snare'] + parts['hat'] + parts['perc'], first, last)
    return finish(t, first, last, tail_ms=8000)


def single(part):
    t = Melodee('single-' + part, songs.SINGLES_BPM)
    t.whole(BPM, songs.SINGLES_BPM)
    t.whole(BUDGET, 32)
    channel, notes = 1, songs.SINGLES[part]
    if part in ('kick', 'hat'):
        channel = 4
        kit(t, 'techno')
        t.select(4)
        if part == 'kick':
            notes = layered_kick(notes, (KNOCK, 96), (CLICK, 80))
    elif part == 'bass':
        t.fm(1, saw_bass(), {LEVEL: 104, VOICE: MONO})
    elif part == 'lead':
        t.prophet(1, MELODY, {LEVEL: 100, VOICE: MONO})
    else:
        t.prophet(1, DUB_CHORD, {LEVEL: 100, **STEREO})
    t.wait(300)
    t.picture('sound')
    t.start()
    t.play(channel, notes, 0, 8)
    t.stop(songs.SINGLES_BEATS, tail_ms=3000)
    return t


SWEPT = ACID | dict(CUTOFF=30, RES=88, ENV_FILTER=24)
LOW, HIGH = 240, 700


def filter_on_faders(t):
    t.down('FADER BANK', 900)
    t.pad(11)
    t.picture('fader-bank-filter')
    t.up('FADER BANK')
    for value in range(0, LOW + 1, 20):
        t.fader(1, value)


def slide(t, start, end, first, last):
    steps = round((last - first) * 60e3 / t.bpm / 10)
    for i in range(steps + 1):
        t.fader(1, start + (end - start) * i / steps, first + (last - first) * i / steps)


def turns(t):
    slide(t, LOW, HIGH, 8, 16)
    t.picture('top', 15.9)
    slide(t, HIGH, LOW, 16, 24)
    t.picture('bottom', 23.9)
    for i in range(16):
        slide(t, *((LOW, HIGH - 150) if i % 2 == 0 else (HIGH - 150, LOW)), 24 + i / 2, 24.45 + i / 2)
    t.picture('wiggled', 31.9)


def sweep():
    song = songs.sweep()
    t = Melodee('sweep', song['bpm'])
    t.whole(BPM, song['bpm'])
    t.prophet(1, SWEPT, {LEVEL: 100, VOICE: MONO})
    t.select(1)
    filter_on_faders(t)
    t.picture('before')
    t.start()
    t.play(1, song['parts']['line'], 0, 32)
    turns(t)
    t.stop(32, tail_ms=2500)
    return t


def sweep_recorded():
    song = songs.sweep()
    t = Melodee('sweep-recorded', song['bpm'], group='sweep', title='sweep-recorded')
    t.whole(CLOCK, 1)
    t.whole(BPM, song['bpm'])
    t.prophet(1, SWEPT, {LEVEL: 100, VOICE: MONO, SLEN: 64, SDIV: 1})
    t.select(1)
    filter_on_faders(t)
    t.press('SEQ REC')
    t.picture('armed')
    t.start()
    t.clock(64)
    t.play(1, song['parts']['line'], 0, 32)
    turns(t)
    t.press('SEQ REC', beat=31.95)
    t.picture('playback-start', 33)
    t.picture('playback-top', 47.9)
    t.picture('playback-end', 63.5)
    t.stop(64, tail_ms=2500)
    return t


def takes():
    yield techno()
    yield psytrance()
    yield dub_techno()
    yield psydub()
    for part in ('kick', 'bass', 'lead', 'chord', 'hat'):
        yield single(part)
    yield sweep()
    yield sweep_recorded()
    yield techno('load', first=48, last=64, strict=True, usb_audio=True)
    yield techno('load-loose', first=48, last=64, usb_audio=True)


def after(out):
    ear.after(out, takes())
