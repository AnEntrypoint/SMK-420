/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "map.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

int main(void)
{
    static const uint16_t HAS[PAGE_COUNT][2] = {
        [PAGE_FIXED] = {0xFFF, 0xFFF}, [PAGE_BIG] = {0x0DF, 0x0FF}, [PAGE_LOOPS] = {0xF00, 0xF00}, [PAGE_PATCH] = {0x001, 0x001},
        [PAGE_PARA] = {0xFFF, 0xFFF}, [PAGE_FX] = {0x0FF, 0x0FF}, [PAGE_SEQ] = {0x0FF, 0x0FF}, [PAGE_ARP] = {0x0FF, 0x0FF},
        [PAGE_REPEAT] = {0x03D, 0x03D}, [PAGE_SCALE] = {0x040, 0x040}, [PAGE_CHORD] = {0x0C4, 0x0C4}, [PAGE_GLOBE] = {0x8AC, 0x0A5},
        [PAGE_STRIP] = {0xFFF, 0xFFF}, [PAGE_SHAPES] = {0xFFF, 0xFFF},
    };
    for (uint32_t page = 0; page < PAGE_COUNT; page++) for (uint32_t side = 0; side < 2; side++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        if (HAS[page][side] >> c & 1u) EXPECT("a control with a job in a hold", MAP[page][side][c] != J_NONE && job_at(page, side, c) == MAP[page][side][c]);
        else EXPECT("a free control keeps its resting job", MAP[page][side][c] == J_NONE && job_at(page, side, c) == MAP[PAGE_FIXED][side][c]);
    }
    printf("map audit: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
