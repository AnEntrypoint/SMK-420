# What can go wrong, what catches it, and the proof that it does

Independent audit of our firmware for the SMK-37 Elite. State of 2026-12-23, source a94b515. **Not signed: no build may be offered for flashing.**

A check counts only when it was seen to go red for the fault it is meant for. "Red proof: none" means that nobody has shown that yet.
Read = found by reading the source; run = reproduced by a machine.

## Faults found

| no | fault | shortest way to see it | how sure | state |
|---|---|---|---|---|
| A1 | The factory calibration is read enciphered, then silently replaced by default curves. `smk.c` reads 0xC1000 through the cache (`smk_trim_load(fm1_xip_ptr(...))`) but never calls `fl_plain_window_init`; upstream does, in `project.c`. On a normal start the boot stub does not open the window either. The emulator opened it itself (`Soc::sfc_boot`) and hid this | start with 0x40300 = 1, then read `smk_trim_ok` | read, and the closed window was measured: 0x40300 is 1 at the application's entry on a real FM-1, under the stock loader 015 and m-bootloader 2.3 (pi32v2-isa, `hw/fm1-2026-11-14-bootprobe`, as reported by the emulator's owner). Not measured on an SMK-37, nor with m-bootloader 3.1 | fixed in 330c326 by reading: the window is opened first and the screen says NOT CALIBRATED; waits for the emulator that starts closed |
| A2 | Six bytes over USB MIDI, F0 22 24 35 7F F7, stop the sound and start an update session with no press on the keyboard. It ends in a restart whatever happens, so all loops are lost | send them while a loop plays | read | fixed in 330c326 by reading: GLOBE must be held; not yet run; see A8 |
| A3 | With a package behind it, the same message erases and writes 0xBB000-0xBFFFF. The rule says nothing that arrives by MIDI can cause a write | answer the read requests with a valid package | read | fixed in 330c326 by reading: the staging starts only after the same press; not yet run |
| A4 | F0 22 24 35 7D F7 over USB MIDI drops the keyboard into the maker's USB start mode, also in the middle of a set | send it while a loop plays | read | fixed in 330c326 by reading: the same press; not yet run; see A8 |
| A5 | Two failed starts in a row, each within 30 s of the start, end in USB start mode without a word on the screen: the keyboard looks dead until it is switched off | two faults within 30 s | read | fixed in 330c326 by reading: two failed starts are named on the screen; a fault before the screen works still ends without words after the third; not yet run |
| A6 | A flash chip still busy after the driver's limit (500 ms erase, 10 ms page) is handed back to the cache: `fl_exit` runs while the chip works, and the next instruction fetched from flash is garbage | an erase of 600 ms in the emulator | read | fixed in 330c326 by reading: the driver stays in RAM until the chip is ready, the watchdog ends a dead one; waits for the slow erase |
| A7 | A refused V016 update shows its reason with `fm1_delay_ms(8000)`, which does not feed the watchdog, armed for about 8 s (0x0D). The keyboard probably restarts there and loses all loops, though since 330c326 it is meant to go on playing | refuse V016 with another boot loader while a loop plays, and look for a restart | read | open |
| A8 | The press that confirms an update or download mode is GLOBE held for 1 s, which is also how tempo and half speed are played. A stray message in a set followed by that gesture stops the set. While it asks, the question also covers the screen and `padled_flush` does not run: up to 15 s, again 5 s later if the message repeats | send F0 22 24 35 7D F7 while a loop plays, then hold GLOBE for 1 s | read | open |
| A9 | Any path that installs a V016 image without the calibration in it can erase the factory calibration. It happened on the owner's keyboard: after V016 was installed by a way other than the restore kit, 0xC1000-0xC122B was blank, and it was put back from a backup. Our own USB updater is such a path: it accepts V016 when the boot loaders match. A keyboard without a backup would lose its calibration for good | in the emulator, with a valid calibration: ours to V016 by the updater, then V016's first start; compare the sector after each | seen on the real keyboard (comparison of backups by the coordinator); 0xC0000 and 0xFF000 were blank too, 0xC2000 held 134 bytes, and the first 0x4000 had not changed, so it was no erase of the whole chip. That fits V016's own first start, which is known to erase 0xC0000-0xC2FFF, better than its loader; not proven | open; until shown harmless our updater should refuse V016, and only a restore that carries the calibration is offered |

## Ways to fail

| no | failure | what catches it today | red proof |
|---|---|---|---|
| **Damage** | | | |
| D1 | a write to the boot loader, 0x0-0x3FFF | `FL_GUARD` in the driver, compile-time asserts; `install.rs` compares sectors | none |
| D2 | a write to the calibration, 0xC1000-0xC1FFF | the same; it covers our own writes only, not those of a V016 loader or of V016 itself, see A9 | none |
| D3 | a write to 0xF4000 and up | the same | none |
| D4 | a path to a flash command that does not pass the guard (update loader, boot stub, a wild jump into the driver in RAM) | nothing looks at the linked binary | none |
| D5 | pairing: the rules allow 0xC0000-0xC0FFF for a new pairing, the driver refuses it always; the day it is opened it lies beside the calibration | the refusal | none |
| D6 | wear: a sector erased again and again, by a cleanup at each start, a failing erase or repeated update messages | `base.rs` prints the writes of the first 6 s and judges nothing | none |
| D7 | an install that cannot be undone, with either boot loader | `install.rs`, runs 51339787842 and 51343717054: red. Shown with the maker's boot loader: ours installs over V016, 7 cuts are finished by the same loader, no state on the way touches boot loader or calibration. **Not shown: the way back.** The unpacked loader for V016 halts in the emulator at 0x16800. V016 makes no sound in the test even before ours was installed, so "it starts and sounds" proves nothing about a restore. After a restore, V016's own start changes 0xC0000 and 0xC1000 (calibration) again; which bytes is unknown. The real keyboard does not seem to do this: its calibration stayed the same byte for byte in all backups from 00:54 to 03:24 on 23 December, across V016 starts, so the test calibration or the emulator is probably wrong. The other boot loader was never reached | seen red, causes not separated |
| D8 | power lost during an install, an erase or STORE | `install.rs` for the install; STORE is not written | none |
| D9 | supply too low during a write | nothing | none |
| **Silence, gaps** | | | |
| S1 | a block takes longer than its time | `fit.rs`: starved, late, longest block. Run 51343717054, 725 us a block: normal set 671 us at most, none missed; 13 notes and 4 drums 761 us, blocks missed; with 12 drums 1,070 us, about half of the blocks missed. Aim: 60 %, 435 us | seen red |
| S2 | the second core faults, misreads or hangs | `audio_worker` retires it after 10 ms; whether one core alone can then play is not measured | none |
| S3 | interrupts closed too long: flash reads, radio, screen | nothing measures the longest closed stretch | none |
| S4 | not a number or infinity stays in a filter, delay or reverb | sanitizers in the sound tests do not look for it | none |
| **Notes and takes** | | | |
| N1 | stuck note: overflow of the input ring, lost link, changed octave, sound or route while held | `beat_test` for routes; the ring's overflow lets go of four parts, not checked | one break in `breaks.txt` |
| N2 | a take lost by undo, link loss, full note memory | `loops_test` | six breaks |
| N3 | a restart in a set: fault, watchdog, A2 | nothing keeps loops over a restart, by design; the rate is not known | none |
| **Hangs** | | | |
| H1 | a wait without end: `fl_cache_idle`, SFC busy, radio, USB | watchdog of 8 s, if it was armed; `fm1_wdt_arm` tells whether it was and `smk.c` ignores the answer | none |
| H2 | stack too small on either core or in nested interrupts | `stack_budget.py` in the build; hardware limits for core 0 only | not shown |
| H3 | memory the decoder of the start uses overlaps something | asserts in `app.ld` and `smk.c` | not shown |
| H4 | Once the loop player is joined to the firmware: the sound interrupt may change loops while the main loop draws. Today `smk.c` does not contain the loop player | since c6b819d every walk over notes in the screen is bounded, so it cannot hang there (read). `screen_loops` in `live.h` still reads `l->take` again after checking it: if a take ends in between, it can index loop 255, and for a waiting take also write there. A wrong outline stays possible until one context owns the loops | none |
| **Time** | | | |
| T1 | drift or jitter of clock and loops, wrap of a 32-bit time | `beat_test` | two breaks; wrap none |
| T2 | the real clock is 44,117.65 Hz, not 44,100: 0.04 %, 0.7 cent and 1.4 s an hour if a tempo counts samples | the test clock of `instrument.c` counts 24,000,000 / 544 since 330c326; tuning and the clock of the loop player are not checked | none |
| T3 | Start at the wrong moment or twice | `beat_test`, cases of `6-setups` | one break; the cases have not played our controls |
| **Link, radio, USB** | | | |
| L1 | damaged or hostile messages: MIDI, SysEx, Bluetooth, packages | none of our workflows runs upstream's tests or a fuzzer | none |
| L2 | believed connected for ever | nothing | none |
| L3 | flood on the link delays notes | nothing | none |
| **Lights, screen, stress** | | | |
| P1 | pads too bright: ghost lights, crackle, current | every case fails above 48 of 255 | none |
| P2 | lights or words wrong | `cases`, `screen_test` | cases have not played our controls |
| P3 | output too loud, DC, full-scale bursts at power-on or restart | sound tests for levels | none for the whole chain |
| **The checks themselves** | | | |
| C1 | a check that cannot go red | `breaks.txt`: 17 deliberate breaks, controls only | sound, screen, flash, emulator: none |
| C2 | the emulator is kinder than the keyboard | `docs/ACCURACY.md` | A1 is one case |
| C3 | upstream's own tests in `tests/` | not run by our workflows | |

## Where the emulator can hide a fault

| what it assumes | what it could hide | shortest test on the real keyboard |
|---|---|---|
| the cipher window at the start: 3 until now, against the FM-1's measured 1; being changed | A1 | show `smk_trim_ok` on the screen of the first build |
| the boot loader does not run | an install the real one refuses, D7 | the unchanged platform once, already offered |
| V016's start with a valid calibration changes 0xC1000 in the emulator, but apparently not on the real keyboard | the test calibration is wrong in at least one place: a real record begins with eight zero bytes and has no copy at 0xFF000, the emulator leaves the eight at FF and the test adds a copy. Hides A9 and spoils every check of the restore: until the emulator leaves a valid sector alone, neither a pass nor a failure counts | none needed: the backups of 23 December already show it |
| flash times are usual figures, not this chip's | A6, S3 | time one erase of the staging area during that install |
| flash chip B3 60 14; upstream's board says EB 60 14 | a driver that refuses, or a different status register | read the number once |
| no brown-out | D9 | none that is safe; needs a rule for low supply |
| bounce, noise and pad pull are guesses | double notes, wandering faders | record one key, one encoder, one resting fader |
| pad brightness and current are not modelled | P1 | all pads at the limit for a minute with sound |
| encryption, scanning and calling out find nobody | L1, L2 | one pairing with the MC-420 |
| two cores reaching the same memory cost nothing | S1 | the same load measured by `smk_sound` on the unit |

## Signature

None. It needs, for one exact package by its SHA-256: every fault above closed or shown harmless, D1 to D8 with a red proof, the way back proven with both boot loaders
and a cut after every write, and S1 green in strict time.
