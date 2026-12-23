/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "../../../firmware/hal/fm1_flash_map.h"

static uint32_t wrong;
static int within(uint64_t from, uint64_t n, uint64_t low, uint64_t high) { return from >= low && from + n <= high; }
static int touches(uint64_t from, uint64_t n, uint64_t low, uint64_t high) { return from < high && from + n > low; }
static void look(uint32_t from, uint32_t n)
{
    int ours = within(from, n, 0xBB000, 0xC0000) || within(from, n, 0xEB000, 0xF4000);
    int kept = touches(from, n, 0, 0x4000) || touches(from, n, 0xC0000, 0xEB000) || touches(from, n, 0xF4000, 0xFE000) || (uint64_t)from + n > 0xFF000u;
    int loader = within(from, n, 0x4000, 0x9D000) || within(from, n, 0x9D000, 0xC0000);
    int bad = !!(FL_RANGE_OK(from, n)) != ours || !!(FL_PROTECTED(from, n)) != kept || !!(FL_GUARD(from, n)) != ours || !!(FL_LDR_RANGE_OK(from, n)) != loader;
    if (bad && wrong++ < 8u) printf("FAIL at %05X, %u bytes\n", from, n);
}

int main(void)
{
    static const uint32_t LENGTH[] = {1, 255, 256, 4095, 4096, 4097, 0x9000, 0x40000, 0x100000, 0xFFFFFFFF};
    for (uint32_t k = 0; k < sizeof LENGTH / sizeof *LENGTH; k++) {
        for (uint32_t from = 0; from < 0x101000u; from += 0x80u) { look(from, LENGTH[k]); look(from + 0x7Fu, LENGTH[k]); }
        look(0xFFFFFF00u, LENGTH[k]);
        look(0x001EB000u, LENGTH[k]);
    }
    printf("flash map: %u wrong\n", wrong);
    return wrong != 0;
}
