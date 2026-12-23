/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { PHRASE_NOTES = 64, PHRASE_PLAYERS = 4, PHRASE_LONGEST = 65535 };
typedef void (*phrase_strikes_t)(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity);
typedef struct { uint16_t at, length; uint8_t note, velocity; } phrase_note_t;
typedef struct { phrase_note_t note[PHRASE_NOTES]; uint8_t count, sound; } phrase_t;
typedef struct { uint64_t sounding; uint32_t began; int8_t shift; uint8_t on, key, velocity, sound; } phrase_player_t;

static int phrase_add(phrase_t *p, uint32_t at, uint32_t length, uint32_t note, uint32_t velocity)
{
    if (p->count >= PHRASE_NOTES || at > PHRASE_LONGEST) return 0;
    p->note[p->count++] = (phrase_note_t){(uint16_t)at, (uint16_t)(length > PHRASE_LONGEST ? PHRASE_LONGEST : length ? length : 1u), (uint8_t)note, (uint8_t)velocity};
    return 1;
}

static void phrase_strikes(const phrase_t *p, phrase_player_t *y, uint32_t n, uint32_t tick, int on, phrase_strikes_t strikes, void *self)
{
    int32_t note = p->note[n].note + y->shift;
    if (note < 0 || note > 127) return;
    if (on) y->sounding |= 1ull << n; else y->sounding &= ~(1ull << n);
    uint32_t velocity = (uint32_t)p->note[n].velocity * y->velocity / 100u;
    strikes(self, tick, y->sound, (uint32_t)note, !on ? 0u : velocity > 127u ? 127u : velocity ? velocity : 1u);
}

static void phrase_lets_go(const phrase_t *p, phrase_player_t *y, uint32_t tick, phrase_strikes_t strikes, void *self)
{
    for (uint32_t n = 0; n < p->count; n++) if (y->sounding >> n & 1u) phrase_strikes(p, y, n, tick, 0, strikes, self);
    y->on = 0;
}

static void phrase_begins(const phrase_t *p, phrase_player_t players[PHRASE_PLAYERS], uint32_t key, int32_t shift, uint32_t velocity, uint32_t tick, phrase_strikes_t strikes, void *self)
{
    phrase_player_t *y = players;
    for (phrase_player_t *z = players; z < players + PHRASE_PLAYERS; z++) if (!z->on) { y = z; break; } else if ((int32_t)(z->began - y->began) < 0) y = z;
    if (y->on) phrase_lets_go(p, y, tick, strikes, self);
    *y = (phrase_player_t){.began = tick, .shift = (int8_t)shift, .on = 1, .key = (uint8_t)key, .velocity = (uint8_t)velocity, .sound = p->sound};
}

static void phrase_run(const phrase_t *p, phrase_player_t players[PHRASE_PLAYERS], uint32_t from, uint32_t to, phrase_strikes_t strikes, void *self)
{
    for (phrase_player_t *y = players; y < players + PHRASE_PLAYERS; y++) {
        if (!y->on) continue;
        for (uint32_t n = 0; n < p->count; n++) {
            uint32_t ends = y->began + p->note[n].at + p->note[n].length;
            if (y->sounding >> n & 1u && (int32_t)(ends - to) < 0) phrase_strikes(p, y, n, ends, 0, strikes, self);
        }
        for (uint32_t n = 0; n < p->count; n++) if (y->began + p->note[n].at - from < to - from) phrase_strikes(p, y, n, y->began + p->note[n].at, 1, strikes, self);
    }
}

static int phrase_sounds(const phrase_player_t players[PHRASE_PLAYERS]) { int on = 0; for (uint32_t y = 0; y < PHRASE_PLAYERS; y++) on |= players[y].on; return on; }
