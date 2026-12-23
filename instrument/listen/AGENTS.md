# Listening

Our firmware plays four pieces (techno 135, psytrance 145, dub techno 122, psydub 95) and is measured beside FMini-1, the sound the owner likes best.

- `scores/songs.py` the notes, the same ones FMini-1 played. `scores/rig_score.py` our sounds, sends and moves for them.
- `rig/` plays the scores straight through `instrument/sound/rig.h` (workflow `rig`, about two minutes, no firmware): for work on the sound.
- `scores/own.py` plays them by USB MIDI on the newest package in fm1-emu (workflow `listen`, after every `firmware` run), with the power-on sounds, a
  scale on every pitched part and the last four techno bars in strict timing with USB audio. Channels 1 to 4 are bass, lead, stab, pad; 5 the drums from note 36.
- `check.py` decides: peak, flat tops, clicks away from notes, tuning within 6 cents (stab and pad have detuned voices that beat: 15 for a note, 4 on average), silence at the end, missed audio blocks, USB gaps. `check_test.py` tests it.
- `reference.json` is FMini-1 2.6.0 Elite, its layered recordings: loudness as it left the keyboard, bands against its own loudness.
- The emulator's sample rate is 44117.65 Hz: recordings read 0.7 cents flat.
- `files/*.opus` in the artifacts are for the ears, all at -18 LUFS.
