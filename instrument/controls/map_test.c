/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "map.h"
#include "lines.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void the_map_is_whole(void)
{
    uint8_t reached[J_COUNT] = {0};
    for (uint32_t page = 0; page < PAGE_COUNT; page++) for (uint32_t side = 0; side < 2; side++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        uint32_t job = job_at(page, side, c);
        EXPECT("no control is ever dead", job != J_NONE);
        reached[job] = 1;
    }
    for (uint32_t job = 1; job < J_COUNT; job++) {
        EXPECT("every job has a place", reached[job]);
        EXPECT("its base is in range", job_base(job) >= 0 && job_base(job) <= VALUE_TOP);
        if (JOB[job].places) EXPECT("a base place reads back", job_place(job, job_base(job)) == JOB[job].base);
        if (JOB[job].draw == FROM_MIDDLE) EXPECT("two-way jobs are in range of the middle", JOB[job].places == 0);
    }
    for (uint32_t k = K1; k <= K2; k++) EXPECT("same place on both sides", MAP[PAGE_FIXED][0][k] == MAP[PAGE_FIXED][1][k]);
}

static lines_t l;
static int32_t play(uint32_t point) { int32_t v = -1; for (uint32_t i = 0; i < LINE_COUNT; i++) if (l.line[i].bars && l.line[i].key == 7) lines_point(&l, i, point, &v); return v; }

static void a_move_repeats(void)
{
    lines_start(&l);
    uint32_t p = 1000;
    for (uint32_t i = 0; i < 32; i++, p++) { int32_t v = (int32_t)(i < 16 ? i : 31 - i) * 512; lines_touch(&l, 7, v, 2); EXPECT("live while touched", play(p) == v); }
    for (uint32_t i = 0; i < TOUCH_POINTS; i++, p++) play(p);
    line_t *e = lines_find(&l, 7);
    EXPECT("half a beat of rest ends the touch", e && !e->touched);
    if (!e) return;
    for (uint32_t round = 1; round < 200; round++) for (uint32_t i = 0; i < 128; i++) {
        int32_t v = play(1000 + round * 128 + i), want = i < 32 ? (int32_t)(i < 16 ? i : 31 - i) * 512 : 0;
        EXPECT("the same every round, the last value stays", abs(v - want) <= 64);
    }
}

static void a_new_touch_starts_clean(void)
{
    uint32_t p = 1000 + 200 * 128;
    for (uint32_t i = 0; i < 4; i++, p++) { lines_touch(&l, 7, 9000, 2); play(p); }
    for (uint32_t i = 0; i < 300; i++, p++) { int32_t v = play(p); EXPECT("nothing of the old line", v < 0 || abs(v - 9000) <= 64); }
    EXPECT("a small set leaves no line", !lines_find(&l, 7) && l.used == 0);
    for (uint32_t i = 0; i < 20; i++, p++) { lines_touch(&l, 7, (int32_t)i * 400, 2); play(p); }
    for (uint32_t i = 0; i <= TOUCH_POINTS; i++, p++) play(p);
    EXPECT("a turn within a bar that ends elsewhere only sets", !lines_find(&l, 7) && l.used == 0);
}

static void a_long_move_grows(void)
{
    uint32_t p = 0;
    for (; p < 6 * POINTS_A_BAR; p++) { lines_touch(&l, 7, (int32_t)(p * 40), 2); play(p); }
    EXPECT("to eight bars", lines_find(&l, 7)->bars == 8);
    lines_free(&l, 7);
}

static void a_full_store_loses_no_control(void)
{
    lines_start(&l);
    for (uint32_t p = 0; p < 4000; p++) for (uint32_t k = 0; k < LINE_COUNT; k++) {
        lines_touch(&l, k, (int32_t)(p % 16384), 2);
        int32_t v;
        for (uint32_t i = k; i == k; i++) EXPECT("still plays live", lines_point(&l, i, p, &v) && v == (int32_t)(p % 16384));
    }
    EXPECT("no more line, no harm", !lines_touch(&l, 200, 1, 2));
    for (uint32_t k = 0; k < LINE_COUNT; k++) lines_free(&l, k);
    EXPECT("all given back", l.used == 0);
}

int main(void)
{
    the_map_is_whole();
    a_move_repeats();
    a_new_touch_starts_clean();
    a_long_move_grows();
    a_full_store_loses_no_control();
    printf("map and lines: %u of %u checks failed; %u jobs, lines take %u bytes\n", bad, checks, J_COUNT - 1, (unsigned)sizeof l);
    return bad != 0;
}
