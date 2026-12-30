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

## Time on the first core and the state at power-on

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

- `instrument_begin` shows the first family's set but the engine is not given it: the four parts play the rig's start
  patches, not the shown sounds, with no sends, until something applies the set, and FX is lit because the zero sends
  differ from the sounds' own. This is a known fault, kept because the fix does not fit the time. Calling `instrument_everything` at the end of `instrument_begin` and
  `set_fresh` for each sound in `set_make` cures it (the cases about sounds, moments and stored sets then pass), and the
  fit check then measures 456 to 542 us against its 445 on the first core, and up to 474 us on the second (run 52434929428).
  Without the sends it is as high (run 52442303750), without the FILTER high-pass too (run 52442309050).
- The extra time is what the shown sounds cost to play, not the act of loading them, so loading earlier or in slices does
  not help (`instrument_refresh` already takes 12 jobs a turn). In the heaviest runs the lead and pad parts have a brightness
  `excess` above 0 with their own patches and are drawn at the full rate: lead 31 to 62 us, pad 147 to 324 us on average
  (part patches, `excess` and fit compared with and without the fix, runs 52561009395 and 52561068666).
- A recalled moment and a stored start set apply everything, so the keyboard reaches that load in use; `emu/src/bin/fit.rs`
  measures the lighter state of a fresh start. Freeing time, and measuring the applied state, come before the fix.
- With the set applied, the longest first-core block of `fit` goes from 278 to 249, 375 to 472, 413 to 520 and 530, and with 96
  moves from 433 to 563 us; the second core from 231, 330, 371, 374 and 342 to 211, 425, 466, 474 and 494 us (runs 52561009395
  and 52561068666, one start point each). No block was late or starved. The line needs 118 us off the first core; the two cores
  differ by 69 us there, so sharing the work evenly could give at most half of that and the work itself has to shrink.
- Over 8 start points the worst first-core block is 438.9 us on main (median 432.8, run 52652956517 gives the set applied:
  559.7, median 504.4; main alone run 52652933967).
- The worst block of one profiled take with the set (run 52655736785, `where.yml`, 504 us, block 2732): 135 us of controls before
  the jobs are released while the second core has only the effects (86 us) to do, then 333 and 322 us of jobs on the two
  cores, ending 12 us apart, then 31 us of mix. All of it cut in half is 453 us, so no sharing of work between the cores and no
  other order of the jobs brings that block under 445; only cheaper sound does. `-O3` does not link (2542 B over fast memory,
  run 52646804800).
- Tried with the set applied, first core least / median / most over 8 start points (`phase.yml`):

  | build | us | run |
  | --- | --- | --- |
  | main, set not applied | 426 / 433 / 439 | 52652933967 |
  | set applied | 497 / 504 / 560 | 52652956517 |
  | lead and pad at half rate (audible) | 473 / 484 / 490 | 52653021267 |
  | lead and pad stacks at most 3 wide (audible) | 485 / 511 / 519 | 52653052069 |
  | pad in 4 pieces instead of 3 | 494 / 568 / 576 | 52659734056 |
  | pad jobs before the lead job | 514 / 559 / 567 | 52659743406 |

  Neither audible cut alone is enough, and both changes to the jobs are worse than the order there is. The last two audible cuts
  together are not measured.
- The overload guard with the set applied (counters put into a trial build, `fit`'s cases, six start points, run 52675658636): in
  13 notes and 12 drums without moves no step of it fires, the first core takes 522 to 534 us and the second 469 to 482; with 96
  moves it halves and narrows parts and dulls drums in thousands of blocks, lets up to 3 quiet tails go (no loud one), and the
  first core takes up to 568 us, the second up to 502, 567 at a press that recalls; nothing is starved or late. Without the set
  the same moves case also fires it (23,287 blocks halved and narrowed, 6,812 dulled, no voice let go, run 52674620876), so the
  guard is not new with the set, the voices let go are. The owner's dispatcher allowed the set over 445 only if no block reached
  the guard, so the fix is not applied.
