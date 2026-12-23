import pathlib
import re

import songs

SOUND = pathlib.Path(__file__).resolve().parents[2] / 'sound'
RATE = 44100


def names(header, enum):
    text = (SOUND / header).read_text()
    body = re.search(r'enum ' + enum + r' \{(.*?)\}', text, re.S)[1]
    result, value = {}, 0
    for item in filter(None, (part.strip() for part in body.split(','))):
        name, _, given = (piece.strip() for piece in item.partition('='))
        value = result.get(given, value) if not given.isdigit() else int(given)
        result[name] = value
        value += 1
    return result


PITCHED = names('voice.h', 'snd_control')
KINDS = names('voice.h', 'snd_kind')
STYLES = names('sounds.h', 'snd_style')
SHARED = names('rig.h', 'snd_shared_control')
DRUM = names('drums.h', 'snd_drum_name')
DRUM_KNOB = names('drums.h', 'snd_drum_control')
TRACK_KNOB = {name: PITCHED['SND_CONTROLS'] + i for i, name in enumerate(('SND_TRACK_REVERB', 'SND_TRACK_DELAY', 'SND_TRACK_DRIVE', 'SND_TRACK_LEVEL'))}
KNOB = {name[4:].lower(): value for name, value in PITCHED.items()} | {name[10:].lower(): value for name, value in TRACK_KNOB.items()}
BASS, LEAD, STAB, PAD, DRUMS = range(5)
TIME = {'1/16': 4, '1/8': 7, '3/16': 9, '1/4': 10}
MIDDLE, TOP = 8192, 16383
ON_NOTE = {36: 'KICK', 37: 'RIM', 38: 'SNARE', 39: 'CLAP', 42: 'CLOSED_HAT', 46: 'OPEN_HAT', 45: 'LOW_PERC', 50: 'HIGH_PERC', 70: 'SHAKER', 51: 'RIDE'}


class Score:
    def __init__(self, name, bpm, style, kit=None):
        self.name, self.bpm, self.style, self.events, self.starts = name, bpm, STYLES['SND_' + style], [], []
        self.put(0, 'tempo', round(60e6 / bpm))
        for kind in range(4):
            self.sound(kind, style)
        self.put(0, 'kit', STYLES['SND_' + (kit or style)])

    def put(self, beat, verb, a=0, b=0, c=0):
        self.events.append((round(beat * 60 / self.bpm * RATE), len(self.events), verb, int(a), int(b), int(c)))

    def sound(self, track, style, beat=0):
        self.put(beat, 'sound', track, STYLES['SND_' + style])

    def set(self, track, beat=0, **knobs):
        for name, value in knobs.items():
            self.put(beat, 'set', track, KNOB[name], max(0, min(TOP, round(value))))

    def shared(self, beat=0, **knobs):
        for name, value in knobs.items():
            self.put(beat, 'shared', SHARED['SND_SHARED_' + name.upper()], max(0, min(TOP, round(value))))

    def drum(self, name, beat=0, **knobs):
        for knob, value in knobs.items():
            self.put(beat, 'drum', DRUM['SND_' + name], DRUM_KNOB['SND_DRUM_' + knob.upper()], max(0, min(TOP, round(value))))

    def line(self, track, knob, points, every=1 / 16):
        for (start, low), (end, high) in zip(points, points[1:]):
            steps = round((end - start) / every)
            for i in range(steps + 1):
                self.set(track, start + i * every, **{knob: low + (high - low) * i / steps})

    def shared_line(self, knob, points, every=1 / 16):
        for (start, low), (end, high) in zip(points, points[1:]):
            steps = round((end - start) / every)
            for i in range(steps + 1):
                self.shared(start + i * every, **{knob: low + (high - low) * i / steps})

    def notes(self, track, notes, shift=0):
        for beat, length, note, velocity in notes:
            self.put(beat, 'on', track, note + shift, velocity)
            self.put(beat + length, 'off', track, note + shift)
            self.starts += [beat, beat + length]

    def hits(self, notes, balance={}):
        for beat, _, note, velocity in notes:
            self.put(beat, 'hit', DRUM['SND_' + ON_NOTE[note]], min(127, round(velocity * balance.get(note, 1))))
            self.starts.append(beat)

    def text(self, beats=64, tail=7):
        order = {'off': 0, 'on': 2, 'hit': 2}
        end = round(beats * 60 / self.bpm * RATE) + tail * RATE
        rows = sorted(self.events, key=lambda e: (e[0], order.get(e[2], 1), e[1]))
        return '\n'.join(f'{at} {verb} {a} {b} {c}' for at, _, verb, a, b, c in rows) + f'\n{end} end 0 0 0\n'


def drum_notes(parts, *extra):
    return sorted([n for name in ('kick', 'snare', 'clap', 'hat', 'open', 'perc') for n in parts.get(name, [])] + [n for part in extra for n in part])


def shakers(first, last, velocity=70):
    return songs.shaped(11, [(bar * 4 + i / 4, 0.1, 70, velocity - 22 * (i % 4 != 2)) for bar in range(first, last) for i in range(16)], 6)


def techno():
    song = songs.techno()
    parts = song['parts']
    s = Score('techno', song['bpm'], 'TECHNO')
    s.shared(duck=11500, duck_length=8192, rumble=8500, tail=8500, tone=7000, time=TIME['3/16'], feedback=7600, warble=3000, spread=11000)
    s.set(DRUMS, level=10800)
    s.set(BASS, level=14500, drive=5000)
    s.set(LEAD, level=14800, delay=7000, reverb=4000, drive=4500, resonance=11000)
    s.set(STAB, level=11800, delay=9500, reverb=7500)
    s.set(PAD, level=11500, reverb=8000)
    s.notes(BASS, parts['bass'])
    s.notes(LEAD, parts['line'])
    s.notes(STAB, parts['chord'])
    s.notes(PAD, parts['pad'])
    s.hits(drum_notes(parts, shakers(8, 16)))
    s.line(LEAD, 'filter', ((8, 4200), (32, 7800), (40, 6000), (48, 9000), (52, 5200), (62, 9600), (64, 8192)))
    s.line(STAB, 'filter', ((16, 4600), (40, 8192), (48, 9200), (52, 6000), (64, 8800)))
    s.line(STAB, 'delay', ((32, 9500), (47, 12000), (52, 9000), (64, 11500)))
    return s


def psytrance():
    song = songs.psytrance()
    parts = song['parts']
    s = Score('psytrance', song['bpm'], 'PSYTRANCE')
    s.shared(duck=2500, duck_length=4000, rumble=0, tail=8000, tone=9500, time=TIME['3/16'], feedback=8000, warble=1500, spread=13000)
    s.set(DRUMS, level=10800)
    s.set(BASS, level=14000, drive=4200)
    s.set(LEAD, level=11500, delay=8200, reverb=4500, drive=3500)
    s.set(PAD, level=9800, reverb=8500)
    s.notes(BASS, parts['bass'])
    zaps = parts['zap']
    s.notes(LEAD, [n for n in parts['line'] if not any(z[0] <= n[0] < z[0] + 0.5 for z in zaps)], 12)
    s.notes(LEAD, zaps, 12)
    for beat, length, *_ in zaps:
        s.line(LEAD, 'pitch', ((beat, TOP), (beat + length, 2000)), 1 / 32)
        s.set(LEAD, beat + 0.45, pitch=MIDDLE)
    s.notes(PAD, parts['pad'])
    s.hits(drum_notes(parts))
    s.line(LEAD, 'filter', ((16, 4000), (32, 8000), (40, 5600), (48, 9600), (52, 5000), (63, 10200), (64, 8192)))
    s.line(LEAD, 'shape', ((16, 6500), (48, 11000), (52, 7000), (64, 12500)))
    s.line(PAD, 'filter', ((32, 5000), (48, 9500), (64, 8000)))
    return s


def dub_techno():
    song = songs.dub_techno()
    parts = song['parts']
    s = Score('dub-techno', song['bpm'], 'DUB')
    s.shared(duck=8500, duck_length=8192, rumble=5000, tail=11200, tone=6000, time=TIME['3/16'], feedback=11200, warble=5000, spread=12500)
    s.set(DRUMS, level=10600)
    s.set(BASS, level=14800)
    s.set(STAB, level=12500, delay=12500, reverb=8500, drive=3000)
    s.set(PAD, level=11500, reverb=9500)
    s.sound(PAD, 'TECHNO')
    s.notes(BASS, parts['bass'], 0)
    s.notes(STAB, parts['chord'])
    s.notes(PAD, parts['pad'])
    s.hits(drum_notes(parts))
    s.line(STAB, 'filter', ((0, 4200), (28, 8000), (44, 5200), (56, 9800), (64, 7000)))
    s.line(STAB, 'length', ((16, 7500), (40, 10500), (64, 8192)))
    s.shared_line('feedback', ((24, 11200), (31, 13600), (32, 11000), (56, 11200), (63, 13800), (64, 9500)))
    return s


def psydub():
    song = songs.psydub()
    parts = song['parts']
    s = Score('psydub', song['bpm'], 'PSYDUB')
    s.shared(duck=6500, duck_length=8192, rumble=3500, tail=10000, tone=7500, time=TIME['3/16'], feedback=9800, warble=4200, spread=13000)
    s.set(DRUMS, level=11000)
    s.set(BASS, level=13200, drive=2500)
    s.set(LEAD, level=11200, delay=9500, reverb=7000)
    s.set(STAB, level=13000, delay=10500, reverb=7000)
    s.set(PAD, level=9000, reverb=9000)
    s.notes(BASS, parts['bass'])
    s.notes(LEAD, parts['line'])
    s.notes(LEAD, parts['zap'])
    for beat, length, *_ in parts['zap']:
        s.line(LEAD, 'pitch', ((beat, TOP), (beat + length, 1000)), 1 / 32)
        s.set(LEAD, beat + 0.45, pitch=MIDDLE)
    s.notes(STAB, parts['chord'])
    s.notes(PAD, parts['pad'])
    s.hits(drum_notes(parts))
    s.line(LEAD, 'filter', ((16, 6000), (32, 8800), (48, 7000), (63, 10000), (64, 8192)))
    s.line(BASS, 'motion', ((0, 3000), (32, 9000), (48, 6000), (64, 11000)))
    s.line(STAB, 'filter', ((8, 5500), (32, 8800), (48, 6500), (64, 9000)))
    return s


def pieces():
    return [techno(), psytrance(), dub_techno(), psydub()]
