import rig_score
import songs
from kit import Take

CONTROL = {'reverb': 91, 'delay': 93, 'filter': 74, 'resonance': 71, 'drive': 75}
BY_NUMBER = {rig_score.KNOB[name]: number for name, number in CONTROL.items()}
SCALE = (36, 41, 48, 55, 60, 67, 72)
SCALE_BPM = 60
CALLED_BY_A_KEY = 5
FAR_TURN = 80
KEYS, DRUMS = 1, 3
LOUD = {KEYS: 14000, DRUMS: 10800}


def fader_at(value):
    return round(10 + 1003 * value / rig_score.TOP)


def set_up(t, score):
    for i in range(6):
        t.put(t.cursor + round(i * 60e6 / score.bpm), 'button', 10, 1)
        t.put(t.cursor + round(i * 60e6 / score.bpm) + 60000, 'button', 10, 0)
    t.wait(6 * 60000 / score.bpm + 1600)
    t.down('PATCH', 450)
    t.key(48 + min(score.style, rig_score.STYLES['SND_DUB'] if score.style >= CALLED_BY_A_KEY else score.style), hold_ms=120)
    t.up('PATCH')
    if score.style >= CALLED_BY_A_KEY:
        for sound in range(4):
            t.down('PATCH', 450)
            t.knob(2, FAR_TURN)
            if sound == 0:
                t.knob(8, FAR_TURN)
            t.picture(f'sound-{sound}')
            t.up('PATCH')
            t.press('PATCH')
    for fader, value in LOUD.items():
        t.fader(fader, 1023)
        t.wait(150)
        t.fader(fader, fader_at(value))
        t.wait(150)


def played(score, first=0, last=64, name=None, only=None, **options):
    t = Take(name or score.name, score.bpm, **options)
    frame = 60 * rig_score.RATE / score.bpm
    before, during, sent = {}, [], {}
    for at, order, verb, a, b, c in sorted(score.events, key=lambda e: (e[0], {'off': 0, 'set': 1}.get(e[2], 2), e[1])):
        beat = at / frame
        if verb == 'set' and b in BY_NUMBER:
            if beat <= first:
                before[a, BY_NUMBER[b]] = c >> 7
            elif beat < last:
                during.append((beat - first, (0xB0 | a, BY_NUMBER[b], c >> 7)))
        elif verb in ('on', 'off', 'hit') and first <= beat < last + 1e-6 and only in (None, 4 if verb == 'hit' else a):
            message = {'on': (0x90 | a, b, c), 'off': (0x80 | a, b, 0), 'hit': (0x94, 36 + a, b)}[verb]
            during.append((beat - first, message))
    set_up(t, score)
    for (track, number), value in before.items():
        t.midi((0xB0 | track, number, value))
    t.picture('stage')
    t.start()
    held = set()
    for beat, message in during:
        kind = message[0] & 0xF0
        if kind == 0xB0:
            if sent.get(message[:2]) == message[2]:
                continue
            sent[message[:2]] = message[2]
        elif message[0] != 0x94:
            (held.add if kind == 0x90 else held.discard)((message[0] & 15, message[1]))
        t.midi(message, beat)
    for track, note in held:
        t.midi((0x80 | track, note, 0), last - first)
    t.starts = sorted({beat - first for beat in score.starts if first <= beat <= last})
    t.stop(last - first, tail_ms=7000)
    return t


def in_tune(track, name):
    t = Take(f'tuning-{name}', SCALE_BPM)
    t.wide = name in ('stab', 'pad')
    t.midi((0xB0 | track, CONTROL['filter'], 64))
    t.start()
    t.scale = [(i, 0.8, note, 100) for i, note in enumerate(SCALE)]
    for beat, length, note, velocity in t.scale:
        t.note(track + 1, beat, length, note, velocity)
    t.starts = sorted([n[0] for n in t.scale] + [n[0] + n[1] for n in t.scale])
    t.stop(len(SCALE), tail_ms=5000)
    return t


def untouched():
    t = Take('untouched', 120)
    t.picture('start')
    t.start()
    for i in range(4):
        t.note(i + 1, i * 2, 1, 48, 100)
    for i in range(12):
        t.note(5, 8 + i, 0.5, 36 + i, 110)
    t.starts = [i * 2 for i in range(4)] + [i * 2 + 1 for i in range(4)] + [8 + i for i in range(12)]
    t.stop(20, tail_ms=4000)
    return t


def takes():
    yield untouched()
    for score in rig_score.pieces():
        yield played(score)
    for track, name in enumerate(('bass', 'lead', 'stab', 'pad')):
        yield in_tune(track, name)
    yield played(rig_score.techno(), 48, 64, 'load', strict=True, usb_audio=True)
