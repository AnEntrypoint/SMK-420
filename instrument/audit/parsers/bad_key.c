/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define main setups_main
#include "setups.c"
#undef main
int main(void)
{
    uint32_t odd = 0, taken = 0;
    for (uint32_t key = 0; key < KEY_LIVE + 80u; key++) {
        uint32_t pad = of_loop(key) ? (key - KEY_LOOPS) / OWN_ROOM : 0u, good = own_key(pad ? 0u : 1u, OWN_LEVEL);
        head_of_a_set(LOOP_COUNT);
        a_line(pad, 0, 0, key);
        a_line(pad ? 0u : 1u, 0, 0, good);
        brings();
        const char *w = lines_are_sound(&in.lines, 1);
        int there = lines_find(&in.lines, key) != 0;
        taken += (uint32_t)there;
        if ((w || there != (key < KEY_LIVE && key_repeats(key))) && odd++ < 4u) printf("control %u: %s, %s\n", key, there ? "taken" : "refused", w ? w : "sound");
    }
    printf("%u controls, %u taken\n", KEY_LIVE + 80u, taken);
    told("A65: a move of a control that is not there is refused without a look past a table", !odd && taken);
    return wrong != 0;
}
