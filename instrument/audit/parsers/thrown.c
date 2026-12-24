/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static uint32_t full(void) { uint32_t n = 0; for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) n += loop_full(&in.loops.loop[pad]) != 0; return n; }
int main(void)
{
    uint32_t outside = 0, lost = 0, runs = 0;
    for (uint32_t ms = 500; ms <= 6000u; ms += 137u) {
        one_loop();
        instrument_pad(&in, 1, 100); wait(20); instrument_pad(&in, 1, 0);
        instrument_key(&in, 20, 100); wait(100); instrument_key(&in, 20, 0);
        wait(ms);
        instrument_key(&in, 22, 100); wait(60); instrument_key(&in, 22, 0);
        wait(30);
        undo(&in);
        wait(300);
        (void)pad_undo(&in, 1);
        wait(300);
        const loop_t *p = &in.loops.loop[1];
        if (!loop_full(p)) continue;
        runs++;
        uint32_t past = 0, there = full();
        for (uint32_t n = in.loops.chain[p->chain].head; n != NO_NOTE; n = in.loops.note[n].next) if (in.loops.note[n].at >= p->content) past = in.loops.note[n].at;
        outside += past != 0;
        stores();
        loads();
        wait(100);
        if (full() == there && in.notice != SAYS_FULL) continue;
        if (lost++ < 4u) printf("take of %u ms thrown and brought back: a note at %u in a loop of %u ticks; stored, loaded: %u of %u loops, notice %u\n", ms + 230u, past, p->content, full(), there, in.notice);
    }
    printf("%u takes, %u with a note past their end, %u sets that do not load\n", runs, outside, lost);
    told("a take thrown and brought back has its notes inside its length", runs && !outside);
    told("a set with such a take loads", runs && !lost);
    return wrong != 0;
}
