/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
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

enum { STORED_JOBS = J_DROPS + 1 };
#define JOBS_IN_ORDER 0xA87E74D5u
static lines_t l;
static int32_t reads(uint32_t ticks) { const line_t *e = lines_find(&l, 7); return e ? line_value(&l, e, ticks) : -1; }

static void a_move_is_read_as_written(void)
{
    for (uint32_t span = SHORTEST; span <= LONGEST; span *= 2u) {
        lines_start(&l);
        line_t *e = lines_begin(&l, 7, 3, 0, 5000, 1);
        EXPECT("room for one", e && line_moves(&l, e, span, 100, 0));
        if (!e) return;
        uint32_t most = span <= 2u * TICKS_A_BEAT ? span * 3u / 4u : 2u * TICKS_A_BEAT;
        for (uint32_t t = 0; t < most; t++) { e->live = (int16_t)(t * 4u); EXPECT("written", line_goes_on(&l, e, 100 + t)); }
        e->touched = HAND_OFF;
        for (uint32_t round = 0; round < 3; round++) for (uint32_t t = 0; t < span; t++) {
            int32_t v = reads(100 + t + round * span), want = t < most ? (int32_t)t * 4 : (int32_t)(most - 1u) * 4;
            EXPECT("the same every round, the last value stays", abs(v - want) <= 64);
        }
        EXPECT("the value before it is kept", e->before == 5000);
        line_drop(&l, e);
        EXPECT("all given back", l.used == 0);
    }
}

static void a_full_store_goes_flat(void)
{
    lines_start(&l);
    uint32_t flat = 0;
    for (uint32_t k = 0; k < LINE_COUNT; k++) { line_t *e = lines_begin(&l, k, 0, 0, 0, 1); if (e) (void)line_moves(&l, e, LONGEST, 0, 0); }
    EXPECT("no move is taken from a running one", !lines_begin(&l, 500, 0, 0, 0, 2));
    for (uint32_t k = 0; k < LINE_COUNT; k++) for (uint32_t t = 0; t < LONGEST; t += 240u) {
        line_t *e = lines_find(&l, k);
        int32_t draws = (int32_t)(t / 240u * 7919u % 16384u);
        e->live = (int16_t)draws;
        flat += !line_goes_on(&l, e, t);
        EXPECT("still plays live", line_value(&l, e, t) == draws);
    }
    printf("%u of %u moves went flat when all jumped at every sixteenth over sixteen bars\n", flat, (unsigned)LINE_COUNT);
    EXPECT("some went flat, some stayed", flat && flat < LINE_COUNT);
    line_sleeps(lines_find(&l, 3), 5);
    EXPECT("a sleeping one gives its place", lines_begin(&l, 500, 0, 0, 0, 6) != 0);
    for (line_t *e = l.line; e < l.line + LINE_COUNT; e++) line_drop(&l, e);
    EXPECT("all given back", l.used == 0);
}

static void hands_need_few_bends(void)
{
    uint32_t most = 0, seed = 5;
    for (uint32_t steps = 1; steps <= 3u; steps++) {
        lines_start(&l);
        line_t *e = lines_begin(&l, 7, 3, 8000, 0, 1);
        (void)line_moves(&l, e, 4u * 3840u, 0, 8000);
        int32_t away = 0;
        static int32_t played[4 * 3840];
        for (uint32_t t = 0; t < 4u * 3840u; t++) {
            if (t % (6u * steps) == 0u) { seed = seed * 1103515245u + 12345u; e->live = (int16_t)(8000.0 + 6000.0 * sin((double)t / 900.0) + (double)(seed >> 16 & 15u)); }
            (void)line_goes_on(&l, e, t);
            played[t] = e->live;
        }
        e->touched = HAND_OFF;
        if (e->nodes > most) most = e->nodes;
        for (uint32_t t = 0; t + 60u < 4u * 3840u; t++) { int32_t by = abs(reads(t) - played[t]); if (by > away) away = by; }
        EXPECT("the repeat is what was played", away < 60 + 60 * (int32_t)steps);
    }
    printf("four bars of a hand that never rests: at most %u of %u bends\n", most, (unsigned)LINE_NODES);
    EXPECT("thirty such moves fit", most * 30u < LINE_NODES);
}

static void the_order_of_jobs_is_stored(void)
{
    uint32_t sum = 2166136261u;
    for (uint32_t job = 0; job < STORED_JOBS; job++) for (const char *c = JOB[job].name; ; c++) { sum = (sum ^ (uint8_t)*c) * 16777619u; if (!*c) break; }
    if (sum != JOBS_IN_ORDER) printf("jobs in order: 0x%08x\n", sum);
    EXPECT("a new job goes to the end: sets keep the number of each", sum == JOBS_IN_ORDER);
}

int main(void)
{
    the_map_is_whole();
    a_move_is_read_as_written();
    a_full_store_goes_flat();
    hands_need_few_bends();
    the_order_of_jobs_is_stored();
    printf("map and lines: %u of %u checks failed; %u jobs, lines take %u bytes\n", bad, checks, J_COUNT - 1, (unsigned)sizeof l);
    return bad != 0;
}
