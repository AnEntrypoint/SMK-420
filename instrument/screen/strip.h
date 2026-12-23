/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../controls/loops.h"
#include "screen.h"

enum { SCR_STRIP_TICKS = 4 * 4 * TICKS_A_BEAT, SCR_OUTLINE = 32 };

static uint32_t scr_share(uint32_t ticks, uint32_t whole) { return ticks * 15u / (whole / 16u); }

static void scr_strip_note(scr_strip_t *s, const note_t *n, uint32_t at, uint32_t page, uint32_t whole, uint32_t low, uint32_t high, int both)
{
    if (at < page || at >= page + whole || s->count == SCR_MARKS) return;
    uint32_t x = scr_share(at - page, whole), long_for = n->length == OPEN ? TICKS_A_STEP : n->length, w = scr_share(long_for, whole);
    scr_mark_t *m = &s->mark[s->count++];
    if (n->part == DRUM_PART) {
        uint32_t line = n->note % 12u;
        *m = (scr_mark_t){(uint8_t)x, 3, (uint8_t)(both ? 40u - line * 14u / 11u : 38u - line * 3u), (uint8_t)(both ? 2 : 3)};
    } else {
        uint32_t span = high - low < 12u ? 12u : high - low, tall = both ? 20u : 36u;
        *m = (scr_mark_t){(uint8_t)x, (uint8_t)(w < 3u ? 3u : w > 240u - x ? 240u - x : w), (uint8_t)(tall + 1u - (n->note - low) * tall / span), 4};
    }
    if (m->x + m->w > 240) m->w = (uint8_t)(240 - m->x);
}

static uint32_t scr_strip_loop(scr_strip_t *s, const loops_t *l, uint32_t pad, uint32_t now)
{
    const loop_t *p = &l->loop[pad];
    int takes = p->state == LOOP_RECORDING;
    if (p->state == LOOP_EMPTY || p->chain == NO_CHAIN) { s->count = 0; s->key = 0; s->revision++; return 0; }
    uint32_t inside = takes ? now - p->origin : loop_position(p, now) % loop_period(p), whole = SCR_STRIP_TICKS;
    if (takes) while (whole > 4u * TICKS_A_BEAT && inside < whole / 2u) whole /= 2u;
    else if (loop_period(p) < whole) whole = loop_period(p);
    uint32_t page = inside / whole * whole, at = scr_share(inside - page, whole);
    uint32_t key = 1u + pad + (uint32_t)p->state * 16u + (uint32_t)l->changes * 128u + page * 31u + whole * 7u + p->content + p->copied * 3u;
    if (key == s->key && (!takes || now - s->made < TICKS_A_STEP)) return at;
    uint32_t low = 127, high = 0, drums = 0, copies = takes ? 1u : loop_copies(p);
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next) {
        const note_t *n = &l->note[i];
        if (n->part == DRUM_PART) { drums++; continue; }
        if (n->note < low) low = n->note;
        if (n->note > high) high = n->note;
    }
    s->count = 0;
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next) {
        const note_t *n = &l->note[i];
        if (!takes && n->at >= p->content) continue;
        for (uint32_t copy = 0; copy < copies; copy++) {
            uint32_t start = n->at + copy * p->content;
            if (takes || start < p->copied) scr_strip_note(s, n, start, page, whole, low, high, drums && low <= high);
        }
    }
    s->key = key;
    s->made = now;
    s->bars = (uint8_t)(whole / (4u * TICKS_A_BEAT));
    s->state = takes ? SCR_RECORDS : p->state == LOOP_MUTED ? SCR_MUTED : SCR_PLAYS;
    s->revision++;
    return at;
}

static void scr_strip_outline(scr_strip_t *s, const uint8_t part[SCR_OUTLINE], uint32_t bars, uint32_t state)
{
    s->count = SCR_OUTLINE;
    s->bars = (uint8_t)bars;
    s->state = (uint8_t)state;
    s->revision++;
    for (uint32_t i = 0; i < SCR_OUTLINE; i++) {
        uint32_t tall = 2u + (part[i] & 7u) * 5u, x = i * 240u / SCR_OUTLINE;
        s->mark[i] = (scr_mark_t){(uint8_t)x, 6, (uint8_t)(21u - tall / 2u), (uint8_t)tall};
    }
}
