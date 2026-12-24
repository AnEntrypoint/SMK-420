/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
#include "lines_sound.h"
int main(void)
{
    uint32_t lost = 0, unlike = 0, flat = 0;
    for (uint32_t own = 0; own < OWN_COUNT; own++) {
        one_loop();
        uint32_t key = own_key(0, own), filter = sound_key(in.now.sound, MAP[PAGE_FIXED][SIDE_SMK][K4]);
        int32_t value = own == OWN_SPEED ? speed_value(1) : VALUE_TOP * 3 / 4;
        hand_moves(&in, key, value, !key_repeats(key), 0);
        wait(700);
        for (uint32_t n = 0; n < 6u; n++) { hand_turns(&in, filter, (int32_t)(1000u + n * 2300u)); wait(23); }
        wait(5000);
        const line_t *e = lines_find(&in.lines, filter), *f = lines_find(&in.lines, key);
        int there = e && line_runs(e);
        int32_t is = value_at(&in, key);
        flat += f && !line_runs(f);
        stores();
        loads();
        wait(300);
        e = lines_find(&in.lines, filter);
        if (there && !(e && line_runs(e)) && lost++ < 6u) printf("value %u of the loop set (repeats %d, kept as a flat move %d): the filter's move does not come back\n", own, key_repeats(key), f != 0);
        if (key_repeats(key) == 0 && value_at(&in, key) != is && unlike++ < 6u) printf("value %u of the loop was %d, comes back as %d\n", own, is, value_at(&in, key));
    }
    printf("%u kept as flat moves, %u sets lose moves, %u values unlike\n", flat, lost, unlike);
    told("a value of a loop that does not repeat costs a stored set none of its moves", !lost);
    told("and comes back itself", !unlike);
    return wrong != 0;
}
