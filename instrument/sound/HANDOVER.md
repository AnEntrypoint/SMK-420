# Hand-over: sound, 2026-12-23

**Done, host tests green:** pitched voice, 24 start sounds, 12 drums in 5 kits, rumble, tempo delay, reverb with freeze, one-knob filter, sends, drive,
limiter, ducking, and `rig.h` which joins them. `firmware/src/instrument.c` plays the rig in the audio interrupt (another agent's file).

**Size** (maker's compiler, -Os): 26,466 B code, 8,744 B constants. RAM: rig 10,232 B, reverb 16,538 B, tape 28,672 B or more.

**Cost on the chip:** not measured yet; see the newest `firmware` run.

**Not proven:** how any of it sounds. Listen to the artifact `waves` of the newest `sound` run: 24 sounds, 5 kits, 6 demo patterns.

**Not here yet, wanted by the control map:** phaser and flanger, crush, tape stop, gate, sweep and low cut as punch-ins, and the KNOB BANK's CLOUD, SCATTER
and SHIMMER. ROLL and RATE work on notes.

**Next:** 1. chip times against the aim (peak under 1,740 us of the 2,902 us for 128 frames, both cores). 2. corrections after listening. 3. the effects above.
