# Hand-over, 2026-12-23

What must be true at the end: `/data/workspace/hyperagent/specs/mc-420-smk37.md`. The exact map: `smk37-quality-of-life.md` beside it.

**What this is:** Melodee nightly 2.0 as the platform (Bluetooth, USB audio, controls, screen driver, storage driver, update path) with our own
sound (`instrument/sound`), loop player and control map (`instrument/controls`) and screen (`instrument/screen`).

**Proven**
- `instrument/controls`: fine values from encoders, faders, wheels and holds; the map as data; caught moves; clock, Start rules, key routes,
  ARP, REPEAT, scales and chords (host tests in `controls.yml`, with deliberate breaks in `breaks.txt`).
- Five parts inside the platform: 49,948 B flash and about 176 KB pool free. The platform's own synths took 3,314 us of the 2,902 us period
  and dropped notes (run 51319427302).
- Stock V016 erases 0xC0000-0xC2FFF at its own first start. An encoder read the platform's way loses steps above 3 turns a second and all of
  them above 4.5, so ours are read every frame by `reading.h`.

**Not proven**
- Our engine on the emulated keyboard: run 51321220151 did not link, "audio working arena below worst-case budget". No time per block yet.
- `loops.h`: see the newest `controls` run.
- `emu/src/bin/install.rs` (V016, ours, V016) is written and has not run.
- Nothing has run on a real keyboard.

**Next, in order**
1. `firmware/src/smk.c`: a unit of our own without the platform's synths, patterns, pages and autosave; then delete those from the tree.
2. Time per block with 13 notes and 12 drums, and key to sound for 32, 64 and 128 frames.
3. `controls/instrument.h`: the state of the whole instrument, which the screen, the lights and the case runner read.
4. The link in its final form (HELLO, BEAT, STATES, HOLDS, PENDING), STORE and the single writer, the whole test list with red proofs.
