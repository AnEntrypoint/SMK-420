import numpy as np

import ear

RATE = 48000
MOMENTS = (10, 30, 80, 160, 300, 600, 1200)


def brightness(mono, rate, at, length=0.03):
    start = round(at * rate)
    part = mono[start:start + round(length * rate)]
    if len(part) < 64 or (part ** 2).mean() < 1e-9:
        return None
    power = np.abs(np.fft.rfft(part * np.hanning(len(part)), 8192)) ** 2
    hertz = np.fft.rfftfreq(8192, 1 / rate)
    keep = hertz > 25
    return round(float(np.exp((power[keep] * np.log(hertz[keep])).sum() / power[keep].sum())))


def edge(mono, rate, at, length=0.03, share=0.99):
    start = round(at * rate)
    part = mono[start:start + round(length * rate)]
    if len(part) < 64 or (part ** 2).mean() < 1e-9:
        return None
    power = np.cumsum(np.abs(np.fft.rfft(part * np.hanning(len(part)), 8192)) ** 2)
    return round(float(np.fft.rfftfreq(8192, 1 / rate)[np.searchsorted(power, share * power[-1])]))


def describe(sound, rate, bpm, notes):
    mono = sound.mean(1)
    first = round(notes[0][0] * 60 / bpm * rate)
    begin = next((i for i in range(first, len(mono)) if abs(mono[i]) > 0.003), first) / rate
    beats = max(b for b, *_ in notes)
    last = begin + (beats - notes[0][0]) * 60 / bpm
    level = np.sqrt(np.convolve(mono ** 2, np.ones(rate // 200) / (rate // 200), 'same'))
    top = level[round(begin * rate):round((begin + 0.4) * rate)]
    whole = ear.db((sound ** 2).mean())
    return {'bands': {name: round(value - whole, 1) for name, value in ear.bands(sound, rate).items()},
            'attack ms': round(float(np.argmax(top > top.max() * 0.9)) / rate * 1000, 1),
            'centre Hz, first note': [brightness(mono, rate, begin + ms / 1000) for ms in MOMENTS[:5]],
            'edge Hz, first note': [edge(mono, rate, begin + ms / 1000) for ms in MOMENTS[:5]],
            'centre Hz, last note': [brightness(mono, rate, last + ms / 1000) for ms in MOMENTS],
            'edge Hz, last note': [edge(mono, rate, last + ms / 1000) for ms in MOMENTS],
            'width': [ear.width(sound, rate, low, high) for low, high in ((20, 120), (300, 3000), (3000, 14000))],
            'crest db': round(ear.db(np.abs(mono).max() ** 2) - ear.db((mono ** 2).mean()), 1)}
