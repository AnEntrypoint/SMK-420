# The sounds of the SMK-420 and the MC-420

What the user asked for stands in `hyperagent/specs/mc-420-smk37.md`, "Sounds". This file holds the list, the bar and the bench.

## The list

Three families of equal weight, and a small group that fits everywhere. In every family each of the four kinds has four places, best first: family, then the sound, two presses.
Names are working names. No name of an artist, a record or a device. A sound that does not pass the bar leaves its place empty.

| | PSY: 138 to 146, and slower or half-time | ROOTS: old school dub, 68 to 84, and dub techno | DEEP: warm organic house, 116 to 124 |
|---|---|---|---|
| bass 1 | ROLLING: one body with the kick, each note cut before the next | FLATWOUND: round, heavy, nothing above 300 Hz, no click | SINGING: round, carries the tune |
| bass 2 | GROWL: moves and speaks in half-time | STEPPER: one long weight a bar, growls only when struck hard | UPRIGHT: plucked wood, short |
| bass 3 | RUBBER: short, bends up into the note, funk between the kicks | FINGER: more string, for busy lines | LOG: tuned wood drum with a falling tail |
| bass 4 | TAR: slow, dirty, sliding | PEDAL: organ pedal, steady | GROUND: hardly heard, only felt |
| lead 1 | SQUELCH: liquid, the dial opens it from drop to stream | MELODICA: reed and breath | FLUTE: breath before tone, late vibrato |
| lead 2 | TALKER: vowels | HORN: short and muted, one or two notes | FAR HORN: soft, long, alone |
| lead 3 | ZAP: 30 to 150 ms, falls or rises | SIREN: its rate is the dial | VOICE: a hum with an open vowel |
| lead 4 | WIRE: thin, nervous, high | TEST TONE: plain, for the echo | BOW: one string, slow |
| stab 1 | DRY FUNK: two notes, short, no tail | BUBBLE: organ between the beats | TINES: electric piano, soft |
| stab 2 | METAL: struck, not a bell | SKANK: damped guitar | WORN KEYS: felt and wood of an old piano |
| stab 3 | WOOD: struck, dry | OLD PIANO: the off-beat | MARIMBA: wood, long low bar |
| stab 4 | ANSWER: one call every four bars | CLAV: percussive line | THUMB: tines on a wooden box |
| pad 1 | SWARM: evolves over 16 bars | TAPE CHORD: dull, unsteady, for long echoes | STRINGS: open over eight bars |
| pad 2 | CAVE: dark, low, without a chord | DRAWBARS: held organ, slow rotor | BREATH: air with a pitch |
| pad 3 | VAPOUR: noise with a pitch | SPRING CRASH: the tank kicked | GLOW: electric piano without its stroke |
| pad 4 | ENGINE: pulses in time | NIGHT: thin strings from an old machine | DUST: worn choir, almost gone |

EVERYWHERE: basses PLAIN (sine with a little warmth), WIDE TOP (mono below, moving above), SHORT (dry thump with a note), GRIT (rough middle, clean bottom); leads SOFT (for any tune),
MUTED (damped pluck), HOLLOW (odd partials), EDGE (cuts through with little level); stabs OPEN FIFTH, TWO NOTES (a second apart), KEYS (clean), DAMPED (behind a door); pads STILL (does not
move), SLOW DOOR (only its filter moves), THIN AIR (high), LOW HUM (one note under all). That makes 64 on both instruments.

`list.json` is the same as data: `number` never changes and is never given again; `place` is the order by usefulness, 0 is top left; `place_in_kind` the same within basses, leads, stabs or pads;
`look` (bright, long, moving, each 0 to 1) draws the small picture; `state` is planned or passed, and only a passed sound may be shown.

Kits, four a family, twelve drums each:
PSY: ROLL (full, the partner of ROLLING), DRY NIGHT (little and dark), HALF (half-time, big snare), FOREST (wood and skin).
ROOTS: ONE DROP, STEPPERS (four to the floor), ROCKERS (busy, timbales and toms), DARK ROOM (dub techno: soft and short).
DEEP: WARM CLUB (deep kick, wide quiet claps), SKIN (congas and bongos in front), WOOD BLOCK (sticks, blocks, wooden drums), SPARSE (brushes, one bell, much room).

The MC-420 gets the same families and names with its own engines, 16 a family, and up to ten kits.

Nothing old is kept or shown beside the new, on either instrument (START on the MC-420 included). The measure is the best records and instruments of the style. The first sentence of every sound is what nobody forgets
about it: whoever calls it up wants to record it at once. A sound that is only correct is not done; weight, character, movement and nerve, not loudness, harshness or piled up effects. Old school dub comes first in ROOTS; TAPE CHORD and NIGHT
are the bridge to dub techno. No drum is a copy between two kits, unless it is written here why it is the best in both.

## The bar

A patch that misses one of the five does not go in. Numbers are tests, words are the judgement of somebody who did not make the patch.

| | tested by number | judged in words |
|---|---|---|
| mature | loudest eighth of an octave no more than 12 dB above its neighbours, except what is meant to ring; 2 to 5 kHz no louder than the band below it | alone in a quiet bar: does it hold, or does it shout |
| modern | below 120 Hz the side is 20 dB under the middle; highs above 8 kHz limited by kind; no offset, no click | would it pass in a finished track of today |
| nuanced | at strengths 40, 80 and 120 the tone differs, not only the level; eight equal notes are not eight equal sounds; even loudness over the range of its job, within 4 dB | does soft playing invite soft playing |
| diverse | distance to the nearest sound of its kind at least 5, of its family at least 4 | is there a job only this one does |
| music ready | level within 1.5 dB of its kind in its own groove; every dial from end to end without a click, silence or a jump over 6 dB; ends in silence | call it up and play: is anything in the way |

The unforgettable thing: the maker writes one sentence about each sound (`thing` in the family file) and does not show it. The judge, who did not make the sound, writes a sentence of their own after
playing and measuring it. If the judge finds none, or one that means something else, the sound goes back.

Mix and match is a test of its own: every bass of a family with every kit, chord and lead, low end and loudness measured, the outliers heard as a groove.

## The bench

`play.c` plays a score on `instrument/sound` with patches given as numbers, before they are in the tables. `bench.py` writes the scores: `Groove.voice` gives a track a patch,
`body` a drum, `play`, `chord` and `steps` the notes with uneven strength and time, `line` moves a dial; `render` plays all or one part, `measured` gives loudness, bands and width,
`even` and `save` level, `print_of` and `apart` tell how far two sounds are from each other (0 the same, the old table's nearest pairs 2.8 to 4). `SOUND=folder` takes another copy of the engine,
to try what it cannot do yet. Work files go to /data/workspace/tmp/hyperagent/bench.
