# The SMK-37 instrument

Private firmware for the SMK-37 Elite, built on Melodee nightly `de21c59` (GPL-3.0-only; github.com/keremimo/melodee) with its module SDK `6c2c50c`
in `firmware/modules/sdk`. The imported tree is byte for byte upstream's except that the SDK is copied in and upstream's workflows are left out.
Nothing is published or opened upstream.

## Rules

- Commits are by lanmower alone. Upstream notices and comments stay; our own files have no comments, facts live here.
- Builds, whole suites, random runs, long loads and sanitizer builds run in GitHub Actions only. On the shared computer only the finished tool `smk37` runs
  (its `AGENTS.md` in smk37-emulator): play, link, single cases, shot, short listens, a few at a time. The maker's toolchain and SDK files are fetched inside
  the job and never committed or uploaded. Nobody flashes anything but the owner.
- A flash backup, the unit id or anything from one is never committed, uploaded or quoted.
- Flash: one function writes, one caller (STORE), besides pairing and a deliberate update. The driver refuses 0x0-0x3FFF, 0xC0000-0xC1FFF (pairing data
  only for a new pairing) and 0xFF000 up. No autosave, no counters, no last values. Every power-on is the same base state.
- The SMK records no sound; it sequences.
- USB MIDI IN that nobody reads (macOS asks only while a program has the port open) is dropped after 50 ms, SysEx kept, and the cable's note book
  counts it as gone, so All Notes Off follows when it is read again. Listening is not affected: a computer that only sends keeps playing the instrument.
- The control map is `/data/workspace/hyperagent/specs/smk37-quality-of-life.md`; nothing of upstream's layout is kept for its own sake.

## Layout

- `instrument/ci`: toolchain fetch and Elite build. `instrument/emu`: drives the package in fm1-emu `e8efd2a`; every file in `src/bin` is one
  scenario and gets the package, the picture folder and the build folder. The emulated flash chip must be given an id the firmware accepts
  (`CHIP`), otherwise nothing is saved and no update starts.
- `_resource_minimum` in `firmware/app.ld` is 29K because the boot decoder unpacks its tables (just under 28K) at `_resource_start`; lower it and a
  package can link and overwrite memory while it starts. `main.c` asserts the same number. Our sound takes nothing from that arena.
- The first core's time in the heaviest `fit` case is mostly serial: the control pass, then the jobs both cores share, then the mix. A saving in a job
  lowers the block by about half of it. Flash misses cost 1.25 us each and come and go with what the screen code evicts, so what a block calls through a
  pointer or reads from a table is named in `BY_POINTER` and `READ_EACH_BLOCK` in `tools/audio_ram.py` (not in the Wi-Fi build, which has no room).
  `where.yml` shows the worst blocks by function, miss and core, and compares a trial build with named commits taken back.
- Emulated audio repeats exactly for one package but not across two builds, not even when only screen code differs, so a render cannot show that a change
  left the sound alone.
- `instrument/controls`: the portable control layer, headers only, no dependency on the base; `*test.c` run in `controls.yml`.
  `link_in.h` is what a platform calls (a Link session, MIDI clock in), `followed.h` applies it; MC-420 first, then a session, then a clock.

## The screen's words

- At every moment the screen says in plain words what pressing or turning each control does now; no pictures that need decoding, no cut words, no codes.
  Layout: a 30 px head (coloured while something is held), then rows of 17 px. Knobs in two columns (1-4 left, 5-8 right), then faders in their own colour, then keys and buttons.
  A control that springs back when the button is let go is grey. `NOT USED` means the control does nothing now.
  A right column moves right when its left neighbour is long (`stage_pair`), so full words need not be cut.
- The reader is someone who has never used the keyboard: full words that say what happens, bottom line first. No small face, no counting codes such as 2X or 4X, no seconds as `2S`, no `K1`, no dash for a name. `reads_plainly` in `screen/words_test.c` holds these; add a new terse form there when one is found.
- The words are in `screen/words.h`, the layout in `screen/stage.h`. The shapes of the faces have no `! " $ ' ( ) * , ; ? @`, and a missing one is left out without a word, so no line leans on a comma.
- The sound page is the one page with 16 px rows and no names per pad: two columns headed `PADS 1-8` and `PADS 9-16`, since a number before each name does not leave the longest two sound names room on one line. An empty place says `EMPTY`.
- `screen/words_test.c` drives the instrument into every state, reads the words back, turns what they name and draws each picture.
  A new state, hold or mode gets a case there. `STAGE_CUT` is its hook for a text that does not fit.
- The `try` workflow with `glass` set to the number of a firmware or links run plays `screen/shots/screens.case` on that package and keeps what the emulated LCD shows (artifact `glass`).
  Every case there ends with a check that cannot hold, so the tool keeps the picture of the state.
- Rule for every screen in every mode: it says what the buttons do there, wherever possible. A button counts as said when
  its print makes the action plain or the screen says what it does now. Print never covers a hold, a double or repeated
  tap, a mode or a job that differs from the print. Nothing on the screen repeats the print or a light.
- The plain-from-print buttons, as tapped: OCTAVE -, OCTAVE +, ARP, NOTE REPEAT, SCALE, CHORD, SEQ PLAY, SEQ REC. The list is
  the `PRINT` table in `screen/words_test.c`, where `buttons_are_clear` and `every_tap_is_named` hold the rule.
- Held pages name a tap only where the print does not: ARP, NOTE REPEAT and SCALE name their double tap, CHORD none. The
  keys screen after `>` says that a tap stays and a hold visits.
- The `glass` artifact is the whole set: emulator pictures (captions in `screen/shots/captions.txt`) and `screen-build-*` pictures of the states the host tests draw (captions in `screen/shots/built.txt`), all listed in its `captions.txt`; add a caption with
  each new case.
- Screens that do not list the other buttons, because they are the answer to one press and leave by themselves: the value
  of a turned knob or fader, the notes after a tap on FX, KNOB BANK or GLOBE, FLAT, erasing, the store opening.
- The rest screen never changes by itself. Pages that turned every 6 s were rejected by the owner: waiting up to 12 s to learn
  what a button does is not clear. It shows the knobs, the faders and three lines by need (`stage_rest_needs` in
  `screen/stage.h`: a held OCTAVE, a kept state and how to leave it, where the keys play, the pads, BT, loops or sound, undo),
  then `HOLD A BUTTON: HELP`. What a button does is shown the moment it is held, on its own page, so the rest screen need
  not list every button. In the small face everything would fit, but the player cannot read it at the true size.
  No page shows loop blocks; the pad lights show the loops.

## Kept controls, four sounds on a pad, the build-up, best ranges

- Kept controls (`controls/macros.h`): a button, pad or drum key held, a control turned, KNOB BANK tapped: the control stands on the next free one of K5 to K8. A kept one is a key of the same kind as a move or an undo step (`key_of`),
  so it reads and writes through the same functions as the page it came from; `MACRO_FAR` marks one of the MC-420. Kept controls live in the running instrument and nowhere else: not in a set, not in STORE, gone at power-on, CLEAR ALL and loading.
  They hold only while nothing else is held; PARA's station and a tap on FADER BANK do not take K5 to K8 from them. FAMILY, BARS and REST BARS cannot be kept. FEEDBACK goes to 95 there, since nobody holds FX.
- With an MC-420 linked a tap on `<` belongs to its UNDO, except right after one of these gestures (`macro_last`): then it brings the knobs back here. Any other press, turn or struck key ends that.
- The gesture must stay one gesture. A second way in, a page for kept controls or a stored assignment was not asked for.
- Four sounds on a pad: each pad of a family and of KITS holds four different sounds or kits, each with its own name, look, best ranges, twelve controls under PARA and, for a kit, its own drum names, echo, rumble, pump and spring. Number = number of the pad's first + 100 * (place - 1), in the code `snd_version_of` 0 to 3; home is the first's. Pads, families and the store's places count first sounds only.
  The pad of the sound in hand goes to the next of its four; ENERGY (PATCH K2) leaves the sounds alone and leans on them: filter, resonance, motion, envelope and bite of all four, each only inside its measured best range (`LEANS`, `rig_energy`), and decay, colour, drive and level of every drum (`DRUM_LEANS`). In the middle nothing leans. The knobs keep their own values. ENERGY STEP (PATCH K3) puts ENERGY at its calm end, the middle or its wild end, SOFT, MEDIUM, HARD, on the next beat while a loop plays (`steps_land`); ENERGY takes it along. It is not stored: ENERGY is, and the step follows from it. The next sound brings its inside values, the panel's outside values stay. The next kit brings its own pump, rumble and sends where the hand has not turned them (`set_kit_beside`).
  In STORE the place is the high half of a byte that was 0 before (`tells[3]`), so older sets read as the first.
- The PATCH page names the four of the pad in hand, in the order they come, two in a row where they fit, the one that plays lit. Names are never cut or set in the small face: where two do not fit side by side the list takes another row, and the line on saved keys goes.
- BUILD (KNOB BANK K6) adds to ALL FILTER, NOISE, CLOUD and ROLL what is more than their own value (`built`, `built_roll`), so their knobs are untouched and the drop is one tap.
- `JOB_ROOM` is full: 127 jobs and NONE. A new control needs a place that is free already or a wider key.
- Best range: `SND_SWEET` holds for each of the 256 sounds twelve zones in sixteenths, measured by `listen/patch/sweet.py`; the screen draws the zone green on the bar of the turned knob. It changes nothing in what the knob does.
- What a hand does at its own pace is `SND_RARE` and runs from flash; fast memory has about 3.8 KB left because of it.

## Time on the first core and the state at power-on

- `fit` plays the first sounds. The same heaviest play with the second, third and fourth sounds of the pads runs in the job `fourths` of `firmware`, one machine a family, on the kept package: together they take longer than the build's own plays.
- One run of `fit` gives one draw, not the worst case. Which note starts, loop strikes and moves share a block depends on where
  the blocks fall against the input, and a change of screen wording alone moves that. The same package begun at 16 points of a
  block read 425.5 to 437.5 us (36e0b23) and 432.2 to 453.6 us (2bce223), so 2bce223 goes past 445 us at some of them (run
  52524077157, `.github/workflows/phase.yml`).
- Screen wording changes no fast-memory symbol (same sizes and addresses) and no fast-memory audio instruction, and the mean
  block costs the same (367.1 and 367.0 us); only flash addresses and which block takes what differ (runs 52541316785,
  52541325950, 52541335736, 52541345635). Heaviest blocks still miss the flash cache: 5 or 6 times on the main build, 11 to 20
  on Wi-Fi, where `loop_plays`, `instrument_sends` and the `smo_` calls stay in flash.
- The emulator has one flash cache of 32 KB, 4-way, 64-byte lines, for code and data. The vendor SDK has separate 32 KB
  instruction and data caches, 8-way, 32-byte data lines, and `hal/fm1_cache.h` leaves 4 KB of the data cache. Flash costs in
  the emulator are not those of the chip until a probe on a keyboard says so.

- The start applies the whole shown set: `instrument_begin` calls `instrument_everything` and `set_make` calls `set_fresh` for
  each sound. Without both, the four parts play the rig's start patches, not the shown sounds, with no sends, and FX is lit.
- That costs what the shown sounds cost to play: lead and pad are brighter than half the rate carries and are drawn at the full
  rate. So `fit` allows 600 us on the first core and 520 us on the second in the cases with 13 notes (with and without the 96
  moves), where it allowed 445. The normal set stays at 445 on both cores, and no case may have a starved or late block. The
  owner's dispatcher decided this: the right sounds at power-on over the margin, with the block itself 725 us and the sound core's
  overload guard planned around 616.
- Measured over six start points in a trial build with guard counters (run 52675658636): 13 notes and 12 drums 522 to 534 us on
  the first core and 469 to 482 on the second; with 96 moves up to 568 and 502, 567 in the block of a press that recalls. The
  Wi-Fi build, one start point: 529 and 481 (run 52674594752).
- Guard: in the normal set and in 13 notes without moves no step of it fires (the ordinary request for half the rate under load
  does, with and without the set). With 96 moves it halves parts in about 15,000 to 68,000 blocks, narrows them in about 11,000,
  dulls drums in about 6,500 and lets up to 3 quiet tails go, never a loud voice. Without the set the same case already halves
  and narrows 23,287 blocks and dulls 6,812, with no voice let go (run 52674620876). Up to 3 quiet tails there are accepted;
  any of these steps in normal play, a loud voice let go, a block of 616 us or a missed block is not.
- The 445 us line could not be kept by sharing work: in one profiled block (run 52655736785, `where.yml`, 504 us) there are 135 us
  of controls before the jobs are released while the second core has only the effects (86 us), 333 and 322 us of jobs ending
  12 us apart, and 31 us of mix; all of it cut in half is 453 us. `-O3` does not link (2542 B over fast memory, run 52646804800).
  Tried over 8 start points (`phase.yml`), first core least / median / most, set applied 497 / 504 / 560 (run 52652956517):
  lead and pad at half rate, audible, 473 / 484 / 490 (run 52653021267); their stacks at most 3 wide, audible, 485 / 511 / 519
  (run 52653052069); the pad in 4 jobs instead of 3, 494 / 568 / 576 (run 52659734056); the pad jobs before the lead job,
  514 / 559 / 567 (run 52659743406).
