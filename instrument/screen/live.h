/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "level.h"

enum { SCR_FINE = TICKS_A_BEAT / SCR_BEAT };
typedef struct {
    uint8_t outline[LOOP_COUNT][SCR_PARTS_MOST];
    uint32_t shape[LOOP_COUNT], turned_ms;
    scr_levels_t levels;
    scr_strip_t strip;
} screen_live_t;

static char scr_sign_of(const loops_t *l, const loop_t *p)
{
    static const char SIGN[DRUM_PART + 1] = {'B', 'L', 'S', 'P', 'D'};
    uint16_t notes[DRUM_PART + 1] = {0};
    uint32_t most = DRUM_PART;
    if (p->chain == NO_CHAIN || !l->chain[p->chain].count) return 0;
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next) if (l->note[i].part <= DRUM_PART) notes[l->note[i].part]++;
    for (uint32_t part = 0; part < DRUM_PART; part++) if (notes[part] && (most == DRUM_PART || notes[part] > notes[most])) most = part;
    return SIGN[most];
}

static uint32_t scr_shape_of(const loops_t *l, const loop_t *p)
{
    return (((uint32_t)p->chain * 31u + l->step) * 31u + p->content) * 31u + p->copied + p->room * 7u + (uint32_t)(p->speed + 8) * 13u + (p->chain == NO_CHAIN ? 0u : l->chain[p->chain].count * 131u) + 1u;
}

static void scr_live_loop(screen_live_t *s, const loops_t *l, uint32_t pad, uint32_t now, uint32_t volume, scr_loop_t *to)
{
    const loop_t *p = &l->loop[pad];
    uint32_t shape = scr_shape_of(l, p);
    if (shape != s->shape[pad]) { s->shape[pad] = shape; to->sign = scr_sign_of(l, p); scr_outline_loop(s->outline[pad], l, pad); }
    int full = loop_full(p), takes = p->state == LOOP_RECORDING || p->state == LOOP_WAITING || l->take == pad;
    to->state = takes ? SCR_RECORDS : p->state == LOOP_PLAYING ? SCR_PLAYS : p->state == LOOP_MUTED ? SCR_MUTED : SCR_EMPTY;
    to->coming = full && !takes && l->waits >> pad & 1u ? to->state == SCR_PLAYS ? SCR_MUTED : SCR_PLAYS : to->state;
    to->level = (uint8_t)volume;
    to->length = (uint16_t)(full ? loop_ticks(p, loop_period(p)) / SCR_FINE : 0u);
    to->start = (uint32_t)((int32_t)(p->origin - l->top) / SCR_FINE);
    if (full && (int32_t)(p->origin - now) > 0) to->start -= to->length;
}

static void screen_loops(screen_live_t *s, const loops_t *l, uint32_t now, uint32_t now_ms, uint32_t picked, const uint8_t volume[LOOP_COUNT], screen_view_t *v)
{
    uint32_t longest = 0, longest_at = 0, turns = now_ms - s->turned_ms >= SCR_LEVEL_MS;
    v->beat = (now - l->top) / SCR_FINE;
    v->now_ms = now_ms;
    v->runs = !l->stopped;
    v->take = l->take;
    v->picked = l->take != NO_PAD ? l->take : (uint8_t)picked;
    v->next_free = (uint8_t)loops_free_pad(l, picked < LOOP_COUNT ? picked : LOOP_COUNT - 1u);
    if (turns) s->turned_ms = now_ms;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        scr_loop_t *to = &v->loop[pad];
        scr_live_loop(s, l, pad, now, volume[pad], to);
        uint32_t since = v->beat - to->start, sounds = to->state == SCR_PLAYS && !l->stopped;
        if (turns) to->loud = (uint8_t)scr_level_turn(&s->levels, pad, sounds ? scr_level(s->outline[pad], since, to->length, volume[pad]) : 0u);
        if (loop_full(&l->loop[pad]) && to->length > longest) { longest = to->length; longest_at = since % longest; }
    }
    v->bars_of = (uint8_t)(longest > SCR_BAR ? (longest + SCR_BAR - 1u) / SCR_BAR : 0u);
    v->bars_at = (uint8_t)(longest_at / SCR_BAR + 1u);
    v->take_length = 0;
    if (l->take != NO_PAD) {
        const loop_t *p = &l->loop[l->take];
        v->take_length = (uint16_t)(p->state == LOOP_RECORDING ? whole_length(now - p->origin, l->any_beat) / SCR_FINE : 0u);
        if (loop_full(p)) v->take_length = v->loop[l->take].length;
        if (p->state == LOOP_WAITING) v->loop[l->take].start = v->beat;
    }
    v->strip = &s->strip;
    v->strip_at = v->picked < LOOP_COUNT ? (uint8_t)scr_strip_loop(&s->strip, l, v->picked, now) : 0;
}
