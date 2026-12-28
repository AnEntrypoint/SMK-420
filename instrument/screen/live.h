/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "level.h"
#include "../controls/route.h"

enum { SCR_FINE = TICKS_A_BEAT / SCR_BEAT, SCR_TOUCH_MS = 1500, SCR_START_MS = 1500, SCR_HOLD_MS = 200, SCR_LOW_MS = 1500, SCR_WARN_MS = 5000, SCR_LEAF_MS = 6000 };
typedef struct {
    uint8_t outline[LOOP_COUNT][SCR_PARTS_MOST];
    uint32_t shape[LOOP_COUNT], turned_ms, turned_at;
    scr_levels_t levels;
    screen_extra_t extra;
    uint32_t touched_ms, began_ms, began, hold_ms, keys_ms, pressed_ms;
    uint8_t starts, touched, page, side, drum, loop, hold, shown, acts, keys_to;
    int32_t fader[CONTROL_FADERS];
    char gate[8], set[12], flags[28], what[16], where[16], now[3][12], there[3][12];
} screen_live_t;

static char scr_sign_of(const loops_t *l, const loop_t *p)
{
    static const char SIGN[DRUM_PART + 1] = {'B', 'L', 'S', 'P', 'D'};
    uint16_t notes[DRUM_PART + 1] = {0};
    uint32_t most = DRUM_PART;
    if (p->chain >= CHAIN_COUNT || !l->chain[p->chain].count) return 0;
    for (uint32_t i = scr_first_note(l, p->chain), left = NOTE_COUNT; i < NOTE_COUNT && left; i = scr_next_note(l, i), left--) if (l->note[i].part <= DRUM_PART) notes[l->note[i].part]++;
    for (uint32_t part = 0; part < DRUM_PART; part++) if (notes[part] && (most == DRUM_PART || notes[part] > notes[most])) most = part;
    return SIGN[most];
}

static uint32_t scr_shape_of(const loops_t *l, const loop_t *p)
{
    return (((uint32_t)p->chain * 31u + l->step) * 31u + p->content) * 31u + p->copied + p->room * 7u + (uint32_t)(p->speed + 8) * 13u + (p->chain >= CHAIN_COUNT ? 0u : l->chain[p->chain].count * 131u) + l->closed * 8191u + 1u;
}

static void scr_live_loop(screen_live_t *s, const loops_t *l, uint32_t pad, uint32_t now, uint32_t volume, scr_loop_t *to)
{
    const loop_t was = scr_loop_now(l, pad), *p = &was;
    uint32_t shape = scr_shape_of(l, p);
    if (shape != s->shape[pad]) { s->shape[pad] = shape; to->sign = scr_sign_of(l, p); scr_outline_loop(s->outline[pad], l, pad); }
    int full = loop_full(p), takes = p->state == LOOP_RECORDING || p->state == LOOP_WAITING || l->take == pad;
    to->state = takes ? SCR_RECORDS : p->state == LOOP_PLAYING ? SCR_PLAYS : p->state == LOOP_MUTED ? SCR_MUTED : SCR_EMPTY;
    to->coming = full && !takes && l->waits >> pad & 1u ? to->state == SCR_PLAYS ? SCR_MUTED : SCR_PLAYS : to->state;
    to->level = (uint8_t)volume;
    to->length = (uint16_t)(full ? loop_ticks(p, loop_period(p)) / SCR_FINE : 0u);
    to->start = (uint32_t)((int32_t)(p->origin - l->top) / SCR_FINE);
    if (full && to->length && (int32_t)(p->origin - now) > 0) to->start -= ((p->origin - now) / SCR_FINE / to->length + 1u) * to->length;
}

static void screen_loops(screen_live_t *s, const loops_t *l, uint32_t now, uint32_t now_ms, uint32_t picked, const uint8_t volume[LOOP_COUNT], screen_view_t *v)
{
    uint32_t longest = 0, longest_at = 0, turns = now_ms - s->turned_ms >= SCR_LEVEL_MS;
    v->beat = (now - l->top) / SCR_FINE;
    uint32_t passed = v->beat - s->turned_at;
    v->now_ms = now_ms;
    v->runs = !l->stopped;
    uint32_t take = scr_take_now(l);
    v->take = (uint8_t)take;
    v->picked = (uint8_t)(take != NO_PAD ? take : picked);
    v->next_free = (uint8_t)loops_offer(l, picked);
    if (turns) { s->turned_ms = now_ms; s->turned_at = v->beat; }
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        scr_loop_t *to = &v->loop[pad];
        scr_live_loop(s, l, pad, now, volume[pad], to);
        uint32_t since = v->beat - to->start, sounds = to->state == SCR_PLAYS && !l->stopped;
        if (turns) (void)scr_level_turn(&s->levels, pad, sounds ? scr_level_since(s->outline[pad], since, passed, to->length, volume[pad]) : 0u);
        to->loud = s->levels.step[pad];
        if (to->state != SCR_EMPTY && to->length > longest) { longest = to->length; longest_at = since % longest; }
    }
    v->bars_of = (uint8_t)(longest > SCR_BAR ? (longest + SCR_BAR - 1u) / SCR_BAR : 0u);
    v->bars_at = (uint8_t)(longest_at / SCR_BAR + 1u);
    v->take_length = 0;
    if (take != NO_PAD) {
        const loop_t was = scr_loop_now(l, take), *p = &was;
        v->take_length = (uint16_t)(p->state == LOOP_RECORDING ? whole_length(now - p->origin, l->any_beat) / SCR_FINE : 0u);
        if (loop_full(p)) v->take_length = v->loop[take].length;
        if (p->state == LOOP_WAITING) v->loop[take].start = v->beat;
    }
    v->extra = &s->extra;
    v->notes = (const uint8_t (*)[SCREEN_PARTS])s->outline;
    v->shapes = s->shape;
}

static void screen_touch(screen_live_t *s, uint32_t control, uint32_t now_ms)
{
    s->touched = (uint8_t)(control + 1u);
    s->touched_ms = now_ms;
}

static void screen_controls(screen_live_t *s, const controls_t *c, uint32_t now_ms, screen_view_t *v)
{
    uint32_t hold = controls_hold(c), page = hold == NO_HOLD ? PAGE_FIXED : PAGE_OF[hold];
    if (page == PAGE_FIXED) hold = NO_HOLD;
    if ((uint8_t)hold != s->hold) { s->hold = (uint8_t)hold; s->hold_ms = now_ms; s->touched = 0; }
    if (s->touched || s->acts) s->hold_ms = now_ms - SCR_HOLD_MS;
    if (now_ms - s->hold_ms < SCR_HOLD_MS) { hold = hold != NO_HOLD && s->shown ? s->shown - 1u : NO_HOLD; page = hold == NO_HOLD ? PAGE_FIXED : PAGE_OF[hold]; }
    s->shown = page == PAGE_FIXED ? 0u : (uint8_t)(hold + 1u);
    const provider_t *held = c->provider[controls_side_of(c, hold)], *plays = c->provider[c->side];
    if (c->side != s->side) s->pressed_ms = now_ms;
    if (c->side != s->side || now_ms - s->touched_ms >= SCR_TOUCH_MS) s->touched = 0;
    s->page = (uint8_t)page;
    s->side = c->side;
    v->page = (uint8_t)page;
    v->side = c->side;
    v->held = page != PAGE_FIXED;
    v->lower = (page == PAGE_PARA || page == PAGE_FX || page == PAGE_GLOBE) && now_ms - s->hold_ms >= SCR_HOLD_MS + SCR_LOW_MS;
    v->touched = s->touched ? (uint8_t)(s->touched - 1u) : SCR_NOBODY;
    for (uint32_t i = 0; i < CONTROL_COUNT; i++) {
        v->value[i] = held->get(held->self, hold, i);
        v->base[i] = job_base(job_banked(page, c->side, i, v->bank));
    }
    for (uint32_t i = 0; i < 4u; i++) v->envelope[i] = plays->get(plays->self, PARA, F1 + i);
    v->cutoff = plays->get(plays->self, NO_HOLD, c->side ? K6 : K4);
    v->resonance = plays->get(plays->self, NO_HOLD, K5);
}

static void screen_route(const route_t *r, screen_view_t *v)
{
    int out_plays_all = !r->drums_low && r->out && (!r->far || r->last_was_out);
    v->keys_to = out_plays_all ? SCR_TO_KO : r->far ? SCR_TO_MC420 : SCR_TO_SMK;
    v->low_to = r->drums_low && r->out ? SCR_TO_KO : v->keys_to;
}
