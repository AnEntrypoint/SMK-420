/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "live.h"

static uint32_t bad;
#define CHECK(x) do { if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static loops_t loops;
static uint8_t part[SCR_PARTS_MOST];

static void nothing(void *self, uint32_t tick, uint32_t part_of, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part_of; (void)note; (void)velocity; (void)pad; }

static void loop_of(uint32_t content, uint32_t copied)
{
    loops_start(&loops, nothing, 0);
    loops.loop[0].state = LOOP_PLAYING;
    loops.loop[0].chain = 0;
    loops.loop[0].content = (uint16_t)content;
    loops.loop[0].copied = (uint16_t)copied;
    loops.chain[0].head = NO_NOTE;
    loops.chain[0].count = 0;
}

static void struck(uint32_t at, uint32_t length, uint32_t velocity, uint32_t of_part)
{
    uint32_t n = loops.chain[0].count++;
    loops.note[n] = (note_t){(uint16_t)at, (uint16_t)length, n ? (uint16_t)(n - 1u) : NO_NOTE, 60, (uint8_t)velocity, (uint8_t)of_part, 0};
    loops.chain[0].head = (uint16_t)n;
}

static uint32_t stands(void)
{
    uint32_t count = 0;
    for (uint32_t i = 0; i < SCR_PARTS_MOST; i++) count += part[i] != 0;
    return count;
}

static void outline(void)
{
    memset(part, 9, sizeof part);
    scr_outline_loop(part, &loops, 0);
}

static void outlines(void)
{
    loop_of(3840, 3840);
    struck(0, 120, 127, 0);
    struck(240, 120, 64, 0);
    struck(480, 120, 2, 0);
    struck(720, 120, 1, 0);
    struck(960, 121, 127, 0);
    struck(1920, 600, 127, DRUM_PART);
    struck(3840, 120, 127, 0);
    struck(2400, 120, 0, 0);
    outline();
    CHECK(part[0] == 7 && part[1] == 0);
    CHECK(part[2] == 6);
    CHECK(part[4] == 1);
    CHECK(part[6] == 1);
    CHECK(part[8] == 7 && part[9] == 7 && part[10] == 0);
    CHECK(part[16] == 7 && part[17] == 0);
    CHECK(part[20] == 0 && part[32] == 0);
    CHECK(stands() == 7u);

    loop_of(3840, 3840);
    struck(3720, 600, 127, 0);
    outline();
    CHECK(part[31] == 7 && part[32] == 0 && stands() == 1u);

    loop_of(960, 3840);
    struck(0, 120, 127, 0);
    outline();
    CHECK(part[0] == 7 && part[8] == 7 && part[16] == 7 && part[24] == 7 && stands() == 4u);

    loop_of(960, 1500);
    loops.loop[0].room = 2340;
    struck(0, 120, 127, 0);
    struck(600, 120, 127, 0);
    outline();
    CHECK(part[0] == 7 && part[5] == 7 && part[8] == 7 && part[13] == 0 && stands() == 3u);

    loop_of(3840, 3840);
    struck(0, 120, 127, 0);
    loops.loop[0].state = LOOP_EMPTY;
    outline();
    CHECK(stands() == 0u);
    loops.loop[0].state = LOOP_RECORDING;
    outline();
    CHECK(stands() == 0u);
    loops.loop[0].state = LOOP_MUTED;
    outline();
    CHECK(stands() == 1u);
    loops.loop[0].content = 0;
    outline();
    CHECK(stands() == 0u);
    loops.loop[0].content = 3840;
    loops.loop[0].chain = CHAIN_COUNT;
    outline();
    CHECK(stands() == 0u);
}

static void heights(void)
{
    CHECK(scr_quieter(127) == 0);
    CHECK(scr_quieter(95) == 3);
    CHECK(scr_quieter(64) == 5);
    CHECK(scr_quieter(63) == 6);
    CHECK(scr_quieter(1) == 41);
    CHECK(scr_level_heard(7, 127) == 4);
    CHECK(scr_level_heard(3, 127) == 2);
    CHECK(scr_level_heard(3, 105) == 1);
    CHECK(scr_level_heard(0, 127) == 0);
    CHECK(scr_level_heard(7, 0) == 0);
    memset(part, 0, sizeof part);
    part[0] = 7;
    part[16] = 3;
    CHECK(scr_level(part, 0, 256, 127) == 4);
    CHECK(scr_level(part, 128, 256, 127) == 2);
    CHECK(scr_level(part, 256, 256, 127) == 4);
    CHECK(scr_level(part, 0, 0, 127) == 0);
}

static void falls(void)
{
    scr_levels_t s;
    memset(&s, 0, sizeof s);
    CHECK(scr_level_turn(&s, 3, 4) == 4);
    CHECK(scr_level_turn(&s, 3, 0) == 4);
    CHECK(scr_level_turn(&s, 3, 4) == 4);
    CHECK(scr_level_turn(&s, 3, 0) == 4);
    CHECK(scr_level_turn(&s, 3, 0) == 3);
    CHECK(scr_level_turn(&s, 3, 0) == 3);
    CHECK(scr_level_turn(&s, 3, 0) == 2);
    CHECK(s.step[2] == 0 && s.step[4] == 0);
}

int main(void)
{
    outlines();
    heights();
    falls();
    return bad != 0;
}
