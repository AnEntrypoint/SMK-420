/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static void turns_speed(uint32_t low, int32_t by, int globe_first)
{
    one_loop();
    press(GLOBE); wait(400);
    instrument_key(&in, low, 100); wait(300);
    if (globe_first) let(GLOBE);
    press(SEQ); wait(100);
    for (uint32_t k = 0; k < CONTROL_KNOBS; k++) {
        what_t w = what_at(&in, SEQ, k);
        if (w.kind == WHAT_LOOP && w.job == J_LOOP_SPEED) for (uint32_t n = 0; n < 40u; n++) { instrument_turn(&in, k, by); wait(8); }
    }
    let(SEQ);
    wait(9000);
    instrument_key(&in, low, 0); wait(50);
    if (!globe_first) let(GLOBE);
    wait(300);
    int32_t speed = in.loops.loop[0].speed;
    char what[128];
    snprintf(what, sizeof what, "%s held, GLOBE let go %s, speed knob %s: speed %d lies in -2 to 2", low == LOW_F ? "F" : "E", globe_first ? "first" : "last", by < 0 ? "down" : "up", speed);
    told(what, loop_full(&in.loops.loop[0]) && speed >= -2 && speed <= 2);
    stores();
    in.loops.loop[0].transpose = 7;
    loads();
    snprintf(what, sizeof what, "the set stored after that comes back, notice %u", in.notice);
    told(what, in.notice == SAYS_LOADED && in.loops.loop[0].speed == speed && !in.loops.loop[0].transpose);
}
int main(void)
{
    for (int first = 0; first < 2; first++) { turns_speed(LOW_F, -400, first); turns_speed(LOW_E, 400, first); }
    return wrong != 0;
}
