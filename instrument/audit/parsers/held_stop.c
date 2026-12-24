/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static int32_t off_beat(void) { int32_t off = (int32_t)(in.loops.loop[0].origin - in.loops.top) % (int32_t)BAR_TICKS; return off < 0 ? off + (int32_t)BAR_TICKS : off; }
static void stops_and_plays(uint32_t low, uint32_t rests)
{
    one_loop();
    int32_t was = off_beat();
    if (low) { press(GLOBE); wait(400); instrument_key(&in, low, 100); wait(300); let(GLOBE); }
    press(PLAY); wait(20); let(PLAY); wait(rests);
    press(PLAY); wait(20); let(PLAY); wait(300);
    if (low) { instrument_key(&in, low, 0); wait(100); }
    char what[128];
    snprintf(what, sizeof what, "stop and play after %u ms, %s: %d ticks into the bar, before %d", rests, low == LOW_F ? "F held" : low == LOW_E ? "E held" : "nothing held", off_beat(), was);
    told(what, loop_full(&in.loops.loop[0]) && !in.loops.loop[0].speed && off_beat() == was);
}
int main(void)
{
    static const uint32_t RESTS[] = {333, 1000, 1700};
    for (uint32_t n = 0; n < 3u; n++) { stops_and_plays(0, RESTS[n]); stops_and_plays(LOW_F, RESTS[n]); stops_and_plays(LOW_E, RESTS[n]); }
    return wrong != 0;
}
