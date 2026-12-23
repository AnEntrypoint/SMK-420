# Test cases for the control map

Every row of the table in `/data/workspace/hyperagent/specs/smk37-quality-of-life.md`, section 11, as something a machine can play and check.
`check.py <this folder>` reads all cases and fails on a line it does not know, a row without a case, or a case for a row that is gone.
`rows.txt` is made from the table: control, then @hold, then :s or :m when the row counts for one side only.

## Reading a case

- A case starts at a fresh power-on, 2,000 ms after it (`cold`: at the power-on itself). `strict`: with true timing of the processor.
- `in`: S the SMK alone, K a KO on the jack, M an MC-420 linked, A both. S>M: the link comes during the case. The case runs once for each.
- Lines are played in order. Time passes only in `wait`, `beats`, `tap` (60 ms down unless a number follows), `listen`, `dial`, `turn`, `fader`.
- PAD1 to PAD16. L1 to L12 the lowest keys, U1 to U25 the others. KB FB are KNOB and FADER BANK, UNDO is <, OUT is >, REP is NOTE REPEAT.
- `given NAME` plays the block of that name from `given.case`. `repeat N` and `each A B` run to `end`; EACH is the one of the round.
- `turn K4 -20 over 200`: clicks and time. `dial K4 -30`: turns until that value is shown, fails after 10 s. Faders 0 to 1023.
  `dial` takes less than a bar at 120, so over running loops it only sets and nothing repeats.
- `listen NAME ms` records the sound for that long; the `during NAME` lines after it happen inside, one after another, or `at` a time.
- Comparisons are between recordings. `by 6`: at least 6 dB; `by -4`: at most 4 dB under. `from 600`: only the part after 600 ms.
- Pitches without a base are Hz, with one semitones; 30 cents either way. `at` counts within a bar of 2,000 ms from the kick; without a kick any place may be the first.
  `until 2000` in a recording of 4,000: the key sounds in one half of the round, wherever the recording began. Onsets may be 10 ms off, a start after a key 15 ms after its contact.
- `clear` forgets the MIDI and link messages heard so far. `jack`, `usb` and `radio` lines speak of what was sent since.
- Channels are 1 to 16. `radio plays 10 36`: a note on. `radio turns 16 23`: a CC on channel 16. Numbers are the MC-420's (`docs/SMK37-LINK.md`).
- `jack starts 1`: how many starts and continues were sent; `jack starts with top`: one came within 15 ms of a kick in the recording `top`.
- Lights follow section 5 of the map: `faint` is up to a third of full, `on` more. `red-blink`: red and dark in turn; `red-green-blink`: the two in turn; a colour alone
  stays, however bright. All that is judged only when 700 ms pass before the next look.
- Every case also fails when a pad gets brighter than 48 of 255 in any colour.
- `watch PAD1 2000` looks at a pad that long: `lit` all the time, `steady` (lit and the same), `peaks 4 every 500`, or `dimmer` than the last time that pad was watched.
- Green of a playing pad never falls below 20 of 255, the quietest of its four steps; `peaks`, `lit` and `dimmer` fail below that.
- `mc loop 1 closes in 700`: the MC-420 says finishing and how long, then plays; `jack starts at the top` is that moment, 15 ms either way.
- `mc loop 1 records`: the played MC-420 tells the keyboard so, with STATES and LOOP.

## What the firmware must show for it

One structure, `shown`, filled from what is drawn and nothing else, kept in RAM (`used`, so the linker leaves it in `symbols.txt`):

```c
struct { char line[6][32]; struct { char name[12], text[12]; int16_t tenths; } dial[12]; char choice[12][12]; } shown;
```

The lines of text; K1 to K8 and F1 to F4 as drawn, value in tenths of the table's unit; the twelve names of the low keys; while GLOBE is held four modes of 12 letters: gate, loop lengths, IN 1, IN 2. 696 bytes. `screen has` reads the lines and the modes.
The jack is read from the ring `smo` of `firmware/src/smk_midi_out.h` (ring, w, r, wait, lost), because the emulator has no wire there: the
runner takes the bytes and moves r itself, so the last step, UART to jack, is not tested.

## Playing them

`instrument/emu/src/bin/cases.rs` plays every case in every setup and says what was right. The `cases` workflow, started by hand with
the number of a firmware run, plays that run's package on four machines without building it: `cases` = `all` or parts of names; `dry` = 1 plays a firmware
without `shown`, to test the runner. In a firmware run only the cases of `ready.txt` are played.
Without `shown` in the firmware it only says that it waits. `ready.txt`, one name a line, lists the cases that must pass; only those can fail the run.
`hear.rs` judges the recordings and has its own tests. `partner.rs` is the MC-420 a case plays with: every `mc` line is a call on its trait
`Partner`. `StandIn` answers HELLO over USB and tells states, loops, time and, when asked, the beat. A real MC-420 behind the same trait checks
such a line instead of telling it.

## Writing one

A case that only checks that nothing happens must first show that the machine is alive (a sound, a Start, a clock), or it passes on a dead one.
Names are those of `instrument/controls/map.h` and the words of `instrument/screen`; a notice has room for 15 letters.

## State

2026-12-23: every row covered. The runner has played 25 runs of 14 cases on a package without our controls (Actions run 51322388110): nothing
crashed, about 6 s a run on four machines, and nearly all fail, as they must. None has been played on our own controls.
