# Test cases for the control map

Every row of `map.tsv` as something a machine can play and check. `map.tsv` is the only copy of the exact table: one row a line, eleven columns with tabs between (control, hold, side, job, range, curve, default, light, screen: the kind of picture, after: what stays, way: from rest); hold is `tap`, `twice` or the button held. The site and the cases read it; why a row is as it is stands in `/data/workspace/hyperagent/specs/smk37-quality-of-life.md`.
`check.py <this folder>` reads all cases and fails on a line it does not know, a row without a case, or a case for a row that is gone.
`rows.txt` holds the rows' names: control, then @hold, then :s or :m when the row counts for one side only. After a change of the table: `check.py . --rows` writes it; `check.py` fails while the two differ.

## Reading a case

- A case starts at a fresh power-on, 2,000 ms after it (`cold`: at the power-on itself). `strict`: with true timing of the processor.
- `in`: S the SMK alone, K a KO on the jack, M an MC-420 linked, A both. S>M: the link comes during the case. The case runs once for each.
- Lines are played in order. Time passes only in `wait`, `beats`, `tap` (60 ms down unless a number follows), `listen`, `dial`, `turn`, `fader`.
- PAD1 to PAD16. L1 to L12 the lowest keys, U1 to U25 the others. KB FB are KNOB and FADER BANK, UNDO is <, OUT is >, REP is NOTE REPEAT.
- A knob turned in the same instant as a button goes down still has its old job; from 5 ms on it has the new one. `wait 10` stands between.
- Between two presses of buttons stand at least 40 ms, or the keyboard sees one long press. After a `light` line stands a wait before the next press, or the press is judged with it.
- `given dry` takes the rumble off the kick, or its tail is counted as hits and keeps a muted beat from being silent; `given beat` does it first. What tests a style as it comes makes its own beat or calls the style afterwards.
- `given NAME` plays the block of that name from `given.case`. `repeat N` and `each A B` run to `end`; EACH is the one of the round.
- `turn K4 -20 over 200`: clicks and time. `dial K4 -30`: turns until that value is shown, fails after 10 s. Faders 0 to 1023.
  `dial` takes less than a bar at 120, so over running loops it only sets and nothing repeats.
- `listen NAME ms` records the sound for that long; the `during NAME` lines after it happen inside, one after another, or `at` a time.
- Comparisons are between recordings. `by 6`: at least 6 dB; `by -4`: at most 4 dB under. `from 600`: only the part after 600 ms.
- Pitches without a base are Hz, with one semitones; 30 cents either way. `at` counts within a bar of 2,000 ms from the kick; without a kick any place may be the first.
  `until 2000` in a recording of 4,000: the key sounds in one half of the round, wherever the recording began. Onsets may be 10 ms off, a start after a key 15 ms after its contact.
- `clear` forgets the MIDI and link messages heard so far. `jack`, `usb` and `radio` lines speak of what was sent since.
- Channels are 1 to 16. `radio plays 10 36`: a note on. `radio turns 16 23`: a CC on channel 16. `radio releases 16 47`: that note was let go. Numbers are the MC-420's (`docs/SMK37-LINK.md`).
- `jack starts 1`: how many starts and continues were sent; `jack starts with top`: one came within 15 ms of a kick in the recording `top`.
- Lights follow section 5 of the map: `faint` is up to a third of full, `on` more. `red-blink`: red and dark in turn; `red-green-blink`: the two in turn; a colour alone
  stays, however bright. All that is judged only when 700 ms pass before the next look.
- Every case also fails when a pad gets brighter than 48 of 255 in any colour.
- `screen noted` keeps the picture and leaves out each pixel that moves by itself in 500 ms (`over 2000 ms`: in a whole bar; the line itself takes that time). `screen changes` (`within 200 ms`, else 150): at least 12 other pixels differ. `screen as noted`: fewer. `knobs noted`, `knobs K2-K8 as noted`: the same for the dials.
- `watch PAD1 2000` looks at a pad that long: `lit` all the time, `steady` (lit and the same), `peaks 4 every 500`, or `dimmer` than the last time that pad was watched.
- Green of a playing pad never falls below 20 of 255, the quietest of its four steps; `peaks` and `lit` fail below that.
  With LIGHT turned down a playing pad goes to half, so `dimmer` asks for 9 only.
- `mc loop 1 closes in 700`: the MC-420 says finishing and how long, then plays; `jack starts at the top` is that moment, 15 ms either way.
- `mc loop 1 records`: the played MC-420 tells the keyboard so, with STATES and LOOP.

## What the firmware must show for it

One structure, `shown`, filled from what is drawn and nothing else, kept in RAM (`used`, so the linker leaves it in `symbols.txt`):

```c
struct { char line[6][32]; struct { char name[12], text[12]; int16_t tenths; } dial[12]; char choice[12][12], mode[4][12]; } shown;
```

The lines of text; K1 to K8 and F1 to F4 as drawn, value in tenths of the table's unit; the twelve names of the low keys; while GLOBE is held four modes of 12 letters: gate, loop lengths, IN 1, IN 2. 696 bytes. `screen has` reads the lines and the modes.

## Playing them

The tool `smk37` of AnEntrypoint/smk37-emulator plays them: `smk37 <run> run <parts of names> --cases instrument/cases`. Here only a few at a time. All of them in Actions: the
`cases` workflow, started by hand with the number of a firmware run, plays that run's package on at most four machines at once without building it. `ready.txt`, one name a line, lists the cases that
must pass (`smk37 run ready`). What a run saw is kept a week as `seen-0` and so on.

## The proof sheet

`sheet.py <folder of a run> <sum of the package> <proofs.json> <commit> <run>` turns what a run printed into one entry for each row of `map.tsv` and setup. The `cases` workflow does it after every playing of all cases, also a red one, as artifact `proofs`.
- `played`: every key, knob and fader of the row was worked by its own case of `turns.tsv`, with the row's button down, and none ended wrong.
- `proven`: played, every one of those cases was seen to turn red by a planted fault, and each control was noticed when it was held still, by sound, message, light or memory; a name or value on the screen does not count. Faults are the tool's (`--plant`) or those of the source: in `instrument/audit/mutation/planted.tsv` (check, fault, commit, run, result) a line counts with a run's number and `red`.
- `wrong`: a case of the row ended wrong. `unknown`: all else, with the reason. `not-known.tsv` names cases whose check cannot be trusted yet.
- `known-wrong.tsv`: a row and a fault confirmed in the source. The row is wrong until every control of it has its own right case.

## One case for every control

`turns.tsv` holds one line for each control of each row of `map.tsv` and side: its name on the screen, both ends and its value at rest, what is done before, how it is made to sound, the measure that belongs to it, the light, and what happens on release. `turns.py` makes the cases from it, all of one shape: listen at rest, hold, turn to one end, read, listen, turn to the other, read, listen, let go. What repeats gets a second case, `-again`: a turn over a running loop, two rounds that are the same.
- `check.py` fails when a control of `map.tsv` has no line, a line has no range or no measure of its effect, or its release is not what `map.tsv` says. So nothing new comes in untested.
- Numbers come from `map.tsv`, never from the firmware. `-`: nothing is asked, because the value belongs to the sound.
- `by hand`: the one shape does not fit, and the case named there does it.
- `check.py . --write` writes them as `each.case` for reading and playing; the file is not kept in git.

## Writing one

A case that only checks that nothing happens must first show that the machine is alive (a sound, a Start, a clock), or it passes on a dead one. `check.py` refuses a case that checks nothing, one whose checks all hold on a dead keyboard, a recording that was never made and a name in `ready.txt` without a case.
Names are those of `instrument/controls/map.h` and the words of `instrument/screen`; a notice has room for 15 letters.

## State

2026-12-24: every row covered. The package built from d5ba8b6 played all cases of that day; `ready.txt` holds what was right in all setups. It only grows, except where the user changes a rule: then the changed cases leave until a package has the new rule. Cases 11 to 17 (moves repeat over the loop, moments, volume effects, held things, nets, pictures, choosing sounds) wait for the firmware that has them. A case that starts in S and is linked later is played by its name without a setup.

- `wheel-and-mod` hears the mod wheel against the pad's own motion turned down (`differs from calm`, `level under calm by 1`, a second calm take as the control), not by `movement`. With the wheels at full range (d4ad64c) the pads' loudness movement still does not reach the 2 dB margin once asked for: INHALE 2.59 against 3.14 dB, with its MOTION down 2.64 against 3.15, WASH 2.32 against 1.39, SWEEP 0.96 against 0.70, SLOW BLOCK 1.32 against 1.46. INHALE moves 16 times a second, which loudness in 50 ms steps mostly averages away, and its own swell of about 3 dB hides the rest.
- `dial K n` with a number stops within 1 of it. For a knob with places dial the shown text, such as `dial K7 "+12"`.
- A pad tapped with no wait after PATCH can reach the keyboard as PATCH and the pad, which chooses a sound and records
  nothing; put `wait 40` between them. `pads-show-their-sounds-when-asked` and `two-loops-in-five-presses` passed or failed with the build until then
  (runs 52492515994 and 52493252891 read the screen at each step).
- SEQ K7 on a held loop is named `PITCH` in `map.tsv` since the screen calls it that (the SEQ page reads `7 PITCH`); the job
  is the loop's transpose.
- A `light` line followed directly by a press sees that press: give it a `wait` first
  (`a-quick-hand-gets-the-sound-not-the-loop`).
- While loops play the rest screen stands still on purpose (the pads show the loops), so
  `the-picture-at-rest-with-loops` asks for an unchanged screen that still says tempo and sound, and for the pad colours.
- `key U..` is a pitch counted from BASS. Another sound in hand may lie an octave away: name the heard `note`.
  A recording is weighed with a window that fades both ends, so a short note at its very start is not heard by
  `has`; press the keys a little after `listen` (`arp-goes-the-way-it-is-told`, hold short enough for one note).
- Calling an empty set place changes nothing and says NOTHING THERE (`bring_asks`), so the loops stay.
- On the STORE page one click of K1 or K8 is one step, counted like every knob with places (`clicks_of`).
- Power-on set and the full run: efa334b had 121 non-required FAIL lines, 61 names (run 52591668403); ae52eba had 246 lines,
  111 names (run 52712071486), 65 of the names new, none required. All 65 leaned on the start patches: each passes unchanged
  with a shown sound or kit picked first, and so do 22 of the 46 older names (probe runs on package run 52681922975). No
  firmware change. With them the full run has 41 FAIL lines, 24 names, none required (run 52753815285). The turn cases' picks are in `sounds.tsv` (case, `given` block), read by `turns.py`; hand-written cases
  carry the `given` line themselves.
- Still failing for another reason, not looked into: BT light (bt-tap), `PLAIN` on the inputs page, the pad colours on the
  sound page, a stored place after power off, the MC-420 side of where the keys go, a hanging note on the KO, PARA's light,
  K3 moving while SEQ is let go, the FX page's throws and sends, DECAY and SUSTAIN at the bottom under PARA, the start of a
  held loop, K1 on a drum under FADER BANK, K7 under KNOB BANK, K4 at PATCH and SCALE.
- The start applies the shown set, so what is heard at power-on is what the screen names (OFF BEAT, TALKER, REED GATE, INHALE):
  short, gated or unpitched sounds. Until then the engine's own start patches played, which are in no bank, and several cases
  leaned on them. A case that needs a note that stands, a pitch, or a drum tail now picks a shown sound for it by a
  `given` block; with those, the same checks pass (probe runs 52708224474 and 52708840089). Pressing the pad of the sound
  already in hand changes nothing.

## Group: BT, inputs, pad kinds, emptying, MC side, hanging note (30 December)

These were in the "not looked into" line above. Run on package run 52681922975 (`smk37 52681922975 run <name>`).

- `bt-tap-in-s-shows-alone`, `bt-tap-on-the-ko`: wrong case. Without an MC-420 BT only says ALONE and the light stays dark
  (`instrument_button`); blue is the MC-420's side. Both now ask dark and ALONE.
- `pads-show-the-kinds`: wrong case. The runner knows no `on` or `faint` for a pad, only colours, so neither line could ever
  pass. PAD1 is now watched at 19 or more, PAD2 asked `blue-faint` (17 or less).
- `empty-frees-a-place`: wrong case. The STORE page fills no dials, so `dial K1` never sees its words (they are in the
  screen's lines), and emptying needs OCTAVE + held 1 s, as the screen says and `store_test.c` holds.
- `a-hanging-note-is-let-go-on-the-ko`: firmware. UNDO + PLAY sent only CC 123 to the KO, which MIDI does not allow in
  place of note offs. The keys held on the KO now get theirs first (`instrument_test.c`). Whether a KO II obeys CC 123 is
  not known. Passes on run 52779022232 (b30823c; controls run 52779022186 green). The package offered on the site (ae52eba)
  lacks this.
- `where-the-keys-go-is-shown-on-the-mc-side`: still fails, a limit of the runner. The picture shows `KEYS NOW PLAY` and
  `MC-420` twice; `screen has` reads only the view's text lines and modes, and `stage.h` draws these words from
  `keys_to`, a number. No host test reads this page on the MC-420's side.
- `inputs-switch-between-effects-and-plain`: built, see the section on the inputs at the end.

## Held loop, PARA and SEQ K3 cases of runs 52681922975 and 52753815285

All reproduced with `smk37` on the ae52eba package before the change and played right on it after. None was a firmware fault; no check was loosened in what the
keyboard must do. Each was the case.

- `each-f2-at-para-s`, `each-f4-at-para-s`: DECAY or RELEASE at the bottom leaves the recording silent from 800 or 900 ms, as asked for, and a level comparison
  fails on a silent side unless the line ends in `or silent` (judge.rs), which F3 already had. The high side still has to stand that far above silence.
- `para-tap-lights-when-the-sound-leaves-its-base`: it turned K4 with no station on, which is the sound's FILTER, not its inside; PARA is faint only for the
  inside (`INSIDE` in `values.h`). K4 is now turned after the first tap, inside the station.
- `each-k3-at-seq-s-again`, `each-k3-at-seq-mc-again`: SPEED has five places, so `turn K3 60` stands at 4x after a few clicks and the move is one value all round
  the loop (read: 4 every 250 ms). Turned down to 1/4 and back up it replays both (read: 4, 0.25, 4). `AWAY` in `turns.py` turns it that way.
- `start-of-a-held-loop`, four faults of the case. KNOB BANK alone with a pad held is the whole mix's page (K8 says GATE PUMP); START set flat is FADER BANK
  held, the pad touched, KNOB BANK held. The stab of power-on is gated and strikes twice a note, so one that stands is picked. Stab and kick were recorded at
  no fixed place to each other; both are now taken on `at beat`. A drum struck at the very end of a take is cut with it, so `given beat` taken that way has three
  kicks, which the stab hid; the case strikes its first kick at the start of the take. Without the turn, or turned by 4, `moved` fails as it should.
- `check.py` now reads a length after `at beat tap`, which the tool always took.

## Turn cases at FX, KNOB BANK, drum reverb and FILTER of runs 52681922975 and 52753815285

Each reproduced with `smk37` on the ae52eba package and measured with checks that cannot hold, which print both values.

One firmware fault. FX K4 TONE rested at -28, not the -30 of the map, in picture and sound: a two-way value has a dead zone of 246 steps on each side
(`scr_from_middle`, `snd_two_sided`) and the start value 5734 did not count it. It is 5562 now (`controls/map.h`).

The rest were cases:
- `each-k4-at-fx-s`, second check: with the shown lead -100 to +100 moved the tail's brightness by 0.75 octaves. It is played on the stab with REVERB 100 (over 1).
- `each-k1-at-fx-s`, `each-k2-at-fx-s`: the shown lead's tail at REVERB 60 and DELAY 80 lay under the -66 dB floor where the check looks, so the sends are
  100 and the quiet side is `or silent`. `each-l1-at-fx-s`, `each-l3-at-fx-s`, `each-l12-at-fx-s`: the quiet side is silence itself, which a level comparison
  takes only with `or silent`; each now also asks that the loud side `sound` there.
- `each-l11-at-fx-s`: the lead's notes run into each other at 31.25 ms; on the bass of power-on the level rises every 30 to 35 ms. `after a click` waits
  200 ms before it listens: from the instant of the press the first rises are 15 ms apart at some phases (also seen at 60 and 130 ms), and the check reads
  only the first three.
- `each-k7-at-knob-bank-s`: SHIMMER adds the octave and hardly moves the whole level (+0.3 dB); above 800 Hz from 900 ms it is 17 dB louder. That is asked.
- `each-k1-at-fader-bank-drum-key-s-s`: the start kit's L3 with REVERB 100 is -65 dB after 500 ms; the psydub kit's is -53 dB.
- `each-k4-at-patch-s-s`, `each-k4-at-scale-s-s`: the bass of power-on is a lone low tone (6.27 octaves, 6.01 at -100), so no lowpass can darken it by an
  octave. They play the pad of power-on, where -100 darkens by 4.5 octaves.

## GLOBE G# and A#: the inputs on the SMK alone

- The keyboard can take the sound: its USB device is UAC1 duplex, one stereo stream from the computer (`usb_audio_desc.h`,
  `smk.c` mixes it). There is no analog input. So INPUT 1 and INPUT 2 alone are the left and the right channel of that
  stream (our reading of the spec's "sound coming in by USB: through the effects, or plain"); with an MC-420 linked the
  two keys and the words stay its own two inputs.
- The case failed for a firmware defect (no switch alone, the screen always `PLAIN`) and was wrong too: it took `PLAIN`,
  the resting word, for the switched state. It now asks `PLAIN` and no `FX` at rest, each key alone, both, that the
  switch stays after GLOBE is let go, and back.
- A side taken goes into the rig's sum before pump, low cut, sweep, gate, tape stop, the master filter and the limiter,
  one block (0.73 ms) later than plain, turned by OUTPUT (0 dB is the plain level). No reverb or delay send: throws are
  for the sound in hand and the accents. The limiter acts above -12 dBFS, so a loud computer is held down only when taken.
  A DAW that both records and monitors the keyboard hears a loop on a taken side. K1 stays the MC-420's input level.
- Proven by host tests (`link_test.c`, `rig_test.c`) and the case (screen only: the runner feeds no USB audio). Not proven:
  that a keyboard plays the computer's sound at all with our firmware, how the two paths sound, and the block time with a
  side taken (by instruction count about 2 us more in 725; nothing changes while both are plain).
- On package run 52817703409 (cb5920a) the case passes on S and K (cases run 52823812502; controls run 52817703534
  green). `fit` with both plain: at most 555.7 us on the first core with 96 moves, 527.5 and 479.1 with 13 notes and 12
  drums, no block missed. `sound.yml` job `target (random-0)` fails as it did before this change (run 52467249084).
- Memory is full: `.bss` and the pool took no 256 B more, so the buffer lies in `.late`, where the boot tables were.
  The package offered on the site (ae52eba) lacks the switch.
- Checked: the fifteen FX, FILTER and drum cases above play right in S and K on firmware run 52783458906 (9f269b7, probe run 52794023572); the site package
  (ae52eba) has the old TONE start and differs from main.

## The two required failures of run 52825414151

- `mc-pads-show-level-too`: a check that turns on the start phase. A larger image unpacks longer, so everything that runs free starts elsewhere
  against the presses. With the delay before `mc beats` varied, run 52895587482 passed at 11 of 12 phases (7 to 211 ms) and at 1 ms and 0 read peaks 450, 550, 500
  apart; ae52eba passed all 12. The beat now starts 7 ms later; the check is the same. That one flash can read 50 ms off at some phase is not explained. Pacing
  the pad colours at 8 ms instead of 50 did not change it and was taken back.
- The `differs` checks of the CHORD, SCALE and PATCH turn cases fail the same way on ae52eba at other start delays (0.8 to 1.5 dB where 1.5 is asked): phase, not firmware.
- `arp-rolls-the-bass`: the case. Under the beat's kick the rolled bass notes run together and the onset finder separates them only at some press phases, on
  the older build too (run 52779022232 failed at 230, 270 and 450 ms). Twelve basses of the other families failed alike at 80 and 200 ms. The key now goes down
  100 ms after ARP (passed on both builds with every bass tried); the check is the same.

## Cases that turned on the start phase (runs 52681922975 and 52817703409)

Tried with 'wait N' before the first 'given', N = 0 1 7 19 37 71 133 211, on both runs. No check or threshold was changed.

- `differs` in the SCALE turn cases (L3 L5 L6 L10 L11): one note of a minor scale moves the colour by about 1.5 dB with the bass sound. They now play deep-standing.
- `differs` in the CHORD turn cases (L1, L8): the rest chord was the neighbour of the chord asked for. It is now the chord of L11, which shares less with it.
- `differs` in the K3 TIME cases of PATCH and SCALE: 0.5 to 1.3 dB with roots-standing. psydub-first-row has the delay clearly in the colour.
- `moment-under-scale-comes-back`: the note was compared while its filter still moved. It plays start-pad and is heard 2,000 ms after the key.
- `fx-tap-cleans-the-sends-on-the-ko`: only the beat sounded, with its quarter of reverb, and the tail of the wet passage still rang in the clean one.
  The kick now has its own REVERB full up with a bright TONE, and 3,000 ms pass after FX.
- `a-take-under-gate-sounds-as-played`: `length` counts from the loudest 20 ms to the last audible one, and four equal strikes have no fixed loudest one.
  With the kick and GATE 0 the colour differs at every delay and the length holds at most, not all: run 52681922975 fails at 19 ms (1550 against 540 ms).
  No sound or set-up tried makes the first strike the loudest at every phase. Still open.
- `pad-is-as-bright-as-its-loop-is-loud`: one flash of four reads about 50 ms off at some phases where 10 are allowed. A loud kick of roots-kit
  makes it rare: it still fails at 7 ms on both runs. The cause is not known. Still open.

## Kept controls, the four sounds of a pad and BUILD (1 January)

- `25-kept-on-hand.case` holds the gestures of kept controls, the next sound of a pad by pressing it again, and BUILD with the drop. New rows of `map.tsv`: KNOB BANK with a held button and a turned control, `K5-K8` `kept`, KNOB BANK with `<`. K6 of KNOB BANK is BUILD and K2 of PATCH is ENERGY and K3 is ENERGY STEP on the SMK's side; before, both were the resting knob for the moment.
- A case that taps the pad of the sound already in hand now gets the next sound of that pad, where it did nothing before. Pick another pad first, or start from PAD2.
