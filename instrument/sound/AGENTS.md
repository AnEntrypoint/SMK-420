# Sound modules

Portable C headers, float32 at 44,100 Hz, 1 to 32 frames a call. No allocation, no libm. The caller gives all memory, except the tables that the start
fills and nothing changes afterwards: the sine (8,194 B), pitches by semitone (`sine.h`) and filter poles (`ladder.h`, together 1,508 B), the levels of the tape's 256 codes (`delay.h`, 1,024 B).
Values are 0..16383 with the middle at 8192, as in `instrument/controls`. Nothing records sound.

- `fast.h` maths, `sine.h` the sine from its table. `patch.h` what a sound consists of, `oscillators.h` its waves, `ladder.h` its filter, `voice.h` the pitched voice and a part with its notes. `sounds.h` 24 start sounds (4 kinds x 6 styles). `drums.h` twelve drums,
  `rumble.h` the rumble, `kits.h` six kits (the sixth, PSYDUB, is index 5). `delay.h`, `reverb.h`, `filter.h` (one knob, and the sends), `drive.h` (and the limiter), `duck.h`,
  `colour.h` (phaser back, flanger forward, crush), `punch.h` (gate, pump, the octave voice of SHIMMER, the rate tables).
- `rig.h` joins them: `snd_rig_track` for tracks 0..4, on either core, then `snd_rig_mix` once all five are done. Tracks write nothing in common.
  Faster on two cores: `snd_rig_effects` (sends, delay, reverb) as a sixth job beside the tracks, then `snd_rig_mix_apart`. It works on the tracks of the block before
  (`page`, two of them in turn), so repeats and room come 0.73 ms later; the dry sound does not. Any core may take any job.
- `jobs.h` cuts a block into 18 jobs for two cores: an opening, pieces and a closing for the drums (3 pieces), STAB (4) and PAD (3), and effects, LEAD and BASS whole. A job's number is its rank;
  a core takes the lowest one that is ready. There is no lock, since the chip has no instruction for one that is known to work across its cores: each core writes its own claim, then reads the
  other's; if both want one job, core 1 gives way. Each word has a seal beside it, because core 1 of some units misreads shared memory; a word that does not fit its seal counts as nothing read.
  Each core adds into buffers of its own (`bench`, `group`), which the closing joins. After core 1 is lost: `snd_jobs_rest` runs what nobody claimed, `snd_jobs_lost` names the tracks to heal.
  Core 1 gets its call at the start of the block and may take only the effects until core 0 has read the controls and says `snd_jobs_go`; that gives back up to half of the smaller of the two (measured: 42 us in the mean random set).
  So the controls run while core 1 works on the echo and the reverb. They may only call the `snd_rig_` setters. What the effects read of them is copied at the end of a block (`snd_rig_listen`), so a value set in one block always counts in the next, whichever core is quicker, and a recording of presses replays to the same samples. The old rule in `audio_worker.h`, that core 0 joins before events and engine changes, holds only for `snd_rig_start`, `snd_rig_heal_*` and everything that touches flash; these stay after `audio_worker_join`.
  `jobs_test.c` loses core 1 at every job, misreads words and runs two real threads. `firmware/src/instrument.c` gives the fence, the pause and the clock.
- After a value that is not a number, a track starts afresh by itself (`snd_rig_heal_track`), likewise what is shared; `healed` counts it. Clamps turn it into a limit.
- `snd_rig_clock` gives the place in beats; without it the rig counts on by the tempo. Gate, pump and the sixteenth gate read it.
- A throw overrides the sends of the sound in hand (never BASS) and of rim, snare and clap until it is let go. FREEZE also takes BASS and all
  drums but the kicks, and lets new sound in only while the held room is not full.
- Tape stop bends notes and drums down four octaves in a beat and fades them; no sound is stored.
- A voice belongs to live playing or to the loops (`snd_part_on_from`, `snd_part_off_from`, `snd_part_level`), so KEYS and LOOPS have their own levels.
- `snd_part_moves` and `snd_part_wave` say what MOTION moves and how; `snd_part_speed` takes hertz.
- The octave voice leaves out the lowest bass: at zero hertz an octave up is the same pitch, and the reverb would feed itself.
- Notes and settings of a track are changed between blocks, on the core that renders it.
- A one-voice sound restarts its waves and its filter at each note; what was still sounding fades in 1 ms (`rest`), so it does not click.
- Hard sync adds its corner at the master's wrap with the height of the drop; ratios stay below 0.4 of the sample rate.
- The delay keeps 8-bit logarithmic samples at half the rate: 28,672 B hold 1.30 s, 66,400 B hold 3.01 s. A time that does not fit is halved.
  Its ping-pong pans the output with a period of two repeats, so one tape is enough.
- Feedback above 95 % counts only while `snd_delay_hold` is on.
- The reverb's size changes at tails of 1.2 s and 12 s by a crossfade, never while frozen. Frozen, the lines run without loss or movement.
- The drive holds loudness by comparing power before and after; it is exactly the input at 0. The filter is exactly the input in the middle.
- Levels: each sound -18 LUFS momentary for its phrase in `voice_test.c`; each drum the value in `drums_test.c`, the same in all kits.
  `level` fields are measured, not guessed: the test prints the even value.

## Time on the chip

The aim is 218 to 362 us a core for 32 frames (725.6 us), in the heaviest set too. State on 2026-12-23: not reached, see the table that `chip` prints. `sound.yml` times every track and the mix on the emulated chip (`chip/`) in six styles with 13 notes,
12 drums and all sends, and saves the cost of every instruction beside the listing (artifact `profile`). The clock of the emulator is 240 MHz and its
costs are real times measured on a 360 MHz chip, so its times are right as they are; the known error is -15 % to +10 %.

What the chip charges, in its own 360 MHz cycles: whole-number add, shift, compare 1; load 2, one more when the value is used at once; store 1.5 to 2;
float add or multiply 2, float to whole and back 2, divide 10 for whole numbers and 4 for floats; whole product 2 to 3, 64-bit product with sum about 5; a taken branch
7.5; a call with its return 22; a flash line that is not in the cache 480. A 16-bit wide load or store rides free with a float operation before it. Therefore:

- Waves are not computed sample by sample. A sum of sawtooths is a straight line with jumps, so `snd_saw` writes only its wraps, with their two
  band-limiting corners, into a list of jumps, and one loop adds them up for all oscillators of a voice. A pulse is two sawtooths. Hard sync does the same
  with the value worked out at each corner. Sines without BITE turn by rotation (three operations a sample).
- While a tone or the width moves, each source is made once at full level and gets a ramp; a wave of the stack that joins or leaves gets its own. No cost at rest.
  Only one voice in four takes the new tone in a block (`round`), so the voices of a chord share the cost; each voice follows every fourth block, on a ramp.
- A part whose filter is dark (`snd_part_excess`: cutoff, contour, resonance, pitch, sidebands) is made at 22,050 Hz and stays there through crush, drive, filter, colour,
  level and sends (16 steps, `thin` 2). The mix adds the low tracks, the delay and the reverb at that rate and raises the sum once (`snd_part_raise`); full-rate tracks
  wait 7 frames for it. `snd_rig_turn` hands the last 7 frames over when a track changes its rate; each ladder stage holds its value plus half a step of its movement, so `snd_voice_block` moves the five states on to the place and step of the new rate. `snd_rig_heard` gives one track as 32 frames for a test.
  The limit is `SND_DARK_BELOW` a kind; it falls by 0.7 semitones for every semitone above note 75 (`SND_FOLDS_ABOVE`), because the harmonics of high notes fold at half rate, and FM stays at full rate
  unless its sidebands are very low (`SND_SIDES_BELOW`). A sound that loses or gains more than the null test allows has its own limit in `.full` (MELODICA, KALIMBA, ECHO REED, WAREHOUSE).
  At half rate a saw's corner has five points instead of two (`snd_fine_jumps`), which holds folded tones at about -50 dB; `instrument/audit/sound/nearer.py` measures them.
  Only blocks of 32 frames are taken by the rig.
- A noisy drum plays a loop of 8-bit noise that is worked out ahead (`snd_drums_ahead`, 34 KB in the rig). The noise is a maximum-length sequence, whose spectrum is exactly
  flat, so a short loop is not coloured by chance. The loop is read in stretches of random start and length, so no hit repeats at a fixed interval (likeness of a ride with itself later: 0.71 when read round and round, 0.03 now), and no hit starts near where the last one did.
  Metals of the open hat and ride fit the loop; the closed hat has its metal as an exact shot of 4,096 frames that starts like a hit, and its noise as a loop beside it that starts anywhere, so no two hits are the same.
  Until a new loop is ready, at most two drums make their noise live (none while more than six sound); the others play the loop that is there, with the new envelope,
  level and body. More than six sounding drums let the work on loops go on only in every fourth block.
- The curve of a resting drive is drawn into a table of 257 places, 32 a block, and read with interpolation.
- The ladder's coefficients step every 8 frames, amplitude ramps every frame. Its states are kept shifted by the bias, which saves two additions a stage.
  Stages 2 to 4 use a shorter curve, since what reaches them is already bounded.
- A drum's settings are worked out only when one of them moves (`snd_drum_plan`). Its envelopes run in straight pieces of 8 frames, 16 or 32 once the hit is over.
  Drums with the same sends are added up first and sent once (`SND_DRUM_GROUPS`, `SND_DRUM_SENDS`); that is why the places of the drums in a kit have only five values.
- A moving drive has a loop of its own for every case; every drive measures its loudness on every second frame.
- The FM sines read the table without interpolation: 4,096 places, error -67 dB.
- Voices and drums add into a middle and a side. A track whose side is silent goes through drive and filter once.
- Reverb and delay run at half the rate, one line after the other for the whole block.
- What is silent is skipped: a drum that has died away, the reverb and the tape after their contents are gone, a send at zero.
- Never assign a whole large struct on the stack (`*r = (snd_rig_t){0}`): the start runs on a small stack. Clear in place. In the build of 2026-12-23 the RAM has 82,560 of 98,304 bytes in use.

A change for speed is compared with the reference, commit a878ae6: `null.c` plays every sound, every drum and full mixes with both versions, `null.py`
prints what is left of the difference, after allowing for the 7 frames, and fails when a sound is not a number, keeps more than -15 dB, or moves by 0.3 dB in level or 1 dB in
a band (2 dB in bands 40 dB and more below the loudest). A drum with noise or a click differs from hit to hit, so it is judged by the mean of 256 hits after its loop is ready:
0.3 dB in level, 1 dB in every band within 20 dB of the strongest. No two neighbouring hits may be more alike than 0.95 (correlation), unless they are in the reference too; commit c39f9f1 fails this for every closed hat. The live noise before that is not judged. When a test fails, the sound is mended, never the limit; what cannot be mended is for the owner's ear. In full mixes only level and bands count, since the parts are late against the drums. Place 3 is left out on both sides: the reference still has a clap there and no kit may have one any more (3c4d285), so its absence is no change of the sound. A drum that only one version plays is a failure.

`chip` prints four worst blocks: with 4 drums (the control map asks for three at once), with all 12 and filter and phaser on every track, just after another sound was chosen, and in the heaviest set while kit and sounds change. For a closer look, give it five more
numbers: style, busy, drums, part, and the least time of the blocks that go into the profile.

## The eight volume effects of a loop

`curves.h` holds the eight curves PUMP, GATE, OFFBEAT, GALLOP, TREMOLO, SHORTEN, SWELL and DROPS, `shapes.h` their use for 21 slots: 0 to 15 are the loops, 16 to 20 the live side of bass, lead, stab, pad and drums.
The curves are the MC-420's (`src/dsp/volume_shapes.h` there) and must stay the same on both; `shapes_test.c` holds sums over its reference table. `curves.h` needs nothing but stdint, so the picture can draw from the same function: `snd_spot_of(tick, 0)` and `snd_curve(shape, amount, &spot, 0.0065f)`.

- One gain for each slot and block, never above 1. A voice or drum multiplies it into the end of the ramp its loudness runs along anyway, so it costs the sample loop nothing.
- An edge is rounded, 144 samples (3.3 ms) long and at most 0.06 beat, worked out from the exact place and played as straight pieces of one block. Its middle moves by less than 0.004 blocks
  wherever the blocks fall. The place is known beforehand, so an edge is over one block before its tick: a note on the beat begins with the full gain, and nothing is delayed.
- `snd_part_on_from`, `snd_part_off_from` and `snd_rig_hit_from` take SND_LIVE or SND_LOOPS + pad. The class (live or loop) still decides which voice a note takes and ends; the pad only chooses the gain. Held keys remember who holds them (`holds`), so a mono voice goes back to the key when a loop lets go.
- `snd_rig_shape(r, slot, shape, value)` sets a dial, 0 to 16383. `snd_rig_shape_step(r, slot, place, length, ticks)` is called once a block before the notes of that block, with the loop's own place at the block's end,
  its length, and the ticks of one block, all in the loop's own ticks (a loop at double speed gives twice as many). The live side gives the beat's place modulo 15360. A slot at rest is left out at once.
- `snd_rig_shape_hand(r, from, to, place)` gives a take the live effects as its own; `place` is the live place where the take began, so all eight, the pattern of DROPS too, fall where they were heard.
- DROPS follows a fixed order over one bar; its first, seventh and eleventh sixteenth always stay.
- On the chip 16 loops with one effect each cost 13 us a block together, with three each 29, 16 loops and all 5 live sounds with all eight 89. A loop without them costs nothing.
- `snd_curve` stays out of line on purpose: inlined, the compiler works out parts of all eight curves for every loop and doubles the time.

## Sounds and kits as values

Sounds (`sounds.h`) and kits (`kits.h`) are plain values in the flash of the image and cost no RAM. Choosing a sound copies one patch, 156 bytes, into its part; a kit is only pointed to.
A sound takes 172 bytes, a kit 974 with its name and number. On 2026-12-24 the image has 218,512 of 573,440 bytes in use, so 56 sounds and 12 kits (about 21 KB) need no packing.

- Every sound and kit has a fixed number that is never given again, also when the sound is gone. What a set stores must be this number, not the place in the table; `snd_sound_numbered` and `snd_kit_numbered` find it.
- A new field of `snd_patch_t` or `snd_drum_t` must mean "as before" at 0. Sounds are written with named fields, so older ones stay valid and no version number is needed.

## What a patch can do inside a note

All of these rest at 0. Prices are from the chip model on 2026-12-24, for one voice and block of 725.6 us.

| field | what it does | price |
|---|---|---|
| `press` | strength of the strike on filter, FM and bend; 1 = all of it | below 0.1 us |
| `strike` | FM follows the opening envelope and reaches zero | none |
| `puff` | noise follows the opening envelope | none |
| `bend`, `bend_time` | the note starts this many semitones away; seconds until the rest is a thousandth | none |
| `squelch`, `squelch_time` | resonance starts this much higher and falls back | 0.2 us |
| `vary` | every strike differs a little in cutoff, FM and level, only downward from the patch | none |
| `wander`, `wander_speed` | cutoff and FM drift inside the note without repeating, up to so many semitones down; turns a second | none |
| `grow` | seconds until the motion has its full depth | none |
| `band` | the filter as a band-pass | 1 to 2 us |
| `vowel`, `mouth`, `mouth_to`, `mouth_time`, `motion_mouth` | two resonant peaks before the filter, given as notes, turn from one pair to the other; the motion can move them too | 7.6 us at full rate, 4 to 6 at half |
| `beats` | one turn of the motion lasts this many beats and follows the tempo | none |
| `strum`, `uneven` | seconds between the notes of a chord and how uneven their levels are, through `snd_part_on_later(.., nth)`; the first note never waits | none |

`vary` and `wander` go down only because a brighter voice would lose the half rate: with drift in both directions the pad cost 235 us instead of 159. Neither touches pitch or phase, so a bass stays exact.

Reading alone never adds a voice: a drum, sound or kit lives where its `home` says (`families.h`: four families, four places for each kind), found by `snd_sound_at` and `snd_kit_at`; no caller may count on the order of a table.

## Drums and their jobs

A place in a kit has no fixed job. `role` of `snd_drum_t` says it: `KICK` ducks, feeds the rumble, gets half of a common send and never varies; `CLOSES` chokes every `CLOSED`; `THROWN` goes with a throw; `PLAIN` has none. Role 0 is for the six old kits, which keep the jobs of their places. `snd_drums_kit` works the jobs out into bit masks and shares the room for recorded noise among the drums that have noise, so a kit must be set through it and never by writing `drums.kit`.

| field | what it does |
|---|---|
| `follow` | a hard hit bends further, rings more and has more noise |
| `vary` | pitch, ring and noise differ a little from hit to hit, never on a kick |
| `other_decay`, `other_note` | every second hit has this share of the decay and lies this many semitones away: open and muted |
| `air_attack` | seconds until the noise has its full level |
| `bursts`, `burst_gap` | further strikes of the noise and the seconds between them; `vary` makes them uneven |
| `reverb`, `delay`, `name` | start values for the controls; the engine does not read them |
| `pulse` | mask of sixteenths for a repeat of its own, bit 0 the first of the bar, 0 none; the engine does not read it |

None of these costs measurable time: the values are worked out at the hit.

## Half the rate under load

`snd_rig_crowd` runs once before the tracks of a block, on one core, and adds up estimates in microseconds of what sounds: voices, effects that are on, drums. Above `ROOM` it asks the pad, then the stab, then the lead for half the rate, for 6,000 blocks (4 s) after the last need, so that a beat that comes and goes asks once. A track follows only when nothing of it is held: when it is silent, dies away or is struck anew. A first version changed at once and stayed 0.13 s; a held chord then changed its rate on every beat, 23 times in eight bars, with steps of up to 30 dB above 9 kHz. `rate_never_flutters` guards that.

A sound that lies more than `SND_BRIGHTEST` (9 semitones) above what half the rate carries (`excess`) keeps the full rate always and the next track is asked: ACID, SCREAM, GLASS, PING, SERPENT, GOA and KALIMBA in the case measured. Those that may go have less than -43 dB of the whole above 9 kHz and lose 6 to 25 dB of it, and up to 6 dB of what lies at 6 to 9 kHz, itself at -28 dB or less. An FM index whose upper sidebands would fold back is held down at half the rate. A caller that leaves `snd_rig_crowd` out gets what `snd_part_excess` decides alone; `null.c` does, and rests first, so that it compares the methods and not the load or the way a sound begins. The bench measures the orders apart, longest block in us:

| order | 4 drums | 12 drums, filter and phaser on all |
| --- | --- | --- |
| everything begins together | 364 | 439 |
| chords held at the full rate, then everything comes in | 401 | 491 |
| sounds brightened by three octaves, together | 465 | 577 |
| the same, chords held first | | 623 |

So the rule helps only chords struck under load; the last three rows need work that is saved always. A filter moved across the limit under a held chord still changes the rate, once each way: up to 1.6 dB below 6 kHz, up to 7.4 dB at 6 to 9 kHz where the sound has -20 to -41 dB of the whole, and up to 24 dB above 9 kHz, at -38 dB or less.

A sound chosen begins with its own values instead of gliding there from those of the last one (`anew`), since what still sounds keeps the old ones; the glide had cost up to 100 us in the first blocks.
`band` and `dirt` turned under a held note go 58 % of what is left each block, ramped inside the block: 95 % after 3 ms. A jump clicks, and nothing a hand turns is made to lag (owner: no latency, ever).

## A block that would not fit

`snd_rig_beside` tells the rig what the controls of this block took. If the count (at most 75 us too low, `net.py` guards it) then goes over `SND_CROWD_LONGEST` less that time, `snd_rig_crowd` takes these steps, each only while the one before is not enough:

1. tails at least 24 dB under the sum are let go in 7 blocks (this one begins 40 us early);
2. every part goes to half the rate at once, held notes too, and stays there for 4 s after the last need; stacks of more than three waves become thinner;
3. drums that are driven or coloured are made at half the rate (`dull`, 1 s after the last need). It joins without a jump: the odd samples are worked out and the even ones lie between them. A drum of noise whose filter lies above half the rate's top (`snd_drum_above`, "Hat in air") keeps the full rate, since nothing of it would be left;
4. louder tails are let go too (`lost`).

Never let go: a held note, bass, a kick, a drum before its last burst, and whatever was struck in the last 50 ms (step 4: 22 ms). Ordinary sets must not reach step 1; the bench ends red if one does.

The random sets (`chip random`, `net.py`) are the measure: 40 sets without moves beside 116 us, 20 with 96 moves and 12 drums on sixteenths at 140 beats beside 195 us, 20 with 12 drums every 29 ms.

The count of a drum is measured (random sets, 19,110 blocks of the profile, 2026-12-25): 9 us, the body 7, a body with an FM index 4 more. The body stood at 4 and the index at 0, so twelve bodies were counted 70 us too low.

A drum with noise costs 15 us more a block until its loop is made. A sounding drum's loop comes first, 32 samples a block when the block is full, 64 or 128 when not.

`red.py` plants the faults of `faults.tsv` one by one; each must turn its test red with a FAIL line, after every test was green without a fault. Whoever adds a check adds a row.

## Changing sound or kit while something sounds

`snd_part_sound` copies the part as it was into `past` when a voice still sounds, and marks those voices `old`: they keep patch, dials of the patch and envelope times, while pitch, bend, wheel, filter, shape, length and level go on following the hand. A third sound chosen before any note of the second leaves that copy alone. If notes of the second sound too, the copy becomes the second sound and what still rings of the first goes on in it. A drum that sounds keeps the row it was struck with (`snd_drum_of`); where its recorded noise has to make room, the two loudest go on with live noise and the noise of further ones ends. `snd_part_voice` chooses between part and copy outside of the voice, because choosing inside cost 1 us a voice.

## Dials of one loop

`snd_rig_own(r, pad, what, value)` turns FILTER, DELAY, REVERB, DECAY or DRIVE for the notes and hits of one loop only (`own.h`; FILTER and DECAY rest at 8192, the others at 0). While no dial of any loop is moved it costs nothing; then about 1 us a voice. FILTER upwards may cost the half rate. FILTER, DECAY and DRIVE belong to the voice: DRIVE pushes it into its own ladder and opens it by up to an octave. DELAY and REVERB are not kept apart by voice, since that would need another bus and another raise per track: the send of the track rises by the dials of the loops that sound in it, weighed by loudness. It is exact as long as one loop of a sound sounds at a time; where two overlap, the other one gets a share. Drums have each dial for themselves.

## Echo

`SND_SHARED_ECHO_FIXED` sets the time in ms whatever the tempo, 0 follows the tempo. `SND_SHARED_ECHO_THIN` moves the low cut inside the loop from 70 to 560 Hz, so every repeat is thinner than the last; tone does the same for the top and warble makes them unsteady. Neither costs time per sample. `SND_KIT_ECHO` holds the start values of a kit: place + 1, ms, thin; 0 leaves a value as it is.

## Broken values

A value that is no number must end somewhere. `snd_near` returns the target when the way to it is no number; each track is looked at before its effects, since drive and filter turn a broken value into an ordinary loud one; the mix is looked at before the limiter for the same reason. `snd_sound_number` reads bits and does not compare. With this, none of the 1,794 cases of `instrument/audit/static/repairs.c` leaves a track or the output silent (268 before). In 191 cases a value at rest stays broken without being heard, because the part that uses it is off and starts afresh.

## Phaser

One chain of four stages works on the middle of the track, and a fifth gives the right side notches of its own; its corner sweeps lower and a quarter turn apart, since at the same corner a low stab got the same notches on both sides. Tracks with one side stay so through drive and filter and only become two before the phaser.

## Fast memory and flash

Everything the audio interrupt can reach lies in fast memory, which has little room left. A function marked `SND_RARE` stays in flash; `tools/audio_ram.py` leaves it out together with what only it calls. This is allowed because flash is only written while the instrument rests. Its first call after a while waits for the flash, so only what happens at a change belongs there: a knob, a sound, a kit, a repair. What runs in every block or at a strike stays in fast memory.

The package is built for size, except this folder: `tools/size_fns.py` lets every function whose name begins with `snd_` be built for speed, else no loop is unrolled whatever `SND_FULL`, `SND_FOUR` or `SND_TWO` ask. A function of the sound keeps that beginning.
29 KB behind the pool hold the boot decoder's tables and are free afterwards: buffers with `ZEROED_AT_START` lie there (`.late`). The build prints what is left of both rooms.
Tried and slower or no better (2026-12-25): the longest ready job on the second core; raising the joined tracks as a job of its own beside the drums' closing, in three orders.

`snd_rig_put` is the last guard: a sample that is no number or lies beyond 1 leaves as 0, and the block is counted in `blocks_mended`. It looks at the bits, since how the chip compares something that is no number is not known.

## A count that was misread

The second core can read a word wrongly, 0x00200020 for 32. So no loop which stores takes its end from memory, the stack included:
- samples go through `SND_EACH`, `SND_PARTS`, `SND_EIGHTS`: the end is 16 or 32 in the code, the length only chooses between them. `i < part + 16` is not enough, the compiler keeps that sum on the stack.
- a span of unknown length passes `SND_UNTOLD` and has a second, fixed end in the same line.
- a small count that the compiler may keep on the stack is asked through `SND_SEEN`, else it turns `<` into `!=`.
- voices, waves and groups end at their array; a block is 16 or 32 long, any other length is refused.

`chip/loops.py` (part `loops` of the workflow) lists what is left, with the line in the source; it must be empty.

## Origin and licence

Written here. Our own sound code carries "GPL-3.0-only OR MIT" and can be used without the rest: `fast.h`, `sine.h`, `own.h`, `curves.h`, `shapes.h`, `patch.h` (what a sound consists of), `oscillators.h`, `drums.h`, `kits.h`, `sounds.h`, `passed.h`, `families.h`. None of them may include a file that is GPL-3.0-only.
Everything else is GPL-3.0-only. Two files contain a model taken from another project's source, both GPL-3.0-only:

| file | from | what was taken |
|---|---|---|
| `ladder.h` | FMini-1, `firmware/src/eng_fmini.c` and `tools/fmini_filter.py`, Guilherme Ruppert (github.com/ruppert/fmini-1), on Felucca by Leo Kuroshita; its calibration is the CA-72 project's (github.com/idlefoundry/ca-72, GPL-3.0-or-later) | the structure, the pole ratios 0.6864 and 0.7587, the loop gain 2.92, the bias, the mixer's headroom; rewritten in float, with ramps, phase reset and 5 ms control smoothing instead of 200 ms |
| `rumble.h` | DUB-1, `firmware/src/dsp/amb.c` (github.com/sbegueria/fm1-dub) | the noise band following the kick, its times and its duck |

`rumble.h` stands before `drums.h` where the rumble is wanted (`rig.h` does so). Without it the drums play and the rumble is silent; the other order does not compile.
`root.h` stays GPL-3.0-only: its start value and its two steps are the usual ones, but one of the firmwares we read (Dawcade, `eng_dc.c`) has the same line.
Compared on 2026-12-24 with every source we had read, 10,270 files: no run of five numbers and no stretch of 50 words in common beyond lists of names and everyday loops.

RhinoTiger (hacha, GPL-3.0-only) gave the idea of the psytrance bass: every phase restarts and the gate closes before the next note. No code of it is here.

## Tests

`sound.yml` builds every `*_test.c` with the address and undefined-behaviour sanitizers and runs it, prints host cycles from a plain -O2 build,
saves what was played as the artifact `waves`, and compiles `target.c` with the maker's compiler for sizes. Host cycles only rank the parts.
The job `mix` renders the four scores (`pieces.py`, through `instrument/listen/rig/play.c`) and the demos and measures loudness, bands, width, density, kick and
movement (`measure.py`), to compare them with recordings of other instruments. "Jolt" is the largest fourth difference: a step of height h gives 6h.
