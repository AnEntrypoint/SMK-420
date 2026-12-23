/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../controls/loops.h"
#include "screen.h"

enum { SCR_OUTLINE = 32, SCR_PARTS_MOST = 4 * SCR_OUTLINE };

_Static_assert(sizeof(loop_t) % 4u == 0, "a loop is read by words");
typedef uint32_t __attribute__((may_alias)) scr_shared_t;

static loop_t scr_loop_now(const loops_t *l, uint32_t pad)
{
    loop_t now;
    const volatile scr_shared_t *from = (const volatile scr_shared_t *)&l->loop[pad];
    for (uint32_t i = 0; i < sizeof now / 4u; i++) ((scr_shared_t *)&now)[i] = from[i];
    return now;
}

static uint32_t scr_take_now(const loops_t *l) { uint32_t take = *(const volatile uint8_t *)&l->take; return take < LOOP_COUNT ? take : NO_PAD; }
static uint32_t scr_first_note(const loops_t *l, uint32_t chain) { return *(const volatile uint16_t *)&l->chain[chain].head; }
static uint32_t scr_next_note(const loops_t *l, uint32_t note) { return *(const volatile uint16_t *)&l->note[note].next; }

static uint32_t scr_parts(uint32_t length) { return SCR_OUTLINE * (length > 16u * SCR_BEAT ? 4u : length > 8u * SCR_BEAT ? 2u : 1u); }
