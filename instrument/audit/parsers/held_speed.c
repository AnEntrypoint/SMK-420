/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static void turns_speed(uint32_t low, int32_t by, int globe_first, int flat)
{
    one_loop();
    press(GLOBE); wait(400);
    instrument_key(&in, low, 100); wait(300);
    if (globe_first) let(GLOBE);
    if (flat) { press(KNOB_BANK); press(FADER_BANK); }
    press(SEQ); wait(100);
    for (uint32_t n = 0; n < 60u; n++) { instrument_turn(&in, K3, by * 2); wait(8); }
    let(SEQ);
    if (flat) { let(FADER_BANK); let(KNOB_BANK); }
    wait(9000);
    const line_t *moves = lines_find(&in.lines, own_key(0, OWN_SPEED));
    int reached = flat ? !moves : moves && line_runs(moves);
    instrument_key(&in, low, 0); wait(50);
    if (!globe_first) let(GLOBE);
    wait(300);
    int32_t speed = in.loops.loop[0].speed;
    char what[160];
    snprintf(what, sizeof what, "%s held, GLOBE let go %s, speed knob %s %s: speed %d can be stored", low == LOW_F ? "F" : "E", globe_first ? "first" : "last", by < 0 ? "down" : "up", flat ? "for the whole loop" : "as a move", speed);
    told(what, reached && loop_full(&in.loops.loop[0]) && (flat ? speed == (by < 0 ? -2 : 2) : !speed));
    stores();
    in.loops.loop[0].transpose = 7;
    loads();
    moves = lines_find(&in.lines, own_key(0, OWN_SPEED));
    snprintf(what, sizeof what, "the set stored after that comes back, notice %u", in.notice);
    told(what, in.notice == SAYS_LOADED && in.loops.loop[0].speed == speed && !in.loops.loop[0].transpose && !flat == (moves && line_runs(moves)));
}
int main(void)
{
    for (int flat = 0; flat < 2; flat++) for (int first = 0; first < 2; first++) { turns_speed(LOW_F, -400, first, flat); turns_speed(LOW_E, 400, first, flat); }
    return wrong != 0;
}
