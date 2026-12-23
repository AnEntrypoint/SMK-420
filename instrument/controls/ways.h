/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { WAY_CHANNELS = 16, WAY_WORDS = 4, WAY_BEND_ROOM = 2, ALL_NOTES_OFF = 123, NO_BEND = 0xFFFF };

typedef struct {
    int (*ready)(void *self);
    uint32_t (*room)(void *self);
    void (*put)(void *self, uint32_t packet);
    void *self;
} way_out_t;
typedef struct { uint32_t held[WAY_CHANNELS][WAY_WORDS], owed[WAY_CHANNELS][WAY_WORDS]; uint16_t bend[WAY_CHANNELS], holds, owes, played, silence, bends; uint8_t there; } way_t;

static uint32_t voice_packet(uint32_t kind, uint32_t channel, uint32_t one, uint32_t two) { return kind | (kind << 4 | channel) << 8 | one << 16 | two << 24; }

static void way_forgets(way_t *w)
{
    memset(w->held, 0, sizeof w->held);
    memset(w->owed, 0, sizeof w->owed);
    w->holds = w->owes = w->bends = 0;
}

static int way_there(way_t *w, const way_out_t *o)
{
    if (o->ready(o->self)) { w->there = 1; return 1; }
    if (w->there) { w->silence |= w->played; w->played = 0; way_forgets(w); }
    w->there = 0;
    return 0;
}

static void way_pays(way_t *w, const way_out_t *o)
{
    if (!way_there(w, o)) return;
    uint32_t room = o->room(o->self);
    for (; w->silence && room; room--) {
        uint32_t c = (uint32_t)__builtin_ctz(w->silence);
        o->put(o->self, voice_packet(11, c, ALL_NOTES_OFF, 0));
        w->silence &= (uint16_t)~(1u << c);
    }
    for (uint32_t c = 0; w->owes && c < WAY_CHANNELS; c++) for (uint32_t n = 0; n < WAY_WORDS; n++) while (w->owed[c][n] && room) {
        uint32_t bit = (uint32_t)__builtin_ctz(w->owed[c][n]);
        o->put(o->self, voice_packet(8, c, n * 32u + bit, 0));
        w->owed[c][n] &= ~(1u << bit);
        w->owes--;
        room--;
    }
    for (; w->bends && !w->owes && room > (uint32_t)w->holds + WAY_BEND_ROOM; room--) {
        uint32_t c = (uint32_t)__builtin_ctz(w->bends);
        o->put(o->self, voice_packet(14, c, w->bend[c] & 127u, w->bend[c] >> 7));
        w->bends &= (uint16_t)~(1u << c);
    }
}

static void way_ends_all(way_t *w, uint32_t c)
{
    for (uint32_t n = 0; n < WAY_WORDS; n++) {
        w->holds = (uint16_t)(w->holds - (uint32_t)__builtin_popcount(w->held[c][n]));
        w->owes = (uint16_t)(w->owes - (uint32_t)__builtin_popcount(w->owed[c][n]));
        w->held[c][n] = w->owed[c][n] = 0;
    }
    w->silence |= (uint16_t)(1u << c);
}

static void way_sends(way_t *w, const way_out_t *o, uint32_t packet)
{
    uint32_t kind = packet & 15u, c = packet >> 8 & 15u, one = packet >> 16 & 127u, two = packet >> 24 & 127u, n = one / 32u, bit = 1u << one % 32u;
    if (!way_there(w, o)) return;
    way_pays(w, o);
    uint32_t room = o->room(o->self), kept = (uint32_t)w->holds + w->owes;
    if (kind == 9u && two) {
        if (w->owed[c][n] & bit || w->silence >> c & 1u || room <= kept + (w->held[c][n] & bit ? 0u : 1u)) return;
        o->put(o->self, packet);
        if (!(w->held[c][n] & bit)) { w->held[c][n] |= bit; w->holds++; }
        w->played |= (uint16_t)(1u << c);
        return;
    }
    if (kind == 8u || kind == 9u) {
        if (!(w->held[c][n] & bit)) return;
        w->held[c][n] &= ~bit;
        w->holds--;
        if (room) { o->put(o->self, packet); return; }
        w->owed[c][n] |= bit;
        w->owes++;
        return;
    }
    if (kind == 11u && one == ALL_NOTES_OFF) { way_ends_all(w, c); way_pays(w, o); return; }
    if (kind == 14u) { w->bend[c] = (uint16_t)(one | two << 7); w->bends |= (uint16_t)(1u << c); way_pays(w, o); return; }
    if (room > kept) o->put(o->self, packet);
}
