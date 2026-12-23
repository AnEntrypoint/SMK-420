# Sound modules

Portable C headers, float32 at 44,100 Hz, 1 to 32 frames a call. No allocation, no libm, no changing statics; the caller gives all memory.
Values are 0..16383 with the middle at 8192, as in `instrument/controls`. Nothing records sound.

- `fast.h` maths. `voice.h` the pitched voice and a part with its notes. `sounds.h` 24 start sounds (4 kinds x 6 styles). `drums.h` twelve drums and
  the rumble, `kits.h` five kits. `delay.h`, `reverb.h`, `filter.h` (one knob, and the sends), `drive.h` (and the limiter), `duck.h`,
  `colour.h` (phaser back, flanger forward, crush), `punch.h` (gate, pump, the octave voice of SHIMMER, the rate tables).
- `rig.h` joins them: `snd_rig_track` for tracks 0..4, on either core, then `snd_rig_mix` once all five are done. Tracks write nothing in common.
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

## Origin and licence

All files are GPL-3.0-only and written here. Two contain a model taken from another project's source, both GPL-3.0-only:

| part | from | what was taken |
|---|---|---|
| ladder in `voice.h` | FMini-1, `firmware/src/eng_fmini.c` and `tools/fmini_filter.py`, Guilherme Ruppert (github.com/ruppert/fmini-1), on Felucca by Leo Kuroshita; its calibration is the CA-72 project's (github.com/idlefoundry/ca-72, GPL-3.0-or-later) | the structure, the pole ratios 0.6864 and 0.7587, the loop gain 2.92, the bias, the mixer's headroom; rewritten in float, with ramps, phase reset and 5 ms control smoothing instead of 200 ms |
| rumble in `drums.h` | DUB-1, `firmware/src/dsp/amb.c` (github.com/sbegueria/fm1-dub) | the noise band following the kick, its times and its duck |

RhinoTiger (hacha, GPL-3.0-only) gave the idea of the psytrance bass: every phase restarts and the gate closes before the next note. No code of it is here.

## Tests

`sound.yml` builds every `*_test.c` with the address and undefined-behaviour sanitizers and runs it, prints host cycles from a plain -O2 build,
saves what was played as the artifact `waves`, and compiles `target.c` with the maker's compiler for sizes. Host cycles only rank the parts; the
chip's own times come from the firmware workflow. "Jolt" is the largest fourth difference: a step of height h gives 6h.
