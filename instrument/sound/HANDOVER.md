# Hand-over: sound, 2026-12-23

**Done, host tests green** (run 51327350207 of `sound`): pitched voice with 24 start sounds and motion, 12 drums in 5 kits, rumble, tempo delay, reverb with
freeze, one-knob filter, sends, drive, limiter, ducking, phaser, flanger, crush, cloud, shimmer, noise, gate, pump, throws, low cut, sweep, tape stop,
separate levels for live and loops, and `rig.h` which joins them. `firmware/src/instrument.c` plays the rig in the audio interrupt.

**Size** (maker's compiler, -Os): 32,948 B code, 9,300 B constants. RAM: rig 18,064 B, reverb 16,538 B, tape 66,400 B in the firmware.

**Host cycles per 32 frames, to rank only:** 13 notes, 12 drums and every send about 148,000 on average: pad 37,000 (5 notes), drums 41,000,
stab 26,000 (4), bass 13,000 (2), lead 13,000 (2), mix 10,000. PAD, BASS and LEAD against DRUMS and STAB splits it nearly evenly.

**Not proven:** the time on the chip (the `firmware` workflow prints it once the package links), and how any of it sounds. Listen to the artifact
`waves` of the newest `sound` run: 24 sounds, 5 kits, 6 demo patterns.

**Where the sequencer has to act, not the sound:** ROLL, SCATTER, repeats, the pulses of REPEAT and ARP.

**Next:** 1. chip times against the aim (peak under 1,740 us of 2,902 us for 128 frames). If over: fewer oscillators in PAD, then -O2 on
`snd_voice_block` and `snd_drum_block`. 2. corrections after listening.
