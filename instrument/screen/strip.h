/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../controls/loops.h"
#include "screen.h"

enum { SCR_STRIP_TICKS = 4 * 4 * TICKS_A_BEAT, SCR_OUTLINE = 32, SCR_PARTS_MOST = 4 * SCR_OUTLINE };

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

static uint32_t scr_share(uint32_t ticks, uint32_t whole) { return ticks * 15u / (whole / 16u); }

typedef struct { uint32_t page, whole, low, high; uint16_t drums; } scr_window_t;

static uint32_t scr_lanes(uint32_t drums) { uint32_t n = 0; for (; drums; drums &= drums - 1u) n++; return n; }

static void scr_strip_note(scr_strip_t *s, const note_t *n, uint32_t at, const scr_window_t *in)
{
    if (at < in->page || at >= in->page + in->whole || s->count == SCR_MARKS) return;
    uint32_t note = n->note, length = n->length;
    int drum = n->part == DRUM_PART, both = in->drums && in->low <= in->high;
    if (drum ? !(in->drums >> note % 12u & 1u) : note < in->low || note > in->high) return;
    uint32_t x = scr_share(at - in->page, in->whole), w = scr_share(drum ? TICKS_A_STEP * 2u / 3u : length == OPEN ? TICKS_A_STEP : length, in->whole), y, h;
    if (drum) {
        uint32_t lanes = scr_lanes(in->drums), under = scr_lanes(in->drums & ((1u << note % 12u) - 1u)), room = both ? 18u : 40u, lane = room / lanes;
        h = lane > 10u ? 9u : lane > 2u ? lane - 1u : lane ? lane : 1u;
        y = 40u - (under + 1u) * room / lanes;
    } else {
        uint32_t span = in->high - in->low < 12u ? 12u : in->high - in->low, tall = both ? 16u : 34u;
        h = both ? 4u : 5u;
        y = tall + 1u - (note - in->low) * tall / span;
    }
    if (w < 3u) w = 3u;
    if (w > 240u - x) w = 240u - x;
    s->mark[s->count++] = (scr_mark_t){(uint8_t)x, (uint8_t)w, (uint8_t)y, (uint8_t)h};
}

static uint32_t scr_strip_loop(scr_strip_t *s, const loops_t *l, uint32_t pad, uint32_t now)
{
    const loop_t seen = scr_loop_now(l, pad), *p = &seen;
    int takes = p->state == LOOP_RECORDING;
    if (p->state == LOOP_EMPTY || p->chain >= CHAIN_COUNT || (!takes && !p->content)) { s->count = 0; s->key = 0; s->revision++; return 0; }
    uint32_t inside = takes ? now - p->origin : loop_position(p, now) % loop_period(p), whole = SCR_STRIP_TICKS;
    if (takes) while (whole > 4u * TICKS_A_BEAT && inside < whole / 2u) whole /= 2u;
    else if (loop_period(p) < whole) whole = loop_period(p);
    uint32_t page = inside / whole * whole, at = scr_share(inside - page, whole);
    uint32_t key = 1u + pad + (uint32_t)p->state * 16u + (uint32_t)l->changes * 128u + page * 31u + whole * 7u + p->content + p->copied * 3u;
    if (key == s->key && (!takes || now - s->made < TICKS_A_STEP)) return at;
    scr_window_t in = {page, whole, 127, 0, 0};
    uint32_t copies = takes ? 1u : loop_copies(p);
    for (uint32_t i = scr_first_note(l, p->chain), left = NOTE_COUNT; i < NOTE_COUNT && left; i = scr_next_note(l, i), left--) {
        const note_t *n = &l->note[i];
        if (n->part == DRUM_PART) { in.drums |= (uint16_t)(1u << n->note % 12u); continue; }
        if (n->note < in.low) in.low = n->note;
        if (n->note > in.high) in.high = n->note;
    }
    s->count = 0;
    for (uint32_t i = scr_first_note(l, p->chain), left = NOTE_COUNT; i < NOTE_COUNT && left; i = scr_next_note(l, i), left--) {
        const note_t *n = &l->note[i];
        if (!takes && n->at >= p->content) continue;
        for (uint32_t copy = 0; copy < copies; copy++) {
            uint32_t start = n->at + copy * p->content;
            if (takes || start < p->copied) scr_strip_note(s, n, start, &in);
        }
    }
    s->key = key;
    s->made = now;
    s->bars = (uint8_t)(whole / (4u * TICKS_A_BEAT));
    s->state = takes ? SCR_RECORDS : p->state == LOOP_MUTED ? SCR_MUTED : SCR_PLAYS;
    s->revision++;
    return at;
}

static void scr_strip_parts(scr_strip_t *s, const uint8_t part[SCR_PARTS_MOST], uint32_t parts, uint32_t length, uint32_t state)
{
    uint32_t together = parts / SCR_OUTLINE;
    s->count = SCR_OUTLINE;
    s->bars = (uint8_t)(length / SCR_BAR);
    s->state = (uint8_t)state;
    s->revision++;
    for (uint32_t i = 0; i < SCR_OUTLINE; i++) {
        uint32_t loud = 0;
        for (uint32_t k = 0; k < together; k++) if ((part[i * together + k] & 7u) > loud) loud = part[i * together + k] & 7u;
        uint32_t tall = 2u + loud * 5u;
        s->mark[i] = (scr_mark_t){(uint8_t)(i * 240u / SCR_OUTLINE), 6, (uint8_t)(20u - tall / 2u), (uint8_t)tall};
    }
}

static void scr_strip_outline(scr_strip_t *s, const uint8_t part[SCR_PARTS_MOST], uint32_t length, uint32_t state) { scr_strip_parts(s, part, scr_parts(length), length, state); }
