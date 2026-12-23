BUTTONS = {n: i for i, n in enumerate([
    'KNOB BANK', 'FADER BANK', '<', '>', 'OCT-', 'OCT+', 'ARP', 'NOTE REPEAT', 'SCALE', 'CHORD', 'GLOBE', 'BT',
    'PATCH', 'PARA', 'FX', 'SEQ', 'SEQ PLAY', 'SEQ REC'])}
FADER, PITCH, MOD, PEDAL = 16, 20, 21, 22
LOWEST_KEY = 48


class Take:
    def __init__(self, name, bpm=120, boot_ms=6000, strict=False, usb_audio=False, group=None, title=None):
        self.name, self.bpm, self.strict, self.usb_audio = name, bpm, strict, usb_audio
        self.group, self.title = group or name, title or name
        self.cursor = boot_ms * 1000
        self.zero = None
        self.steps = []

    def put(self, at_us, *words):
        self.steps.append((int(at_us), len(self.steps), ' '.join(str(w) for w in words)))

    def when(self, beat):
        if beat is None:
            return self.cursor
        return self.zero + beat * 60e6 / self.bpm

    def wait(self, ms):
        self.cursor += ms * 1000

    def midi(self, data, beat=None, gap_ms=2):
        self.put(self.when(beat), 'midi', bytes(data).hex())
        if beat is None:
            self.wait(gap_ms)

    def note(self, channel, beat, length, note, velocity=100):
        self.midi([0x90 | channel - 1, note, velocity], beat)
        self.midi([0x80 | channel - 1, note, 0], beat + length)

    def cc(self, channel, number, value, beat=None):
        self.midi([0xB0 | channel - 1, number, max(0, min(127, int(value)))], beat)

    def program(self, channel, number, beat=None):
        self.midi([0xC0 | channel - 1, number], beat)
        if beat is None:
            self.wait(300)

    def bend(self, channel, value, beat=None):
        v = max(0, min(16383, int(value) + 8192))
        self.midi([0xE0 | channel - 1, v & 127, v >> 7], beat)

    def ramp(self, channel, number, start, end, first, last, every=1 / 16):
        steps = max(1, round((last - first) / every))
        previous = None
        for i in range(steps + 1):
            value = round(start + (end - start) * i / steps)
            if value != previous:
                self.cc(channel, number, value, first + i * every)
            previous = value

    def press(self, name, hold_ms=90, after_ms=250, beat=None):
        at = self.when(beat)
        self.put(at, 'button', BUTTONS[name], 1)
        self.put(at + hold_ms * 1000, 'button', BUTTONS[name], 0)
        if beat is None:
            self.wait(hold_ms + after_ms)

    def down(self, name, after_ms=90):
        self.put(self.cursor, 'button', BUTTONS[name], 1)
        self.wait(after_ms)

    def up(self, name, after_ms=250):
        self.put(self.cursor, 'button', BUTTONS[name], 0)
        self.wait(after_ms)

    def key(self, note, hold_ms=200, after_ms=150, velocity_us=8000, beat=None):
        at = self.when(beat)
        self.put(at - 1, 'velocity', velocity_us)
        self.put(at, 'key', note - LOWEST_KEY, 1)
        self.put(at + hold_ms * 1000, 'key', note - LOWEST_KEY, 0)
        if beat is None:
            self.wait(hold_ms + after_ms)

    def pad(self, number, force=700, hold_ms=80, after_ms=150, beat=None):
        at = self.when(beat)
        self.put(at, 'analog', number - 1, force)
        self.put(at + hold_ms * 1000, 'analog', number - 1, 0)
        if beat is None:
            self.wait(hold_ms + after_ms)

    def fader(self, number, value, beat=None):
        self.put(self.when(beat), 'analog', FADER + number - 1, int(value))
        if beat is None:
            self.wait(60)

    def analog(self, index, value, beat=None):
        self.put(self.when(beat), 'analog', index, int(value))

    def knob(self, number, clicks, beat=None, each_ms=12):
        at = self.when(beat)
        for i in range(abs(clicks)):
            self.put(at + i * each_ms * 1000, 'knob', number - 1, 1 if clicks > 0 else -1)
        if beat is None:
            self.wait(abs(clicks) * each_ms + 60)

    def picture(self, label, beat=None):
        self.put(self.when(beat), 'picture', f'{self.name}--{label}')

    def start(self, at_ms=None, settle_ms=500):
        self.wait(settle_ms)
        if at_ms is not None:
            assert at_ms * 1000 >= self.cursor, (self.name, at_ms, self.cursor)
            self.cursor = at_ms * 1000
        self.zero = self.cursor
        self.put(self.zero, 'record', self.name)

    def clock(self, beats, first=0, transport=True):
        if transport:
            self.midi([0xFA], first)
        for i in range(round(beats * 24)):
            self.midi([0xF8], first + i / 24)
        if transport:
            self.midi([0xFC], first + beats)

    def stop(self, beat, tail_ms=4000, silence_ms=8000):
        end = self.when(beat) + tail_ms * 1000
        self.put(end, 'stop')
        self.put(end + silence_ms * 1000, 'listen')
        self.put(end + (silence_ms + 1000) * 1000, 'heard', 'after-silence')

    def text(self):
        return '\n'.join(f'{at} {what}' for at, _, what in sorted(self.steps)) + '\n'


class Mix:
    def __init__(self, name, layers, group=None, title=None, levels=None):
        self.name, self.layers, self.group, self.title = name, layers, group or name, title or name
        self.levels = levels or [0] * len(layers)
