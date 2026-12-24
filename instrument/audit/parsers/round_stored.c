/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
#include "lines_sound.h"
static uint32_t moves_on(void) { uint32_t on = 0; for (uint32_t n = 0; n < LINE_COUNT; n++) on += in.lines.line[n].state == LINE_ON && line_runs(&in.lines.line[n]); return on; }
static void turns_for(uint32_t control, uint32_t ms, uint32_t every) { for (uint32_t n = 0; n * every < ms; n++) { own_set(&in, NO_HOLD, control, (int32_t)((n * 700u) % (VALUE_TOP + 1))); wait(every); } wait(700); }
int main(void)
{
    static const uint32_t EVERY[] = {4, 9, 23, 60};
    uint32_t lost = 0, runs = 0;
    for (uint32_t e = 0; e < 4u; e++) for (uint32_t ms = 300; ms <= 5400u; ms += 300u) {
        one_loop();
        uint32_t period = loop_ticks(&in.loops.loop[0], loop_period(&in.loops.loop[0])) * 60000u / (960u * (in.beat.bpm / 100u));
        turns_for(K4, ms, EVERY[e]);
        turns_for(K5, 200, 20);
        turns_for(K6, 200, 20);
        uint32_t there = moves_on();
        const line_t *first = lines_find(&in.lines, sound_key(in.now.sound, J_FILTER));
        int whole = first && line_can_be_read(&in.lines, first);
        stores();
        if (in.store.state != STORE_DONE && in.store.state != STORE_CLOSED) { printf("not stored\n"); return 2; }
        loads();
        uint32_t back = moves_on();
        runs++;
        if (back != there) { if (lost++ < 6u) { printf("K4 turned for %u ms, a value each %u ms, loop of %u ms: %u moves stored, %u come back, notice %u, can be read %d\n", ms, EVERY[e], period, there, back, in.notice, whole); if (first) line_talks(&in.lines, first); } }
    }
    printf("%u of %u sets lose moves\n", lost, runs);
    told("a control turned longer than its loop is stored with the moves after it", !lost);
    return wrong != 0;
}
