/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "link_far.h"
int main(void)
{
    uint32_t left_on = 0, aimed = 0, ways = 0, not_again = 0;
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
        uint32_t first = far_holds[port][MC][MC_UNDO];
        aimed += first;
        instrument_button(&in, BACK, 0);
        wait(gap);
        instrument_turn(&in, knob, 300);
        wait(3000);
        ways++;
        if (far_holds[port][MC][MC_UNDO] && left_on++ < 6u) printf("port %u, side %u: K%u turned under BACK, BACK let go, K%u turned on after %u ms: UNDO stays pressed on the MC-420\n", port, side, knob + 1u, knob + 1u, gap);
        instrument_button(&in, BACK, 1);
        wait(300);
        instrument_turn(&in, knob, -300);
        wait(30);
        if (far_holds[port][MC][MC_UNDO] != first && not_again++ < 6u) printf("port %u, side %u: K%u under BACK a second time after %u ms: UNDO is not pressed on the MC-420 as the first time\n", port, side, knob + 1u, gap);
        instrument_button(&in, BACK, 0);
        wait(605);
        if (far_holds[port][MC][MC_UNDO] && left_on++ < 6u) printf("port %u, side %u: K%u under BACK a second time: UNDO stays pressed on the MC-420\n", port, side, knob + 1u);
    }
    printf("%u ways, UNDO pressed in %u while BACK is held, left pressed in %u, not pressed by the next BACK in %u\n", ways, aimed, left_on, not_again);
    printf("%s LINK: UNDO of the MC-420 is let go with BACK and pressed again by the next\n", left_on || not_again || !aimed ? "OPEN  " : "ok    ");
    return left_on || not_again || !aimed;
}
