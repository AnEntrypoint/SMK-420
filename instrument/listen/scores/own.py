import melodee_nightly as sounds
import melodee_nightly_kit as protocol
import songs
from melodee_nightly_kit import *

SYNTHS, DRUMS_ON = (1, 2, 3, 4), 5
SCALE = (36, 41, 48, 55, 60, 67, 72)
SCALE_BPM = 60


class Own(protocol.Melodee):
    def install(self):
        self.ask(82, 0, wait=300)
        self.press('OCT+', after_ms=500)


def begin(name, song, **options):
    t = Own(name, song['bpm'], **options)
    sounds.begin(t, song['bpm'])
    return t


def kit(t, name, level):
    shape, lanes, edits = sounds.KITS[name]
    t.drums(DRUMS_ON, shape, {LEVEL: level}, lanes, edits)


def bass(t, patch, level, duck=0, **settings):
    t.fm(1, patch, {LEVEL: level, VOICE: MONO, **settings})
    if duck:
        t.ducked(1, duck)


def play(t, song, first, last, bass_from=()):
    parts = song['parts']
    t.select(1)
    t.picture('stage')
    t.start()
    t.clock(last - first)
    t.play(1, parts['bass'], first, last)
    t.play(2, parts.get('line', []) + parts.get('zap', []), first, last)
    t.play(3, parts.get('chord', []), first, last)
    t.play(4, parts.get('pad', []), first, last)
    drums = [n for name in ('kick', 'snare', 'hat', 'open', 'clap', 'perc') for n in parts.get(name, [])]
    t.play(DRUMS_ON, drums, first, last)
    t.sweeps(2, 74, ((8, 44), (32, 64), (40, 58), (48, 84), (52, 60), (62, 88), (64, 66)), first, last)
    t.sweeps(3, 74, ((0, 50), (32, 72), (48, 60), (64, 78)), first, last)
    t.sweeps(4, 74, ((0, 50), (32, 60), (48, 74), (64, 66)), first, last)
    t.picture('playing', last - first - 2)
    t.stop(last - first, tail_ms=7000)
    t.starts = sorted({n[0] - first for notes in parts.values() for n in notes if first <= n[0] < last})
    return t


def techno(name='techno', first=0, last=64, **options):
    song = songs.techno()
    t = begin(name, song, **options)
    t.shared(1, (HARD, 127, 58, 74, 0), (REVERB, 127, 92, 70, 20), (ROOM, 127, 40, 60, 10), budget=32)
    bass(t, sounds.rumble(), 100, 52)
    t.sends(1, 44, 0, 0)
    t.prophet(2, sounds.MACHINE, {LEVEL: 96, VOICE: MONO})
    t.sends(2, 34, 30, 40)
    t.fm(3, sounds.stab(), {LEVEL: 96, **sounds.STEREO})
    t.sends(3, 20, 70, 0)
    t.fm(4, sounds.glass_pad(), {LEVEL: 72, **sounds.STEREO})
    t.ducked(4, 48)
    t.sends(4, 0, 70, 0)
    kit(t, 'techno', 112)
    t.sends(DRUMS_ON, 26, 0, 16)
    return play(t, song, first, last)


def psytrance(name='psytrance', first=0, last=64, **options):
    song = songs.psytrance()
    t = begin(name, song, **options)
    t.shared(1, (SOFT, 127, 60, 84, 0), (REVERB, 127, 80, 60, 24), (PHASER, 127, 22, 74, 0), budget=32)
    bass(t, sounds.saw_bass(), 104)
    t.sends(1, 24, 0, 0)
    t.prophet(2, sounds.ACID, {LEVEL: 100, VOICE: MONO})
    t.sends(2, 50, 22, 30)
    t.fm(3, sounds.stab(), {LEVEL: 90, **sounds.STEREO})
    t.fm(4, sounds.glass_pad(), {LEVEL: 80, **sounds.STEREO})
    t.ducked(4, 48)
    t.sends(4, 0, 60, 60)
    kit(t, 'psytrance', 112)
    t.sends(DRUMS_ON, 14, 4, 0)
    return play(t, song, first, last)


def dub_techno(name='dub-techno', first=0, last=64, **options):
    song = songs.dub_techno()
    song['parts']['chord'] = sounds.echoed(song['parts']['chord'])
    t = begin(name, song, **options)
    t.shared(0, (TAPE, 90, 50, 70, 0), (PHASER, 54, 14, 60, 0), (REVERB, 84, 110, 84, 22), budget=32)
    bass(t, sounds.dub_sub(), 104, 36)
    t.sends(1, 0, 0, 0)
    t.prophet(3, sounds.DUB_CHORD, {LEVEL: 108, **sounds.STEREO})
    t.sends(3, 84, 0, 0)
    t.fm(4, sounds.glass_pad(), {LEVEL: 76, **sounds.STEREO})
    t.ducked(4, 40)
    t.sends(4, 70, 0, 0)
    kit(t, 'dub-techno', 108)
    t.sends(DRUMS_ON, 7, 0, 0)
    return play(t, song, first, last)


def psydub(name='psydub', first=0, last=64, **options):
    song = songs.psydub()
    song['parts']['chord'] = sounds.echoed(song['parts']['chord'], 0.75, 3, 0.55)
    t = begin(name, song, **options)
    t.shared(0, (TAPE, 80, 50, 70, 0), (FLANGER, 40, 20, 60, 0), (REVERB, 76, 98, 76, 22), budget=32)
    bass(t, sounds.dub_sub(), 104)
    t.prophet(2, sounds.MELODY, {LEVEL: 100, VOICE: MONO})
    t.sends(2, 60, 0, 0)
    t.fm(3, sounds.stab(78), {LEVEL: 96, **sounds.STEREO})
    t.sends(3, 64, 0, 0)
    t.fm(4, sounds.glass_pad(), {LEVEL: 76, **sounds.STEREO})
    t.sends(4, 70, 0, 0)
    kit(t, 'psydub', 110)
    t.sends(DRUMS_ON, 9, 0, 0)
    return play(t, song, first, last)


def in_tune(track):
    t = Own(f'tuning-{track}', SCALE_BPM)
    t.whole(BPM, SCALE_BPM)
    if track == 1:
        t.fm(1, sounds.dub_sub(), {LEVEL: 100, VOICE: MONO})
    elif track == 4:
        t.fm(4, sounds.glass_pad(), {LEVEL: 100})
    else:
        plain = sounds.ACID | dict(LEVEL_B=0, ENV_FILTER=0, RES=0, CUTOFF=90, SUS_A=120, VINTAGE=0)
        t.prophet(track, plain, {LEVEL: 100, VOICE: MONO})
    t.start()
    t.scale = [(i, 0.8, note, 100) for i, note in enumerate(SCALE)]
    t.play(track, t.scale)
    t.starts = sorted([n[0] for n in t.scale] + [n[0] + n[1] for n in t.scale])
    t.stop(len(SCALE), tail_ms=3000)
    return t


def first_hits():
    t = Own('untouched', 120)
    t.picture('start')
    t.start()
    for i, channel in enumerate((*SYNTHS, DRUMS_ON)):
        t.note(channel, i * 2, 1, 36 if channel == DRUMS_ON else 60, 100)
    t.starts = list(range(0, 11))
    t.stop(10, tail_ms=3000)
    return t


def takes():
    yield first_hits()
    yield techno()
    yield psytrance()
    yield dub_techno()
    yield psydub()
    for track in SYNTHS:
        yield in_tune(track)
    yield techno('load', first=48, last=64, strict=True, usb_audio=True)
