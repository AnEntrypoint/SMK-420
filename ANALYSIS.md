# What can go wrong, what catches it, and the proof that it does

Independent audit of our firmware for the SMK-37 Elite. State of 2026-12-23, source 16874da. **Not signed: no build may be offered for flashing.**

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
| A7 | A refused V016 update shows its reason with `fm1_delay_ms(8000)`, which does not feed the watchdog, armed for about 8 s (0x0D). The keyboard probably restarts there and loses all loops, though since 330c326 it is meant to go on playing | refuse V016 with another boot loader while a loop plays, and look for a restart | read | fixed in 16874da by reading: the wait feeds the watchdog; not yet run |
| A8 | The press that confirms an update or download mode is GLOBE held for 1 s, which is also how tempo and half speed are played. A stray message in a set followed by that gesture stops the set. While it asks, the question also covers the screen and `padled_flush` does not run: up to 15 s, again 5 s later if the message repeats | send F0 22 24 35 7D F7 while a loop plays, then hold GLOBE for 1 s | read | fixed in d8d39e4 by reading: KNOB BANK and REC held, refused while loops play or a take runs, lights go on. A button pressed while the question stands stays unheard until it is let go, so REC starts no take afterwards. Not yet run |
| A9 | V016 erases the factory calibration at its own start when the end mark of its data area is missing. Read in V016's code by the emulator's owner: it looks for "usrdata" and a zero byte at 0xEAFF8; without it, it erases two 64 KB blocks, the first rounded down to 0xC0000-0xCFFFF, so pairing and calibration go too. That session still plays right from RAM; the next start finds no "trimdat" and writes defaults. One keyboard lost its calibration in this way. The factory reset is not needed to explain it | in the emulator, with a synthetic calibration: V016 starts with the mark, without it, over foreign data, and after our firmware; each with and without m-bootloader's guard | run in the emulator with a synthetic calibration: with its own data and mark V016 changes nothing in two starts; with the mark missing, foreign data without it, or the area blank, the first start blanks pairing and calibration and the second writes defaults. Read in its code: the mark is compared at 0x200628C, the blocks are erased at 0x20066E4 and 0x20066F0. Seen a second time, apart from the first, with `smk37 flash` at e154c19 | our updater refuses V016 since 78fdd8a, run by the firmware's owner, not yet repeated by the auditor. V016 written over 330c326 after its 26 s run keeps the calibration; not yet repeated with 16874da. The way back stays the restore kit with an image that contains calibration, data area and mark |
| A10 | Our own flash map invites A9. The driver may write 0xC2000-0xE9FFF and erase 0xEA000; upstream's storage erases V016's end marker there before its first write, on purpose, so that V016 sets up the area afresh, and "FELU" is that storage's own mark. The area also holds this keyboard's wheel values around 0xC2060 and 0xC2080, which nothing can recreate. `smk.c` does not contain that storage today, so nothing is written there yet; STORE is still to come | let STORE write once, then start V016 in the emulator and read 0xC1000 | read; wheel values and erasing by V016 according to m-bootloader's specification 3.1, 5.5 and 12 | fixed in 78fdd8a by reading: the driver may write only 0xBB000-0xBFFFF and 0xEB000-0xF3FFF; built in 16874da, red proof outstanding |
| A11 | The mark is at 0xEAFF8, sector 0xEA000 (settled; 0xE9FF8 was a wrong guess about where the area begins). Our driver explicitly allows erasing just this sector, `FL_STOCKTAG_OK` | call the driver's erase with 0xEA000 | read; `smk.c` has no caller today | fixed in 78fdd8a by reading, built in 16874da. Red proof there: with 0xEA000 erased after our firmware, V016 loses the calibration. Still wanted: a build that touches 0xEA000 fails |
| A12 | One damaged number in the sound's memory ends in an access outside it, or in a sound that stays silent or broken. On the keyboard the first should mean STOPPED, a restart and lost loops. The engine did not make such a number itself in 576,000 blocks; a misread or stray write could | `instrument/audit/sound`: `quality healing` | run on 23 December on this computer, working tree: 5 of 258 damaged words lead outside, one of them in `voice.h` line 431, `snd_share`, 4 in the delay; 24 of 258 do not recover within 3 s, most in the limiter. Correction: only the access in `snd_share` was named by an address check. The 4 in the delay were very likely made by the test itself, which also overwrote addresses of this computer inside the sound state; not proven | closed: at 299781f 0 of 254 damaged words lead outside, also when built with address and bounds checks that abort, and 0 do not recover within 3 s. Pointers and sizes written once at the start are not covered |
| A13 | The pad driver has no brightness limit: `padled_set` passes 255 for all 48 colours, against our limit of 48. The colour tables stay below it, but one wrong value is enough | `instrument/audit/sound`: pads | run on the present driver; green with a limit in `padled_set` | closed: 48 at most a colour in `padled_set`, the pads check is green with all pads asked for 255 |
| A14 | A loop that plays for a very long time without a new top hangs the sound interrupt for ever: the catch-up loop in `loops.h` never ends once the 32-bit loop clock has run over. Then only the watchdog helps, and all loops are lost | `instrument/audit/parsers`: `faults`, L-DAYS2 and L-DAYS4. After about 26 days at 120 BPM, 6.5 days at four times the speed | run: still running after 60 s | closed: fixed in 16874da, `faults` is green for it |
| A15 | Swing as long as the step loses every second note of the ARP; REPEAT has the same formula | `faults`, T-SWING: swing 120 at 120 ticks, 160 of 320 notes are missing | run for the ARP, read for REPEAT | closed: fixed in 16874da, `faults` is green for it, for the ARP; REPEAT read |
| A16 | A clock pulse on the jack waits behind notes already queued: 14.4 ms behind twelve notes, so the KO's tempo stumbles on every chord | `faults`, T-JACK | run | closed: fixed in 16874da, `faults` is green for it |
| A17 | CLEAR ALL during an overdub: one undo does not bring that loop back, a second one without the overdub | `faults`, L-CLEAR | run | closed: fixed in 16874da, `faults` is green for it |
| A18 | After 12.9 days the clock sent out shifts against the beat, after 25.9 days the place in the bar jumps from 255 to 0 (120 BPM) | `faults`, T-CLOCK and T-BAR | run | fixed in 16874da by reading, for the bar, which keeps its own start now; T-BAR measured the wrong thing, is corrected and has not run again. The clock is shown right by T-CLOCK |
| A19 | The GLOBE light marks the first beat with `tick % BAR_TICKS` (`lights.h` line 88), not with the bar's own start: after 25.9 days at 120 BPM, or whenever the bar starts elsewhere, the bright flash is on the wrong beat | start the bar at a tick that is no multiple of a bar and look at GLOBE | read | withdrawn: `tick` in that function is already counted from the loops' own start, which moves on in whole bars. The auditor had misread it |
| A20 | Without a USB cable the maker's USB block does not answer; `usb_retry` then starts it again every second, from the same loop that serves the screen, the lights and Bluetooth. One start was measured at 76 ms. On battery these could stall once a second; the sound runs in an interrupt and should not | play for ten seconds without a cable and take the longest turn of the main loop | read; the tool `smk37` always has a cable in, so no run so far says anything about it | fixed in cab72b5 by reading: the 25 ms pass without waiting, and after one unanswered access it gives up until the next second, about 6 ms by estimate. Not yet run without a cable |

## Ways to fail

| no | failure | what catches it today | red proof |
|---|---|---|---|
| **Damage** | | | |
| D1 | a write to the boot loader, 0x0-0x3FFF | `FL_GUARD` in the driver, compile-time asserts; `install.rs` compares sectors | none |
| D2 | a write to the calibration, 0xC1000-0xC1FFF | `FL_GUARD` and compile-time asserts; they cover our own writes only, not V016's, see A9. A 26 s run of 16874da leaves every guarded sector as it was, byte for byte | for the damage: V016 without its mark loses the calibration in the emulator. For the guard itself: none |
| D3 | a write to 0xF4000 and up | the same | none |
| D10 | a write to 0xFF000-0xFFFFF: m-bootloader 3.1 keeps its copy of the calibration there, "TRIMCOPY" and the record from 0xFF010, and the chip's keys lie at its end | `FL_PROTECTED` in the driver; the loader's ranges end at 0xC0000 | none, needed |
| D11 | our firmware is on the keyboard and there is no way into USB download mode. According to the guide of M-Flasher the maker's boot loader knows no key combination; a unit whose firmware does not start is "often" in download mode already. Ours opens it in two ways: a message over USB confirmed on the keyboard, or by itself after a third failed start in a row without the power being cut. A firmware that starts and stays up, but whose USB or buttons do not work, has neither | nothing; wanted: two buttons held at power-on open download mode, looked at before anything else can fail | none, needed |
| D4 | a path to a flash command that does not pass the guard (update loader, boot stub, a wild jump into the driver in RAM) | nothing looks at the linked binary | none |
| D5 | pairing: the rules allow 0xC0000-0xC0FFF for a new pairing, the driver refuses it always; the day it is opened it lies beside the calibration | the refusal | none |
| D6 | wear: a sector erased again and again, by a cleanup at each start, a failing erase or repeated update messages | `base.rs` prints the writes of the first 6 s and judges nothing | none |
| D7 | an install that cannot be undone, with either boot loader | `install.rs`, runs 51339787842 and 51343717054: red. Shown with the maker's boot loader: ours installs over V016, 7 cuts are finished by the same loader, no state on the way touches boot loader or calibration. The way back that is offered is a restore of the owner's own full backup in USB download mode, boot loader left alone; it never uses V016's loader, and our firmware refuses V016 as a package. **Not shown: that restore.** The auditor has not seen its script, and download mode does not exist in the emulator. V016's own loader is therefore no condition any more; what is known of it: Its halt at 0x16800 came from the test, which entered it without a stack and in the wrong mode; entered rightly it starts, but does not answer over MIDI. By m-bootloader's specification 5.6 it answers over USB HID, which the test does not speak. V016 written directly over 330c326 does start and keeps the calibration. The real m-bootloader has not been run. `smk37 flash` at e154c19, package 16874da: V016 to ours finishes with the maker's boot loader and with m-bootloader's guard rebuilt as a step, one cut tried in each, boot loader and calibration untouched. That run ended red for reasons in the test and is being repeated | signs of life of V016 (picture, answer, note, sound after PATCH) all vanish when sector 0x4000, 0x5000, 0xA000 or 0x20000 is damaged; none for the install itself |
| D8 | power lost during an install, an erase or STORE | `install.rs` for the install; STORE is not written | none |
| D9 | supply too low during a write | nothing | none |
| **Silence, gaps** | | | |
| S1 | a block takes longer than its time | `fit.rs`: starved, late, longest block. Run 51343717054, 725 us a block: normal set 671 us at most, none missed; 13 notes and 4 drums 761 us, blocks missed; with 12 drums 1,070 us, about half of the blocks missed. 16874da in `smk37 load`: usual playing 338 us at most, everything with 12 drums 621 us (86 %), none missed in 3,970 blocks each. Aim: 60 %, 435 us, so the heaviest set is still above it | seen red |
| S2 | the second core faults, misreads or hangs | `audio_worker` retires it after 10 ms; whether one core alone can then play is not measured | none |
| S3 | interrupts closed too long: flash reads, radio, screen | `smk37 --check` lists the longest wait of each interrupt. 16874da: 92 ms, while Bluetooth starts, before the sound is let through; harmless there, a gap if it ever starts again while playing | none |
| S4 | not a number or infinity stays in a filter, delay or reverb | `instrument/audit/sound`: `numbers`, denormals and, since 299781f, `healing` green, see A12 | seen red: two breaks in `drive.h`, one in `snd_quiet` |
| **Notes and takes** | | | |
| N1 | stuck note: overflow of the input ring, lost link, changed octave, sound or route while held | `beat_test` for routes; overflow and a lost USB or Bluetooth link let go of held notes, `faults` N-LOST green on the working tree | one break in `breaks.txt` |
| N2 | a take lost by undo, link loss, full note memory | `loops_test` | six breaks |
| N3 | a restart in a set: fault, watchdog, A2 | nothing keeps loops over a restart, by design; the rate is not known | none |
| **Hangs** | | | |
| H1 | a wait without end: `fl_cache_idle`, SFC busy, radio, USB | watchdog of 8 s, if it was armed; `fm1_wdt_arm` tells whether it was and `smk.c` ignores the answer | none |
| H2 | stack too small on either core or in nested interrupts | `stack_budget.py` in the build; hardware limits for core 0 only. Seen in 16874da with one held note: core 1 3,828 of 7,168 bytes, core 0 main 6,088, its sound interrupt 4,292 | not shown |
| H3 | memory the decoder of the start uses overlaps something | asserts in `app.ld` and `smk.c` | not shown |
| H4 | The sound interrupt changes the loops while the main loop draws. The loop player has been in the firmware since d8d39e4, so this now matters on the keyboard | walks over notes are bounded (c6b819d); every shared index is read once, and a test has a second thread change the loops while the screen reads them (dc88f22, screen run 51348264014 green). A wrong outline stays possible while nobody has said which context owns the loops | not checked by the auditor yet |
| **Time** | | | |
| T1 | drift or jitter of clock and loops, wrap of a 32-bit time | `beat_test`; seven CBMC proofs of ring, pulse and bar arithmetic; `faults` for the wrap, see A14 and A18 | seen red: two breaks, one for each proof |
| T2 | the real clock is 44,117.65 Hz, not 44,100 | `beat.h` counts the chip's rate since the audit found it: after a simulated hour 0.00 s off. Tuning is 0.69 cent high at the real rate, harmless. Jitter has no valid result yet | seen red: one break each in `beat.h` and `snd_hertz` |
| T3 | Start at the wrong moment or twice | `beat_test`, cases of `6-setups` | one break; the cases have not played our controls |
| **Link, radio, USB** | | | |
| L1 | damaged or hostile messages: MIDI, SysEx, Bluetooth, packages | fuzzers for USB, SysEx, Bluetooth and packages, green at 9b2902f (run 51347947577). One control message without content reads one byte too far, `ble_ll.c` line 670, harmless on this chip as far as read. The link to the MC-420 and stored sets have no parser to test yet | seen red: USB two breaks, packages one, Bluetooth none yet |
| L2 | believed connected for ever | nothing | none |
| L3 | flood on the link delays notes | nothing | none |
| **Lights, screen, stress** | | | |
| P1 | pads too bright: ghost lights, crackle, current | every case fails above 48 of 255 | the driver without a limit is the red case, see A13 |
| P2 | lights or words wrong | `cases`, `screen_test` | cases have not played our controls |
| P3 | output too loud, DC, bursts at power-on, a hang that repeats the last 1.5 ms as a buzz until the watchdog acts | `instrument/audit/sound`: peak 0.880 and silence at power-on green; since 299781f also the steady offset at full drive, 0.002, and a kit change under a sounding tom, 0.0022; the hang is only read | seen red: `reverb.h`, `drive.h`, `rest` in `voice.h`; offset, one in `rig.h` |
| **The checks themselves** | | | |
| C1 | a check that cannot go red | `instrument/audit/mutation`: deliberate changes caught in the controls 35 to 69 %, in the screen 23 to 34 %, in the two judges 35 to 37 %; sound not measured yet. The case run is green although only 6 of 56 were played right, because `ready.txt` does not exist; six cases passed on a dead keyboard, changed in cbf4d8e and not played since; `check.py` now refuses empty cases, dead ones and missing names, confirmed by `gates.py`; `sound/null.py` refuses silence since 299781f; the pad test compares with `PAD_MOST` and not with 48, so raising both goes unseen; in the first of 8 shares of the sound changes about half survive, among them drums missing on the left. **`smk.c` writes the text the cases read (`shown`) once at power-on and never again**, so in every firmware so far `screen`, `knob` and `dial` lines saw the start picture: "is still" passes whatever happens, "is moving" always fails. Changed in f7a91f8 to 20 times a second, not yet run. Until then no case result that rests on such a line counts, green or red | measured in run 51344352781 |
| C2 | the emulator is kinder than the keyboard | `docs/ACCURACY.md`; the sound of 16874da is bit for bit the same on the chip model and on the computer, 6 styles at -O2 and one at -Os, 3,000 blocks each (run 51359387744), and a changed ladder is caught | A1 is one case |
| C3 | upstream's own tests in `tests/` | not run by our workflows | |

## What happened to other owners

Reported on a public list for the SMK-37 and passed on to the auditor, who could not open the page itself. "No test" is open work.

| report | could it happen with ours | what tests it |
|---|---|---|
| an install cut half way and resumed | yes, D8 | `install.rs`: 7 cuts finished by the same loader; a cut after every write outstanding |
| V016 hangs at "switching to update mode" | on the way from V016 to ours and back | no test; the way out must be known before the first install: download mode and the owner's full backup |
| V016 shows "C" for every key and stays silent, its key mapping damaged | if anything of ours writes into 0xC2000-0xEAFFF | the driver refuses that range since 78fdd8a, red proof outstanding; V016 after 330c326 finds its data untouched. Data left in 0xE0000-0xE2FFF is never erased by V016 and damages its fresh presets (run). SMK-dee and Melodee 1.3.2 put their update data at 0xE0000-0xE4FFF, inside V016's own data (run): a possible cause of this report, not shown. A keyboard that had one of them may already have damaged V016 data before ours is installed |
| wheels dead after a repair until taught again | after a restore without the wheel values around 0xC2060 and 0xC2080 | no test; only a full backup holds them |
| an early Melodee stopped part way through its update | our updater comes from Melodee | our update from itself ran for the firmware's owner; cuts in it have no test |
| WL82 download mode as the last way in | the way back when nothing starts | cannot be shown in the emulator |
| V016 needed first, V013 and V015 are not enough | an install over an older version | no test; must be a condition, see below |

## Where the emulator can hide a fault

| what it assumes | what it could hide | shortest test on the real keyboard |
|---|---|---|
| the cipher window at the start: 3 until now, against the FM-1's measured 1; being changed | A1 | show `smk_trim_ok` on the screen of the first build |
| the boot loader does not run | an install the real one refuses, D7 | the unchanged platform once, already offered |
| the test image lacked V016's end mark, so V016 set up its area afresh and erased the calibration, as it would on the real keyboard; the emulator was right. The eight bytes before the curves are not checked by V016. m-bootloader's copy at 0xFF000 has a header of its own | every check of the restore in the runs so far: they count neither as passed nor as failed | none needed |
| flash times are usual figures, not this chip's | A6, S3 | time one erase of the staging area during that install |
| flash chip B3 60 14; upstream's board says EB 60 14 | a driver that refuses, or a different status register | read the number once |
| no brown-out | D9 | none that is safe; needs a rule for low supply |
| bounce, noise and pad pull are guesses | double notes, wandering faders | record one key, one encoder, one resting fader |
| pad brightness and current are not modelled | P1 | all pads at the limit for a minute with sound |
| encryption, scanning and calling out find nobody | L1, L2 | one pairing with the MC-420 |
| a USB cable is always in | A20, and everything that happens on battery | play for a minute on battery and watch the screen |
| two cores reaching the same memory cost nothing | S1 | the same load measured by `smk_sound` on the unit |

## The guard in m-bootloader 3.1

Read in its public source, tag v3.1 (`rust/src/formats.rs`, `guard`; `docs/SPEC.md` 9.3). It runs at every start, before the application. It is documented as working on an SMK-37 Pro, not on an Elite.

- Makes its copy at 0xFF000 once: when those 572 bytes are all blank and "trimdat" stands at 0xC1224. It never renews the copy.
- Restores from the copy only when "trimdat" is missing at 0xC1224 and the copy is valid, CRC included. It erases 0xC1000-0xC1FFF and writes back the 556 bytes.
- A record that is damaged but still has "trimdat" is not repaired.
- If V016 erases the calibration while running, it comes back at the next start, not at once.
- Its rule, rebuilt from the specification and played in the emulator, brings the 556 bytes back before the next start in every case where V016 lost them; pairing and wheel values stay lost. The boot loader itself was not run.
- It does not cover the wheel values in 0xC2000. An official V016 update puts the maker's boot loader back; the copy then stays but nobody uses it.

So it is a second net, never a reason to allow a write.

## Conditions for every install

1. A full backup first, with "trimdat" present at 0xC1224.
2. After the first start, 0xC1000-0xC1FFF is read back and compared with the backup.
3. Never the factory reset. What it does could not be shown: the test did not get its menu open.
4. The way back is only the restore kit with its image that contains the calibration, never the plain V016 file. That image is this one keyboard's own and is never used for another.
5. Nothing of ours writes or erases 0x0-0x3FFF, 0xC1000-0xC1FFF or 0xFF000-0xFFFFF. 0xC0000-0xC0FFF only when the player pairs.
6. Before V016 starts over any other firmware, its end mark "usrdata" must be in place (A11). The mark alone over foreign data is not enough: V016 would read that data as its own settings.
7. Blocked until the way back is proven: the restore script read by the auditor; an image restored over our firmware starts as V016 with calibration, data and wheel values whole, in the emulator; the same after a restore cut at any sector and then repeated; and a way into download mode that does not need a working USB or a finished start (D11), shown for a firmware that fails at every stage of its start. The way there is proven with both boot loaders and a power cut after every write. The restore must check the backup for its size, "trimdat" and "usrdata" before it writes, and compare the flash with it before it restarts: the start of V016 is what erases.
8. V016 must be the version on the keyboard, not V013 or V015.

## Signature

None. It needs, for one exact package by its SHA-256: every fault above closed or shown harmless, the conditions above met, D1 to D8 and D10 with a red proof, the way there and back proven as in condition 7, and S1 green in strict time.
