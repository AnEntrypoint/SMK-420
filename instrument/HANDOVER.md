# Hand-over, 2026-12-25

What the instrument must be: `AGENTS.md` beside this file. What was tried against it and what is still open in detail: [ANALYSIS.md](../ANALYSIS.md).
Nothing has run on a real keyboard, and nobody may flash it before the owner says so.

**Shown on GitHub Actions**
- Controls, screen, link, bounds and the emulated rig: green; each check has planted faults that it catches.
- Time: every set of the fit list under 445 us a block on the first core, the tightest 428.5 (run 51800896737). Idle keys cost nothing in the input scan.
- Storage: the model of STORE plays every scene with power cuts, 96 million comparisons, none wrong, and the proofs of the flash map hold (run 51799653438).
  Its scene S24 now also loads loops with values of their own and catches the two planted faults it had missed (run 51781564727).
- Stored sets, messages, UNDO and moves: the audit's own programs (`audit-parsers`) are green but for the one named below. On 25 December they led to repairs in
  UNDO after STOP and PLAY, PLAY after notes on ARP, low keys that choose, damaged sets, speeds held over PLAY, and the last bend of a full round.
- Random hands on the emulated keyboard (`smk37-emulator`, `random`): of 110 plays on 25 December 15 had finds. They led to repairs in UNDO after CLEAR ALL (a move that stood at STOP, a mute and a length
  that waited), the length of a late note on the glass, the FX lamp of a sound with its own echo, and in the player's own rules.
- Loops of the second core that end at a value read from memory (A75): none left (run 51758975907).
- Sounds: 64, and 13 kits, all in `sound/passed.h`.

**Red, and known**
- `sound`, job random-0: made-up extreme scenes take up to 903 us of 725. A set that dense loses notes by the rule for crowded blocks.
- `audit-static`, chip part: the owner's aim of 362 us (half of a block) is missed, 414.8 on the first core and 378.0 on the second;
  and hands with moves take 196 us in one block when the cache is emptied all the time.
- `smk37-emulator`, `random`: rarely an answer is a little late in a made-up scene: a key after 6.0 to 9.2 ms where 6 are allowed (linked to an MC-420, seeds 76816840022, 11653800007 and 11653820018),
  a pad's light after 67 ms where 60 are (seed 11653860020), and once two pads just erased still stood as being erased (seed 11653800021, setup K).
  One play had a late block, two missed by the converter, just after CLEAR ALL and < (seed 11653820037, setup K, run 51797116538). Causes not found.
- `audit-parsers`, `loops_model`: the plain model does not know that a note just struck by hand is left out in its first round. `loops_model_past` leaves that out and is green.

**Not judged, or changed since**
- The PSY kits TAIL, LONG KICK and BREATH were changed in 7a5ccf7 and have no verdict of the blind judge since. DEEP TINE and LOW ORGAN have none on record.
- DEEP REST, HALF TIME, ONE DROP, WORN TAPE and SPARSE changed a little after they passed.
- CELLS, BUBBLE and LAST CHORD were sent back by the owner's ear in 2bc6e69, made anew and passed in ce88708. The owner has not heard the new ones.
- The judge needs the bench key, so it runs on the owner's computer.

**Only the keyboard can show**
- The first install, the way back to V016, both ways into download mode (A38, A39, A79), the real rate of misreads of the second core (A41, A75), brightness of the pads.

**Next, in order**
1. The verdicts named above, then an own listen to the three new sounds and to a dense set.
2. `audit-flash` with all its jobs on the package that is to be installed.
3. The restore rehearsed on the keyboard with the owner's own backup, before the first install.
4. The aim of 362 us.
