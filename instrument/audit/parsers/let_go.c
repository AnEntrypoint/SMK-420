/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
int main(void)
{
    uint32_t odd = 0, waited = 0, undone = 0, runs = 0;
    for (int by = -1; by <= 1; by += 2) for (uint32_t order = 0; order < 2u; order++) for (uint32_t ms = 20; ms <= 1500u; ms += 74u) {
        one_loop();
        if (!order) { speed_all(&in, by); wait(ms); }
        loop_set(&in, K1, J_COPY, place_value(J_COPY, 3));
        uint32_t waits = in.loops.changes & 1u;
        if (order) { wait(20); speed_all(&in, by); wait(ms); }
        int held = in.loops.coming[0].held != 0;
        waited += waits && held;
        speed_all(&in, 0);
        wait(7000);
        const loop_t *p = &in.loops.loop[0];
        runs++;
        if ((p->held || p->speed) && odd++ < 4u) printf("speed %d held, %s, let go after %u ms: the loop keeps speed %d\n", by, order ? "after its length was turned" : "before its length is turned", ms, p->speed);
    }
    for (int by = -1; by <= 1; by += 2) for (uint32_t ms = 20; ms <= 1500u; ms += 74u) {
        one_loop();
        speed_all(&in, by);
        wait(ms);
        (void)loops_overdub(&in.loops, 0);
        instrument_key(&in, 25, 100); wait(60); instrument_key(&in, 25, 0);
        loops_overdub_end(&in.loops, instrument_tick(&in));
        uint32_t kept = 0;
        for (uint32_t n = 0; n < in.loops.backs; n++) kept += in.loops.back[n].loop.held != 0;
        undone += kept != 0;
        speed_all(&in, 0);
        wait(300);
        undo(&in);
        wait(300);
        const loop_t *p = &in.loops.loop[0];
        runs++;
        if ((p->held || p->speed) && odd++ < 8u) printf("speed %d held, an overdub after %u ms, let go, one step back: the loop keeps speed %d\n", by, ms, p->speed);
    }
    printf("%u runs, %u with a change waiting under the hold, %u with a step kept under it, %u odd\n", runs, waited, undone, odd);
    told("a speed held for a while ends with the hold, also in what waits and in what comes back", !odd && waited && undone);
    return wrong != 0;
}
