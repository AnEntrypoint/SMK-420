import json
import numpy as np
import soundfile as sf

BANDS = {'sub': (20, 60), 'bass': (60, 150), 'lowmid': (150, 500), 'mid': (500, 2000), 'presence': (2000, 6000), 'air': (6000, 16000)}


def db(power):
    return round(float(10 * np.log10(power + 1e-12)), 1)


def between(sound, rate, low, high):
    spectrum = np.fft.rfft(sound, axis=0)
    at = np.fft.rfftfreq(len(sound), 1 / rate)
    spectrum[(at < low) | (at >= high)] = 0
    return np.fft.irfft(spectrum, len(sound), axis=0)


def bands(sound, rate):
    mono = sound.mean(1)
    power = np.abs(np.fft.rfft(mono)) ** 2 / max(1, len(mono)) ** 2 * 2
    at = np.fft.rfftfreq(len(mono), 1 / rate)
    return {name: db(power[(at >= low) & (at < high)].sum()) for name, (low, high) in BANDS.items()}


def width(sound, rate, low, high):
    part = between(sound, rate, low, high)
    return round(db(((part[:, 0] - part[:, 1]) ** 2).mean()) - db(((part[:, 0] + part[:, 1]) ** 2).mean()), 1)


def pitch_curve(sound, rate, step=0.005, length=0.4):
    mono = between(sound, rate, 20, 1000).mean(1)
    loud = np.flatnonzero(np.abs(mono) > np.abs(mono).max() * 0.1)
    if not len(loud):
        return []
    mono = mono[loud[0]:loud[0] + int(length * rate)]
    spectrum = np.fft.fft(mono)
    half = np.zeros(len(mono))
    half[0], half[1:(len(mono) + 1) // 2] = 1, 2
    analytic = np.fft.ifft(spectrum * half)
    turn = np.diff(np.unwrap(np.angle(analytic))) * rate / 2 / np.pi
    size = int(step * rate)
    return [(round(i * step * 1000), round(float(np.median(turn[i * size:(i + 1) * size]))), db((np.abs(analytic[i * size:(i + 1) * size]) ** 2).mean()))
            for i in range(len(turn) // size)]


def decay_ms(sound, rate, fall):
    level = np.sqrt(np.convolve(sound.mean(1) ** 2, np.ones(441) / 441, 'same'))
    top = int(level.argmax())
    under = np.flatnonzero(level[top:] < level[top] * 10 ** (-fall / 20))
    return round(float(under[0]) / rate * 1000) if len(under) else None


def low_repeat(sound, rate, bpm):
    low = between(sound, rate, 25, 160).mean(1)
    size = round(60 / bpm * rate)
    result = []
    for bar in range(int(len(low) / size / 4)):
        beats = np.stack([low[round((bar * 4 + b) * 60 / bpm * rate):][:size] for b in range(4)])
        if min(map(len, beats)) < size or (beats ** 2).mean() < 1e-7:
            result.append(None)
            continue
        c = np.corrcoef(beats)
        result.append(round(float(c[np.triu_indices(4, 1)].mean()), 2))
    return result


def beat_shape(sound, rate, bpm, first=16, last=64):
    low = between(sound, rate, 25, 160).mean(1) ** 2
    slots = [[] for _ in range(8)]
    for eighth in range(first * 8, last * 8):
        a, b = (round(x / 8 * 60 / bpm * rate) for x in (eighth, eighth + 1))
        if b <= len(low):
            slots[eighth % 8].append(low[a:b].mean())
    return [db(np.mean(s)) if s else None for s in slots]


def echo(sound, rate, bpm):
    mono = between(sound, rate, 300, 5000).mean(1)
    size = rate // 200
    level = np.abs(mono[:len(mono) // size * size]).reshape(-1, size).mean(1)
    level = np.diff(level).clip(0)
    level -= level.mean()
    whole = np.correlate(level, level, 'full')[len(level) - 1:]
    whole /= whole[0] + 1e-12
    beat = 60 / bpm * 200
    return {name: round(float(whole[round(beat * part)]), 2) for name, part in (('1/16', .25), ('1/8', .5), ('3/16', .75), ('1/4', 1), ('5/16', 1.25), ('3/8', 1.5)) if round(beat * part) < len(whole)}


def describe(path, bpm):
    sound, rate = sf.read(path, always_2d=True)
    if sound.shape[1] == 1:
        sound = np.repeat(sound, 2, 1)
    if np.abs(sound).max() < 1e-4:
        return {'silent': True}
    peak = np.abs(sound).max()
    flat = int(((np.abs(sound[1:]) >= peak * 0.9995) & (np.abs(np.diff(sound, axis=0)) < 1e-9)).sum())
    bar = 240 / bpm * rate
    bars = [sound[round(i * bar):round((i + 1) * bar)] for i in range(int(len(sound) / bar))]
    return {'seconds': round(len(sound) / rate, 2), 'peak_dbfs': db(peak ** 2), 'rms_db': db((sound ** 2).mean()),
            'crest_db': round(db(peak ** 2) - db((sound ** 2).mean()), 1), 'flat_tops': flat,
            'offset': round(float(sound.mean()), 5), 'bands': bands(sound, rate),
            'width_low': width(sound, rate, 20, 120), 'width_mid': width(sound, rate, 300, 3000), 'width_high': width(sound, rate, 3000, 14000),
            'low_repeat_by_bar': low_repeat(sound, rate, bpm), 'low_level_by_eighth_of_beat': beat_shape(sound, rate, bpm), 'echo': echo(sound, rate, bpm),
            'by_bar': [list(bands(b, rate).values()) for b in bars[:20]]}


def after(out, takes):
    bpm = {}
    for take in takes:
        bpm[take.name] = take.layers[0].bpm if hasattr(take, 'layers') else take.bpm
        for layer in getattr(take, 'layers', []):
            bpm[layer.name] = layer.bpm
    lines = [f'bands {list(BANDS)} in dB; width is side against mid in dB; low_repeat is likeness of 25-160 Hz from beat to beat, 1 is identical']
    for path in sorted((out / 'work').glob('*/*.wav')):
        name = path.stem if path.stem != 'usb-audio' else path.parent.name
        found = describe(path, bpm.get(name, 120))
        if 'kick' in name and 'silent' not in found:
            sound, rate = sf.read(path, always_2d=True)
            sound = sound[:round(rate * 60 / bpm.get(name, 120) * 2)]
            found['kick_ms_hz_db'] = pitch_curve(sound, rate)
            found['kick_fall_ms'] = {fall: decay_ms(sound, rate, fall) for fall in (6, 20, 40)}
        lines.append(f'== {path.parent.name}/{path.stem} ' + json.dumps(found))
    (out / 'looks' / 'ear.txt').write_text('\n'.join(lines) + '\n')
