import contextlib
import fcntl
import hashlib
import os
import pathlib
import random
import subprocess
import sys
import time

import numpy as np
from scipy import signal

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent), str(here.parent / 'scores')]
import ear
import loud
import rig_score
from rig_score import BASS, DRUM, DRUMS, KNOB, LEAD, MIDDLE, PAD, RATE, STAB, TIME, TOP, Score

SOUND = pathlib.Path(os.environ.get('SOUND', rig_score.SOUND))
WORK = pathlib.Path(os.environ.get('BENCH', '/data/workspace/tmp/hyperagent/bench'))
PART = {'bass': BASS, 'lead': LEAD, 'stab': STAB, 'pad': PAD, 'drums': DRUMS}
MOVES = {name: i for i, name in enumerate(('open', 'shape', 'pitch', 'level', 'pan', 'bite', 'width'))}
EDGES = (20, 60, 150, 500, 2000, 6000, 16000)


class Groove(Score):
    def __init__(self, name, bpm, style='TECHNO', seed=1):
        super().__init__(name, bpm, style)
        self.chance = random.Random(seed)

    def own(self, beat, verb, a, b, c):
        self.events.append((max(0, round(beat * 60 / self.bpm * RATE)), len(self.events), verb, a, b, c))

    def voice(self, track, fields, beat=0):
        for name, value in fields.items():
            self.own(beat, 'patch', track, name, value)

    def body(self, drum, fields, beat=0):
        for name, value in fields.items():
            self.own(beat, 'body', DRUM['SND_' + drum], name, value)

    def moves(self, track, what, beat=0):
        self.own(beat, 'moves', track, MOVES[what], 0)

    def play(self, track, beat, length, note, velocity=100, late_ms=0.0, loose_ms=0.0, loose=0):
        at = beat + (late_ms + self.chance.uniform(-loose_ms, loose_ms)) * self.bpm / 60000
        strength = max(1, min(127, round(velocity + self.chance.uniform(-loose, loose))))
        self.notes(track, [(max(0, at), length, note, strength)])

    def chord(self, track, beat, length, notes, velocity=100, late_ms=0.0):
        for note, less, later in notes:
            self.play(track, beat, length, note, velocity * 10 ** (less / 40), late_ms + later)

    def one_key(self, track, beat, length, notes, velocity=100):
        for nth, note in enumerate(notes):
            self.put(beat, 'later', track + 10 * nth, note, velocity)
            self.put(beat + length, 'off', track, note)
        self.starts += [beat, beat + length]

    def tap(self, drum, beat, velocity=100, late_ms=0.0, loose_ms=0.0, loose=0):
        at = max(0, beat + (late_ms + self.chance.uniform(-loose_ms, loose_ms)) * self.bpm / 60000)
        self.put(at, 'hit', DRUM['SND_' + drum], max(1, min(127, round(velocity + self.chance.uniform(-loose, loose)))))
        self.starts.append(at)

    def steps(self, drum, bars, pattern, late_ms=0.0, loose_ms=0.0, loose=0):
        for bar in bars:
            for i, mark in enumerate(pattern):
                if mark != '.':
                    self.tap(drum, bar * 4 + i * 4 / len(pattern), 12 + 11.5 * int(mark, 16) * 2 / 3, late_ms, loose_ms, loose)


def player():
    stamp = hashlib.sha1((here / 'play.c').read_bytes() + b''.join(f.read_bytes() for f in sorted(SOUND.glob('*.h')))).hexdigest()[:12]
    WORK.mkdir(parents=True, exist_ok=True)
    binary = WORK / f'play-{stamp}'
    if not binary.exists():
        fresh = binary.with_suffix(f'.{os.getpid()}')
        subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', f'-I{SOUND}', '-o', fresh, here / 'play.c', '-lm'], check=True)
        fresh.rename(binary)
    return binary


@contextlib.contextmanager
def turn(places=2):
    WORK.mkdir(parents=True, exist_ok=True)
    files = [open(WORK / f'turn-{i}', 'w') for i in range(places)]
    try:
        while True:
            for f in files:
                try:
                    fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    yield
                    return
                except BlockingIOError:
                    continue
            time.sleep(0.02)
    finally:
        for f in files:
            f.close()


def render(groove, beats, only=None, tail=3):
    if only is not None and not isinstance(only, int):
        only = PART[only] if only in PART else 100 + DRUM['SND_' + only]
    binary = player()
    base = WORK / f'{groove.name}-{os.getpid()}-{only}'
    score, raw = base.with_suffix('.score'), base.with_suffix('.raw')
    score.write_text(groove.text(beats, tail))
    with turn():
        subprocess.run([binary, score, raw, *([] if only is None else [str(only)])], check=True)
    sound = np.fromfile(raw, np.float32).reshape(-1, 2).astype(float)
    raw.unlink()
    score.unlink()
    return sound


def measured(sound):
    volume = loud.measure(sound, RATE)
    size = 8192
    f, power = signal.welch(sound, RATE, nperseg=size, axis=0, scaling='spectrum')
    whole = 10 * np.log10(power.sum() + 1e-20)
    bands = [round(float(10 * np.log10(power[(f >= a) & (f < b)].sum() + 1e-20) - whole), 1) for a, b in zip(EDGES, EDGES[1:])]
    return {'lufs': volume['integrated'], 'momentary': volume['momentary'], 'peak': volume['peak'], 'bands': bands, 'width': ear.width(sound, RATE, 300, 6000)}


def even(sound, target=-18.0):
    return sound * 10 ** ((target - loud.measure(sound, RATE)['integrated']) / 20)


def save(path, sound, target=-18.0):
    path = pathlib.Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    found = loud.measure(sound, RATE)
    loud.save(path, sound, RATE, min(target - found['integrated'], -1.5 - found['peak']))


def print_of(sound, frames=24):
    mid = sound.mean(1)
    f, t, z = signal.stft(mid, RATE, nperseg=2048, noverlap=1536)
    edges = 40 * 2 ** (np.arange(25) / 2.8)
    power = np.array([(np.abs(z[(f >= a) & (f < b)]) ** 2).sum(0) if ((f >= a) & (f < b)).any() else np.zeros(len(t)) for a, b in zip(edges, edges[1:])])
    level = 10 * np.log10(power + 1e-12)
    start = int(np.argmax(level.max(0) > level.max() - 30))
    times = start + np.unique(np.round(np.geomspace(1, max(2, len(t) - start - 1), frames)).astype(int)) - 1
    picture = level[:, np.minimum(times, len(t) - 1)]
    return np.maximum(picture - picture.max(), -50)


def apart(a, b):
    n = min(a.shape[1], b.shape[1])
    return round(float(np.sqrt(((a[:, :n] - b[:, :n]) ** 2).mean())), 1)
