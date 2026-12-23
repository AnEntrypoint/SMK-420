import hashlib
import json
import pathlib
import struct
import urllib.request
from functools import cache
from kit import Take

LEVEL, ATK, DEC, SUS, REL, ED_FLT, LRATE, LWAVE, LPHASE, SLEN, SDIV, VOICE, GLIDE, PAN = 0, 1, 2, 3, 4, 5, 9, 10, 11, 29, 30, 37, 38, 39
M1SRC, M1DST, M1AMT, M2SRC, M2DST, M2AMT = 49, 50, 51, 52, 53, 54
LSYNC, LTRIG, LPOL, SPRD, NOTE_FX, NOTE_MIX, NOTE_RATE, NOTE_CHAR = 92, 93, 94, 95, 96, 97, 98, 99
SEND, E = (108, 109, 110), 116
BPM, CLOCK, FXRETURN, FXMODE, BUDGET = 0, 2, 39, 40, 41
SLOTS = ((27, 28, 29, 30, 42), (31, 32, 33, 34, 43), (35, 36, 37, 38, 44))
PHASER, WIDTH, FORMANT, TAPE, SPIT, ROOM, REVERB, CHORUS, NOTE_ECHO = 1, 2, 3, 4, 5, 7, 8, 9, 11
SOFT, HARD, FOLD, FUZZ, CRUSH, FLANGER, PEDAL_PHASER, PEDAL_CHORUS = range(12, 20)
LFO, CUTOFF, AMP, SAW = 1, 2, 4, 2
POLY, MONO, LEGATO, UNISON = range(4)
PROPHET, FM6, CZ, SID, KIT808 = 2, 3, 4, 5, 6
ECHO_PUNCH, FREEZE_PUNCH = 14, 23
FIELDS = '''FREQ_A FREQ_B FINE_B SAW_A PULSE_A SAW_B TRI_B PULSE_B PW_A PW_B SYNC LOW_B KEY_B GLIDE LEVEL_A LEVEL_B NOISE CUTOFF RES
KEY_FILTER FILTER_REV LFO_RATE LFO_INITIAL LFO_SAW LFO_TRI LFO_PULSE WHEEL_MIX WHEEL_FREQ_A WHEEL_FREQ_B WHEEL_PW_A WHEEL_PW_B
WHEEL_FILTER POLY_ENV POLY_B POLY_FREQ POLY_PW POLY_FILTER VINTAGE PRESS_FILTER PRESS_LFO ENV_FILTER VEL_FILTER VEL_AMP ATK_F ATK_A
DEC_F DEC_A SUS_F SUS_A REL_F REL_A RELEASE_ON'''.split()
FIELD = {name: i for i, name in enumerate(FIELDS)} | {'BEND': 86}
LANES = 'KICK SNARE CLAP HAT_C HAT_O TOM RIM BELL'.split()
DRUMS = 'KICK SNARE TOM_L TOM_M TOM_H RIM CLAP HAT_C HAT_O CYMBAL COWBELL CONGA_L CONGA_M CONGA_H CLAVE MARACA'.split()


@cache
def modules():
    entry = json.loads((pathlib.Path(__file__).resolve().parent.parent / 'packages.json').read_text())['melodee-nightly']['modules']
    request = urllib.request.Request(entry['address'], headers={'User-Agent': 'package-fetch'})
    data = urllib.request.urlopen(request, timeout=120).read()
    found = hashlib.sha256(data).hexdigest()
    assert found == entry['sha256'], found
    files, at = [], 0
    while at < len(data):
        size = struct.unpack_from('<I', data, at + 8)[0]
        files.append(data[at:at + size])
        at += size
    return files


def v14(value):
    value = int(value) + 8192
    return [value & 127, value >> 7]


def u14(value):
    return [value & 127, value >> 7]


def sevens(value, count):
    return [value >> 7 * i & 127 for i in range(count)]


def packed(data):
    out = []
    for i in range(0, len(data), 7):
        group = data[i:i + 7]
        out += [sum((b >> 7) << j for j, b in enumerate(group)), *(b & 127 for b in group)]
    return out


def operator(level, ratio=1, rates=(99, 40, 30, 60), levels=(99, 95, 90, 0), detune=0, velocity=0, fine=0, scaling=0, fixed=0, shimmer=0):
    return [*rates, *levels, 39, 0, 0, 0, (detune + 7) << 3 | scaling, velocity << 2 | shimmer, level, ratio << 1 | fixed, fine]


SILENT = operator(0)
FUNCTIONS = [12, 12, 0, 0, 0, 0, 99, 1, 0, 0, 0, 0, 0, 0, 0, 0]


def dx(name, algorithm, feedback, *operators, lfo=(30, 0, 0, 0), wave=4, pitch=(99, 99, 99, 99, 50, 50, 50, 50), sensitivity=0):
    body = []
    for op in reversed([*operators, *[SILENT] * (6 - len(operators))]):
        body += op
    body += [*pitch, algorithm - 1, 8 | feedback, *lfo, sensitivity << 4 | wave << 1, 24]
    return body + list(name.ljust(10)[:10].encode()) + FUNCTIONS + [63]


class Melodee(Take):
    def __init__(self, name, bpm=120, **options):
        super().__init__(name, bpm, **options)
        self.install()

    def ask(self, command, *data, wait=20):
        flat = []
        for item in data:
            flat.extend(item) if isinstance(item, (list, tuple)) else flat.append(item)
        self.midi([0xF0, 0x7D, 0x46, 0x4C, command, *flat, 0xF7], gap_ms=wait)

    def install(self):
        for slot, data in enumerate(modules()):
            self.ask(84, 1, slot, sevens(len(data), 5), wait=500)
            for at in range(0, len(data), 256):
                self.ask(84, 2, slot, sevens(at, 3), packed(data[at:at + 256]), wait=16)
            self.ask(84, 3, slot, wait=500)
        self.ask(84, 0, wait=60)
        self.ask(82, 0, wait=300)
        self.press('OCT+', after_ms=500)

    def whole(self, number, value):
        self.ask(3, 1, number, v14(value))

    def value(self, track, number, value):
        self.ask(31, track - 1, number, v14(value))

    def values(self, track, settings):
        for number, value in settings.items():
            self.value(track, number, value)

    def select(self, track):
        self.ask(27, track - 1, wait=60)

    def engine(self, track, engine, preset=0):
        self.select(track)
        self.ask(8, engine, preset & 127, preset >> 7, wait=300)

    def patch(self, track, engine, data):
        self.ask(86, 1, 0, engine, u14(track - 1), packed(data), wait=120)

    def field(self, track, number, value):
        self.ask(88, 1, track - 1, u14(number), v14(value))

    def fm(self, track, patch, settings):
        self.engine(track, FM6)
        self.patch(track, FM6, patch)
        self.values(track, settings)

    def prophet(self, track, patch, settings):
        self.engine(track, PROPHET)
        for name, value in patch.items():
            self.field(track, FIELD[name], value)
        self.values(track, settings)

    def drums(self, track, shape, settings, lanes, edits):
        self.engine(track, KIT808)
        self.values(track, dict(zip(range(E + 1, E + 8), shape)) | settings)
        self.values(track, {84 + LANES.index(name): level for name, level in lanes.items()})
        offsets = [0] * 64
        for name, (tune, decay, third, cut) in edits.items():
            at = DRUMS.index(name) * 4
            offsets[at:at + 4] = [tune & 255, decay & 255, third & 255, cut]
        self.patch(track, KIT808, offsets)

    def shared(self, mode, *slots, budget=None):
        self.whole(FXMODE, mode)
        for numbers, values in zip(SLOTS, slots):
            for number, value in zip(numbers, values):
                self.whole(number, value)
        if budget:
            self.whole(BUDGET, budget)

    def sends(self, track, *amounts):
        self.values(track, dict(zip(SEND, amounts)))

    def ducked(self, track, amount, phase=0):
        self.values(track, {LSYNC: 5, LWAVE: SAW, LTRIG: 1, LPHASE: phase, M1SRC: LFO, M1DST: AMP, M1AMT: amount})

    def punch(self, effect, first, last):
        self.midi([0xF0, 0x7D, 0x46, 0x4C, 49, 1, effect, 0xF7], first)
        beat = first + 1
        while beat < last:
            self.midi([0xF0, 0x7D, 0x46, 0x4C, 25, 0xF7], beat)
            beat += 1
        self.midi([0xF0, 0x7D, 0x46, 0x4C, 49, 2, 0xF7], last)

    def play(self, channel, notes, first=0, last=64):
        for beat, length, note, velocity in notes:
            if first <= beat < last:
                self.note(channel, beat - first, min(length, last - beat - 0.02), note, velocity)

    def sweeps(self, channel, number, points, first=0, last=64):
        for (start, low), (end, high) in zip(points, points[1:]):
            if start >= first and end <= last:
                self.ramp(channel, number, low, high, start - first, end - first, 1 / 8)
