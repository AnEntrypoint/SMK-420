# Hand-over, 2026-12-25

What the instrument must be: `AGENTS.md` beside this file. What was tried against it and what is still open in detail: [ANALYSIS.md](../ANALYSIS.md).
The package of 69b0144 (run 51843145302) runs on the owner's keyboard since 26 December, see the end. The newest candidate is 177c4a2, see 2027-01-01 at the end. Nobody flashes another one before the owner says so.

**Shown on GitHub Actions**
- Controls, screen, link, bounds and the emulated rig: green; each check has planted faults that it catches.
- Time: the normal set of `fit` under 445 us a block on both cores, the cases with 13 notes under 600 us on the first and 520 on the second since the start applies the shown set (`AGENTS.md`, "Time on the first core and the state at power-on"); before that every set was under 445 (run 51800896737). Idle keys cost nothing in the input scan.
- Storage: the model of STORE plays every scene with power cuts, 96 million comparisons, none wrong, and the proofs of the flash map hold (run 51799653438).
  Its scene S24 now also loads loops with values of their own and catches the two planted faults it had missed (run 51781564727).
- Stored sets, messages, UNDO and moves: the audit's own programs (`audit-parsers`) are green but for the one named below. On 25 December they led to repairs in
  UNDO after STOP and PLAY, PLAY after notes on ARP, low keys that choose, damaged sets, speeds held over PLAY, and the last bend of a full round.
- Random hands on the emulated keyboard (`smk37-emulator`, `random`): of 110 plays on 25 December 15 had finds. They led to repairs in UNDO after CLEAR ALL (a move that stood at STOP, a mute and a length
  that waited), the length of a late note on the glass, the FX lamp of a sound with its own echo, and in the player's own rules.
  A second round of 119 plays had 8 finds, and one was a fault: a long take with NOTE REPEAT on many drums made a block late (A83). A hit now costs the same however long the take is.
  A third round of 101 plays had 7 finds, and one was a fault: the line of a loop that begins more than a round ahead stood in the wrong place on the glass (A84).
  A fourth round of 113 plays had 3 finds, and one was a fault: CLEAR ALL with a full UNDO took longer than a block, as did loading a set while it plays (A85). Both copy by words now, and a load is put in place over 16 blocks (A89): at most 622 us of 725 (run 51857781897, all sets, on main).
  A fifth round of 125 plays (run 51832940335) had 2 finds with one cause: a loop's pad pressed in the middle of a turn made the glass name the control of the loop (A88).
- `audit-parsers` found two ways to leave a note on the MC-420 when the link ends: in the middle of a strum (A86), and while the queue is full (A87). Both inputs are kept in `found.txt`.
- The whole flash audit (`audit-flash`) runs again. Its plays had gone out of date with STORE's page and the size of a set; the red proofs `torn`, `broken` and `before` catch every planted fault.
- Loops of the second core that end at a value read from memory (A75): none left (run 51758975907).
- Sounds: 256 and 64 kits, four different ones under each pad, all in `sound/passed.h` (see 2027-01-01, four sounds on a pad).

**Red, and known**
- `sound`, job random-0: made-up extreme scenes take up to 903 us of 725. A set that dense loses notes by the rule for crowded blocks.
- `audit-static`, chip part: the owner's aim of 362 us (half of a block) is missed, 414.8 on the first core and 378.0 on the second;
  and hands with moves take 196 us in one block when the cache is emptied all the time.
  Looked at on 27 December (`try` with `load`, run 52090600518 on e20fe4f): 13 notes and 12 drums 417.6 us on the first core and 376.2 on the second; with 96 moves 443.2 and 346.8, 1.8 us under the 445 that `fit` allows.
  The cores are nearly even: jobs about 595 us on average (drums 156, pad 148, stab 121, effects 81, bass 32, lead 31), hands 33, mix 26, waiting 3. The longest block is the one that strikes all notes and drums (drums 60 us over the average, stab 50, hands 46 for the incoming notes).
  On the chip model (run 51946203924, moves) the ladder filter with its voice is 28 % of the four parts and drums, the drum block 28 %, the oscillators 14 %, joining and closing the drums 15 %; these loops have no waste that pays without changing the sound.
  The whole firmware at -O3 (run 52092490633) links with 224 B of audio arena to spare, but `fit` stops in the play with moves and runs out of its time: not taken. 362 us needs about 9 % less work in the longest block even with even cores.
- `smk37-emulator`, `random`: a key is sometimes called late, 6.0 to 9.2 ms where 6 are allowed. Looked at closely in seven plays: five had CRUSH at full or were almost silent, one sound rises slowly,
  so the start cannot be seen in what is heard; one stays open (seed 11653800007, setup A, 6.9 ms, CRUSH at full behind a filter). One pad's light answered after 67 ms where 60 are allowed, as its take ended.
  UNDO after CLEAR ALL brings a new length back at once that was still waiting for the seam (seed 72625560008): meant so, the player calls it a difference.
- `audit-flash`, `now`: 180 of 181 hold. D8 is red and true: an install over V016 that is cut half way does not finish by itself. The keyboard goes to USB download mode, and a computer has to repeat the install,
  because the start code only takes an update loader that our own firmware has put at 0xBB000, and V016 puts it at 0xBC000. Taking both would change the start code, which is the owner's to decide.
- `audit-parsers`, `sleeping`: the scene where loops begin two bars later with 96 moves read a move 15 blocks late where 14 were allowed. The check now counts the slide: a move that slides over a seam may be one block later (0.7 ms) than one that does not.
  All 96 moves slide there from the value they held before the loops began: a slide takes 7 blocks (`SLIDE_BLOCKS`) and ends at the first read after that, and a round of reads of 96 moves is 8 blocks. The firmware is unchanged; a slide of 6 blocks would pass too and was not taken, it changes what is heard.
  `sleeping_past` was the same check without this scene and is gone; its three planted faults belong to `sleeping` now.
- `random`, sixth round (run 51842356608): 130 of 134 right. Three keys have their start hidden by CRUSH or by a sound that runs already, and one pad's light answers after 62 ms where 60 are allowed.
- `random`, eighth round (run 51952790871, the package of f2c7d90): 103 of 108 right... 
- `random`, eighth round (run 51952790871, the package of f2c7d90): 115 of 121 right, no block late. Three keys have their start hidden by what sounds already. Two clears bring a change back at once that was still waiting for the seam,
  meant so (seeds 79087100013 and 79087100017, the first a length, the second two mutes). One play did not end in silence because the player left a latched arpeggio of BASS running while it stood on the MC-420's side; it ends it there now. 69b0144 does the same.
- `random`, seventh round (run 51851095920, the package of 69b0144): 122 of 124 right. One key only joins at the next step of what runs; the other find was the reader's own: a button let go 8 ms after the last click of a knob,
  seen in one look. It takes them in the right order now.

**Not judged, or changed since**
- The PSY kits TAIL, LONG KICK and BREATH were changed in 7a5ccf7 and have no verdict of the blind judge since. DEEP TINE and LOW ORGAN have none on record.
- DEEP REST, HALF TIME, ONE DROP, WORN TAPE and SPARSE changed a little after they passed.
- CELLS, BUBBLE and LAST CHORD were sent back by the owner's ear in 2bc6e69, made anew and passed in ce88708. The owner has not heard the new ones.
- The judge needs the bench key, so it runs on the owner's computer.

**Only the keyboard can show**
- The way back to V016, both ways into download mode (A38, A39, A79), the real rate of misreads of the second core (A41, A75), brightness of the pads.

**Next, in order**
1. The verdicts named above, then an own listen to the three new sounds and to a dense set.
2. The banks tried by hand on the keyboard with the next package: 64 sounds, twelve controls each (`BANKS.md`).
3. The restore rehearsed on the keyboard with the owner's own backup.
4. The aim of 362 us.

## 2026-12-26: owner decision and first flash
- D8 decision: follow Melodee's handling for the SMK-37 Elite. The start code accepts only our staged loader at 0xBB000, not V016's at 0xBC000; an install over V016 cut half way enters USB download mode and the host repeats the install.
- The owner directed the flash with the keyboard on stock V016. Package SMK-37 Elite_92000 from build run 51843145302 (69b0144, SHA-256 5070b26224c892290e79343153bc8c143d998d871b434f7deb6f200f270b67c2) was written with m-flasher firmware in download mode to 0x04000-0x9CFFF, keeping bootloader and calibration. It restarted into the SMK-420 USB audio/MIDI device; a MIDI note sounded and released.
- Recorded later from the owner (28 December): 69b0144 was flashed, came up as SMK-420 USB audio/MIDI, a note sounded, and the owner used it to make a few casual tracks. No individual feature was separately verified on the keyboard. f4b1fa3 has never been flashed.
- Sounds and timings are to be judged on the flashed unit.

## 2026-12-26: the banks fit
- The 27 new jobs made each set 270 bytes longer, and there are 23 sets in fast memory: 4,092 bytes too many (run 51943053795). A set now holds only the 93 jobs that have a value in it, not the 33 of loops and of the link (`map.h`, `J_IN_SET`).
- What is stored keeps its numbers: a job is written under its place in `JOBS` (`KEPT_OF_JOB`, `JOB_OF_KEPT`), so sets stored with 69b0144 load as before. New jobs still go to the end of `JOBS`; there is room for two more (`JOB_ROOM` 128).
- `instrument_test.c` turns all twelve controls of all 64 banks from end to end: each turns something, and `<` with PARA gives the sound back. It found that WIDTH took another spread at its first click and kept it after `<` (17 sounds, in 69b0144 too). It now starts at the spread of the sound.
- `loops_model` now knows exactly which strikes the hand played, and `loops_model_past` is gone. It found three small faults of recording over a loop (A91), all repaired with tests.
- Checked on the package of f2c7d90: firmware 51949897988, controls 51949897969, screen 51949897916, `audit-flash` 51952788742 (all but D8 and a scene of S18 that no longer filled the flash, since sets are shorter; the scene is repaired), and `audit-emulator` 51950594449 with the repairs of
  its own checks in 51952862726 (`worn`) and 51953575906 (`pieces`). `audit-emulator` had not been built since fe33414: two functions had one name.
- Still red in `audit-emulator`: `unplugged`, one tick of the 0.1 ms timer is lost as the cable is pulled, no sound block is late: the wait for an unanswered read, accepted by the owner (ANALYSIS A20), firmware and check unchanged.
  `load`, the aim of 363 us (463 us at most, 725 is the limit). `watched` lists what it finds and has no list of what is known; each finding (run 51950594449) wants a look at the code before it may be listed as known. `planted` had its anchors renewed in bd490ee.

## 2026-12-27: Ableton Link over Wi-Fi, a first bring-up build (never on a keyboard)
A second package, built with `MELODEE_WIFI=1` by the `wifi` workflow (artifact `firmware-wifi-1`; its SHA-256 and block times are in the run's summary). The default package holds none of it. Nobody flashes it before the owner says so. Wi-Fi on an Elite is untried by anyone.

**What it does.** Five seconds after power-on it joins the open network `ticker` (channel 6, the lowest BSSID), takes an address by DHCP and joins the Link session (start and stop are not shared). The bottom line of the screen says where it is.
Nothing is muted or buffered for it: keys, pads, MIDI and sound run in interrupts, and Wi-Fi is polled in the main loop with interrupts on. It hosts no network itself and carries no notes over Wi-Fi.
Its supply setup at boot is the default package's: 1.3 V on the DC-DC converter and the same raised voltages, as 69b0144 already runs on this keyboard. On top of that only the radio's own 1.2 V regulator is set, to automatic, as the radio starts.

**First trial**
1. Keep your own backup of the flash, and the package that runs now (69b0144).
2. Start a `ticker` network (an esp-idf-link unit) and one other Link app on it.
3. Install the Wi-Fi package as any other (the computer asks, the keyboard shows UPDATE?, hold KNOB BANK and REC). Switch off and on.
4. Watch the bottom line: `WIFI WAITS`, `WIFI SCAN`, `WIFI AUTH`, `WIFI ASSOC`, `WIFI DHCP`, `IP .7` (the address 192.168.4.7, no peer yet), then `LINK 1  120.0` (peers, tempo).
5. Check: listen for a click five seconds after power-on, play while Bluetooth MIDI is connected and judge whether it lags (the two share the radio), change the tempo on each side, leave it ten minutes, switch the network off and on.

| Line | What failed |
| --- | --- |
| `WIFI E1 NO BLE` | Bluetooth did not start, so Wi-Fi was not tried |
| `WIFI E12 NO SUPPLY` | the supply voltages did not read back as set; the second core is off too |
| `WIFI E2 NO SIGNAL` | the radio receives nothing at all |
| `WIFI E3 NO ticker` | frames arrive, no open `ticker` among them |
| `WIFI E4 NO AUTH`, `E5 NO ASSOC` | the network did not answer |
| `WIFI E6 KICKED` | it sent us away |
| `WIFI E7 NO DHCP` | joined, no address |
| `E8 NO PEER .7` | address 7, no Link peer heard for ten seconds |
| `WIFI E9 AP LOST` | nothing heard for eight seconds; it looks again |
| `WIFI E10 NO SEND`, `E11 NO RECEIVE` | the radio hangs; Wi-Fi is off until the next power-on |
| `WIFI OFF: < HELD`, `WIFI OFF: CRASHED` | off, see below |

**Getting back**
- The package of 69b0144 or f2c7d90 installed over it is the whole way back: Wi-Fi keeps nothing in flash.
- Hold `<` while switching on: Wi-Fi stays off (and the stored set is not loaded, as always with `<`).
- A crash or a watchdog reset while the radio ran leaves Wi-Fi off (`WIFI OFF: CRASHED`) until the keyboard is fully switched off and on. Two failed starts go to USB download mode by themselves.
- Hold KNOB BANK and REC while switching on: USB download mode, before anything of Wi-Fi runs. Install the earlier package from the computer.

**Only the keyboard can show:** that the radio receives and sends at all, the join, DHCP, how tight the beat stays, whether Bluetooth MIDI lags beside Wi-Fi, whether the supply holds with the radio drawing current, clean flash reads and no click as the radio starts.
The emulator has no Wi-Fi radio: the block time it measures with Wi-Fi on has no frame in it. The join, the loss and rejoin and the hung radio run only on a computer, against a made-up radio (`firmware/radio/net/smk_wifi_test.c`).

## 2026-12-27: follows a Link session and a MIDI clock (not flashed)
- The platform calls `link_in_view(&instrument.follow, &view, now_us)` at least every 2 s and reads `link_in_tempo_request(&instrument.follow)`: microseconds a beat after a tempo set by hand (knob, TAP, BACK with GLOBE, the first loop while alone), else 0. `view.beat_ubeats` is the session's beat at `view.at_us`, `now_us` is on the same clock.
- With peers, tempo and the place in 16 beats are the session's. Nothing starts or stops by itself. The first loop does not set the tempo. PLAY joins the running phrase of 16 beats. The Start to gear on our clock waits no longer than without a session: the next turn of the first loop, or after PLAY the next bar. It carries no song position, so that gear can sit a bar or more away from the phrase of 16.
- The clock jumps only while nothing plays. Otherwise it goes at most 2 in 100 faster or slower until it is there, so a shift of 2 beats takes about 100 beats; whole bars are taken at once, without moving a playing loop.
- A session tempo outside 40 to 240 is not followed. Without peers, or 2 s without a view, the last tempo stays.
- New for every build: MIDI clock in by USB or Bluetooth (F8, FA, FB, F2) is followed; before, it was ignored. FC changes nothing. No clock goes back to the port it came from.
- Priority: MC-420, then a session, then a MIDI clock. With none of them the behaviour is as before.
- Seen, not changed: `clock_sends` in `firmware/src/instrument.c` sends F8 by USB also when the ports leave USB out (an MC-420 linked by USB gets the clock).

## 2026-12-27: RESAMPLE on the SMK's own loops (GLOBE, low F#; not flashed)
- Without an MC-420, F# arms the next take and says RESAMPLE; the take gets what the other loops play (notes as heard, at the loop's level) beside what the hand plays. F# again before or during the take says PLAIN TAKE.
- One take only: it ends with that take, and CLEAR ALL ends it. A muted loop, or one turned to nothing, is not taken. The sources keep playing.
- With an MC-420 linked, F# still sends the MC-420's resample as before.

## 2026-12-27: six faults of the controls, found by host tests (not flashed)
None of these is in the package of f2c7d90 or on the keyboard. All have their check in the `*test.c` files; nothing was heard or tried on the unit.
- GLOBE with low C (loops from the top on the next beat) lost the first note of ARP and NOTE REPEAT when the new top lay within the block being played (`play.h`, `step_from`).
- A first take that began before the loops' top played its volume effects 4.27 beats away from where they were heard (`moves.h`, `take_shapes`).
- A bend held in steps walked the learned middle of the wheel with it: let go, it stayed bent until the next start, and near an end it could divide by zero. The middle now stays within a sixth of where it began, so a bend held further than that stays a bend (`reading.h`).
- A keyboard that rests now jumps to the MC-420's beat: with the first BEAT that says the beat is ahead, and, since a BEAT that says it is behind may only be late, with the second one that says so (about 1 s). Before it jumped only on the first BEAT or a new tempo and was otherwise steered, up to 42 s for 1.7 beats. One late BEAT, or two that a radio held back, move nothing below 1 s of delay (`beat.h`). Nothing waits longer than before.
- With USB and Bluetooth both there, HELLO on the way that waited always carried session 0, so the MC-420 began a new session and told everything again each second. Each way now keeps the session named to it (`linked.h`); a way that takes over is told everything afresh.
- A loop with a SPEED move that was muted and unmuted came back at the place where it had been muted and stayed there until its next lap. It is now read from where the loop is when it sounds again, as after PLAY (`loops.h`).
Left as it is: BEAT tempos outside 40 to 240 bpm (a Link peer can set them) are not followed, the keyboard keeps its last tempo and drifts from the MC-420 until the tempo is back. Following at half or double would need every place that counts the MC-420's beats as ours to change.

## 2026-12-27: no input message waits for a block (not flashed)
- The input ring holds 128 messages (was 64; 320 bytes more RAM, about 500 stay free) and one block takes all of them: both Bluetooth links full are played in the block they came in (`instrument/audit/parsers/ble_burst.c`). Past that, which the radio cannot send in one block, the radio's notes are let go and nobody else's. Before, a full ring held radio messages back for the next block, and the computer was told to wait when more than 40 were queued (now more than 104).

## 2026-12-27: red audit items repaired, checks only (no firmware change)
- `cases`: five checks were wrong, none the firmware. Low D# (L4) is an empty drum on the six start kits and most passed kits since the claps left (only ONE DROP, STEPPERS and WORN TAPE sound there), so cases that wanted a hit from it use L3; whether the key gets a sound is the owner's to decide.
  SEQ K7 shows PITCH (the arpeggio's shows TRANSPOSE) and is judged with LEAD, a stab chord two octaves down has no pitch to read; LIGHT stops at 50; `dimmer` in the emulator asks 9 and not 19; a pad struck in the same instant a button is let go counts as under it, so one case waits 40 ms.
- `audit-parsers`, `breaks`: a line of `breaks.txt` with `|=` stopped the whole job, so no later planted fault had been tried; `fuzz_store_field` had none. Behind that, four faults went unseen, each with its check now:
  a loop's read head after PLAY while it is muted (`repaired`), a move with no points for a control that is not there (`bad_key`), UNDO of the MC-420 pressed by the next BACK (`undo_held`), notes left by a load that failed (`fuzz_store.c`).
- `audit-emulator`, `long`: both quiet minutes were faults of the check. Control 74 over the cable sets a part's filter and leaves the knob's setting, which the check called wrong; and a value written back unchanged counted as raising the sound.
  The whole hour has a reason for every quiet minute (run 52090888494, f2c7d90), and `long_proof` holds all nine cases (run 52117614077); it can be started alone (`plays` = `long_proof`).

## 2026-12-27: LIGHT (GLOBE, K4) dims the button lamps too (not flashed)
- The control table says pads and buttons; only the pads followed. The lamps are now lit 16 of 16 column slots at full and 8 of 16 at half, faint ones by the same share. At 100 % nothing differs.
- Host checks: `controls/audit_lights.c`, `tests/smk_keys_test.c`. Not looked at on the unit.

## 2026-12-28: the package to flash, checked (not flashed)
Firmware of commit f4b1fa3. What is on `main` after it changes audit tools and this note only.

| Package | Run | Artifact | SHA-256 of `package.fwsc` |
| --- | --- | --- | --- |
| default | `firmware` 52162928109 | `firmware` | c9d177a9cb53cdb094c5e9f6e55bda0c3e75ababa57e38eaf5f219945644f21b |
| Wi-Fi | `wifi` 52162928120 | `firmware-wifi-1` | 1f652d3d832942d7770c19645395a32bee60091a030b95d9cf5ab8ed672718e8 |

GitHub drops these artifacts on 2027-01-10, and that of 69b0144 (run 51843145302) on 2027-01-08: keep your own copies.

**Last change that can be heard:** BAND and DIRT turned under a held note arrive in 3 ms (95 %), ramped inside each block. On the computer the click measures about as small as with the slow glide before; nobody has listened.

**Green on f4b1fa3:** `firmware`, `controls`, `links`, `screen`, `bounds`, `rig`, `wifi` (both builds), `site`. `sound` is red in random-0 only, as before.

**Time and room, thin**
- Longest block on the first core before the start applied the shown set, of the 445 then allowed: 442.8 us default, 439.9 us Wi-Fi. The number moves by up to 18 us with changes that only shift code and data: the Wi-Fi build of 040b9c9 measured 451.4 and passed again after one field moved.
- Fast memory: about 1.4 KB free. `.data` and `.bss`: about 800 B free with Wi-Fi.

**Audits**
- `audit-flash`, default: 52164500707, and 52175972773 for `broken`, the store model and the proofs after two of the audit's own anchors were mended (793a28a). All hold but D8.
- `audit-flash`, Wi-Fi: 52170374720, all play kinds; all hold but D8. The store model and the proofs were not run for it, they read sources.
- `audit-emulator`, `planted` only: 52168205008, all four planted faults seen (after b4979e1). The other plays were not run on this commit.
- `audit-mutation`: 52164542018 is red. `judges/hear.rs` catches 47 % where 65 % are asked, as the two nights before. `sound/sounds.h` caught 2 of only 6 changes drawn (33 % of 46 asked; the night run 52027441622 had 47 % of 150).
  The four `dead` jobs stopped before playing, `dead.py` no longer fitted the emulator; mended in 0b2ba30 and not run since.

**First Wi-Fi Link trial** (details and the table of error lines: 2026-12-27 above)
1. Save your flash backup, the 69b0144 package and the Wi-Fi package on the computer. Check the SHA-256.
2. Start the `ticker` network and one Link app on it.
3. Install the Wi-Fi package: confirm UPDATE? with KNOB BANK and REC, then switch off and on.
4. The bottom line should reach `LINK 1` and a tempo. A line with `E` and a number says what failed.
5. Listen for a click at five seconds, play over Bluetooth MIDI and judge the lag, change the tempo on both sides, leave it ten minutes.

**Getting back:** install 69b0144 over it. To keep Wi-Fi off until then, hold `<` while switching on. If it does not start, hold KNOB BANK and REC while switching on (USB download mode) and install from the computer.

## 2027-01-01: versions, kept knobs, the build, best ranges (not flashed, heard by nobody)
What the owner asked for: the sound design and arrangement guides carried out to the full in patches, parameters and sweet spots, more patches without confusion, obvious improvements of the screen, and the last four knobs free for any control until they are cleared.

**What is new on the keyboard**
- Every one of the 64 sounds and 16 kits has four versions: PLAIN (the sound as it was, bit for bit), SOFT, HARD, WILD. Under PATCH the same pad again gives the next one. PATCH and K2 (ENERGY) moves all four sounds and the kit together. What stands on the panel stays, the twelve values inside go to the new version's.
- PSY has four kits now: TAIL, LONG KICK and BREATH stand beside DRY.
- Any control can be kept on knobs 5 to 8: hold its button, pad or drum key, turn it, tap KNOB BANK (on KNOB BANK's own page FADER BANK). The same again frees it, `<` with KNOB BANK frees all. Power-off, CLEAR ALL and loading a set free them; nothing of it is stored.
- KNOB BANK, K6 is BUILD: low end out, noise in, the last notes roll faster. The tap on KNOB BANK drops it.
- A knob of a sound shows its best range in green on the page of the moved control. It only shows; the knob does what it did.

**How the versions were made and judged**
- `listen/patch/versions_find.py` and `versions_kits.py` searched them under the gate of the patch bench, `table.py` writes them. All 192 and 48 pass the gate. `sweet.py` measured the best ranges: 12 knobs, 17 places, every sound and version.
- A blind judge told the versions of each sound apart from pictures and numbers, not by ear: 250 of 256 right. 17 that it sent back, or that left the key, were made anew. A second look at those found HARD versions whose extra treble lay only above 12 kHz, hiss in INHALE and SWEEP, and WILD ones off the key.
  The same faults are now rules of `versions_find.py` (`weak`): bite between 500 Hz and 5 kHz, nothing piled up above it, the held note on its key, no lost body. 27 more versions were made anew by them and pass the gate. The judge saw 26 of them as they are now and would ship all but one: it found INHALE HARD too close to PLAIN. INHALE and GLISS HARD were made once more after that and were not judged.
- Left as they are though they miss a rule of `weak`: THREE EDGES and BUBBLE HARD, STRUCK SOFT and the WILD of CHATTER, TICK, CHIRP, ROUND, HOLLOW, DEEP BANK, BUBBLE. No better one passed the gate, or the first judge had accepted them.
- DRY's open hat (about 15 kHz) and the plain INHALE, SWEEP and WASH (bright for pads) were named too and left as they are: they are the owner's own sounds.
- **Nobody has listened to any version.** PLAIN is there to compare with.

**The package to try: commit b115f62, run `firmware` 53142728102, artifact `firmware`, SHA-256 of `package.fwsc` 4ff1add6c64ae4c9074a8e6e628042c23601f7a24de9162f6514ef1334b414f9.** Not flashed. 69b0144 stays on the keyboard until the owner says so.
Stored sets of 69b0144 and later load: a set without a version is PLAIN.

**Checks on it**
- Green: `firmware` with `strengths`, `controls`, `screen`, `bounds`, `rig`, `wifi` (both builds). `sound` is red in random-0 only, as before (936 us in a made-up extreme scene, 903 before).
- Longest blocks of the heaviest play: 570.4 us on the first core and 493.6 on the second in PLAIN, 549.3 and 497.5 in the other strengths, of 600 and 520 allowed. `.data` and `.bss` 98,092 of 98,304 B: the next control needs room made first.
- `cases`, all, on the package of 56e1d2d (run 53130549312): 1,318 of 1,338 plays right. One fault of the firmware: with an MC-420, `<` did not bring freed knobs back. Repaired since (`macro_last`). The one required failure, delay-repeats-in-time, was the case's own: TALKER's slow sweep blurred the echo's start; the old and the new code give the same samples for it, and the case plays STAB now, right at four start times.
  The other failures turned on the start time in `probe` runs 53140173356 (cb5920a) and 53140403267 (56e1d2d), or are known from main, but for pitch-without-scale-lands-on-clean-intervals, seen once and not looked into. 
- `cases`, all, on the package offered (run 53145467532): 1,313 of 1,338 right, none of those that must pass failed. The kept knobs, the versions, ENERGY and BUILD are right in every setup.
  Wrong or not known there: tap-tempo, each-k7-at-arp-s, each-k6-at-fx-s-s and sixteen-notes-and-everything-on were played again in run 53154876296: all right at four start times but tap-tempo, right at two of four (99.9 read for 100, a beat 10 ms off); sixteen-notes had only run out of its machine's time.
  Not played again: each-k6-at-arp-s with an MC-420, the `-again` cases of K6 and K8 on a held pad, 3.0 and 4.2 dB apart where they must be alike, each right on 56e1d2d. Known from before: where-the-keys-go on the MC side, repeat-under-gate.
- PLAIN is the sound as it was: TALKER with its echo came out sample for sample the same from the code of 6f8a714 and from this one, on a computer.

**Also**
- Seven films are new or filmed again, on the branch `films`. `site/content/films.json` says which.
- The owner said yes on 1 January to offering b115f62 on the install page. It is the site's fourth package, copied unchanged from run 53142728102.
- `fit` in the other strengths is a job of its own now, one machine a family.

## 2027-01-01: four sounds on a pad (the package of 177c4a2, on the install page)
The owner said that four original sounds would be better than four intensities. SOFT, HARD and WILD are gone from the source; b115f62 on the install page still has them.

- Each of the 64 sound pads and 16 kit pads holds four different sounds or kits with names of their own. Under PATCH the same pad again gives the next one, after the fourth the first. PATCH and K2 is still ENERGY, as the owner asked, but no longer chooses versions: it leans on whatever is chosen, smoothly from calm to wild, all four sounds and the drums, and rests in the middle. K3 is the same as a switch, as the owner asked too: SOFT, MEDIUM, HARD for everything, the moment it is turned.
- ENERGY works on top of the knobs (`rig_energy`, `snd_drums_energy`): the knobs keep their places, and the middle is the sound bit for bit. Each sound leans only inside its measured best ranges. Measured on all 256: both ends are clearly another tone, and louder or fainter by less than 4 dB (`listen/patch/energy.py`).
- The PATCH page names the four of the pad in hand under its header and lights the one that plays.
- The next kit brings its own echo, rumble, pump and spring. What the hand has turned stays.
- The numbers did not change (base + 100 * place), so sets stored with b115f62 load, but a stored SOFT, HARD or WILD plays the second, third or fourth sound of its pad.
- The 192 new sounds and 48 new kits are in `listen/patch/more.json` and `more_kits.json`: for every value the span the guide gives and the page it comes from. All 256 and 64 pass the gate side by side, and `guide.py` finds none outside the guide. One bass (SWAMP STEP, 2.5 dB up) and four drums (WORN TAPE, BAMBOO GATE, FOREST FLOOR, FRESH SNOW) were mended after they were joined.
- K3 is the 129th job. ENERGY STEP is not stored and takes no key, so `JOB_ROOM` stays 128 for what is; the next job that a set must hold needs more room first.
- Time: OFF BEAT opens its throat wider than the plain one did, and above its own range its first 9 ms were drawn at the full rate. With 13 notes and 12 drums that made the second core 520.1 us of 520 (run 53207118545). Its `full` is 126 now, half the rate from the first sample: no change up to F sharp 2, under 1 dB below 9 kHz above it. Small stab jobs last did not help (run 53210118873) and was taken back.
- Cases: 39 of them leaned on what the old sounds did (a snare with no kick bands, a stab with little top, a pad that stands still). They now choose a sound or kit that carries what they listen for (`sounds.tsv`, `given.case`). Four ask another way: FILTER of OFF BEAT half an octave instead of a whole one, CRUSH 0.2 instead of 0.5, the sus chord by its notes alone, a shortened kick by how the level moves. ACCENT looked weaker in the cases than one build before; measured on three packages (53222088538, 53222103860, 53222118670) it is the same within 0.1 dB, and what differed was the chance in TALKER and in the noise of the hat without any accent.
- The package: commit 177c4a2, run `firmware` 53212715376, artifact `firmware`, SHA-256 of `package.fwsc` c23edeb0e95eda8d4c52962d960dfcabb34502be1e4c7504d7efa54f630eaec1. Not flashed, not listened to. The owner said yes on 2 January to offering it: it is the fifth package of the install page, copied unchanged from that run.
- Green on it or its sources: `firmware` with all sixteen fourths, `wifi` (53212719671), `bounds` (53212728178), `controls` (53214217819), `screen` (53214215467), `rig` (53214220373). `sound` is red in random-0 only, as before (53212723855).
- Longest blocks of the heaviest play: 589.2 us on the first core and 503.2 on the second, of 600 and 520 allowed; over eight start points the first core took 514.6 to 585.4 (`phase` 53217289685). `.data` and `.bss` 98,204 of 98,304 B.
- `cases`, all, on the package (run 53216677468): 1,308 of 1,338 right, 9 not known, 21 wrong. Each was looked into and none is a fault of the firmware: the listener could not tell a drum of DRY apart from its neighbour, a soft accent from no hit, or a sound had too little of what was asked. With sounds and kits that carry it they are right (runs 53222805054, 53227327944, 53228265192, 53229143493). Not known still: drumming-through-a-tap and repeat-under-gate. Wrong still: where-the-keys-go on the MC side, as before.
- `listen` is red on one take as on the package before (53149331256, 53226782796): psydub holds one run of four equal samples at -16 dBFS, which is no clipping.
- Left to the owner: hearing it, flashing it, and the branch `carry-package`, which nothing uses.
- With SCALE off the PITCH knob counts every semitone and the sound takes the nearest clean interval, so the screen can say -6 while -7 sounds. So it was before; the case had stopped on -6. Landing the knob itself on clean intervals is one condition in `turn_places`.
