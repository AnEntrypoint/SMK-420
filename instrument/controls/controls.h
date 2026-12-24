/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "reading.h"

enum { CONTROL_KNOBS = 8, CONTROL_FADERS = 4, CONTROL_COUNT = CONTROL_KNOBS + CONTROL_FADERS, BUTTON_COUNT = 18, NO_HOLD = 255, TAP_MS = 350 };

typedef struct {
    void *self;
    int32_t (*get)(void *self, uint32_t hold, uint32_t control);
    void (*set)(void *self, uint32_t hold, uint32_t control, int32_t value);
    void (*hold)(void *self, uint32_t button, int on);
    void (*tap)(void *self, uint32_t button);
} provider_t;

typedef struct {
    const provider_t *provider[2];
    uint32_t own_holds, far_holds, held, used, modifiers, pair;
    uint32_t since[BUTTON_COUNT];
    int32_t place[CONTROL_FADERS], exact[CONTROL_FADERS];
    uint8_t order[BUTTON_COUNT], depth, side, exact_hold[CONTROL_FADERS], exact_side[CONTROL_FADERS];
} controls_t;

static void controls_start(controls_t *c, const provider_t *own, const provider_t *other, uint32_t own_holds)
{
    *c = (controls_t){.provider = {own, other}, .own_holds = own_holds};
    for (uint32_t f = 0; f < CONTROL_FADERS; f++) { c->place[f] = -1; c->exact_side[f] = 2; }
}

static uint32_t controls_side_of(const controls_t *c, uint32_t hold)
{
    if (hold == NO_HOLD) return c->side;
    return c->far_holds >> hold & 1u ? 1u : c->own_holds >> hold & 1u ? 0u : c->side;
}

static int controls_pair(const controls_t *c) { return c->pair && !c->side && (c->held & c->pair) == c->pair; }
static uint32_t controls_hold(const controls_t *c)
{
    if (!controls_pair(c)) return c->depth ? c->order[c->depth - 1u] : NO_HOLD;
    for (uint32_t n = c->depth; n--;) if (!(c->pair >> c->order[n] & 1u)) return c->order[n];
    return (uint32_t)__builtin_ctz(c->pair & c->own_holds);
}

static void controls_button(controls_t *c, uint32_t button, int down, uint32_t now_ms)
{
    uint32_t bit = 1u << button;
    const provider_t *p = c->provider[controls_side_of(c, button)];
    if (down) {
        if (c->held & bit) return;
        c->used &= ~bit;
        if (c->held && (c->modifiers & (c->held | bit))) c->used |= c->held | bit;
        c->held |= bit;
        if (c->pair && (c->held & c->pair) == c->pair) c->used |= c->pair;
        c->since[button] = now_ms;
        c->order[c->depth++] = (uint8_t)button;
        p->hold(p->self, button, 1);
        return;
    }
    if (!(c->held & bit)) return;
    c->held &= ~bit;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < c->depth; i++) if (c->order[i] != button) c->order[kept++] = c->order[i];
    c->depth = (uint8_t)kept;
    p->hold(p->self, button, 0);
    if (!(c->used & bit) && now_ms - c->since[button] < TAP_MS) p->tap(p->self, button);
}

static void controls_side(controls_t *c, uint32_t side)
{
    if (side == c->side) return;
    for (uint32_t i = 0; i < c->depth; i++) if (!((c->own_holds | c->far_holds) >> c->order[i] & 1u)) {
        const provider_t *from = c->provider[c->side], *to = c->provider[side];
        from->hold(from->self, c->order[i], 0);
        to->hold(to->self, c->order[i], 1);
    }
    c->used |= c->held;
    c->side = (uint8_t)side;
}

static void controls_far(controls_t *c, uint32_t holds)
{
    uint32_t were = c->far_holds, own = c->own_holds;
    for (uint32_t i = 0; i < c->depth; i++) {
        uint32_t button = c->order[i], from = were >> button & 1u ? 1u : own >> button & 1u ? 0u : c->side, to = holds >> button & 1u ? 1u : own >> button & 1u ? 0u : c->side;
        if (from == to) continue;
        c->provider[from]->hold(c->provider[from]->self, button, 0);
        c->provider[to]->hold(c->provider[to]->self, button, 1);
        c->used |= 1u << button;
    }
    c->far_holds = holds;
}

static void controls_touch(controls_t *c, uint32_t hold) { if (hold != NO_HOLD) c->used |= 1u << hold; }

static void controls_knob(controls_t *c, uint32_t knob, int32_t turn)
{
    if (!turn) return;
    uint32_t hold = controls_hold(c);
    const provider_t *p = c->provider[controls_side_of(c, hold)];
    int32_t value = p->get(p->self, hold, knob) + turn;
    controls_touch(c, hold);
    p->set(p->self, hold, knob, value < 0 ? 0 : value > VALUE_TOP ? VALUE_TOP : value);
}

static void controls_fader_to(controls_t *c, uint32_t fader, int32_t place, uint32_t side)
{
    int32_t from = c->place[fader];
    c->place[fader] = place;
    if (from < 0 || place == from) return;
    uint32_t hold = controls_hold(c);
    const provider_t *p = c->provider[side];
    int32_t value = p->get(p->self, hold, CONTROL_KNOBS + fader);
    if (c->exact_side[fader] != side || c->exact_hold[fader] != hold || c->exact[fader] >> VALUE_BITS != value)
        c->exact[fader] = value << VALUE_BITS;
    c->exact_side[fader] = (uint8_t)side;
    c->exact_hold[fader] = (uint8_t)hold;
    c->exact[fader] = fader_glide(c->exact[fader], from, place);
    controls_touch(c, hold);
    p->set(p->self, hold, CONTROL_KNOBS + fader, c->exact[fader] >> VALUE_BITS);
}

static void controls_fader(controls_t *c, uint32_t fader, int32_t place) { controls_fader_to(c, fader, place, controls_side_of(c, controls_hold(c))); }
