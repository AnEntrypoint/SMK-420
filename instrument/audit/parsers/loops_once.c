/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "../../controls/loops.h"
#ifndef OVERDUB
#define OVERDUB 0
#endif
enum { STRUCK = 24, PARTS = 6, LOWEST_NOTE = 40, NEVER = 1 << 30, BASE_NOTE = 1 };
typedef struct { uint32_t at, let_go, due, last, sounded; uint8_t held, gone, part; } struck_t;
static loops_t l;
static struck_t struck[STRUCK];
static uint32_t count, now, zero, step, period, take_from, take_to;
static uint8_t quantise, swing;

static void fails(const char *what, uint32_t n, uint32_t tick)
{
    const struck_t *s = &struck[n];
    fprintf(stderr, "ONCE: %s; %s, loop of %u, take from %u to %u, grid from %u, part %u struck at %u, let go at %u, sounds at %u, %u sounds before, quantise %u, swing %u\n", what, OVERDUB ? "overdub" : "first take", period, take_from - zero, take_to - zero, l.top - zero, s->part, s->at - zero, s->let_go - zero, tick - zero, s->sounded, quantise, swing);
    abort();
}

static void hear(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    (void)self; (void)pad;
    if (!velocity || note < LOWEST_NOTE) return;
    uint32_t n = note - LOWEST_NOTE;
    if (n >= count || part != struck[n].part) abort();
    struck_t *s = &struck[n];
    if (s->gone) fails("a note after the end of the take comes back", n, tick);
    if (!s->sounded && (int32_t)(tick - (s->due - EARLIEST)) < 0) fails("sounds again before its next round", n, tick);
    if (s->sounded && tick - s->last != period) fails("not once a round", n, tick);
    s->last = tick;
    s->sounded++;
}

static void let_go(uint32_t n)
{
    struck[n].held = 0;
    struck[n].let_go = now;
    loops_note(&l, struck[n].part, LOWEST_NOTE + n, 0, now);
}

static void go(uint32_t ticks)
{
    for (uint32_t to = now + ticks; now != to;) {
        uint32_t next = to - now < step ? to : now + step;
        for (uint32_t n = 0; n < count; n++) if (struck[n].held && (int32_t)(struck[n].let_go - next) < 0) next = struck[n].let_go;
        loops_run(&l, now, next);
        now = next;
        for (uint32_t n = 0; n < count; n++) if (struck[n].held && struck[n].let_go == now) let_go(n);
    }
}

static uint32_t sets_period(const uint8_t *d)
{
    l.any_beat = d[0] & 1u;
    return l.any_beat ? (1u + d[4] % 16u) * TICKS_A_BEAT : (uint32_t)SHORTEST << d[4] % 7u;
}

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t size)
{
    if (size < 9) return 0;
    loops_start(&l, hear, 0);
    memset(struck, 0, sizeof struck);
    count = 0;
    zero = now = d[0] & 2u ? 0u - 2000u : 1u << 20;
    l.top = zero;
    step = 1u + d[5] % 32u;
    quantise = NATURAL;
    swing = 0;
    period = sets_period(d);
    now += d[0] & 4u ? d[1] * 4u : 0u;
    if (!loops_record(&l, 0, now, 0)) abort();
    if (OVERDUB) {
        loops_note(&l, 0, BASE_NOTE, 100, now);
        go(100);
        loops_note(&l, 0, BASE_NOTE, 0, now);
        go(period - 100);
        if (loops_finish(&l, now, 0) != period) abort();
        quantise = d[2] > 128u ? NATURAL : d[2];
        swing = d[3] % 121u;
        l.loop[0].quantise = quantise;
        l.loop[0].swing = swing;
        go(d[6] * 16u);
        if (!loops_overdub(&l, 0)) abort();
    }
    take_from = take_to = now;
    for (size_t k = 8; k + 2 < size && count < STRUCK; k += 3) {
        uint32_t gap = d[k] + (d[k + 1] & 7u) * 256u, held = 1u + d[k + 2] * d[k + 2] / 8u;
        if (!OVERDUB && now + gap - take_from >= LONGEST - 4096u) break;
        go(gap);
        struck_t *s = &struck[count];
        *s = (struck_t){.at = now, .let_go = now + held, .due = OVERDUB ? now + period : now + NEVER, .held = 1, .part = (uint8_t)((d[k + 1] >> 3) % PARTS)};
        if (!loops_note(&l, s->part, LOWEST_NOTE + count, 100, now)) abort();
        count++;
        go(1);
    }
    if (!count) return 0;
    go(d[7] * 8u);
    int sets_tempo = !OVERDUB && d[0] & 8u;
    uint32_t since = now - take_from;
    take_to = now;
    uint32_t length = loops_finish(&l, now, sets_tempo);
    if (OVERDUB ? length != period : !length) abort();
    period = length;
    for (uint32_t n = 0; n < count; n++) {
        struck_t *s = &struck[n];
        uint32_t at = s->at - take_from, ready = s->held || !OVERDUB ? now : s->let_go;
        if (!OVERDUB) {
            at = sets_tempo ? at * length / since : at;
            s->gone = at >= length;
            s->due = sets_tempo ? now + at : s->at + length;
        }
        while (!s->gone && (int32_t)(s->due - EARLIEST - ready) < 0 && !s->sounded) s->due += period;
    }
    uint32_t most = now;
    for (uint32_t n = 0; n < count; n++) if (!struck[n].gone && (int32_t)(struck[n].due - most) > 0) most = struck[n].due;
    uint32_t due[STRUCK];
    for (uint32_t n = 0; n < count; n++) { due[n] = struck[n].due; if (!struck[n].sounded) struck[n].due = OVERDUB || !sets_tempo ? struck[n].at + period : now + (struck[n].at - take_from) * length / since; }
    go(most - now + 2u * period + LATEST + 1u);
    for (uint32_t n = 0; n < count; n++) if (!struck[n].gone && (!struck[n].sounded || (int32_t)(struck[n].last - (due[n] + period)) < -EARLIEST)) fails("does not come back in its round", n, now);
    loops_stop(&l, now);
    if (l.soundings) abort();
    return 0;
}
