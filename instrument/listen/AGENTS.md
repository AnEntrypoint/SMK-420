# Listening to the SMK-420

The SMK-420, our firmware, plays four pieces (techno 135, psytrance 145, dub techno 122, psydub 95) and is measured beside FMini-1, the reference for the sound.

- `scores/songs.py` the notes, the same ones FMini-1 played. `scores/rig_score.py` our sounds, sends and moves for them.
- `rig/` plays the scores straight through `instrument/sound/rig.h` (workflow `rig`, about two minutes, no firmware): for work on the sound.
- `scores/own.py` plays them by USB MIDI on the newest package with `smk37` (workflow `listen`, after every `firmware` run), a
  scale on every pitched part and the last four techno bars in strict timing with USB audio. Channels 1 to 4 are bass, lead, stab, pad; 5 the drums from note 36.
- `scores/parts.py` plays every part of every piece alone, bars 9 to 12 (`gh workflow run listen.yml -f score=parts`, `-f score=demos` for the patterns, `-f score=everything` for all of it in one run; each has its own artifact), for the site.
- `scores/demos.py` plays six short patterns, one for each style. Before every piece `own.set_up` taps the tempo on GLOBE, calls the style's moment (PATCH and a low
  key), which brings its ducking and rumble too, and sets the KEYS and DRUMS faders, as a player would.
- `run.py` plays two takes at once on this computer, where memory is short, and one for each processor in Actions; `PLAYERS` changes it.
- `check.py` decides: peak, flat tops (the round crest of a quiet bass repeats a 16-bit value too, so a cut also needs a step beside it), clicks away from notes, tuning within 6 cents (stab and pad have detuned voices that beat: 15 for a note, 4 on average), silence at the end, missed audio blocks, USB gaps. `check_test.py` tests it.
- The pad's scale is played after PATCH and the fourth low key, whose pad has a pitch. The pad heard at power-on is INHALE, a breath
  through a band with 15 semitones of detune, so no note of it can be measured (run 52685422492 read -60 to +46 cents).
- `reference.json` is FMini-1 2.6.0 Elite, its layered recordings: loudness as it left the keyboard, bands against its own loudness.
- The keyboard plays 44117.65 samples a second; `smk37` writes that rate into its files.
- `loud.py` measures loudness and writes Opus without ffmpeg, so `rig/run.py`, `run.py` and `waves.py` run anywhere with numpy, scipy and soundfile.
- `files/*.opus` in the artifacts are for the ears, all at -18 LUFS; the `.mp3` beside each is for telephones that do not play Opus.
- A cancelled `firmware` run also starts `listen`; it gets a concurrency group of its own, so that it cannot stop one that plays.
