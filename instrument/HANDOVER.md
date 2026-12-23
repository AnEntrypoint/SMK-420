# Hand-over, 2026-12-23

**Where:** the base is Melodee nightly 2.0 (Skiff 2.8 is the fallback). Only one question is open now: does it carry the final control map
(`/data/workspace/hyperagent/specs/smk37-quality-of-life.md`, section 12)? Four sounds in hand (bass, lead, stab, pad) and drums, 12 drums,
16 loops, caught moves per sound, 1.3 s delay, reverb, ducking, one Bluetooth link and USB audio, no missed audio block in strict timing.
And: can the keyboard read a hold button, a low key and a knob together with several keys down?

**Proven**
- `instrument/controls`: fine values from encoders, faders, wheels and holds with one owner; host tests pass (2.4 million checks).
- In fm1-emu with a sibling, SMK-dee 1.6.1 (repository smk-dee-mc420, run 51305038467): update from stock V016 and back works; the released
  SMK-dee 1.6.1 ERASES 0xC0000 and 0xC1000 (calibration) once 32 project sectors are full; stock V016 erases 0xC0000-0xC2FFF at its own first
  start; an encoder read upstream's way loses steps above 3 turns a second and all of them above 4.5.

**Not proven:** everything about this repository's own package: see the newest `firmware` run in Actions.

**Next steps, in order:** 1. fit numbers from the build log. 2. strict load with five sounding parts. 3. Skiff's numbers beside them. 4. verdict.
After that: writes and base state, sound, page in a browser (branch `page-in-work`), Bluetooth proof; each has a paragraph of goals in AGENTS.md
of the hyperagent spec files. Four helpers were started on these and stopped the same day; only `firmware/src/sound_controls.h` and
`instrument/page` came of it.
