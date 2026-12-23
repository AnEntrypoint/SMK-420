/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "strip.h"

enum { SCR_STEPS = 4, SCR_LEVEL_MS = 50, SCR_FALL_TURNS = 2 };
typedef struct { uint8_t step[16], still[16]; } scr_levels_t;

static void scr_outline_loop(uint8_t part[SCR_OUTLINE], const loops_t *l, uint32_t pad)
{
    const loop_t *p = &l->loop[pad];
    memset(part, 0, SCR_OUTLINE);
    if (p->chain == NO_CHAIN || !loop_full(p)) return;
    uint32_t period = loop_period(p), copies = loop_copies(p);
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next) {
        const note_t *n = &l->note[i];
        if (n->at >= p->content) continue;
        for (uint32_t copy = 0; copy < copies; copy++) {
            uint32_t start = n->at + copy * p->content, loud = 1u + n->velocity * 6u / 127u;
            if (start >= p->copied) break;
            uint32_t first = start * SCR_OUTLINE / period, last = n->part == DRUM_PART ? first : (start + n->length - 1u) * SCR_OUTLINE / period;
            for (uint32_t at = first; at <= last && at < SCR_OUTLINE; at++) if (part[at] < loud) part[at] = (uint8_t)loud;
        }
    }
}

static uint32_t scr_level(const uint8_t part[SCR_OUTLINE], uint32_t since, uint32_t length, uint32_t volume)
{
    return length ? ((part[since % length * SCR_OUTLINE / length] & 7u) * volume * SCR_STEPS + 444u) / 889u : 0u;
}

static uint32_t scr_level_turn(scr_levels_t *s, uint32_t pad, uint32_t heard)
{
    if (heard >= s->step[pad]) { s->step[pad] = (uint8_t)heard; s->still[pad] = 0; }
    else if (++s->still[pad] >= SCR_FALL_TURNS) { s->step[pad]--; s->still[pad] = 0; }
    return s->step[pad];
}
