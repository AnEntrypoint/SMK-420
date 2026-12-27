/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { LINK_FRAME = 40, LINK_FRAMES = 8, LINK_PORTS = 3, LINK_QUEUE = 96, LINK_TURNS = 16, LINK_CROWDED = 24, LINK_CHANNELS = 16, LINK_NOWHERE = 255 };
enum { LINK_HELLO = 0x41, LINK_MODE = 0x42, LINK_TEMPO = 0x43, LINK_REFRESH = 0x45, LINK_PLACES = 0x46, LINK_ELITE = 3 };
enum { LINK_HELLO_MS = 1000, LINK_TEMPO_MS = 10000, LINK_FLUSH_MS = 8, LINK_STEP = 16, LINK_MOST = 63 };

typedef struct { uint8_t byte[LINK_FRAMES][LINK_FRAME], count[LINK_FRAMES], some, inside; volatile uint8_t w, r; } link_in_t;

static void link_in_byte(link_in_t *q, uint32_t b)
{
    static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
    if (b >= 0xF8u) return;
    if (b == 0xF0u) { q->some = 0; q->inside = (uint8_t)(q->w - q->r) < LINK_FRAMES; }
    else if (b & 0x80u && b != 0xF7u) q->inside = 0;
    if (!q->inside) return;
    if (q->some == LINK_FRAME || (q->some < sizeof HEAD && b != HEAD[q->some])) { q->inside = 0; return; }
    uint32_t at = q->w % LINK_FRAMES;
    q->byte[at][q->some++] = (uint8_t)b;
    if (b != 0xF7u) return;
    q->count[at] = q->some;
    q->inside = 0;
    __asm__ volatile("" ::: "memory");
    q->w++;
}

static const uint8_t *link_in_frame(const link_in_t *q, uint32_t *count)
{
    if (q->r == q->w) return 0;
    __asm__ volatile("" ::: "memory");
    *count = q->count[q->r % LINK_FRAMES];
    return q->byte[q->r % LINK_FRAMES];
}
static void link_in_done(link_in_t *q) { __asm__ volatile("" ::: "memory"); q->r++; }
static void link_in_forget(link_in_t *q) { q->r = q->w; }

typedef struct { int32_t units; uint8_t channel, cc, per_step; } link_turn_t;
typedef struct {
    uint32_t packet[LINK_QUEUE], w, r, room[LINK_PORTS], hello_ms, tempo_ms, flushed_ms, lost;
    link_turn_t turn[LINK_TURNS];
    uint32_t down[LINK_CHANNELS][4], owed[LINK_CHANNELS][4];
    uint16_t tempo, fader[4], session[LINK_PORTS];
    uint8_t owes, owes_to, to[LINK_QUEUE], up, was_up, port, turns_at, plays, faders, undo_down, bends, bend_low, bend_high, wheel, wheels, pedal;
} link_t;

static uint32_t link_voice(uint32_t status, uint32_t channel, uint32_t one, uint32_t two) { return status >> 4 | (status | (channel - 1u)) << 8 | (one & 127u) << 16 | (two & 127u) << 24; }

static void link_put(link_t *l, uint32_t port, uint32_t packet)
{
    if (port >= LINK_PORTS) return;
    if (l->w - l->r >= LINK_QUEUE) { l->lost++; return; }
    l->packet[l->w % LINK_QUEUE] = packet;
    l->to[l->w % LINK_QUEUE] = (uint8_t)port;
    l->w++;
}

static void link_frame(link_t *l, uint32_t port, uint32_t type, const uint8_t p[4])
{
    if (l->w - l->r + 4u > LINK_QUEUE) { l->lost++; return; }
    link_put(l, port, 4u | 0xF0u << 8 | 0x7Du << 16 | 0x4Du << 24);
    link_put(l, port, 4u | 0x34u << 8 | 0x01u << 16 | type << 24);
    link_put(l, port, 4u | (uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24);
    link_put(l, port, 6u | (uint32_t)p[3] << 8 | 0xF7u << 16);
}

static int link_down(const link_t *l, uint32_t channel, uint32_t note) { return l->down[channel - 1u][note >> 5 & 3u] >> (note & 31u) & 1u; }

static void link_note(link_t *l, uint32_t channel, uint32_t note, uint32_t velocity)
{
    uint32_t *down = &l->down[channel - 1u][note >> 5 & 3u], *owed = &l->owed[channel - 1u][note >> 5 & 3u], bit = 1u << (note & 31u);
    if (l->port >= LINK_PORTS || (velocity && l->w - l->r >= LINK_QUEUE * 2u / 3u)) { l->lost++; return; }
    if (velocity) { *down |= bit; *owed &= ~bit; }
    else *down &= ~bit;
    if (!velocity && l->w - l->r >= LINK_QUEUE) { *owed |= bit; l->owes = 1; l->owes_to = l->port; return; }
    link_put(l, l->port, link_voice(velocity ? 0x90u : 0x80u, channel, note, velocity));
}

static void link_pays_owed(link_t *l)
{
    if (!l->owes) return;
    for (uint32_t channel = 0; channel < LINK_CHANNELS; channel++) for (uint32_t n = 0; n < 4u; n++) while (l->owed[channel][n]) {
        if (l->w - l->r >= LINK_QUEUE) return;
        uint32_t bit = (uint32_t)__builtin_ctz(l->owed[channel][n]);
        l->owed[channel][n] &= l->owed[channel][n] - 1u;
        link_put(l, l->owes_to, link_voice(0x80u, channel + 1u, n * 32u + bit, 0));
    }
    l->owes = 0;
}

static void link_lets_go(link_t *l)
{
    if (l->port >= LINK_PORTS) return;
    for (uint32_t at = l->r; at != l->w; at++) if (l->to[at % LINK_QUEUE] == l->port && (l->packet[at % LINK_QUEUE] & 15u) == 9u) l->packet[at % LINK_QUEUE] = (l->packet[at % LINK_QUEUE] & 0x007F0F00u) | 0x8008u;
    if (l->owes && l->owes_to != l->port) memset(l->owed, 0, sizeof l->owed);
    for (uint32_t channel = 0; channel < LINK_CHANNELS; channel++) for (uint32_t n = 0; n < 4u; n++) { l->owed[channel][n] |= l->down[channel][n]; l->down[channel][n] = 0; }
    l->owes = 1;
    l->owes_to = l->port;
    link_pays_owed(l);
}
static void link_tap(link_t *l, uint32_t channel, uint32_t note) { link_note(l, channel, note, 127); link_note(l, channel, note, 0); }

static void link_turn_sends(link_t *l, link_turn_t *t)
{
    for (int32_t steps = t->units / t->per_step; steps && l->w - l->r < LINK_QUEUE - 8u;) {
        int32_t now = steps > LINK_MOST ? LINK_MOST : steps < -LINK_MOST ? -LINK_MOST : steps;
        link_put(l, l->port, link_voice(0xB0u, t->channel, t->cc, (uint32_t)(64 + now)));
        steps -= now;
        t->units -= now * t->per_step;
    }
}

static void link_turns(link_t *l, uint32_t channel, uint32_t cc, int32_t units, uint32_t per_step)
{
    link_turn_t *t = 0;
    for (uint32_t n = 0; n < LINK_TURNS; n++) if (l->turn[n].per_step && l->turn[n].channel == channel && l->turn[n].cc == cc) t = &l->turn[n];
    if (!t) {
        t = &l->turn[l->turns_at++ % LINK_TURNS];
        if (t->per_step) link_turn_sends(l, t);
        *t = (link_turn_t){.channel = (uint8_t)channel, .cc = (uint8_t)cc, .per_step = (uint8_t)per_step};
    }
    t->units += units;
}

static void link_flush(link_t *l, uint32_t now_ms)
{
    link_pays_owed(l);
    if (now_ms - l->flushed_ms < LINK_FLUSH_MS || l->port >= LINK_PORTS || l->room[l->port] < LINK_CROWDED || l->w - l->r > LINK_QUEUE / 2u) return;
    l->flushed_ms = now_ms;
    for (uint32_t n = 0; n < LINK_TURNS; n++) if (l->turn[n].per_step) link_turn_sends(l, &l->turn[n]);
    for (uint32_t f = 0; f < 4u; f++) if (l->faders >> f & 1u) {
        link_put(l, l->port, link_voice(0xB0u, 16, 102u + f, l->fader[f] & 127u));
        link_put(l, l->port, link_voice(0xB0u, 16, 70u + f, l->fader[f] >> 7));
    }
    if (l->bends) link_put(l, l->port, link_voice(0xE0u, 13, l->bend_low, l->bend_high));
    if (l->wheels) link_put(l, l->port, link_voice(0xB0u, 13, 1, l->wheel));
    l->faders = l->bends = l->wheels = 0;
}

static void link_forgets(link_t *l)
{
    link_lets_go(l);
    memset(l->turn, 0, sizeof l->turn);
    l->faders = l->bends = l->wheels = l->undo_down = l->wheel = l->pedal = 0;
    l->port = LINK_NOWHERE;
}

static void link_start(link_t *l) { memset(l, 0, sizeof *l); l->port = LINK_NOWHERE; link_forgets(l); }
