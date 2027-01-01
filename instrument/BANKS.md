# PAGE_PARA banks

Each of the 64 passed sounds (numbers 25 to 88) owns the twelve jobs of the held
PARA page and the SMK PARA station: K1 to K8 and F1 to F4. `controls/banks.h`
holds the table; `controls/map.h` looks it up by sound number. Sounds without a
row (the 24 old start sounds) keep the generic PAGE_PARA map, and the MC-420
side with BT lit keeps its own generic synth pages. Fixed K1 to K8, fixed
faders, FX, KNOB BANK, PATCH, SEQ and the low-key moves and waves are unchanged.
The second to fourth sound of a pad have twelve controls of their own too: `listen/patch/table.py` (`bank_of`) picks them from what the patch uses, mouth first, then glide, FM, squelch, bend, movement, and writes them into `SND_PASSED_BANKS`. An entry in `more.json` with a `bank` of twelve job names overrules it. The table below holds the first sounds, chosen by hand.

A bank job starts at the sound's own value: `sound_base` normalises the patch
field into the job's range, so turning away from zero or from the patch value
is an audible change and `<` + PARA resets the whole bank to base. Every job in
a bank is inside the sound, repeats with the loop where the job has repeats,
and is stored per sound like the generic inside jobs.

## New jobs and ranges

| Job | Range | Patch field | Sweet spots |
| --- | --- | --- | --- |
| KEY TRACK | -2 to +2 | track / 2 | 0.1 to 0.6, negative for falling filter |
| OPEN ATTACK | 1 ms to 4.1 s | open_attack | 1 to 20 ms pluck, 0.2 to 2 s pad |
| OPEN DECAY | 5 ms to 10.2 s | open_decay | 0.1 to 0.5 s stab, 2 to 6 s pad |
| OPEN SUS | 0 to 100 % | open_sustain | 0.2 to 0.8 |
| PRESS | 0 to 100 % | press | 0.4 to 1 |
| STRIKE | 0 to 100 % | strike | 0.5 to 1 for transient bite |
| PUFF | 0 to 100 % | puff | 0.5 to 1 noisy attack |
| BEND TIME | 0.5 ms to 2.05 s | bend_time | 15 to 100 ms bass, 0.2 to 0.6 s siren |
| BAND | 0 to 100 % | band | 0.25 to 0.8 band-pass ladder |
| SQUELCH | 0 to 100 % | squelch | 0.25 to 0.5 rubber resonance |
| SQUELCH T | 0.5 ms to 2.05 s | squelch_time | 50 to 300 ms twang, 1 to 1.5 s fade |
| VARY | 0 to 100 % | vary | 0.3 to 0.8 per-note variation |
| WANDER | 0 to 48 semitones | wander / 48 | 1 to 9 subtle, 34 huge drift |
| WANDER RATE | 0.05 to 12.8 Hz | wander_speed | 0.3 to 2 Hz slow, 4 to 7 Hz fast |
| GROW | 0 to 8 s | grow | 0.5 to 2 s swell, 5 to 7 s build |
| UNEVEN | 0 to 100 % | uneven | 0.3 to 0.5 staggered voices |
| VOWEL | 0 to 100 % | vowel | 0.4 to 0.85 formant voice |
| MOUTH 1/2 | 0 to 132 note | mouth[0..1] | 58 to 84 |
| TO MTH1/2 | 0 to 132 note | mouth_to[0..1] | 64 to 104 |
| MTH TIME | 0.5 ms to 20 s | mouth_time | 0.1 to 1 s speech, 3 to 20 s morph |
| MTH MOVE | 0 to 100 % | motion_mouth | 0.08 to 0.9 wave mouth travel |
| BEATS | 16 places FREE to 16 | beats | 1/4 to 2 beat cycle |
| DIRT | 0 to 100 % | dirt | 0.2 to 0.6 clipped dirt |
| RESTART | ON/OFF | restart | ON for phase-aligned hits |
| SUB DOWN | ON/OFF | sub_down | ON for half-time sub |

## Catalog blueprints

| Blueprint | SMK engine realisation and bank home |
| --- | --- |
| P-01 modal pluck | Band-pass ladder with STRIKE, PUFF, BEND TIME, KEY TRACK and short decay; 34 STRUCK, 64 PLUCK, 80 TINE, 84 SOFT PLUCK |
| P-02 comb pluck/drone | Band and decay plus OPEN ATTACK/DECAY; 34 STRUCK, 38 SLOW BLOCK, 53 DEEP BANK, 69 LAST CHORD |
| P-03 spectral pad | Slow OPEN env, MOTION/SPEED/BEATS and BAND; 37 to 40, 53 to 56, 69 to 72, 85 to 88 |
| P-04 acid filter lead | GLIDE, BAND, SQUELCH, SQUELCH T, ENVELOPE, VARY, WANDER; 30 GLISS, 45 SCOOPED, 46 DUB REED, 47 DELAY WHIP |
| P-05 hertz microsound | SPEED/BEATS, VARY, short ATTACK/DECAY, BAND; 28 ELASTIC, 31 TICK, 48 CHIRP |
| P-06 granular cloud | SPEED/BEATS, WIDTH, VARY, WANDER, OPEN env; 37 INHALE, 39 SWEEP, 40 WASH, 55 DUB VEIL, 87 DUST |
| P-07 generative vocal chop | VOWEL, MOUTH 1/2 to TO MTH 1/2, MTH TIME/MOVE, GLIDE; 29 TALKER, 32 CHATTER, 41 ROUND SINGER, 70 WEATHER, 73 SINGING, 79 VOICE |
| P-08 staggered cloud pad | WIDTH, UNEVEN, MOTION, OPEN/amp envelope, GROW; 38 SLOW BLOCK, 40 WASH, 49 DUB ORGAN, 69 LAST CHORD, 85 STRINGS, 88 SLOW BUILD |
| P-09 vocal glitch chain | Workflow: NOTE REPEAT, ARP, SEQ and FX throws with the bank SPEED/BEATS/GLIDE; vocal sounds above |
| P-10 rubber squelch | BEND TIME, BAND, SQUELCH, SQUELCH T, PRESS, OPEN env; 26 BUNGEE, 35 SIDESTEP, 45 SCOOPED, 58 PLUMB, 76 SKIN NOTE |
| P-11 bass-locked squelch | GLIDE/POLY, BEND TIME, BAND, SQUELCH, PRESS, VARY; 26 BUNGEE, 43 LOW TIDE, 46 DUB REED, 58 PLUMB |
| P-12 bitcrusher formant | VOWEL/MOUTH/MTH MOVE, SQUELCH, BAND, BEND TIME; 31 TICK, 36 BLOB, 62 REED, 63 CELLS, 65 CHOP, 66 BUBBLE, 72 EDGE |
| P-13 percussion loop generator | Workflow: SEQ/loops/NOTE REPEAT and FADER BANK; short bank env on 25 OFF BEAT, 31 TICK, 48 CHIRP, 82 SHORT PAIR |
| P-14 dark chord stab | CHORD INVERSION/SPREAD plus short env, OPEN env, BAND, SQUELCH; 33, 35, 49 to 52, 67, 68, 69, 81, 82, 83 |
| P-15 stacked FM/PM | BITE, INTERVAL, WIDTH, ENVELOPE, PRESS, STRIKE; 50 CLAV COMP, 52 SKANK, 78 OCTAVES, 80 TINE, 81 WORN KEYS |
| P-16 quantized slide lead | GLIDE, BEND TIME, BAND, SQUELCH, WANDER, short env; 30 GLISS, 45 SCOOPED, 46 DUB REED, 47 DELAY WHIP, 62 REED, 77 FAR HORN |
| P-17 sync lead and twin | BITE (sync), WIDTH, INTERVAL, PRESS, STRIKE, OPEN env; 35 SIDESTEP, 68 THROWN, 78 OCTAVES, 80 TINE, 83 WIDE STAB |
| P-18 glide unison lead | GLIDE, BEND TIME, WIDTH, OPEN ATTACK/DECAY, GROW; 61 SIREN, 77 FAR HORN, 79 VOICE |
| P-19 WAIO stepped arp | Workflow: ARP/SEQ/REPEAT plus gradual filter and GLIDE/BEATS on the lead banks |
| P-20 acid pluck resonance | SQUELCH, SQUELCH T, ENVELOPE, BAND, short OPEN env; 30 GLISS, 31 TICK, 33 REED GATE, 45 SCOOPED, 46 DUB REED, 84 SOFT PLUCK |
| P-21 lead atlas | Covered by P-04, P-15, P-16, P-17, P-18 banks above |
| P-22 three-lane kick | Drum kits and kit automation (not sound banks); bass banks carry PRESS/STRIKE/BEND TIME/SUB DOWN counterparts |
| P-23 phase-aligned bass | PRESS, STRIKE, BEND TIME, TRACK, OPEN env, SUB DOWN, RESTART; 25, 26, 27, 28, 42, 43, 44, 57, 59, 60, 74, 75, 76 |
| P-24 rising square-saw bass | TRACK, PRESS, BEND TIME, OPEN DECAY, MOTION/SPEED, DIRT, VARY; 27, 28, 57, 59, 74 |
| P-25 frozen resonator | Workflow: FX PHASER/WARBLE/TAIL/FEEDBACK and MOD_RATE; slow pad banks feed it with OPEN env and WANDER |
| P-26 reverb-bus rig | Workflow: FX throw/freeze, FADER BANK levels and KNOB BANK; bank keeps dry sound shaping separate |
| P-27 dual sequenced CV | Workflow: SEQ/ARP/SCALE/CHORD with SPEED/BEATS/GLIDE; 53, 54, 56, 60, 70 |

## Per-sound banks

K1-K8 then F1-F4 as in `controls/banks.h`.

| No | Sound | Blueprint | Focus and sweet spots |
| --- | --- | --- | --- |
| 25 | OFF BEAT | P-23 | GLIDE/BEND/PRESS/STRIKE/TRACK/OPEN DECAY/MOTION/SPEED; ADSR. Release 25 ms, bend 30 ms |
| 26 | BUNGEE | P-10/P-23 | BEND/BAND/SQUELCH/SQUELCH T/OPEN ATK/DECAY/MOTION/PRESS; ADSR. Squelch 0.35 at 180 ms |
| 27 | THREE EDGES | P-23/P-24 | BEND/PRESS/TRACK/OPEN DECAY/VARY/MOTION/SPEED/DIRT; ADSR. Vary 0.3 |
| 28 | ELASTIC | P-23/P-24 | GLIDE/BEND/PRESS/TRACK/OPEN ATK/DECAY/MOTION/SPEED; ADSR. Random wave and motion 0.7 |
| 29 | TALKER | P-07/P-12 | VOWEL/MOUTH 1/MOUTH 2/TO MTH 1/TO MTH 2/MTH MOVE/MTH TIME/BEATS; ADSR. Vowel 0.85, mouth 61/97 to 74/80 |
| 30 | GLISS | P-16/P-04 | GLIDE/BEND/BAND/SQUELCH/SQUELCH T/OPEN DECAY/MOTION/SPEED; ADSR. Band 0.65, glide 0 |
| 31 | TICK | P-12/P-20 | BEND/BAND/SQUELCH/SQUELCH T/VOWEL/MOUTH 1/MOUTH 2/MTH MOVE; ADSR. 6 to 10 ms squelch |
| 32 | CHATTER | P-07/P-12 | VOWEL/MOUTHS/MTH MOVE/MTH TIME/BAND; ATK/DEC/BEATS/REL. Beats 1/4, mouth 83/90 to 66/102 |
| 33 | REED GATE | P-01/P-02 | BAND/TRACK/PRESS/STRIKE/SQUELCH/SQUELCH T/OPEN DECAY/VARY; ADSR. Band 0.55 random wave |
| 34 | STRUCK | P-01/P-02 | TRACK/BAND/PRESS/STRIKE/PUFF/BEND T/INTERVAL/VARY; ADSR. Puff and strike 1 |
| 35 | SIDESTEP | P-01/P-14 | PRESS/STRIKE/PUFF/SQUELCH/SQUELCH T/TRACK/INTERVAL/BAND; ADSR. Interval 7 |
| 36 | BLOB | P-12/P-20 | VOWEL/MOUTHS/MTH MOVE/BAND/SQUELCH; ATK/DEC/MTH TIME/REL. Mouth 62/81 to 78/86 |
| 37 | INHALE | P-03/P-06 | WIDTH/MOTION/SPEED/BEATS/BAND/ENVELOPE/WANDER/VARY; ATK/REL/OPEN ATK/DEC. Beats 1/8 |
| 38 | SLOW BLOCK | P-08/P-02 | WIDTH/UNEVEN/MOTION/SPEED/ENVELOPE/TRACK/PRESS/STRIKE; OPEN ATK/DEC/DEC/REL. Uneven 0.6 |
| 39 | SWEEP | P-03/P-06 | WIDTH/MOTION/SPEED/BEATS/ENVELOPE/BAND/WANDER/DRIFT; ATK/REL/OPEN ATK/DEC. Beats 8 |
| 40 | WASH | P-03/P-08 | WIDTH/MOTION/SPEED/BEATS/BAND/WANDER/DRIFT/VARY; ATK/REL/OPEN ATK/DEC. Beats 16, motion 0.85 |
| 41 | ROUND SINGER | P-07/P-12 | VOWEL/MOUTHS/MTH MOVE/MTH TIME/GLIDE; ATK/DEC/GROW/REL. Mouth 58/72 to 64/80, grow 0.4 s |
| 42 | DEEP REST | P-23 | OPEN ATK/DEC/SUS/MOTION/SPEED/BEATS/PRESS/STRIKE; ADSR. Open 150 ms to 300 ms |
| 43 | LOW TIDE | P-23 | BEND/PRESS/STRIKE/INTERVAL/OPEN DECAY/MOTION/SPEED/GROW; ADSR. Grow 0.5 s |
| 44 | FALLING | P-23/P-24 | BEND/PRESS/STRIKE/TRACK/OPEN DECAY/MOTION/WANDER/VARY; ADSR. Wander 6 |
| 45 | SCOOPED | P-16/P-20 | GLIDE/BEND/PUFF/BAND/SQUELCH/SQUELCH T/GROW/WANDER; ATK/DEC/OPEN DECAY/REL. Bend 420 ms, grow 0.9 s |
| 46 | DUB REED | P-16/P-10 | GLIDE/BEND/BAND/SQUELCH/SQUELCH T/PUFF/GROW/WANDER; ADSR. Grow 0.8 s |
| 47 | DELAY WHIP | P-16/P-04 | GLIDE/BAND/SQUELCH/SQUELCH T/MOTION/SPEED/WANDER/DRIFT; ADSR. Wander 8, drift 5 Hz |
| 48 | CHIRP | P-05/P-20 | BEND/PRESS/STRIKE/MOTION/SPEED/VARY/GROW/BAND; ADSR. Bend 450 ms, speed 23 |
| 49 | DUB ORGAN | P-14/P-08 | WIDTH/UNEVEN/MOTION/SPEED/INTERVAL/GROW/WANDER/DRIFT; ADSR. Uneven 0.5, interval 12 |
| 50 | CLAV COMP | P-01/P-14 | TRACK/PRESS/STRIKE/INTERVAL/UNEVEN/VARY/WANDER/DRIFT; ADSR. Uneven 0.2, interval 7 |
| 51 | ORGAN BUBBLE | P-14/P-15 | WIDTH/UNEVEN/INTERVAL/BAND/PRESS/STRIKE/WANDER/DRIFT; ADSR. Interval 12, uneven 0.35 |
| 52 | SKANK | P-14/P-15 | WIDTH/UNEVEN/INTERVAL/MOTION/SPEED/VARY/WANDER/DRIFT; ADSR. Uneven 0.6, vary 0.8 |
| 53 | DEEP BANK | P-03/P-15 | WIDTH/MOTION/SPEED/BEATS/INTERVAL/ENVELOPE/GROW/WANDER; ADSR. Interval 12, beats 2 |
| 54 | STEPPING | P-03/P-08 | WIDTH/MOTION/SPEED/ENVELOPE/OPEN ATK/DECAY/WANDER/VARY; ADSR. Open 800 ms to 600 ms |
| 55 | DUB VEIL | P-03/P-06 | WIDTH/MOTION/SPEED/BEATS/INTERVAL/PUFF/WANDER/DRIFT; ATK/REL/OPEN ATK/DEC. Puff 0.7, beats 2 |
| 56 | ORGAN BED | P-03/P-15 | WIDTH/MOTION/SPEED/BEATS/INTERVAL/ENVELOPE/WANDER/OPEN SUS; ATK/DEC/REL/OPEN DEC. Beats 8 |
| 57 | ROUND | P-23/P-24 | PRESS/STRIKE/BEND/TRACK/DIRT/OPEN ATK/DECAY/VARY; ADSR. Dirt 0.2 to 0.4 adds grit |
| 58 | PLUMB | P-10/P-23 | BEND/PRESS/STRIKE/PUFF/TRACK/OPEN ATK/DECAY/VARY; ADSR. Bend 40 ms, puff 1 |
| 59 | HOLLOW | P-24 | BEND/PRESS/TRACK/OPEN DECAY/MOTION/SPEED/VARY/DIRT; ADSR. Dirt 0.3, pulse width 0.5 |
| 60 | SLIDER | P-23/P-18 | GLIDE/PRESS/TRACK/OPEN DECAY/MOTION/SPEED/BEATS/VARY; ADSR. Glide 0.32, beats 1/4 |
| 61 | SIREN | P-18 | BEND/PRESS/STRIKE/TRACK/OPEN ATK/DECAY/MOTION/GROW; ADSR. Bend 620 ms, grow 1.5 s |
| 62 | REED | P-16/P-12 | BAND/SQUELCH/SQUELCH T/WANDER/DRIFT/GROW/BEND/VOWEL; ADSR. Wander 9, drift 1.7 Hz |
| 63 | CELLS | P-12/P-15 | VOWEL/MOUTHS/MTH MOVE/BAND/SQUELCH; ATK/DEC/MTH TIME/REL. Mouth 72/88 to 83/103 |
| 64 | PLUCK | P-01/P-02 | TRACK/BAND/PRESS/STRIKE/PUFF/BEND/INTERVAL/SUB DOWN; ADSR. Puff 1, interval 5.17 |
| 65 | CHOP | P-14/P-12 | VOWEL/MOUTHS/MTH MOVE/BAND/UNEVEN; ATK/DEC/MTH TIME/REL. Vowel 0 to 0.5 opens formants |
| 66 | BUBBLE | P-12/P-20 | VOWEL/MOUTHS/MTH MOVE/BAND/SQUELCH; ATK/DEC/MTH TIME/REL. Mouth 72/88 to 83/100 |
| 67 | DEAD STOP | P-14/P-17 | OPEN ATK/DEC/SUS/PRESS/TRACK/MOTION/SPEED/RESTART; ADSR. Open 210 ms, release 2 ms |
| 68 | THROWN | P-14/P-17 | OPEN ATK/DEC/PRESS/TRACK/MOTION/SPEED/SQUELCH/SQUELCH T; ADSR. Squelch time 0.5 s |
| 69 | LAST CHORD | P-14/P-08 | WIDTH/UNEVEN/MOTION/SPEED/ENVELOPE/OPEN ATK/DECAY/WANDER; ADSR. Uneven 0.6, wander 3 |
| 70 | WEATHER | P-03/P-07 | MOTION/SPEED/BEATS/BAND/VOWEL/MTH MOVE/WANDER/DRIFT; ATK/REL/MTH TIME/OPEN ATK. Wander 13.3, mouth time 20 s |
| 71 | HAZE | P-03/P-20 | MOTION/SPEED/ENVELOPE/SQUELCH/SQUELCH T/WANDER/DRIFT/BEND; ATK/DEC/OPEN ATK/REL. Squelch 1.5 s |
| 72 | EDGE | P-03/P-12 | WIDTH/MOTION/SPEED/BAND/SQUELCH/SQUELCH T/GROW/VOWEL; ATK/REL/OPEN ATK/DEC. Grow 5 s, open 800 ms |
| 73 | SINGING | P-07/P-12 | VOWEL/MOUTHS/MTH MOVE/MTH TIME/GLIDE; ADSR. Mouth 62/77 to 77/85 |
| 74 | GROUND | P-23/P-24 | PRESS/STRIKE/BEND/TRACK/GLIDE/OPEN ATK/DECAY/DIRT; ADSR. Press 0.5, bend 0.1 s |
| 75 | TWO FLOORS | P-23/P-24 | PRESS/TRACK/OPEN ATK/DEC/SUS/MOTION/SPEED/SUB DOWN; ADSR. Open decay 1.5 s, sub down ON |
| 76 | SKIN NOTE | P-22/P-10 | PRESS/PUFF/SQUELCH/SQUELCH T/BEND/TRACK/OPEN ATK/DECAY; ADSR. Squelch 0.3 at 400 ms |
| 77 | FAR HORN | P-16/P-18 | GLIDE/BEND/PRESS/TRACK/OPEN ATK/DECAY/MOTION/GROW; ADSR. Glide 0.12, grow 1.3 s |
| 78 | OCTAVES | P-15/P-17 | WIDTH/INTERVAL/ENVELOPE/BITE/MOTION/SPEED/PRESS/STRIKE; ADSR. Interval 12, bite 0.35 |
| 79 | VOICE | P-07/P-12 | VOWEL/MOUTHS/MTH TIME/MTH MOVE/GLIDE; ADSR. Mouth 77/86 to 62/77 over 5 s |
| 80 | TINE | P-15/P-01 | BITE/INTERVAL/WIDTH/ENVELOPE/PRESS/STRIKE/GROW/WANDER; ADSR. Ratio 2.996, grow 1 s |
| 81 | WORN KEYS | P-14/P-15 | WIDTH/PRESS/STRIKE/PUFF/TRACK/OPEN ATK/DECAY/VARY; ADSR. Interval 0.08, open decay 0.8 s |
| 82 | SHORT PAIR | P-14/P-13 | PRESS/TRACK/OPEN DECAY/INTERVAL/MOTION/SPEED/VARY/RESTART; ADSR. Interval 3.86, restart ON |
| 83 | WIDE STAB | P-14/P-17 | WIDTH/MOTION/SPEED/PRESS/TRACK/OPEN ATK/DECAY/VARY; ADSR. Motion 1, spread 0.97 |
| 84 | SOFT PLUCK | P-01/P-20 | PRESS/PUFF/SQUELCH/SQUELCH T/TRACK/OPEN ATK/DECAY/BAND; ADSR. Squelch 0.45 at 300 ms |
| 85 | STRINGS | P-03/P-08 | WIDTH/MOTION/SPEED/ENVELOPE/BAND/WANDER/DRIFT/GROW; ATK/REL/OPEN ATK/DEC. Open 2.2 s, grow 2.5 s |
| 86 | LOW ORGAN | P-03/P-15 | WIDTH/MOTION/SPEED/INTERVAL/ENVELOPE/OPEN ATK/DEC/SUS; ADSR. Interval 12, open sustain 0.45 |
| 87 | DUST | P-03/P-06 | WIDTH/MOTION/SPEED/BAND/ENVELOPE/WANDER/DRIFT/GROW; ATK/REL/OPEN ATK/DEC. Noise 0.45, grow 2 s |
| 88 | SLOW BUILD | P-03/P-08 | WIDTH/MOTION/SPEED/ENVELOPE/OPEN ATK/DECAY/GROW/WANDER; ADSR. Grow 7 s, motion open 30 |
