# Test cases for the control map

Every row of the table in `/data/workspace/hyperagent/specs/smk37-quality-of-life.md`, section 12, as something a machine can play and check.
`check.py <this folder>` reads all cases and fails on a line it does not know, a row without a case, or a case for a row that is gone.
`rows.txt` is made from the table: control, then @hold, then :s or :m when the row counts for one side only.

## Reading a case

- A case starts at a fresh power-on, 2,000 ms after it (`cold`: at the power-on itself). `strict`: with true timing of the processor.
- `in`: S the SMK alone, K a KO on the jack, M an MC-420 linked, A both. S>M: the link comes during the case. The case runs once for each.
- Lines are played in order. Time passes only in `wait`, `beats`, `tap` (60 ms down unless a number follows), `listen`, `dial`, `turn`, `fader`.
- PAD1 to PAD16. L1 to L12 the lowest keys, U1 to U25 the others. KB FB are KNOB and FADER BANK, UNDO is <, OUT is >, REP is NOTE REPEAT.
- `given NAME` plays the block of that name from `given.case`. `repeat N` and `each A B` run to `end`; EACH is the one of the round.
- `turn K4 -20 over 200`: clicks and time. `dial K4 -30`: turns until that value is shown, fails after 10 s. Faders 0 to 1023.
- `listen NAME ms` records the sound for that long; the `during NAME` lines after it happen inside, one after another, or `at` a time.
- Comparisons are between recordings. `by 6`: at least 6 dB; `by -4`: at most 4 dB under. `from 600`: only the part after 600 ms.
- Pitches without a base are Hz, with one semitones; 30 cents either way. Onsets may be 10 ms off, a start after a key 15 ms after its contact.
- `clear` forgets the MIDI and link messages heard so far. `jack`, `usb` and `radio` lines speak of what was sent since.
- Channels are 1 to 16. `radio plays 10 36`: a note on. `radio turns 16 23`: a CC on channel 16. Numbers are the MC-420's (`docs/SMK37-LINK.md`).
- `mc loop 1 records`: the played MC-420 tells the keyboard so, with the link's own message and pad colour.

## What the firmware must show for it

One structure, `shown`, that the drawing code draws from and nothing else fills: the text lines, twelve names and twelve values of the knobs and
faders as drawn (tenths of the table's unit, or text), and the twelve names of the low keys. The runner finds it in `symbols.txt`, so a case checks
what is on the screen without reading pixels. The jack's bytes are read where they are handed to its UART, because the emulator has no wire there.

## State

2026-12-23: 126 cases, every row covered, none played yet: the controls are not in the firmware. The runner is not written.
