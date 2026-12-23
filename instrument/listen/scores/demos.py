import own
import rig_score
from rig_score import BASS, DRUM, LEAD, PAD, STAB, STYLES

BARS = 6
LEAD_LINE = (12, 0, 15, 0, 0, 19, 0, 12, 0, 22, 0, 0, 24, 0, 19, 0)
CHORD = (12, 15, 19)
DEMOS = (
    ('techno', 'TECHNO', 130, 33, {13: 3}, {'KICK': 'x...x...x...x...', 'CLAP': '....x.......x...', 'OPEN_HAT': '..x...x...x...x.', 'PERC': '...x..x....x....', 'SHAKER': 'x' * 16}, '..x...x...x..xx.'),
    ('psytrance', 'PSYTRANCE', 145, 33, {}, {'KICK': 'x...x...x...x...', 'CLAP': '....x.......x...', 'CLOSED_HAT': 'x.x.x.x.x.x.x.x.', 'OPEN_HAT': '..x...x...x...x.'}, '.xxx.xxx.xxx.xxx'),
    ('dub', 'DUB', 75, 33, {3: 3, 6: 7, 10: 5, 12: 3}, {'KICK': '........x.......', 'CLOSED_HAT': 'x..x..x.x..x..x.', 'PERC': '......x....x....', 'SHAKER': '..x...x...x...x.'}, 'x..x..x...x.x...'),
    ('broken', 'BROKEN', 133, 31, {6: 3, 14: 10}, {'KICK': 'x.....x...x.....', 'SNARE': '....x.......x..x', 'CLOSED_HAT': 'x.xxx.x.xxx.x.xx', 'OPEN_HAT': '..............x.', 'PERC': '...x.....x......'}, 'x..x..x...x...x.'),
    ('percussive', 'PERCUSSIVE', 124, 36, {5: 7, 13: 10}, {'KICK': 'x...x...x...x...', 'CLOSED_HAT': '..x...x...x...x.', 'PERC': 'x..x..x.x..x.xx.', 'SHAKER': 'x.xxx.xxx.xxx.xx'}, '..x..x....x..x..'),
    ('psydub', 'PSYDUB', 100, 33, {3: 12, 10: 3, 11: 5, 14: 7}, {'KICK': 'x.......x.......', 'CLAP': '....x.......x...', 'CLOSED_HAT': '..x...x...x...x.', 'OPEN_HAT': '..........x.....', 'PERC': '...x..x.......x.'}, 'x.xx..x.x.xx..x.'),
)
LOUD = {'KICK': 120, 'SNARE': 112, 'CLAP': 110, 'OPEN_HAT': 100}


def demo(name, style, bpm, root, up, drums, bass):
    s = rig_score.Score(f'demo-{name}', bpm, style)
    s.shared(tail=8192, feedback=6702, tone=5734, warble=5181, spread=8192)
    s.set(STAB, delay=9500, reverb=7000)
    s.set(LEAD, delay=8000)
    s.set(PAD, reverb=8000)
    for step in range(BARS * 16):
        beat, place, bar = step / 4, step % 16, step // 16
        velocity = 85 if step % 2 else 112
        for drum, steps in drums.items():
            if steps[place] == 'x':
                hit = ('HIGH_PERC' if step & 2 else 'LOW_PERC') if drum == 'PERC' else drum
                s.put(beat, 'hit', DRUM['SND_' + hit], LOUD.get(drum, velocity))
                s.starts.append(beat)
        if bass[place] == 'x':
            s.notes(BASS, [(beat, 0.24, root + up.get(place, 0), 108)])
        if place == 6 or step % 32 == 27:
            s.notes(STAB, [(beat, 0.5, root + 12 + n, 105) for n in CHORD])
        if bar >= 2 and LEAD_LINE[place]:
            s.notes(LEAD, [(beat, 0.24, root + 12 + LEAD_LINE[place], 95)])
        if step == 16:
            s.notes(PAD, [(beat, (BARS - 1) * 4 - 0.5, root + 24 + n % 12, 80) for n in CHORD])
    s.line(BASS, 'filter', ((12, 8192), (15.75, 2900)))
    s.set(BASS, 16, filter=8192)
    return s


def pieces():
    return [demo(*row) for row in DEMOS]


def takes():
    for score in pieces():
        take = own.played(score, 0, BARS * 4)
        take.keep = True
        yield take
