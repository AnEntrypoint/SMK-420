/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "smk_input.h"
#include "fm1_sys.h"

enum { DOOR_MS = 500, DOOR_FIRST_COLUMN = 2, DOOR_SECOND_COLUMN = 4, DOOR_ROWS = 0x60, DOOR_ROW = 0x40, DOOR_MISSES = 2, DOOR_SETTLE_US = 40, DOOR_WORDS = 16 };

static uint32_t door_rows(uint32_t column)
{
    volatile uint32_t word = SMK_COLW((column + DOOR_WORDS - 1u) % DOOR_WORDS) & 0xFFFFFFC7u;
    SMK_SPI2_CON |= 0x4000u;
    SMK_SPI2_ADR = (uint32_t)(uintptr_t)&word;
    SMK_SPI2_CNT = 4u;
    fm1_delay_us(DOOR_SETTLE_US);
    smk__latch();
    fm1_delay_us(DOOR_SETTLE_US);
    return smk__rows() & DOOR_ROWS;
}

static int door_button(uint32_t code)
{
    uint32_t row = 1u << (code & 15u), first = door_rows(code >> 4) & row;
    fm1_delay_us(DOOR_SETTLE_US);
    return first && door_rows(code >> 4) & row;
}

static int door_pair_alone(void)
{
    uint32_t wrong = 0;
    for (uint32_t c = 0; c < FM1_NCOL; c++) wrong |= door_rows(c) ^ (c == DOOR_FIRST_COLUMN || c == DOOR_SECOND_COLUMN ? (uint32_t)DOOR_ROW : 0u);
    return !wrong;
}

static __attribute__((noinline)) int door_held(void)
{
    smk__pin_out(FM1_PA, 1u << 0 | 1u << 1 | 1u << 3 | 1u << 4, 0);
    smk__pin_in_pu(FM1_PA, 1u << 2 | 1u << 5 | 1u << 6 | 1u << 7 | 1u << 9);
    smk__pin_in_pu(FM1_PH, 1u << 6 | 1u << 8 | 1u << 9);
    smk__common(2);
    SMK_IOMAP_CON1 = (SMK_IOMAP_CON1 & ~0x30000u) | 0x20000u;
    SMK_SPI2_CON = 0x4020u;
    SMK_SPI2_BAUD = 5u;
    SMK_SPI2_CON |= 1u;
    fm1_delay_us(200);
    uint32_t misses = 0, begun = fm1_ticks();
    while (fm1_ticks() - begun < DOOR_MS * 1000u * FM1_TICKS_PER_US) {
        if (door_pair_alone()) misses = 0;
        else if (++misses > DOOR_MISSES) return 0;
    }
    return !misses;
}
