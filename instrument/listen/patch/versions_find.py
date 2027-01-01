#!/usr/bin/env python3
import importlib
import json
import math
import os
import pathlib
import random
import sys

import numpy as np
from scipy import signal

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here / 'families'), str(here.parent)]
sys.dont_write_bytecode = True
import gate
from bench import RATE, apart, even, print_of

WORDS = ('SOFT', 'HARD', 'WILD')
REST = dict(sine=0, saw=0, pulse=0, duty=0.5, sub=0, noise=0, bite=0, cutoff=60, resonance=0, contour=0, track=0.5, attack=0.001, decay=0.5, sustain=0, release=0.05,
            open_attack=0.001, open_decay=0.3, open_sustain=0, detune=0, interval=0, spread=0, motion=0, speed=1, motion_open=0, motion_duty=0, motion_pitch=0, motion_shape=0,
            motion_level=0, motion_pan=0, motion_bite=0, motion_width=0, ratio=1, glide=0, push=1, level=0.5, press=0, strike=0, puff=0, bend=0, bend_time=0.05, band=0, squelch=0,
            squelch_time=0.1, vary=0, wander=0, wander_speed=1, grow=0, strum=0, uneven=0, width=1, mono=0, sync=0, restart=0, sub_down=0, wave=0, vowel=0, mouth_low=60,
            mouth_high=80, mouth_to_low=60, mouth_to_high=80, mouth_time=0.1, motion_mouth=0, beats=0, dirt=0)
TOPS = dict(sine=1.2, saw=1.6, pulse=1.4, sub=1, noise=3, bite=1, resonance=0.95, sustain=1, open_sustain=1, press=1, strike=1, puff=1, band=0.9, squelch=0.6, vary=1, uneven=1, spread=1,
            vowel=0.95, motion=1, motion_mouth=1, dirt=0.6, push=4, duty=0.95, cutoff=118)
WILD = {
    'OFF BEAT': 'growl sequence', 'BUNGEE': 'rubber siren', 'THREE EDGES': 'growl lowmod', 'ELASTIC': 'bubbles rubber', 'TALKER': 'sequence gate', 'GLISS': 'twopeaks growl',
    'CHATTER': 'bubbles lowmod', 'TICK': 'clang bubbles', 'STRUCK': 'clang bubbles', 'SIDESTEP': 'lowmod rubber', 'BLOB': 'growl rubber', 'REED GATE': 'sync sequence',
    'INHALE': 'twopeaks bubbles', 'SLOW BLOCK': 'sequence twopeaks', 'SWEEP': 'gate bubbles', 'WASH': 'staggered sequence',
    'ROUND SINGER': 'wobble growl', 'DEEP REST': 'wobble lowmod', 'LOW TIDE': 'growl wobble', 'FALLING': 'siren rubber', 'SCOOPED': 'breath glide', 'DUB REED': 'twopeaks breath',
    'DELAY WHIP': 'twopeaks sequence', 'CHIRP': 'siren bubbles', 'DUB ORGAN': 'sequence staggered', 'CLAV COMP': 'growl lowmod', 'ORGAN BUBBLE': 'sequence clang', 'SKANK': 'sync staggered',
    'DEEP BANK': 'wobble sequence', 'STEPPING': 'sequence twopeaks', 'DUB VEIL': 'gate shimmer', 'ORGAN BED': 'shimmer staggered',
    'ROUND': 'wobble growl', 'PLUMB': 'clang rubber', 'HOLLOW': 'growl siren', 'SLIDER': 'glide wobble', 'SIREN': 'siren bubbles', 'CELLS': 'growl sequence', 'PLUCK': 'clang lowmod',
    'REED': 'breath twopeaks', 'BUBBLE': 'growl sequence', 'DEAD STOP': 'sync siren', 'CHOP': 'sequence wobble', 'THROWN': 'sync growl', 'LAST CHORD': 'staggered shimmer',
    'WEATHER': 'gate twopeaks', 'HAZE': 'gate shimmer', 'EDGE': 'twopeaks sequence',
    'SINGING': 'wobble growl', 'GROUND': 'lowmod wobble', 'TWO FLOORS': 'sequence growl', 'SKIN NOTE': 'siren clang', 'FAR HORN': 'glide breath', 'OCTAVES': 'sequence shimmer',
    'VOICE': 'twopeaks growl', 'TINE': 'clang shimmer', 'WORN KEYS': 'clang staggered', 'SHORT PAIR': 'sequence sync', 'WIDE STAB': 'staggered sync', 'SOFT PLUCK': 'bubbles clang',
    'STRINGS': 'gate staggered', 'LOW ORGAN': 'wobble shimmer', 'DUST': 'sequence gate', 'SLOW BUILD': 'twopeaks sequence',
}
PAGE = {
    'round': 'dub-bass', 'felt': 'velocity-and-ghost-notes', 'far': 'evolving-pad', 'drive': 'saturation-and-clipping', 'snap': 'bass-filter-envelope', 'edge': 'saturation-and-clipping', 'open': 'filters-and-key-tracking',
    'growl': 'growl-bass', 'sequence': 'lfo-as-sequencer', 'rubber': 'rubber-squelch', 'siren': 'pitch-envelopes', 'lowmod': 'fm-lead', 'bubbles': 'forest-bubble-line',
    'gate': 'gated-chord-lead', 'twopeaks': 'two-peak-lead', 'clang': 'bells-and-mallets', 'sync': 'hard-sync', 'staggered': 'staggered-voice-pad', 'wobble': 'reese-and-wobble',
    'breath': 'bowed-and-blown-tones', 'glide': 'glide-lead', 'shimmer': 'shimmer-reverb',
}


def spread(chance, low, high, middle=None):
    middle = (low + high) / 2 if middle is None else middle
    return min(high, max(low, chance.gauss(middle, (high - low) / 4)))


def soft(p, kind, chance, way):
    s = lambda a, b: spread(chance, a, b)
    dark = {'bass': (4, 10), 'lead': (6, 14), 'stab': (6, 14), 'pad': (6, 15)}[kind]
    p['cutoff'] -= s(*dark)
    p['contour'] *= s(0.45, 0.8)
    p['resonance'] *= s(0.4, 0.85)
    p['push'] = 1 + (p['push'] - 1) * s(0.0, 0.5)
    p['bite'] *= s(0.35, 0.7)
    p['noise'] *= s(0.3, 0.7)
    p['dirt'] = 0
    p['sine'] += s(0.1, 0.5)
    if way == 'round':
        p['attack'] = max(p['attack'], s(0.005, 0.012))
        p['open_attack'] = max(p['open_attack'], s(0.01, 0.03))
        p['decay'] *= s(1.1, 1.8)
        p['release'] *= s(1.2, 2)
    if way == 'felt':
        p['attack'] = max(p['attack'], s(0.006, 0.02))
        p['strike'] *= s(0.5, 0.9)
        p['bend'] *= s(0.2, 0.6)
        p['release'] *= s(1.3, 2.5)
        p['squelch'] *= 0.5
    if way == 'far':
        p['attack'] = max(0.01, p['attack'] * s(1.5, 3))
        p['open_attack'] *= s(1.2, 2.5)
        p['release'] *= s(1.5, 2.5)
        p['motion'] *= s(0.6, 0.9)
    return p


def hard(p, kind, chance, way):
    s = lambda a, b: spread(chance, a, b)
    p['cutoff'] += s(1, 7)
    p['attack'] = min(p['attack'], 0.001 if kind != 'pad' else p['attack'] * 0.5)
    p['press'] = max(p['press'], s(0.6, 0.95))
    if p['vowel']:
        p['vowel'] *= s(0.5, 0.95)
        up = s(0, 9)
        p['mouth_high'] += up
        p['mouth_to_high'] += up
    if way == 'drive':
        p['push'] = p['push'] * s(1.4, 2.2) + 0.2
        p['dirt'] = s(0.12, 0.4)
        p['saw'] += s(0.1, 0.4)
        p['resonance'] += s(0.0, 0.12)
    if way == 'snap':
        p['contour'] = abs(p['contour']) + s(8, 20)
        p['open_decay'] *= s(0.4, 0.8)
        p['decay'] *= s(0.6, 0.9)
        p['strike'] = max(p['strike'], s(0.6, 1))
        p['bite'] = p['bite'] + s(0.1, 0.35)
        p['squelch'] = max(p['squelch'], s(0.1, 0.35))
        p['push'] *= s(1.1, 1.6)
        p['bend'] += s(1, 5)
        p['bend_time'] = s(0.012, 0.04)
    if way == 'edge':
        p['dirt'] = s(0.25, 0.6)
        p['resonance'] += s(0.05, 0.35)
        p['bite'] += s(0.15, 0.55)
        p['pulse'] += s(0.1, 0.7)
        p['duty'] = s(0.2, 0.5)
        p['band'] = max(p['band'], s(0.0, 0.5))
        p['push'] *= s(1.2, 2.4)
        p['cutoff'] += s(-4, 12)
        p['ratio'] = chance.choice((p['ratio'], 2, 3, 4))
    if way == 'open':
        p['cutoff'] += s(4, 10)
        p['resonance'] += s(0.03, 0.15)
        p['saw'] += s(0.15, 0.5)
        p['bite'] += s(0.05, 0.25)
        p['open_attack'] *= s(0.3, 0.7)
        p['push'] *= s(1.1, 1.7)
        p['dirt'] = s(0.0, 0.2)
    return p


def wild(p, kind, chance, way):
    s = lambda a, b: spread(chance, a, b)
    one = chance.choice
    held = kind in ('pad', 'lead') or p['sustain'] > 0.3
    p['motion'] = max(p['motion'], s(0.75, 1))
    rich = lambda least: p.__setitem__('saw', max(p['saw'], least - p['pulse']))
    if way == 'growl':
        rich(0.7)
        low = {'bass': 50, 'lead': 60, 'stab': 60, 'pad': 58}[kind]
        p.update(vowel=s(0.6, 0.88), mouth_low=low + s(0, 6), mouth_high=low + s(13, 20), mouth_to_low=low + s(10, 18), mouth_to_high=low + s(26, 36), mouth_time=s(0.08, 0.4),
                 motion_mouth=s(0.5, 1), beats=one((0.25, 0.5, 0.75)), dirt=s(0.1, 0.35), wave=0)
        p['cutoff'] = max(p['cutoff'], {'bass': 70, 'lead': 82, 'stab': 82, 'pad': 80}[kind] + s(-3, 5))
    if way == 'sequence':
        rich(0.5)
        p.update(wave=4, beats=0.25 if kind != 'pad' else one((0.25, 0.5)), motion_open=s(16, 30), motion_bite=s(0.2, 0.6), motion_pan=s(0, 0.6) if kind != 'bass' else 0, resonance=max(p['resonance'], s(0.45, 0.72)))
        p['sustain'] = max(p['sustain'], s(0.5, 0.9) if held else 0)
    if way == 'rubber':
        rich(0.7)
        p.update(bend=s(14, 34) * one((1, -1)), bend_time=s(0.09, 0.28), band=s(0.45, 0.75), squelch=s(0.3, 0.5), squelch_time=s(0.12, 0.3), resonance=max(p['resonance'], s(0.55, 0.78)), contour=p['contour'] + s(6, 16))
        p['decay'] = max(p['decay'], s(0.25, 0.5))
    if way == 'siren':
        p.update(bend=s(7, 24) * one((1, -1)), bend_time=s(0.12, 0.5), motion_pitch=s(0.3, 1.8), speed=s(4.5, 11), beats=0, wave=one((0, 3)), grow=s(0.1, 0.8))
        p['decay'] = max(p['decay'], s(0.35, 0.9))
        p['release'] = max(p['release'], s(0.1, 0.3))
    if way == 'lowmod':
        p.update(sine=s(0.8, 1), ratio=one((0.25, 0.5, 0.5, 0.75)), bite=s(0.55, 0.85), strike=s(0.3, 0.8), motion_bite=s(0.3, 0.7), wave=one((0, 4)), beats=one((0.25, 0.5)), open_decay=max(p['open_decay'], s(0.1, 0.4)))
        p['saw'] *= 0.4
        p['cutoff'] += s(4, 10)
    if way == 'bubbles':
        p.update(wave=4, beats=one((0.125, 0.25)), motion_pitch=s(0.1, 0.45), press=max(p['press'], s(0.5, 0.9)), resonance=max(p['resonance'], s(0.6, 0.85)), band=max(p['band'], s(0.3, 0.7)), motion_open=s(12, 24), vary=s(0.4, 0.8))
        p['sine'] = max(p['sine'], s(0.4, 0.9))
        p['decay'] = max(p['decay'], s(0.3, 0.7))
        p['sustain'] = max(p['sustain'], s(0.1, 0.6))
    if way == 'gate':
        p.update(wave=3, beats=0.25, motion_level=s(0.8, 1), motion_open=s(4, 14), motion_pan=s(0, 0.5), speed=8)
        p['sustain'] = max(p['sustain'], 0.8)
        p['resonance'] += s(0.05, 0.2)
        p['attack'] = min(p['attack'], 0.05)
    if way == 'twopeaks':
        rich(0.6)
        p.update(vowel=s(0.6, 0.9), mouth_low=s(55, 64), mouth_high=s(86, 98), mouth_to_low=s(78, 90), mouth_to_high=s(66, 76), mouth_time=s(0.5, 2.5) if kind != 'pad' else s(2, 8), motion_mouth=s(0.5, 1),
                 beats=one((0.75, 1.5, 3)) if kind != 'pad' else one((3, 6)), wave=0)
        p['cutoff'] = max(p['cutoff'], 84 + s(-4, 6))
    if way == 'clang':
        p.update(sine=s(0.7, 1), ratio=one((1.41, 2.76, 3.53, 4.24, 5.4, 6.8)) + s(-0.05, 0.05), bite=s(0.5, 0.85), strike=1, puff=s(0.4, 1), open_decay=s(0.05, 0.35), motion_pitch=s(0, 0.5), bend=s(1, 3), bend_time=s(0.008, 0.02), press=s(0.7, 1))
        p['saw'] *= 0.3
        p['pulse'] *= 0.3
        p['decay'] = max(p['decay'], s(0.4, 1.6) if kind != 'bass' else s(0.3, 0.6))
        p['release'] = max(p['release'], s(0.1, 0.8) if kind != 'bass' else 0.06)
        p['cutoff'] += s(4, 14)
    if way == 'sync':
        rich(0.8)
        p.update(sync=1, bite=s(0.35, 0.7), strike=s(0.4, 1), open_decay=s(0.07, 0.35), ratio=1, motion_bite=s(0.3, 0.7), detune=max(p['detune'], 6))
        p['cutoff'] += s(5, 12)
        p['width'] = max(2, p['width'])
    if way == 'staggered':
        p.update(strum=s(0.02, 0.05), uneven=s(0.35, 0.6), vary=s(0.6, 1), wander=s(6, 14), wander_speed=s(0.4, 3), motion_pitch=s(0.1, 0.45), motion_pan=s(0.3, 0.8), wave=4, motion_open=s(8, 18), speed=s(0.5, 3), beats=0)
        p['resonance'] += s(0.05, 0.2)
    if way == 'wobble':
        rich(0.7)
        p.update(motion_open=s(18, 30), beats=one((0.25, 0.5, 0.75)), wave=one((0, 1)), resonance=max(p['resonance'], s(0.3, 0.55)), detune=s(8, 16), dirt=s(0, 0.2))
        p['sustain'] = max(p['sustain'], s(0.7, 1))
        p['decay'] = max(p['decay'], 1.5)
        p['cutoff'] += s(-2, 4)
    if way == 'breath':
        p.update(noise=p['noise'] + s(0.2, 0.7), puff=s(0, 0.5), attack=s(0.02, 0.09), grow=s(0.4, 1.2), motion_level=s(0.2, 0.5), motion_pitch=s(0.15, 0.6), speed=s(4, 6), wave=0, beats=0, band=max(p['band'], s(0.2, 0.5)), bend=-s(0.5, 3), bend_time=s(0.1, 0.3))
        p['interval'] = one((0, 7, 12))
    if way == 'glide':
        p.update(mono=1, glide=s(0.1, 0.3), bend=-s(2, 7), bend_time=s(0.05, 0.2), grow=s(0.5, 1.2), motion_pitch=s(0.2, 0.6), speed=s(4.5, 6.5), beats=0, wave=0, detune=s(6, 14), interval=one((7, 12, -12, 0.1)))
        rich(0.5)
        p['sustain'] = max(p['sustain'], 0.7)
        p['cutoff'] += s(2, 8)
    if way == 'shimmer':
        p.update(interval=one((12, 19, 24)), motion_pitch=s(0.08, 0.3), spread=s(0.7, 1), motion_pan=s(0.3, 0.8), wander=s(3, 9), wander_speed=s(0.3, 1.2), motion_level=s(0.2, 0.6), wave=4, speed=s(2, 7), beats=0, detune=max(p['detune'], s(6, 14)))
        p['width'] = max(2, p['width'])
        p['cutoff'] += s(4, 12)
        p['release'] = max(p['release'], s(0.6, 2)) if kind == 'pad' else p['release'] * 2
    return p


WAYS = {'SOFT': {'bass': ('round', 'felt'), 'lead': ('felt', 'round'), 'stab': ('felt', 'round'), 'pad': ('far', 'round')},
        'HARD': {'bass': ('drive', 'snap'), 'lead': ('open', 'snap', 'drive'), 'stab': ('snap', 'open', 'drive'), 'pad': ('open', 'drive')}}
MAKE = {'SOFT': soft, 'HARD': hard, 'WILD': wild}


EDGES = (20, 60, 150, 500, 1200, 5000, 12000, 24000)


def held(sound):
    middle, beats = sound.get('note', sum(sound['range']) // 2), 2 * max(gate.HOLD[sound['kind']], 3 if sound['kind'] == 'pad' else 1.5)
    heard = gate.cut(gate.notes('held', sound, [(0, beats, middle, 100)], beats + 2), 0, beats).mean(1)
    f, t, z = signal.stft(heard, RATE, nperseg=4096, noverlap=3072)
    power = np.abs(z) ** 2
    whole = power[f > 20].sum() + 1e-20
    parts = [float(10 * np.log10(power[(f >= low) & (f < high)].sum() / whole + 1e-12)) for low, high in zip(EDGES, EDGES[1:])]
    root, off = 440 * 2 ** ((middle - 69) / 12), []
    overtones = [n for n in range(1, 13) if root * n > 180][:4]
    for i in range(power.shape[1] // 3, power.shape[1] * 5 // 6):
        seen = []
        for n in overtones:
            at = np.flatnonzero((f > root * n * 2 ** -0.1) & (f < root * n * 2 ** 0.1))
            k = at[power[at, i].argmax()]
            x, y, w = np.log(power[k - 1:k + 2, i] + 1e-20)
            seen.append((power[k, i], 1200 * math.log2((k + min(1, max(-1, 0.5 * (x - w) / (x - 2 * y + w - 1e-12)))) * f[1] / (root * n))))
        off.append(max(seen)[1])
    return {'parts': parts, 'off': float(np.median(off)), 'sways': float(np.percentile(off, 90) - np.percentile(off, 10))}


def weak(word, kind, t, was):
    gains = [a - b for a, b in zip(t['parts'], was['parts'])]
    bite = max(gains[3:6] if was['parts'][4] > -4 else gains[3:5])
    if word == 'HARD' and bite < 1.5:
        return 'no bite'
    low, were = max(t['parts'][:3]), max(was['parts'][:3])
    if low < min(-9, were - 5):
        return 'hollow'
    if word == 'HARD' and gains[3] < -7:
        return 'scooped'
    if word == 'SOFT' and was['parts'][4] > -35 and min(gains[3:5]) > -4 and t['bright'] - was['bright'] > -0.25:
        return 'hardly softer'
    if t['parts'][6] > max(-9, was['parts'][6] + 4):
        return 'only air'
    if t['parts'][5] > max(-5, was['parts'][5] + 3):
        return 'hiss'
    if was['sways'] < 100 and abs(t['off']) > max(25, abs(was['off']) + 20):
        return 'off the key'
    if was['sways'] < 60 and t['sways'] > 160:
        return 'no steady pitch'
    if kind != 'bass' and t['parts'][0] > max(-12, was['parts'][0] + 6):
        return 'rumbles'
    if kind == 'bass' and max(t['parts'][:2]) < max(was['parts'][:2]) - 6:
        return 'lost its lows'
    return ''


def told(sound):
    middle, hold = sound.get('note', sum(sound['range']) // 2), sound.get('hold', gate.HOLD[sound['kind']])
    heard = gate.notes('versions', sound, [(0, 2 * hold, middle, 100), (4 * hold + 1, 0.2, middle, 70)], 4 * hold + 3)
    first = gate.cut(heard, 0, 2 * hold + 0.5)
    level = gate.loudest(first)
    f, t, z = signal.stft(first.mean(1), RATE, nperseg=1024, noverlap=768)
    power = np.abs(z) ** 2
    use = (f > 60) & (f < 14000)
    weight = power[use].sum(1)
    bright = float((np.log2(f[use]) * weight ** 0.5).sum() / (weight ** 0.5).sum())
    envelope = power[use].sum(0)
    envelope = envelope / envelope.max()
    rise = float(np.argmax(envelope > 0.5) * 256 / RATE)
    centre = (np.log2(f[use])[:, None] * power[use]).sum(0) / (power[use].sum(0) + 1e-12)
    loud = envelope > 0.03
    moves = float(np.abs(np.diff(centre[loud])).mean()) if loud.sum() > 4 else 0.0
    part = [float(power[(f >= low) & (f < high)].sum()) + 1e-12 for low, high in ((60, 150), (150, 500), (500, 2000), (2000, 6000), (6000, 16000))]
    sharp = 10 * math.log10(max(part[3:]) / max(part[:3]))
    return {'print': print_of(even(heard)), 'level': level, 'sharp': sharp, 'bright': bright, 'rise': rise, 'moves': moves} | held(sound)


def tidy(p):
    for name, most in TOPS.items():
        p[name] = min(most, max(0, p[name]))
    p['cutoff'] = max(36, p['cutoff'])
    p['width'] = int(min(7, max(1, p['width'])))
    for name in ('mono', 'sync', 'restart', 'sub_down', 'wave'):
        p[name] = int(p[name])
    return {k: (v if isinstance(v, int) else round(float(f'{v:.4g}'), 5)) for k, v in p.items()}


def differs(whole, parent):
    return {k: v for k, v in whole.items() if abs(v - parent.get(k, REST.get(k, 0))) > 1e-9}


def fits(name, word, t, was, others, sound):
    own = apart(t['print'], was['print'])
    sisters = [apart(t['print'], o['print']) for w, o in others.get(name, {}).items() if w != word]
    rest = min(apart(t['print'], o['print']) - (0.6 if o['kind'] == sound['kind'] else 0) for o in others['all'] if o['name'] != name)
    lighter = t['bright'] - was['bright']
    if t['sharp'] > max(0, was['sharp']) + 0.5 or weak(word, sound['kind'], t, was):
        return None
    want = {'SOFT': lighter < -0.1, 'HARD': lighter > 0.08, 'WILD': own > 6}[word]
    least = {'SOFT': NEAR, 'HARD': NEAR, 'WILD': NEAR + 2.4}[word]
    return (own, rest, lighter) if want and own >= least and rest >= 4.0 and (not sisters or min(sisters) >= 4.2) else None


def asked(name, sound, word, others, mine, tries, gates, seed):
    chance = random.Random(f'{name}/{word}/{seed}')
    parent = {**REST, **sound['patch']}
    was, found = mine[name], []
    ways = WILD[name].split() if word == 'WILD' else WAYS[word][sound['kind']]
    if seed % 10 and word == 'WILD':
        ways = [w for w in PAGE if w not in ('round', 'felt', 'far', 'drive', 'snap', 'open', 'edge') and not (sound['kind'] == 'bass' and w in ('shimmer', 'staggered', 'breath'))]
        chance.shuffle(ways)
    if seed % 10 and word != 'WILD':
        ways = ('round', 'felt', 'far') if word == 'SOFT' else ('drive', 'snap', 'open', 'edge')
    for n in range(tries):
        way = ways[n % len(ways)]
        p = tidy(MAKE[word](dict(parent), sound['kind'], chance, way))
        made = sound | {'patch': p} | ({'rings': True} if (word == 'SOFT' and sound['kind'] == 'bass') or name in RINGS else {})
        try:
            t = told(made)
        except Exception as error:
            continue
        if not math.isfinite(t['level']) or t['level'] < -70:
            continue
        p['level'] = round(p['level'] * 10 ** ((was['level'] - t['level']) / 20), 4)
        if not 0.02 < p['level'] < 3:
            continue
        marks = fits(name, word, t, was, others, sound)
        if not marks:
            continue
        own, rest, lighter = marks
        aim = {'SOFT': 7, 'HARD': 7, 'WILD': 11}[word]
        found.append((abs(own - aim) * 0.5 - min(rest, 8) * 0.4 - (t['moves'] * 2 if word == 'WILD' else 0) + 0.15 * abs(t['rise'] - was['rise']) * 20, n, way, made, t, own, rest, lighter))
    found.sort(key=lambda f: f[:2])
    why = 'nothing stood far enough away' if not found else ''
    for _, n, way, made, t, own, rest, lighter in found[:gates]:
        wrong, numbers = gate.judged(f'{name} {word}', made)
        for turn in range(mends):
            if not wrong:
                break
            p = dict(made['patch'])
            changed = [k for k in p if p[k] != parent.get(k, 0) and k != 'level' and not isinstance(p[k], int)]
            for k in chance.sample(changed, max(1, int(len(changed) * chance.choice((0.25, 0.4, 0.6))))):
                p[k] = parent[k] + (p[k] - parent[k]) * chance.uniform(0.0, 0.75) if chance.random() < 0.8 else p[k] + (p[k] - parent[k]) * chance.uniform(0.0, 0.3)
            p = tidy(p)
            near = made | {'patch': p}
            try:
                u = told(near)
            except Exception:
                continue
            if not math.isfinite(u['level']) or u['level'] < -70:
                continue
            p['level'] = round(p['level'] * 10 ** ((was['level'] - u['level']) / 20), 4)
            marks = fits(name, word, u, was, others, sound)
            if not marks or not 0.02 < p['level'] < 3:
                continue
            still, _ = gate.judged(f'{name} {word}', near)
            if len(still) <= len(wrong):
                made, t, wrong = near, u, still
                own, rest, lighter = marks
        if not wrong:
            t |= {'name': name, 'kind': sound['kind']}
            return {'way': way, 'page': PAGE[way], 'patch': differs(made['patch'], parent), 'apart': own, 'nearest': round(float(rest), 1), 'brighter': round(lighter, 2)}, t, ''
        why = '; '.join(wrong)
    return None, None, why


RINGS = os.environ.get('RINGS', '').split(',')
NEAR = float(os.environ.get('NEAR', 3.6))
mends = int(os.environ.get('MENDS', 0))


def main():
    family, out = sys.argv[1], pathlib.Path(sys.argv[2])
    tries, gates, rounds = (int(v) for v in (sys.argv[3:6] + ['30', '6', '3'][len(sys.argv) - 3:]))
    sounds = {n: s | {'family': f} for f in gate.FAMILIES for n, s in importlib.import_module(f).SOUNDS.items()}
    prints = {n: told(s) | {'name': n, 'kind': s['kind']} for n, s in sounds.items()}
    others = {'all': list(prints.values())}
    done = json.loads(out.read_text()) if out.exists() else {}
    for name, versions in done.items():
        for word, v in versions.items():
            t = told(sounds[name] | {'patch': {**REST, **sounds[name]['patch'], **v['patch']}}) | {'name': name, 'kind': sounds[name]['kind']}
            others['all'].append(t)
            others.setdefault(name, {})[word] = t
    for name in [n for n, s in sounds.items() if s['family'] == family]:
        for word in WORDS:
            if done.get(name, {}).get(word):
                continue
            for turn in range(rounds):
                got, t, why = asked(name, sounds[name], word, others, prints, tries, gates, turn + int(os.environ.get('SEED', 0)))
                if got:
                    break
            if got:
                done.setdefault(name, {})[word] = got
                others['all'].append(t)
                others.setdefault(name, {})[word] = t
                out.write_text(json.dumps(done, indent=1))
            print(name, word, {k: v for k, v in got.items() if k != 'patch'} if got else f'NONE: {why}', flush=True)


if __name__ == '__main__':
    main()
