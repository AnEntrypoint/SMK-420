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
    for (uint32_t version = 0; version < 4u; version++) for (uint32_t number = SND_BANK_FIRST; number <= SND_BANK_LAST; number++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        uint32_t job = sound_bank(number + version * SND_BANK_VERSION)[c];
        EXPECT("every banked sound fills all twelve controls", job != J_NONE && job < J_COUNT && JOB[job].scope == PER_SOUND);
        if (job < J_COUNT) reached[job] = 1;
    }
    for (uint32_t job = 1; job < J_COUNT; job++) {
        EXPECT("every job has a place", reached[job] || job == J_SOUND || job == J_KIT);
        EXPECT("its base is in range", job_base(job) >= 0 && job_base(job) <= VALUE_TOP);
        if (JOB[job].places) EXPECT("a base place reads back", job_place(job, job_base(job)) == JOB[job].base);
        if (JOB[job].draw == FROM_MIDDLE) EXPECT("two-way jobs are in range of the middle", JOB[job].places == 0);
    }
    for (uint32_t k = K1; k <= K2; k++) EXPECT("same place on both sides", MAP[PAGE_FIXED][0][k] == MAP[PAGE_FIXED][1][k]);
}

#define JOBS_IN_ORDER 0x02B03521u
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

static int32_t waves(int32_t t) { int32_t at = t % 5600, x = at < 2800 ? at : at - 2800, y = x * (2800 - x) / 327; return at < 2800 ? y : -y; }

static void a_move_in_places(void)
{
    lines_start(&l);
    line_t *e = lines_begin(&l, 7, 3, 1000, 0, 1);
    e->steps = 1;
    (void)line_moves(&l, e, 3840, 0, 1000);
    for (uint32_t t = 0; t < 1000; t++) { e->live = (int16_t)(1000 + (int32_t)(t / 40u) * 100); (void)line_goes_on(&l, e, t); }
    e->touched = HAND_OFF;
    for (uint32_t t = 0; t < 1000; t++) EXPECT("a place holds until the next, nothing between", reads(t) == 1000 + (int32_t)(t / 40u) * 100);
}

static void a_take_is_stretched(void)
{
    for (uint32_t way = 0; way < 3; way++) {
        static const uint32_t SINCE[3] = {3600, 4100, 4000};
        lines_start(&l);
        line_t *e = lines_begin(&l, 7, 3, 100, 0, 1);
        (void)line_moves(&l, e, LONGEST, 0, 100);
        e->taking = 1;
        for (uint32_t t = 0; t < SINCE[way]; t++) { e->live = (int16_t)(100 + t * 3u); (void)line_goes_on(&l, e, t); }
        e->touched = HAND_OFF;
        line_fits(&l, e, 3840, SINCE[way], way < 2);
        for (uint32_t t = 20; t < 3600; t++) { int32_t want = 100 + (int32_t)((way < 2 ? t * SINCE[way] / 3840u : t) * 3u); EXPECT("stretched with the notes, or cut with them", abs(reads(t) - want) <= 64); }
        line_drop(&l, e);
        EXPECT("nothing is left over", !l.used);
    }
}

static void a_place_that_leaps(void)
{
    lines_start(&l);
    line_t *e = lines_begin(&l, 7, 3, 100, 0, 1);
    (void)line_moves(&l, e, 7680, 0, 100);
    for (uint32_t t = 0; t < 7000; t++) { e->live = (int16_t)(100 + t); (void)line_goes_on(&l, e, t); }
    for (uint32_t t = 2000; t < 2500; t++) { e->live = 12000; (void)line_goes_on(&l, e, t); }
    e->touched = HAND_OFF;
    for (uint32_t t = 0; t < 7680; t++) { int32_t want = t >= 2000 && t < 2500 ? 12000 : t < 7000 ? 100 + (int32_t)t : 7099; if (t < 1996 || t > 2503 || (t > 2003 && t < 2497)) EXPECT("what the leap did not touch stays", abs(reads(t) - want) <= 32); }
    line_drop(&l, e);
    EXPECT("nothing is lost by a leap", !l.used);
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
            if (t % (6u * steps) == 0u) { seed = seed * 1103515245u + 12345u; e->live = (int16_t)(8000 + waves((int32_t)t) + (int32_t)(seed >> 16 & 15u)); }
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
    for (uint32_t job = 0; job < KEPT_COUNT; job++) for (const char *c = JOB[JOB_OF_KEPT[job]].name; ; c++) { sum = (sum ^ (uint8_t)*c) * 16777619u; if (!*c) break; }
    if (sum != JOBS_IN_ORDER) printf("jobs in order: 0x%08x\n", sum);
    EXPECT("a new job goes to the end: sets keep the number of each", sum == JOBS_IN_ORDER);
    for (uint32_t job = 0; job < J_COUNT; job++) {
        EXPECT("a job and its stored number find each other", JOB_OF_KEPT[KEPT_OF_JOB[job]] == job);
        EXPECT("a set holds a value for each job of a sound or of all, and for no other", (job < J_IN_SET) == (JOB[job].scope == PER_SOUND || JOB[job].scope == OF_ALL));
    }
}

int main(void)
{
    the_map_is_whole();
    a_move_is_read_as_written();
    a_full_store_goes_flat();
    a_move_in_places();
    a_take_is_stretched();
    a_place_that_leaps();
    hands_need_few_bends();
    the_order_of_jobs_is_stored();
    printf("map and lines: %u of %u checks failed; %u jobs, lines take %u bytes\n", bad, checks, J_COUNT - 1, (unsigned)sizeof l);
    return bad != 0;
}
