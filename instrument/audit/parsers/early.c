/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static uint32_t hits(uint32_t pad, uint32_t *length)
{
    uint32_t count = 0;
    const loop_t *p = &in.loops.loop[pad];
    if (p->chain == NO_CHAIN) return 0;
    for (uint32_t n = in.loops.chain[p->chain].head; n != NO_NOTE; n = in.loops.note[n].next) if (in.loops.note[n].velocity) { count++; *length = in.loops.note[n].length; }
    return count;
}
int main(void)
{
    static const uint32_t BEFORE[] = {1, 5, 20, 40, 55, 66, 90, 200}, LONG[] = {4, 20, 50, 120, 300}, KEY[] = {2, 20};
    uint32_t missing = 0, extra = 0, unlike = 0, hang = 0, twice = 0, taken = 0;
    for (uint32_t first = 0; first < 2u; first++) for (uint32_t k = 0; k < 2u; k++) for (uint32_t b = 0; b < 8u; b++) for (uint32_t l = 0; l < 5u; l++) {
        if (first) { memset(stub_chip, 0xFF, sizeof stub_chip); power_on(); wait(500); } else one_loop();
        uint32_t pad = first ? 0u : 1u, before = BEFORE[b], how_long = LONG[l], length = 0, at = 0;
        instrument_key(&in, KEY[k], 100);
        int down = 1;
        if (how_long < before) { wait(how_long); instrument_key(&in, KEY[k], 0); down = 0; at = how_long; }
        wait(before - at);
        instrument_pad(&in, pad, 100);
        if (down) { wait(how_long - before + 1u); instrument_key(&in, KEY[k], 0); }
        wait(20);
        instrument_pad(&in, pad, 0);
        wait(2000);
        instrument_pad(&in, pad, 100); wait(20); instrument_pad(&in, pad, 0);
        wait(300);
        uint32_t there = hits(pad, &length), wants = before <= 60u;
        if (before <= 60u || !first) {
            missing += there < wants;
            extra += there > wants;
            if (there != wants && missing + extra < 6u) printf("%s take, key %u struck %u ms before the pad for %u ms: %u hits in the loop\n", first ? "first" : "later", KEY[k], before, how_long, there);
        }
        taken += there;
        if (there && loop_full(&in.loops.loop[pad])) {
            uint32_t whole = first ? how_long * in.loops.loop[pad].content / 2020u : how_long * (in.beat.bpm / 1000u) * 960u / 60000u, least = down ? whole * (how_long > before ? how_long - before : 0u) / how_long : whole;
            if (length > whole * 3u / 2u + 40u || length + 40u < least / 2u) { if (unlike++ < 6u) printf("%s take, key %u struck %u ms before the pad for %u ms: %u ticks long, played %u\n", first ? "first" : "later", KEY[k], before, how_long, length, whole); }
        }
        loops_stop(&in.loops, instrument_tick(&in));
        wait(200);
        for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) hang += rig.part[s].voices[v].gate != 0;
        hang += in.loops.soundings;
    }
    for (uint32_t gap = 2; gap <= 50u; gap += 12u) for (uint32_t before = 5; before <= 40u; before += 7u) {
        one_loop();
        uint32_t length = 0;
        instrument_pad(&in, 1, 100); wait(20); instrument_pad(&in, 1, 0);
        wait(1500);
        instrument_key(&in, 2, 100); wait(3); instrument_key(&in, 2, 0);
        wait(before);
        instrument_pad(&in, 1, 100); wait(gap); instrument_pad(&in, 1, 0);
        instrument_pad(&in, 2, 100); wait(20); instrument_pad(&in, 2, 0);
        wait(2000);
        instrument_pad(&in, 2, 100); wait(20); instrument_pad(&in, 2, 0);
        wait(300);
        uint32_t one = hits(1, &length), two = hits(2, &length);
        if (one + two != 1u && twice++ < 4u) printf("struck %u ms before the pad that ends a take, the next take %u ms later: %u hits in the first, %u in the second\n", before + 3u, gap, one, two);
    }
    printf("%u hits taken, %u missing, %u too many, %u of another length, %u hanging, %u in two takes or none\n", taken, missing, extra, unlike, hang, twice);
    told("a hit just before the pad is in the take once", !missing && !extra && taken);
    told("such a hit is as long as it was played", !unlike);
    told("nothing of it hangs", !hang);
    told("a hit before the pad that ends a take is in one take only", !twice);
    return wrong != 0;
}
