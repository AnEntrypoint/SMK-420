/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "link_far.h"
int main(void)
{
    uint32_t left_on = 0, aimed = 0, ways = 0;
    for (uint32_t port = 0; port < 2u; port++) for (uint32_t side = 0; side < 2u; side++) for (uint32_t knob = 0; knob < CONTROL_KNOBS; knob++) for (uint32_t gap = 5; gap <= 605u; gap += 100u) {
        power_on();
        wait(100);
        up = 1u << port;
        far_talks = 1;
        turn(1);
        announces(port, 1);
        wait(DEAD_MS + 100u);
        MUST("the link is there", in.far.there);
        if ((uint32_t)mc_side(&in) != side) { instrument_button(&in, BT, 1); turn(1); instrument_button(&in, BT, 0); wait(50); }
        if ((uint32_t)mc_side(&in) != side) { printf("the side does not change\n"); return 2; }
        instrument_button(&in, BACK, 1);
        wait(300);
        instrument_turn(&in, knob, 300);
        wait(30);
        aimed += far_holds[port][MC][MC_UNDO];
        instrument_button(&in, BACK, 0);
        wait(gap);
        instrument_turn(&in, knob, 300);
        wait(3000);
        ways++;
        if (far_holds[port][MC][MC_UNDO] && left_on++ < 6u) printf("port %u, side %u: K%u turned under BACK, BACK let go, K%u turned on after %u ms: UNDO stays pressed on the MC-420\n", port, side, knob + 1u, knob + 1u, gap);
    }
    printf("%u ways, UNDO pressed in %u while BACK is held, left pressed in %u\n", ways, aimed, left_on);
    printf("%s LINK: UNDO of the MC-420 is let go with BACK\n", left_on || !aimed ? "OPEN  " : "ok    ");
    return left_on || !aimed;
}
