/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "../../controls/values.h"
#ifndef FAMILY_MARKS
#define FAMILY_MARKS 6u
#endif

int main(void)
{
    static set_t s;
    uint32_t wrong = 0;
    for (uint32_t style = 0; style < FAMILY_MARKS; style++) {
        set_make(&s, style);
        int32_t last = -1;
        for (int32_t knob = 0; knob <= VALUE_TOP; knob++) {
            s.value[0][J_GATE_PUMP] = (int16_t)knob;
            int32_t pulse = pulse_value(&s), duck = kick_ducks(&s);
            if (pulse >= last && pulse >= 0 && pulse <= VALUE_TOP && (!duck || pulse >= VALUE_MIDDLE)) { last = pulse; continue; }
            if (!wrong++) printf("OPEN   PULSE: GATE/PUMP only rises over the knob, style %u, knob %d: pulse %d after %d, duck %d\n", style, knob, pulse, last, duck);
            last = pulse;
        }
    }
    printf("%u wrong of %u places\n", wrong, (uint32_t)FAMILY_MARKS * (VALUE_TOP + 1u));
    return wrong != 0;
}
