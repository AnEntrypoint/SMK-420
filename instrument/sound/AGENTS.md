# Sound modules

Portable C headers, float32 at 44,100 Hz, 1 to 32 frames a call. No allocation, no libm. The caller gives all memory, except the tables that the start
fills and nothing changes afterwards: the sine (8,194 B), pitches and filter poles by semitone (1,508 B, all `sine.h`), the levels of the tape's 256 codes (`delay.h`, 1,024 B).
Values are 0..16383 with the middle at 8192, as in `instrument/controls`. Nothing records sound.

- `fast.h` maths, `sine.h` the sine from its table. `voice.h` the pitched voice and a part with its notes. `sounds.h` 24 start sounds (4 kinds x 6 styles). `drums.h` twelve drums and
  the rumble, `kits.h` six kits (the sixth, PSYDUB, is index 5). `delay.h`, `reverb.h`, `filter.h` (one knob, and the sends), `drive.h` (and the limiter), `duck.h`,
  `colour.h` (phaser back, flanger forward, crush), `punch.h` (gate, pump, the octave voice of SHIMMER, the rate tables).
- `rig.h` joins them: `snd_rig_track` for tracks 0..4, on either core, then `snd_rig_mix` once all five are done. Tracks write nothing in common.
  Faster on two cores: `snd_rig_effects` (sends, delay, reverb) as a sixth job beside the tracks, then `snd_rig_mix_apart`. It works on the tracks of the block before
  (`page`, two of them in turn), so repeats and room come 0.73 ms later; the dry sound does not. Any core may take any job: PAD, drums, STAB, effects, BASS, LEAD is a good order.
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
- A part whose filter is dark (`snd_part_dark`: cutoff, contour, resonance, pitch, sidebands) is made at 22,050 Hz and stays there through crush, drive, filter, colour,
  level and sends (16 steps, `thin` 2). The mix adds the low tracks, the delay and the reverb at that rate and raises the sum once (`snd_part_raise`); full-rate tracks
  wait 7 frames for it. `snd_rig_turn` hands the last 7 frames over when a track changes its rate. `snd_rig_heard` gives one track as 32 frames for a test.
  The limit is `SND_DARK_BELOW` a kind; a sound that loses or gains more than the null test allows has its own in `.full` (MELODICA, KALIMBA, ECHO REED).
  Only blocks of 32 frames are taken by the rig.
- A noisy drum plays a loop of 8-bit noise that is worked out ahead (`snd_drums_ahead`, 43 KB in the rig). The noise is a maximum-length sequence, whose spectrum is exactly
  flat, so a short loop is not coloured by chance. Metals of the open hat and ride fit the loop; the closed hat has its metal as an exact shot of 4,096 frames that starts like a hit, and its noise as a loop beside it that starts anywhere, so no two hits are the same.
  Until a new loop is ready, at most two drums make their noise live (none while more than six sound); the others play the loop that is there, with the new envelope,
  level and body. More than six sounding drums let the work on loops go on only in every fourth block.
- The curve of a resting drive is drawn into a table of 513 places, 32 a block, and read with interpolation.
- The ladder's coefficients step every 8 frames, amplitude ramps every frame. Its states are kept shifted by the bias, which saves two additions a stage.
  Stages 2 to 4 use a shorter curve, since what reaches them is already bounded.
- A drum's settings are worked out only when one of them moves (`snd_drum_plan`). Its envelopes run in straight pieces of 8 frames, 16 or 32 once the hit is over.
  Drums with the same sends are added up first and sent once (`SND_DRUM_GROUPS`, `SND_DRUM_SENDS`); that is why the places of the drums in a kit have only five values.
- A moving drive has a loop of its own for every case; every drive measures its loudness on every second frame.
- The FM sines read the table without interpolation: 4,096 places, error -67 dB.
- Voices and drums add into a middle and a side. A track whose side is silent goes through drive and filter once.
- Reverb and delay run at half the rate, one line after the other for the whole block.
- What is silent is skipped: a drum that has died away, the reverb and the tape after their contents are gone, a send at zero.
- Never assign a whole large struct on the stack (`*r = (snd_rig_t){0}`): the start runs on a small stack. Clear in place. The rig has room for about 500 bytes more before the firmware no longer links (2026-12-23).

A change for speed is compared with the reference, commit a878ae6: `null.c` plays every sound, every drum and full mixes with both versions, `null.py`
prints what is left of the difference, after allowing for the 7 frames, and fails when a sound is not a number, keeps more than -15 dB, or moves by 0.3 dB in level or 1 dB in
a band (2 dB in bands 40 dB and more below the loudest). A drum with noise or a click differs from hit to hit, so it is judged by the mean of 64 hits after its loop is ready:
0.3 dB in level, 1 dB in every band within 20 dB of the strongest. No two neighbouring hits may be more alike than 0.95 (correlation), unless they are in the reference too; commit c39f9f1 fails this for every closed hat. The live noise before that is not judged. When a test fails, the sound is mended, never the limit; what cannot be mended is for the owner's ear. In full mixes only level and bands count, since the parts are late against the drums.

`chip` prints four worst blocks: with 4 drums (the control map asks for three at once), with all 12 and filter and phaser on every track, just after another sound was chosen, and in the heaviest set while kit and sounds change. For a closer look, give it five more
numbers: style, busy, drums, part, and the least time of the blocks that go into the profile.

## Origin and licence

All files are GPL-3.0-only and written here. Two contain a model taken from another project's source, both GPL-3.0-only:

| part | from | what was taken |
|---|---|---|
| ladder in `voice.h` | FMini-1, `firmware/src/eng_fmini.c` and `tools/fmini_filter.py`, Guilherme Ruppert (github.com/ruppert/fmini-1), on Felucca by Leo Kuroshita; its calibration is the CA-72 project's (github.com/idlefoundry/ca-72, GPL-3.0-or-later) | the structure, the pole ratios 0.6864 and 0.7587, the loop gain 2.92, the bias, the mixer's headroom; rewritten in float, with ramps, phase reset and 5 ms control smoothing instead of 200 ms |
| rumble in `drums.h` | DUB-1, `firmware/src/dsp/amb.c` (github.com/sbegueria/fm1-dub) | the noise band following the kick, its times and its duck |

RhinoTiger (hacha, GPL-3.0-only) gave the idea of the psytrance bass: every phase restarts and the gate closes before the next note. No code of it is here.

## Tests

`sound.yml` builds every `*_test.c` with the address and undefined-behaviour sanitizers and runs it, prints host cycles from a plain -O2 build,
saves what was played as the artifact `waves`, and compiles `target.c` with the maker's compiler for sizes. Host cycles only rank the parts.
The job `mix` renders the four scores (`pieces.py`, through `instrument/listen/rig/play.c`) and the demos and measures loudness, bands, width, density, kick and
movement (`measure.py`), to compare them with recordings of other instruments. "Jolt" is the largest fourth difference: a step of height h gives 6h.
