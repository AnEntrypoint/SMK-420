import numpy as np
import soundfile as sf
from scipy import signal


def weighted(sound, rate):
    for gain, q, centre, shelf in ((3.999843853973347, 0.7071752369554196, 1681.974450955533, True), (0, 0.5003270373238773, 38.13547087602444, False)):
        k = np.tan(np.pi * centre / rate)
        a0 = 1 + k / q + k * k
        a = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
        if shelf:
            high = 10 ** (gain / 20)
            band = high ** 0.4996667741545416
            b = [(high + band * k / q + k * k) / a0, 2 * (k * k - high) / a0, (high - band * k / q + k * k) / a0]
        else:
            b = [1, -2, 1]
        sound = signal.lfilter(b, a, sound, axis=0)
    return sound


def lufs(power):
    return -0.691 + 10 * np.log10(power + 1e-14)


def measure(sound, rate):
    sound = np.asarray(sound, float).reshape(len(sound), -1)
    if sound.shape[1] == 1:
        sound = np.repeat(sound, 2, 1)
    size, hop = round(0.4 * rate), round(0.1 * rate)
    total = np.concatenate([[0], np.cumsum((weighted(sound, rate) ** 2).sum(1))])
    starts = np.arange(0, max(1, len(sound) - size + 1), hop)
    power = (total[np.minimum(starts + size, len(sound))] - total[starts]) / size
    heard = power[lufs(power) > -70]
    whole = -70.0
    if len(heard):
        heard = heard[lufs(heard) > lufs(heard.mean()) - 10]
        whole = lufs(heard.mean())
    peak = max(np.abs(signal.resample_poly(part, 4, 1)).max() for part in sound.T)
    return {'integrated': round(float(whole), 1), 'momentary': round(float(lufs(power.max())), 1), 'peak': round(float(20 * np.log10(peak + 1e-9)), 1)}


def gain_for(found, single=False):
    return min(-20 - found['momentary'] if single else -18 - found['integrated'], -1.5 - found['peak'])


def save_mp3(path, sound, rate, gain=0.0):
    sf.write(path, resampled(sound, rate, 48000) * 10 ** (gain / 20), 48000, format='MP3', bitrate_mode='CONSTANT', compression_level=0.55)


def resampled(sound, rate, to):
    divisor = np.gcd(to, rate)
    return signal.resample_poly(sound, to // divisor, rate // divisor, axis=0)


def save(path, sound, rate, gain=0.0):
    sound = resampled(sound, rate, 48000) * 10 ** (gain / 20)
    with sf.SoundFile(path, 'w', 48000, sound.shape[1], format='OGG', subtype='OPUS') as target:
        for start in range(0, len(sound), 48000):
            target.write(sound[start:start + 48000])
