BASE = dict(sine=0, saw=0, pulse=0, duty=.5, sub=0, noise=0, bite=0, open=0, cutoff=80, resonance=.1, contour=0, track=.5, attack=.002, decay=.3, sustain=0, release=.04,
            open_attack=.001, open_decay=.1, open_sustain=0, detune=0, interval=0, spread=0, motion=0, speed=.3, motion_open=0, motion_duty=0, motion_pitch=0, motion_shape=0, motion_level=0,
            motion_pan=0, motion_bite=0, motion_width=0, ratio=1, glide=0, push=1, level=.3, full=0, press=0, strike=0, puff=0, bend=0, bend_time=.05, band=0, squelch=0, squelch_time=.1,
            vary=0, wander=0, wander_speed=1, grow=0, strum=0, uneven=0, width=1, mono=0, sync=0, restart=0, sub_down=0, wave=0)

SOUNDS = {
    'SCOOPED': {
        'kind': 'lead', 'range': (60, 84), 'note': 72, 'method': 'tuned breath', 'moves_by': 'late vibrato',
        'job': 'breath, comes up into long notes, late vibrato',
        'thing': "The breath has a voice of its own an octave above the tone, and a hard blow lets that voice take over.", 'wild': {'motion': ((0, .2), (6, .5), (15, .85)), 'bite': ((4, .1), (14, .5))},
        'patch': BASE | dict(sub=.6, sine=.16, noise=1, puff=.9, bite=.33, ratio=1, press=1, cutoff=60, resonance=.85, track=1, contour=4, open_attack=.02, open_decay=.3, open_sustain=.42,
                             bend=-2.2, bend_time=.42, attack=.06, decay=3, sustain=.85, release=.15, mono=1, restart=1, glide=.035, motion=.6, motion_pitch=.55, motion_open=5, speed=5.1, grow=.9,
                             vary=.4, wander=5, wander_speed=5, level=.23)},
    'FAR BELL': {
        'kind': 'lead', 'range': (60, 84), 'note': 72, 'hold': .15, 'method': 'struck fm', 'moves_by': 'tones drifting apart',
        'job': 'a long tune or triplets into the echo', 'rings': 1,
        'thing': "After the stroke the bell goes away from the middle and comes back once more, as if the wind had turned.", 'wild': {'bite': ((0, .1), (5, .4), (14, .8)), 'length': ((6, .5), (15, .8))},
        'patch': BASE | dict(sub=.4, sine=.62, bite=.25, ratio=2, strike=.9, press=.7, open_decay=.7, cutoff=74, contour=34, track=.7, width=2, detune=38, interval=17.4, spread=.9, restart=1,
                             attack=.003, decay=3.4, release=1.9, motion=.45, motion_open=8, motion_pan=.4, speed=.6, vary=.4, level=.3)},
    'UNDERTOW': {
        'kind': 'lead', 'range': (45, 67), 'note': 53, 'method': 'resonant string', 'moves_by': 'resonance across the overtones',
        'job': 'a liquid resonant line that plays a tune below another',
        'thing': "Every note swallows: a bright drop climbs through its overtones and sinks again, never by the same path.", 'wild': {'filter': ((0, .35), (8, .55), (15, .7)), 'motion': ((4, .1), (15, .9))},
        'patch': BASE | dict(saw=.15, pulse=.9, duty=.1, sub=.12, band=.6, resonance=.8, cutoff=56, contour=26, press=0, track=.9, open_attack=.085, open_decay=.4, open_sustain=.3,
                             attack=.003, decay=1.2, sustain=.6, release=.09, mono=1, glide=.03, motion=.3, motion_open=14, speed=2.7, vary=.6, wander=12, wander_speed=6, level=.48)},
    'CHIRP': {
        'kind': 'lead', 'range': (74, 96), 'note': 86, 'hold': .14, 'method': 'plain tones', 'moves_by': 'pitch up, then random hooks',
        'job': 'a fast sweep upwards, thrown into the echo', 'rings': 1, 'bright': 1,
        'thing': "A creature that leaps up and then says something, and it never says the same word twice.", 'wild': {'motion': ((0, 0), (6, .5), (14, 1)), 'length': ((4, .4), (15, .75))},
        'patch': BASE | dict(sine=1, bite=.13, ratio=1.5, strike=.6, press=.4, open_attack=.05, open_decay=.12, cutoff=118, bend=-24, bend_time=.45, attack=.004, decay=.6, release=.08, restart=1,
                             motion=.8, motion_pitch=4, motion_pan=.45, wave=4, speed=23, grow=.13, vary=.6, level=.45)},
    'DARK SKANK': {
        'kind': 'stab', 'range': (53, 72), 'note': 60, 'hold': .11, 'method': 'soft fm', 'moves_by': 'pitch at the start',
        'job': 'short, low middle, dry',
        'thing': "The chord sits down: it lands on its pitch from above like a heavy body on wood.", 'wild': {'bite': ((0, .1), (6, .4), (14, .75)), 'envelope': ((6, .5), (15, .9))},
        'patch': BASE | dict(sine=1, sub=.2, bite=.42, ratio=1, strike=.8, press=.5, open_attack=.02, open_decay=.16, cutoff=78, contour=10, resonance=.35, track=.7, width=2, interval=7, spread=.35, bend=3, bend_time=.13,
                             attack=.003, decay=.5, release=.045, noise=.25, puff=1, motion=.5, motion_bite=.4, speed=5, vary=.6, strum=.009, uneven=.5, restart=1, level=.48)},
    'SHUFFLE': {
        'kind': 'stab', 'range': (55, 76), 'note': 64, 'hold': .08, 'method': 'plain tones', 'moves_by': 'a new stop for every note',
        'job': 'organ in swung sixteenths',
        'thing': "Someone pulls another stop and stands in another place for each sixteenth, so one key holds a conversation.", 'wild': {'motion': ((0, .1), (8, .6), (15, 1)), 'bite': ((4, .2), (15, .6))},
        'patch': BASE | dict(sine=.85, sub=.4, bite=.13, ratio=3, press=.35, width=2, interval=12, restart=1, spread=.4, cutoff=92, track=.4, attack=.002, decay=.7, sustain=.7, release=.028, noise=.15, puff=1, open_decay=.02, open_sustain=.3,
                             motion=.75, motion_bite=.3, motion_pan=.55, motion_open=6, wave=4, speed=5, vary=.5, uneven=.5, strum=.006, level=.28)},
    'STEPPING': {
        'kind': 'pad', 'range': (52, 73), 'note': 60, 'method': 'resonant string', 'moves_by': 'random steps',
        'job': 'changes its colour in slow steps',
        'thing': "Each key of a chord changes its light on its own, and together the changes make a tune nobody played.", 'wild': {'motion': ((0, .1), (6, .6), (15, 1)), 'rate_of_motion': ((6, .5), (15, .75))},
        'patch': BASE | dict(saw=.28, sine=.8, sub=.3, bite=.2, ratio=3, band=.35, resonance=.82, cutoff=74, track=.5, contour=5, press=.5, width=2, detune=6, spread=.4, restart=1, attack=.35, decay=8, sustain=1, release=1.1,
                             open_attack=.8, open_decay=5, open_sustain=.6, motion=.85, motion_open=14, motion_bite=.35, wave=4, speed=1.5, vary=.4, wander=3, wander_speed=.6, level=.28)},
    'DIVE': {
        'kind': 'pad', 'range': (26, 38), 'note': 28, 'hold': 1.1, 'method': 'plain tones', 'moves_by': 'pitch down, resonance up',
        'job': 'a plain tone that falls and marks the turn',
        'thing': "While the tone falls to the floor, a thin whistle climbs out of it, and the floor trembles when it lands.", 'wild': {'resonance': ((0, .2), (15, .9)), 'motion': ((4, 0), (15, .9))},
        'patch': BASE | dict(sub=.6, sine=.4, saw=.16, resonance=.89, cutoff=88, contour=-38, track=.3, press=.4, open_attack=.001, open_decay=2.1, bend=19, bend_time=2.6, attack=.015, decay=7, sustain=.9, release=.3,
                             motion=.45, motion_level=.7, motion_open=5, speed=5.3, grow=1.1, vary=.4, restart=1, level=.25)},
}
HUSH = dict(note=60, drop=0, drop_time=.05, snap=0, hold=0, decay=.05, tone=0, push=1, click=0, ring=0, ratio=1, metal=0, noise=0, air=100, air_width=1, air_high=0, air_decay=.02, bursts=0, side=0, level=.4,
            follow=.5, vary=.3, other_note=0, other_decay=0, air_attack=0, burst_gap=0, role=0)

KITS = {
    'TRIPLETS': {
        'echo': (6, 0, 7440), 'job': 'dry rim, gliding hand drums between the main strokes, shaker', 'bpm': 69,
        'names': {'KICK': 'Round kick', 'RIM': 'Dry rim', 'SNARE': 'Skin stick', 'CLAP': 'Closed hand', 'KICK_SHORT': 'Heel', 'LOW_PERC': 'Low hand, up', 'CLOSED_HAT': 'Seed tick', 'HIGH_PERC': 'High hand', 'SHAKER': 'Seed shaker', 'TOM': 'Gliding hand', 'OPEN_HAT': 'Jingles', 'RIDE': 'Dry cymbal'},
        'stuff': {'KICK': 'LOW', 'RIM': 'WOOD', 'SNARE': 'SKIN', 'CLAP': 'SKIN', 'KICK_SHORT': 'SKIN', 'LOW_PERC': 'SKIN', 'CLOSED_HAT': 'NOISE', 'HIGH_PERC': 'SKIN', 'SHAKER': 'NOISE', 'TOM': 'SKIN', 'OPEN_HAT': 'METAL', 'RIDE': 'METAL'},
        'drums': {
            'KICK': HUSH | dict(tone=1, note=30, drop=2.1, drop_time=.13, snap=1.4, hold=1.6, decay=.3, push=1.2, click=.05, level=.44, vary=0),
            'RIM': HUSH | dict(tone=.8, note=84, drop=.1, snap=.6, decay=.05, push=1.8, click=.35, ring=.9, ratio=1.62, side=.1, noise=.15, air=100, air_decay=.015, level=.6),
            'SNARE': HUSH | dict(tone=.6, note=61, drop=.2, drop_time=.04, snap=.6, decay=.13, push=1.5, click=.2, ring=.5, ratio=2.14, noise=.55, air=103, air_width=1, air_high=.2, air_decay=.12, level=.7),
            'CLAP': HUSH | dict(tone=1, note=70, drop=.12, drop_time=.03, snap=.7, decay=.1, push=1.3, click=.1, ring=.9, ratio=3.01, noise=.2, air=90, air_width=.8, air_decay=.04, side=-.2, level=.45),
            'KICK_SHORT': HUSH | dict(tone=1, note=37, drop=1.2, drop_time=.05, snap=1, decay=.14, push=1.2, click=.05, level=.6, vary=0),
            'LOW_PERC': HUSH | dict(tone=1, note=46, drop=-.38, drop_time=.42, snap=.5, hold=.3, decay=.55, push=1.3, click=.08, ring=.2, ratio=2, side=-.22, level=.45, other_decay=.35, other_note=3, follow=.7),
            'CLOSED_HAT': HUSH | dict(noise=1, air=119, air_width=.8, air_high=.3, air_decay=.028, side=.2, level=.62),
            'HIGH_PERC': HUSH | dict(tone=1, note=66, drop=.06, drop_time=.05, snap=.5, decay=.42, push=1.1, click=.14, ring=.55, ratio=2, side=.35, level=.35, other_decay=.3, other_note=2, follow=.7),
            'SHAKER': HUSH | dict(noise=1, air=105, air_width=.45, air_high=.05, air_decay=.13, side=-.3, air_attack=.016, level=.58),
            'TOM': HUSH | dict(tone=1, note=60, drop=-.25, drop_time=.3, snap=.6, decay=.38, push=1.2, click=.1, ring=.3, ratio=1.5, noise=.1, air=92, air_width=.8, air_decay=.03, side=.25, level=.42, other_decay=.45, other_note=-2, follow=.8),
            'OPEN_HAT': HUSH | dict(metal=.75, note=81, noise=1, air=117, air_width=.5, air_high=.35, air_decay=.24, side=-.25, level=.3),
            'RIDE': HUSH | dict(metal=.6, note=63, noise=1, air=113, air_width=.9, air_high=.5, air_decay=.55, side=-.12, level=.2)}},
    'HALF TIME': {
        'echo': (10, 0, 7440), 'job': 'deep kick, one woody snare with a falling tail, much space', 'bpm': 74,
        'names': {'KICK': 'Deep kick', 'RIM': 'Wood, high', 'SNARE': 'Falling wood', 'CLAP': 'Box knock', 'KICK_SHORT': 'Soft kick', 'LOW_PERC': 'Low tick', 'CLOSED_HAT': 'Soft hat', 'HIGH_PERC': 'Wood, low', 'SHAKER': 'Breath', 'TOM': 'Falling tom', 'OPEN_HAT': 'Half open', 'RIDE': 'Dark cymbal'},
        'stuff': {'KICK': 'LOW', 'RIM': 'WOOD', 'SNARE': 'WOOD', 'CLAP': 'WOOD', 'KICK_SHORT': 'LOW', 'LOW_PERC': 'LOW', 'CLOSED_HAT': 'NOISE', 'HIGH_PERC': 'WOOD', 'SHAKER': 'NOISE', 'TOM': 'SKIN', 'OPEN_HAT': 'METAL', 'RIDE': 'METAL'},
        'drums': {
            'KICK': HUSH | dict(tone=1, note=25, drop=2.6, drop_time=.3, snap=1.6, hold=1.2, decay=.62, push=1.3, click=.06, level=.36, vary=0),
            'RIM': HUSH | dict(tone=1, note=83, drop=.15, drop_time=.03, decay=.07, push=1.2, click=.12, ring=.35, ratio=2.6, side=.2, noise=.1, air=102, air_decay=.012, level=.42),
            'SNARE': HUSH | dict(tone=.42, note=57, drop=9, drop_time=.95, decay=1.05, push=1.3, click=.3, ring=1.1, ratio=.5, noise=1.3, air=79, air_width=.5, air_decay=.12, level=.8, follow=.8, vary=.5),
            'CLAP': HUSH | dict(tone=1, note=64, drop=.3, drop_time=.04, snap=.5, decay=.12, push=1.8, click=.1, ring=.7, ratio=1.41, noise=.3, air=80, air_width=.7, air_decay=.05, side=.12, level=.5),
            'KICK_SHORT': HUSH | dict(tone=1, note=33, drop=1.6, drop_time=.09, snap=.6, hold=.2, decay=.24, push=1, click=0, level=.6, vary=0),
            'LOW_PERC': HUSH | dict(tone=1, note=45, drop=.3, drop_time=.05, snap=1.2, decay=.12, push=1.5, click=.2, ring=.4, ratio=2.7, side=-.25, level=.42),
            'CLOSED_HAT': HUSH | dict(metal=.2, note=60, noise=1, air=111, air_width=1.4, air_high=.3, air_decay=.07, side=.2, level=.4),
            'HIGH_PERC': HUSH | dict(tone=1, note=74, drop=.12, drop_time=.03, decay=.1, push=1.3, click=.1, ring=.45, ratio=2.6, side=-.2, level=.4),
            'SHAKER': HUSH | dict(noise=1, air=101, air_width=1, air_high=.12, air_decay=.18, side=-.3, air_attack=.03, level=.42),
            'TOM': HUSH | dict(tone=1, note=38, drop=2, drop_time=.6, snap=.5, hold=.2, decay=.7, push=1.5, ring=.2, ratio=1.5, noise=.06, air=80, air_width=1, air_decay=.05, side=.15, level=.42),
            'OPEN_HAT': HUSH | dict(metal=.3, note=59, noise=1, air=108, air_width=1.3, air_high=.4, air_decay=.55, side=-.18, level=.24),
            'RIDE': HUSH | dict(metal=.9, note=52, noise=1, air=101, air_width=.7, air_high=.2, air_decay=1.4, side=-.2, level=.15)}},
}
