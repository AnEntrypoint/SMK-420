/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
static uint8_t stub_chip[PLACE_SECTORS * SECTOR_BYTES], stored[PLACE_SECTORS * SECTOR_ROOM];
static uint32_t stored_bytes, stub_touched;
static int stub_inside(uint32_t from, uint32_t n) { return from >= PLACES_FROM && n <= sizeof stub_chip && from - PLACES_FROM <= sizeof stub_chip - n; }
static int stub_reads(void *self, uint32_t from, void *to, uint32_t n)
{
    (void)self;
    if (!stub_inside(from, n)) { fprintf(stderr, "STORE: reads outside its sectors, %x\n", from); abort(); }
    memcpy(to, &stub_chip[from - PLACES_FROM], n);
    return 0;
}
static int stub_erases(void *self, uint32_t sector) { (void)self; if (!stub_inside(sector, SECTOR_BYTES) || sector % SECTOR_BYTES) abort(); stub_touched++; memset(&stub_chip[sector - PLACES_FROM], 0xFF, SECTOR_BYTES); return 0; }
static int stub_writes(void *self, uint32_t to, const void *from, uint32_t n) { (void)self; if (!stub_inside(to, n)) abort(); stub_touched++; for (uint32_t b = 0; b < n; b++) stub_chip[to - PLACES_FROM + b] &= ((const uint8_t *)from)[b]; return 0; }
typedef __typeof__(((flash_t *)0)->rest((void *)0)) stub_rest_t;
static stub_rest_t stub_rests(void *self) { (void)self; return __builtin_choose_expr(__builtin_types_compatible_p(stub_rest_t, int), 0, (void)0); }
static const flash_t STUB_FLASH = {0, stub_reads, stub_erases, stub_writes, stub_rests};

static void say_byte(uint32_t v) { if (stored_bytes < sizeof stored) stored[stored_bytes++] = (uint8_t)v; }
static void say_two(uint32_t v) { say_byte(v); say_byte(v >> 8); }
static void say_number(uint32_t v) { for (; v > 127u; v >>= 7) say_byte(v | 128u); say_byte(v); }

static void seal(uint32_t place, uint32_t holds)
{
    uint32_t parts = stored_bytes ? (stored_bytes + SECTOR_ROOM - 1u) / SECTOR_ROOM : 1u;
    memset(stub_chip, 0xFF, sizeof stub_chip);
    for (uint32_t part = 0; part < parts; part++) {
        uint32_t from = part * SECTOR_ROOM, n = stored_bytes - from < SECTOR_ROOM ? stored_bytes - from : SECTOR_ROOM;
        sector_head_t h = {.magic = PLACE_MAGIC, .serial = 1, .check = check_of(0, stored + from, n), .length = (uint16_t)n, .place = (uint8_t)place, .holds = (uint8_t)holds, .part = (uint8_t)part, .parts = (uint8_t)parts, .layout = PLACE_LAYOUT};
        h.head_check = check_of(0, &h, sizeof h - 4u);
        memcpy(stub_chip + part * SECTOR_BYTES, &h, sizeof h);
        memcpy(stub_chip + part * SECTOR_BYTES + SECTOR_HEAD, stored + from, n);
    }
}
