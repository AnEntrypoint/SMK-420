/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { HEARD_FROM = 4, HEARD_PARTS = 4, HEARD_WORDS = 4 };
typedef void (*heard_off_t)(void *self, uint32_t part, uint32_t note);
typedef struct { uint32_t held[HEARD_FROM][HEARD_PARTS][HEARD_WORDS], ends[HEARD_FROM]; uint8_t gone[HEARD_FROM], changed, any; } heard_t;

static void heard_note(heard_t *h, uint32_t from, uint32_t part, uint32_t note, uint32_t velocity)
{
    uint32_t bit = 1u << note % 32u, *word = &h->held[from % HEARD_FROM][part][note / 32u];
    *word = velocity ? *word | bit : *word & ~bit;
    h->changed = 1;
}

static uint32_t heard_any(heard_t *h)
{
    if (!h->changed) return h->any;
    uint32_t any = 0;
    for (uint32_t f = 0; f < HEARD_FROM; f++) for (uint32_t p = 0; p < HEARD_PARTS; p++) for (uint32_t n = 0; n < HEARD_WORDS; n++) any |= h->held[f][p][n];
    h->changed = 0;
    return h->any = any != 0;
}

static void heard_part_off(heard_t *h, uint32_t from, uint32_t part, heard_off_t off, void *self)
{
    from %= HEARD_FROM;
    for (uint32_t n = 0; n < HEARD_WORDS; n++) {
        uint32_t others = 0;
        for (uint32_t f = 0; f < HEARD_FROM; f++) if (f != from) others |= h->held[f][part][n];
        for (uint32_t left = h->held[from][part][n] & ~others; left; left &= left - 1u) off(self, part, n * 32u + (uint32_t)__builtin_ctz(left));
        h->held[from][part][n] = 0;
        h->changed = 1;
    }
}

static void heard_lost(heard_t *h, uint32_t from, uint32_t queued_to, heard_off_t off, void *self)
{
    from %= HEARD_FROM;
    h->ends[from] = queued_to;
    h->gone[from] = 1;
    for (uint32_t part = 0; part < HEARD_PARTS; part++) heard_part_off(h, from, part, off, self);
}

static int heard_from(const heard_t *h, uint32_t from)
{
    uint32_t any = 0;
    for (uint32_t p = 0; p < HEARD_PARTS; p++) for (uint32_t n = 0; n < HEARD_WORDS; n++) any |= h->held[from % HEARD_FROM][p][n];
    return any != 0;
}

static int heard_stale(heard_t *h, uint32_t from, uint32_t queued_at)
{
    from %= HEARD_FROM;
    if (!h->gone[from]) return 0;
    if ((int32_t)(queued_at - h->ends[from]) < 0) return 1;
    h->gone[from] = 0;
    return 0;
}
