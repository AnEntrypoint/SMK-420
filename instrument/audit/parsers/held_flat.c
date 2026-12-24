/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static uint32_t beside(void) { uint32_t off = (uint32_t)((int32_t)(in.loops.loop[0].origin - in.loops.top) % TICKS_A_STEP + TICKS_A_STEP) % TICKS_A_STEP; return off; }
static void sets_speed(uint32_t low, int32_t by, uint32_t late, int stopped)
{
    one_loop();
    uint32_t was = beside();
    if (stopped) { press(PLAY); wait(20); let(PLAY); wait(100); }
    press(GLOBE); wait(400 + late);
    if (low) instrument_key(&in, low, 100);
    wait(300); let(GLOBE);
    press(KNOB_BANK); press(FADER_BANK); press(SEQ); wait(60);
    for (uint32_t n = 0; n < 60u; n++) { instrument_turn(&in, K3, by); wait(8); }
    let(SEQ); let(FADER_BANK); let(KNOB_BANK);
    if (stopped) { press(PLAY); wait(20); let(PLAY); }
    wait(9000);
    if (low) instrument_key(&in, low, 0);
    wait(300);
    int32_t speed = in.loops.loop[0].speed, off = (int32_t)beside() - (int32_t)was, ticks = off < 0 ? -off : off;
    if (ticks > TICKS_A_STEP / 2) ticks = TICKS_A_STEP - ticks;
    char what[160];
    snprintf(what, sizeof what, "%s, %s, speed set flat %s after %u ms: speed %d, %d ticks (%d ms) beside its place in the step", low == LOW_F ? "F held" : low == LOW_E ? "E held" : "nothing held", stopped ? "stopped" : "playing", by < 0 ? "down" : "up", late, speed, ticks, (int32_t)((int64_t)ticks * 60000 * 100 / 960 / (int32_t)in.beat.bpm));
    told(what, speed == (by < 0 ? -2 : 2) && ticks <= 2);
}
int main(void)
{
    static const uint32_t LATE[] = {0, 70, 210, 350};
    for (uint32_t stopped = 0; stopped < 2u; stopped++) for (uint32_t n = 0; n < 4u; n++) {
        sets_speed(0, -800, LATE[n], (int)stopped);
        sets_speed(LOW_F, -800, LATE[n], (int)stopped);
        sets_speed(LOW_E, 800, LATE[n], (int)stopped);
    }
    return wrong != 0;
}
