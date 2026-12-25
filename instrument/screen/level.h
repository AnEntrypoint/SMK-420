/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "looked.h"

enum { SCR_STEPS = 4, SCR_LEVEL_MS = 50, SCR_FALL_TURNS = 2 };
typedef struct { uint8_t step[16], still[16]; } scr_levels_t;

static uint32_t scr_quieter(uint32_t volume)
{
    uint32_t decibels = 0;
    if (!volume) return 99;
    while (volume < 64u) { volume *= 2u; decibels += 6u; }
    return decibels + (volume < 127u ? 127u - volume : 0u) * 6u / 64u;
}

static void scr_outline_loop(uint8_t part[SCR_PARTS_MOST], const loops_t *l, uint32_t pad)
{
    const loop_t seen = scr_loop_now(l, pad), *p = &seen;
    memset(part, 0, SCR_PARTS_MOST);
    if (p->chain >= CHAIN_COUNT || !loop_full(p) || !p->content) return;
    uint32_t period = loop_period(p), copies = loop_copies(p), parts = scr_parts(period / (TICKS_A_BEAT / SCR_BEAT));
    for (uint32_t i = scr_first_note(l, p->chain), left = NOTE_COUNT; i < NOTE_COUNT && left; i = scr_next_note(l, i), left--) {
        const note_t *n = &l->note[i];
        if (n->at >= p->content || !n->velocity) continue;
        uint32_t under = scr_quieter(n->velocity) / 5u, loud = under > 6u ? 1u : 7u - under;
        for (uint32_t copy = 0; copy < copies; copy++) {
            uint32_t start = n->at + copy * p->content;
            if (start >= p->copied) break;
            uint32_t first = start * parts / period, last = n->part == DRUM_PART || !n->length ? first : (start + n->length - 1u) * parts / period;
            for (uint32_t at = first; at <= last && at < parts; at++) if (part[at] < loud) part[at] = (uint8_t)loud;
        }
    }
}

static uint32_t scr_level_heard(uint32_t loud, uint32_t volume)
{
    if (!loud) return 0;
    uint32_t under = (7u - loud) * 5u + scr_quieter(volume);
    return under >= 35u ? 0u : ((35u - under) * SCR_STEPS + 17u) / 35u;
}

static uint32_t scr_level(const uint8_t part[SCR_PARTS_MOST], uint32_t since, uint32_t length, uint32_t volume)
{
    return scr_level_heard(length ? part[since % length * scr_parts(length) / length] & 7u : 0u, volume);
}

static uint32_t scr_parts_passed(uint32_t since, uint32_t passed, uint32_t length, uint32_t parts)
{
    if (passed > since) passed = since;
    if (passed + length / parts >= length) return parts;
    return (since % length * parts / length + parts - (since - passed) % length * parts / length) % parts;
}

static uint32_t scr_level_since(const uint8_t part[SCR_PARTS_MOST], uint32_t since, uint32_t passed, uint32_t length, uint32_t volume)
{
    if (!length) return 0;
    uint32_t parts = scr_parts(length), at = since % length * parts / length, loud = part[at] & 7u;
    for (uint32_t n = 1, all = scr_parts_passed(since, passed, length, parts); n < all; n++) {
        at = (at ? at : parts) - 1u;
        if ((part[at] & 7u) > loud) loud = part[at] & 7u;
    }
    return scr_level_heard(loud, volume);
}

static uint32_t scr_level_turn(scr_levels_t *s, uint32_t pad, uint32_t heard)
{
    if (heard >= s->step[pad]) { s->step[pad] = (uint8_t)heard; s->still[pad] = 0; }
    else if (++s->still[pad] >= SCR_FALL_TURNS) { s->step[pad]--; s->still[pad] = 0; }
    return s->step[pad];
}
