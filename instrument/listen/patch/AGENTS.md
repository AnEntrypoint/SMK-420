# The sounds of the SMK-420 and the MC-420

What the user asked for stands in `hyperagent/specs/mc-420-smk37.md`, "Sounds". This file holds the list, the bar and the bench.

## The list

Four families of equal weight: PSY, PSYDUB, ROOTS and DEEP. Each has named references, which stand in the spec above and not here: no name of an artist, a record or a device goes into a sound name, the firmware, the
site or this repository. Each family has 4 basses, 4 leads, 4 stabs, 4 pads and 4 kits: 64 sounds and 16 kits on both instruments. On the SMK-420 each of them is the first of four under its pad (see "Four sounds on a pad").
A sound that would sit as well in a neighbouring family belongs there. A sound that does not pass the bar leaves its place empty.

`list.json` is the list. `place` runs from 0 to 15: basses, leads, stabs, pads, best first in each four. `number` belongs to a sound for good once it has passed; 1 to 24 and kits 1 to 6 are the old table's. `look` (bright, long,
moving, each 0 to 1) draws the small picture, an estimate until `python3 look.py --write FAMILY` has measured it on fixed scales; `state` is planned or passed, and only a passed sound may be shown. A place missing from the file is empty. Names have at most 12 letters. A kit has a `look` too, and once it has passed its
`drums`: for each place it uses the drum's own name, `kind` (LOW, SKIN, WOOD, METAL or NOISE) and `lasts` (0 to 1). What stands there as planned is a draft until the studies of the
references are in: each entry then gets its reason, or goes.

ROOTS is not dub techno: its chords and pads have left the family. The bass line is the tune and the desk is the instrument; bass and drums alone carry a minute before anything else comes in. Plain waves and small drum
machines belong there where the records use them, played with weight and dirt. PSYDUB is neither PSY slowed down nor ROOTS with effects.

Nothing old is kept or shown beside the new, on either instrument (START on the MC-420 included). The measure is the best records and instruments of the style. The first sentence of every sound is what nobody forgets
about it: whoever calls it up wants to record it at once. A sound that is only correct is not done; weight, character, movement and nerve, not loudness, harshness or piled up effects. No drum is a copy between two kits, unless it is written here why it is the best in both.

## The bar

A patch that misses one of the five does not go in. Numbers are tests, words are the judgement of somebody who did not make the patch.

| | tested by number | judged in words |
|---|---|---|
| mature | loudest eighth of an octave no more than 12 dB above its neighbours, except what is meant to ring; 2 to 5 kHz no louder than the band below it | alone in a quiet bar: does it hold, or does it shout |
| modern | below 120 Hz the side is 20 dB under the middle; highs above 8 kHz limited by kind; no offset, no click | would it pass in a finished track of today |
| nuanced | at strengths 40, 80 and 120 the tone differs, not only the level; eight equal notes are not eight equal sounds; even loudness over the range of its job, within 4 dB | does soft playing invite soft playing |
| diverse | distance to the nearest sound of its kind at least 5, of its family at least 4 | is there a job only this one does |
| music ready | level within 1.5 dB of its kind in its own groove; every dial from end to end without a click, silence or a jump over 6 dB; ends in silence | call it up and play: is anything in the way |

The work is patches, not music: no groove, tune, demo song or ready pattern is made for the user or shipped on either instrument. Test figures that show whether a patch fits its family stay on the bench.
No clap and no finger snap, in any kit or anywhere else, on either instrument. Every sound and drum earns its place from the music: for each it is written in which records of its family it carries the
groove, and what it does there; what only belongs to "a drum machine" or "a synth" goes out. Each family names its own drums and says what sits on two and four, or that nothing does.

PSY serves four artists, each studied by itself and not averaged. Nothing from nineties dance music: no rave stab, hoover, trance chord, supersaw, plain 303 line, 909 or 808
set piece, orchestra hit, snare roll or riser by the book. Whoever hears a sound and thinks of a decade or a machine sends it back. A judge who knows the study but not the intention says which of the four a sound would sit
beside in a groove, and why; "none" or "a generic one" means back to work. Nuance is the measure in all four families: detail found on the third listening, small changes inside a note, answers between sounds, judged quietly
and on headphones as well as loud.

The unforgettable thing: the maker writes one sentence about each sound (`thing` in the family file) and does not show it. The judge, who did not make the sound, writes a sentence of their own after
playing and measuring it. If the judge finds none, or one that means something else, the sound goes back.

Variety is counted by `gate.py`: every sound names its `method` (how it is made) and `moves_by` (how it moves); no method carries more than a third of a family, that is 5 of 16. Register, length and brightness differ too.

The tests let a sound rest for a second after it is called up. The filter dial is judged up to 0.72 of its way; above that it is the track's high-pass and empties dark sounds, as it should. A sound whose colour
answers strength clearly (2.5 or more) may answer in level by only 2.5 dB.

Mix and match is a test of its own: every bass of a family with every kit, chord and lead, low end and loudness measured, the outliers heard as a groove.

## The bench

`play.c` plays a score on `instrument/sound` with patches given as numbers, before they are in the tables. `bench.py` writes the scores: `Groove.voice` gives a track a patch,
`body` a drum, `play`, `chord` and `steps` the notes with uneven strength and time, `line` moves a dial; `render` plays all or one part, `measured` gives loudness, bands and width,
`even` and `save` level, `print_of` and `apart` tell how far two sounds are from each other (0 the same, the old table's nearest pairs 2.8 to 4). `SOUND=folder` takes another copy of the engine,
to try what it cannot do yet. Work files go to /data/workspace/tmp/hyperagent/bench.

Nothing is compiled or rendered on the owner's computer. `python3 away.py send NAME FOLDER +patches 'COMMAND'...` sends drafts to the workflow `patch bench` and `python3 away.py get NAME OUT MINUTES` brings the answer back: commands run side by side in a copy of the folder, `$TOOLS` holds these tools, what lands in `$OUT` returns: texts, tables and pictures with `get`, sound files only when asked for with `away.py clips NAME OUT`, and `$OUT/set` stays online. `many.py MODULE` tests and renders every sound and kit of a candidate file at once: mp3 clips and one json of measurements. Drafts and answers are sealed with a key that only the repository secret BENCH_KEY and the owner's computer hold, because runs of a public repository can be read by anybody. `%NAME` gives a job the `set` folder of an earlier job, for a judge who must not see names.

`tools/patch-fit/near.py` of the MC-420 moves a draft towards a clip of single notes, or towards another patch: an evolution search turns the patch's continuous numbers within what the sounds here use, each try rendered by `play.c` in this bench. Send that folder's `near.py`, `smk.py`, `search.py` and `sound.py` with the draft; its README has the command. What comes back is a draft whose spectrum and envelope stand nearer. It has passed nothing: the gate, the judge and the ear come after it, and a patch that only copies a clip still needs the thing of its own.

`gate.py` tests sounds by number, `kits.py` drums, kits, and each bass of a family with each of its kits. Both read `families/{psy,psydub,roots,deep}.py`, or the folder named in `PATCHES` for drafts. A family file holds
`SOUNDS` (kind, range, patch, job, method, moves_by, thing, wild) and `KITS` (job, drums, names, stuff, and where the family start does not fit `rumble`, `pump` and `echo` place of the echo time plus 1 or 0, milliseconds, thinning 0 to 16383 for a low cut of 70 to 560 Hz in the loop; `spring`: 1 for the spring in place of the room, and how hard RIM, SNARE and CLAP strike it, 0 to 16383, where 5000 is about 20 dB below a snare). `python3 page.py FOLDER [family...]` builds the wall for the user: every patch played softly, firmly and with the dials in `wild`
moving from still to wild, every drum alone and then from soft to hard, all at equal loudness, with marks that become one line to copy. Only what has passed goes on that page.

`kits.py` also refuses a drum that reads as a hand clap: three or more bursts within the first 80 ms that fall and rise by 5 dB each, in a sound that is noise between 700 and 5000 Hz (flatness 0.15 or more). Beating tones reach the same number of bursts with a flatness under 0.1 and pass. It also refuses equal hits that jump more than 3 dB of level: an `other_decay` drum alternates long and short decays on every other hit and reads as a broken drum.

`gate.py` sweeps the dials over short notes. Where motion or its rate seems to do nothing there, it plays held notes at two places of the dial, twice each, and compares how fast and how far every third of an octave moves; the difference has to be 1 dB and larger than the chance difference between two equal notes. Where that finds nothing either, twelve equal notes are compared at both ends of the dial: motion may also be a new value for each note. A sound at rest can still have living motion dials: give it a target and leave `motion` at 0.

STRINGS in DEEP jumps 6.3 dB on its shape dial against the general limit of 6; it was judged by its sound and stays, so its entry carries `'jumps': {'shape': 7}` and `gate.py` reads any per-sound jump limit from that key.

`bounds.json` holds for each passed sound and kit within what it is right: level, pitch, brightness, length, movement, width, lowest and highest part, measured on soft and hard notes, at both ends of the range and at both ends of each dial; for each drum the same without pitch and movement. Each number is the mean of three to six equal notes; the bounds are the spread of that mean over six takes that begin after a different number of notes, plus a fixed room (`ROOM` in `bounds.py`). The check plays two more takes that the book has not seen; a number is a fault when both lie outside on the same side. `python3 bounds.py` says what lies outside; the workflow `bounds` runs it when the engine or a family file changes, and `--faults` plants a level, brightness, length, pitch and movement fault in every sound and wants nine of ten found. A sound outside its bounds is a fault of the change, not of the book: `bounds.py --write NAME` is for a sound that has been judged again by ear, and for one that has just passed.

## The sound design guide

The owner wants every sound and kit to follow the sound design guide (`anentrypoint/sounddesign`). `follows_{psy,psydub,roots,deep}.py` name the guide pages of each sound and kit and compare each setting of those pages with the patch, in the page's own unit: `sweet`, `range`, and a reason where the value is in the range but outside the sweet part. A setting the patch cannot have stands in `not_here` with its reason.
`follows_mended.py` holds what a second check corrected and goes over the four. `GUIDE=sounddesign/data python3 guide.py [family...]` must end with 0 open. A changed patch is changed there too. About one row in seven is a measured number and stays as it is until somebody measures again.
`push` of a voice has no zero in common with the page's dB of drive: the filter takes its input at a quarter of full scale. Where a page asks for drive behind the filter, `dirt` is that field.
Left outside a page on purpose: the release of HAZE, and the kick length of TAIL.

## Four sounds on a pad, and best ranges

Each pad holds four different sounds, each kit pad four different kits: no strengths of one. The first is the one in `list.json` and the family file. The second to fourth stand in `more.json` and `more_kits.json`, one entry a name:
`family`, `pad` (name of the pad's first sound), `turn` (2, 3 or 4), `kind`, `job`, `thing`, `method`, `moves_by`, `range`, `note`, `pages`, `spans`, `patch` and `look`; a kit has `names`, `stuff`, `drums`, `lasts` and, where it needs them, `echo`, `rumble`, `pump` and `spring` in place of the first three. Its number is that of the pad's first plus 100 * (turn - 1).
`more.py` reads the first ones and the others into one list. `look.py`, `gate.py`, `kits.py`, `bounds.py`, `guide.py`, `sweet.py` and `table.py` all take it from there; `MORE=folder` lets them read other files, and with `PATCHES=folder` they look for them there.
- `energy.py` plays every sound with ENERGY at rest, at its calm end and at its wild end: each end must change the sound by 1.5 or more and keep its loudness within 4 dB. `--write` puts the level that evens them out into `energy.json`, which `table.py` writes as `SND_PASSED_ENERGY`. Run `table.py` and `energy.py` again after it.

How a new sound or kit is made:
1. Write `drafts_X.py` with a draft for each: the pad, the turn, the guide pages it follows and for each number a span from the page (`'cutoff': (60, 72, 'page | setting')`). Two names under one pad must not be one sound in two strengths: another way of making it, another movement, another job.
2. `python3 make.py drafts_X.py [NAME...]` searches inside the spans for a patch that passes `gate.judged` and stands apart from all others, and writes `made/X.json`. `python3 make_kits.py drafts_X.py [NAME...]` does the same for kits, drum by drum and then with the basses of the family, and writes `made_kits/X.json`. `TRIES` and `SEED` give it more or other tries.
3. `python3 more.py FOLDER` joins `FOLDER/made` and `FOLDER/made_kits` into the two files. A measured look stays while the patch is the same.
4. `python3 look.py more --write` measures the looks, `python3 gate.py` and `python3 kits.py` judge the whole list (names or families as words judge only those), `GUIDE=... python3 guide.py` checks each number against its span, `python3 table.py` writes `passed.h`, then `python3 sweet.py FAMILY sweet.json` measures the best ranges and `table.py` once more puts them in. `python3 bounds.py --write NAME` for each that has passed.

Distances `gate.py` asks for: 5 within a kind of a family, 4.3 within a kind of two families, 4 between kinds of one family.
`table.py` stops when a pad lacks one of its four, a look is missing or a name has more than 12 letters. `--draft` fills each gap with the first sound of the pad, named `OFF BEAT 2` and so on, for trying the code only.

`sweet.json` comes from `python3 sweet.py FAMILY sweet.json`: twelve knobs at 17 places each, compared with the sound at rest. A place is good while the level stays within 3 dB (6 for FILTER and FILTER ENV, which are meant to take sound away), 2 to 6 kHz does not become the loudest band and RESONANCE does not whistle; for REVERB and DELAY while the tail stays 8 dB under the note. For a knob that rests at zero the range begins where a change is first heard. There is one entry a name; a sound without one shows no range. The numbers are those of the guide's page on macros and playable range. Nobody has checked the ranges by ear.
