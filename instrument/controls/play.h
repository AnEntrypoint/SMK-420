/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { PLAY_BEAT = 960, PLAY_STEP = 240, PLAY_BAR = 3840, ARP_NOTES = 16, ARP_RATES = 11, REPEAT_RATES = 9, RATE_KEYS = 8, SCALES = 8, CHORDS = 12, CHORD_NOTES = 5, DRUM_KEYS = 12 };
enum { ARP_UP, ARP_DOWN, ARP_BOTH, ARP_RANDOM, ARP_PLAYED };
typedef void (*strike_t)(void *self, uint32_t tick, uint32_t note, uint32_t velocity);

static const uint16_t ARP_TICKS[ARP_RATES] = {240, 3840, 1920, 960, 640, 480, 320, 240, 160, 120, 80};
static const uint16_t REPEAT_TICKS[REPEAT_RATES] = {240, 960, 640, 480, 320, 240, 160, 120, 80};
static const uint8_t RATE_OF_KEY[RATE_KEYS] = {1, 2, 3, 4, 5, 6, 7, 8};
static const uint16_t SCALE_NOTES[SCALES] = {0x5AD, 0x5AB, 0x6AD, 0x9AD, 0x4A9, 0xAB5, 0x4E9, 0x555};
static const int8_t CHORD_SHAPE[CHORDS][CHORD_NOTES] = {
    {0, 3, 7, -1, -1}, {0, 4, 7, -1, -1}, {0, 3, 7, 10, -1}, {0, 4, 7, 11, -1}, {0, 3, 7, 10, 14}, {0, 2, 7, -1, -1},
    {0, 5, 7, -1, -1}, {0, 3, 6, -1, -1}, {0, 7, 12, -1, -1}, {0, 12, 24, -1, -1}, {0, 5, 10, 15, -1}, {0, 7, 15, 26, -1},
};
static const uint16_t NATURAL_STEPS[DRUM_KEYS] = {0x1111, 0x9249, 0x1010, 0x1010, 0x4000, 0x4924, 0xFFFF, 0x2492, 0xFFFF, 0xA400, 0x4444, 0x5555};
static const uint16_t NATURAL_LOUD[DRUM_KEYS] = {0x1111, 0x0049, 0x1010, 0x1010, 0x4000, 0x0104, 0x4444, 0x0410, 0x4444, 0x2000, 0x4444, 0x1111};

static uint32_t scale_fit(uint32_t scale, uint32_t root, uint32_t note)
{
    while (!(SCALE_NOTES[scale] >> (note + 12u - root) % 12u & 1u) && note) note--;
    return note;
}

static int32_t scale_step(uint32_t scale, uint32_t root, int32_t note, int32_t steps)
{
    int32_t way = steps < 0 ? -1 : 1;
    for (int32_t left = steps * way; left && note > 0 && note < 127;) {
        note += way;
        if (SCALE_NOTES[scale] >> ((uint32_t)note + 12u - root) % 12u & 1u) left--;
    }
    return note;
}

static uint32_t chord_notes(uint32_t chord, uint32_t inversion, uint32_t spread, uint32_t root, uint8_t *out)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < CHORD_NOTES && CHORD_SHAPE[chord][i] >= 0; i++) n++;
    for (uint32_t i = 0; i < n; i++) {
        int32_t note = (int32_t)root + CHORD_SHAPE[chord][i] + (i < inversion ? 12 : 0) + (i & 1u ? 12 * (int32_t)spread : 0);
        while (note > 127) note -= 12;
        out[i] = (uint8_t)note;
    }
    return n;
}

typedef struct {
    uint8_t note[ARP_NOTES], velocity[ARP_NOTES], count, down, on, latch, octaves, rate, direction, accent, swing, sounding, fresh;
    int8_t transpose;
    uint16_t gate;
    uint32_t off_at, turn, seed;
} arp_t;

static void arp_start(arp_t *a, uint32_t rate) { *a = (arp_t){.octaves = rate ? 2 : 1, .rate = (uint8_t)rate, .gate = 128, .seed = 7}; }

static void arp_press(arp_t *a, uint32_t note, uint32_t velocity)
{
    if (a->latch && !a->down) { a->count = 0; a->turn = 0; }
    a->down++;
    for (uint32_t i = 0; i < a->count; i++) if (a->note[i] == note) return;
    if (a->count == ARP_NOTES) return;
    if (!a->count) a->turn = 0;
    a->note[a->count] = (uint8_t)note;
    a->velocity[a->count++] = (uint8_t)velocity;
}

static void arp_release(arp_t *a, uint32_t note)
{
    if (a->down) a->down--;
    if (a->latch) return;
    for (uint32_t i = 0; i < a->count; i++) if (a->note[i] == note) {
        a->count--;
        memmove(&a->note[i], &a->note[i + 1u], a->count - i);
        memmove(&a->velocity[i], &a->velocity[i + 1u], a->count - i);
        return;
    }
}

static void arp_quiet(arp_t *a, uint32_t now, strike_t strike, void *self)
{
    if (a->sounding) strike(self, now, a->sounding - 1u, 0);
    a->sounding = 0;
}

static void arp_clear(arp_t *a, uint32_t now, strike_t strike, void *self) { arp_quiet(a, now, strike, self); a->count = a->down = 0; }

static void arp_strike(arp_t *a, uint32_t tick, uint32_t step, strike_t strike, void *self)
{
    uint32_t whole = (uint32_t)a->count * a->octaves, at = a->turn % whole;
    if (a->direction == ARP_DOWN) at = whole - 1u - at;
    if (a->direction == ARP_BOTH && whole > 1u) { at = a->turn % (2u * whole - 2u); if (at >= whole) at = 2u * whole - 2u - at; }
    if (a->direction == ARP_RANDOM) { a->seed = a->seed * 1664525u + 1013904223u; at = (a->seed >> 16) % whole; }
    uint32_t want = at % a->count, index = want;
    if (a->direction != ARP_PLAYED) for (uint32_t i = 0; i < a->count; i++) {
        uint32_t under = 0;
        for (uint32_t j = 0; j < a->count; j++) under += a->note[j] < a->note[i];
        if (under == want) index = i;
    }
    int32_t note = a->note[index] + 12 * (int32_t)(at / a->count) + a->transpose;
    a->turn++;
    arp_quiet(a, tick, strike, self);
    if (note < 0 || note > 127) return;
    uint32_t velocity = a->velocity[index], length = (uint32_t)ARP_TICKS[a->rate] * a->gate / 256u;
    if (step & 1u) velocity -= velocity * a->accent / 160u;
    strike(self, tick, (uint32_t)note, velocity ? velocity : 1u);
    a->sounding = (uint8_t)(note + 1);
    a->off_at = tick + (length ? length : 1u);
}

static uint32_t step_from(uint32_t top, uint32_t from, uint32_t every)
{
    int32_t since = (int32_t)(from - top);
    return since < 0 ? 0u - ((uint32_t)-since + every - 1u) / every : (uint32_t)since / every;
}

static void arp_run(arp_t *a, uint32_t top, uint32_t from, uint32_t to, strike_t strike, void *self)
{
    if (a->sounding && (int32_t)(a->off_at - to) < 0) arp_quiet(a, (int32_t)(a->off_at - from) < 0 ? from : a->off_at, strike, self);
    if (!a->on || !a->count) return;
    uint32_t every = ARP_TICKS[a->rate], swing = every <= PLAY_STEP ? a->swing * every / PLAY_STEP : 0;
    for (uint32_t step = step_from(top, from, every); ; step++) {
        uint32_t tick = top + step * every + (step & 1u ? swing : 0u);
        if ((int32_t)(tick - to) >= 0) break;
        if ((int32_t)(tick - from) < 0 || (!a->rate && !(step & 3u))) continue;
        arp_strike(a, tick, step, strike, self);
    }
}

typedef struct { uint16_t down, latched, steps[DRUM_KEYS]; uint8_t velocity[DRUM_KEYS], on, latch, rate, accent, swing; } repeat_t;

static void repeat_press(repeat_t *r, uint32_t drum, uint32_t velocity)
{
    uint16_t bit = (uint16_t)(1u << drum);
    if (r->latch && r->latched & bit) { r->latched &= (uint16_t)~bit; return; }
    r->velocity[drum] = (uint8_t)velocity;
    r->down |= bit;
    if (r->latch) r->latched |= bit;
}
static void repeat_release(repeat_t *r, uint32_t drum) { r->down &= (uint16_t)~(1u << drum); }
static uint32_t repeat_playing(const repeat_t *r) { return r->on ? r->down | r->latched : 0u; }

static void repeat_run(repeat_t *r, uint32_t top, uint32_t from, uint32_t to, strike_t strike, void *self)
{
    uint32_t playing = repeat_playing(r), every = REPEAT_TICKS[r->rate], swing = every <= PLAY_STEP ? r->swing * every / PLAY_STEP : 0;
    if (!playing) return;
    for (uint32_t step = step_from(top, from, every); ; step++) {
        uint32_t tick = top + step * every + (step & 1u ? swing : 0u);
        if ((int32_t)(tick - to) >= 0) break;
        if ((int32_t)(tick - from) < 0) continue;
        for (uint32_t d = 0; d < DRUM_KEYS; d++) if (playing >> d & 1u) {
            uint32_t place = step & 15u, own = r->steps[d], loud = r->rate ? !(step & 1u) : (own ? 0x1111u : (uint32_t)NATURAL_LOUD[d]) >> place & 1u;
            if (!r->rate && (!((own ? own : NATURAL_STEPS[d]) >> place & 1u) || (!own && d == 6u && playing >> 10 & 1u && (place & 2u)))) continue;
            uint32_t velocity = r->velocity[d] - (loud ? 0u : (uint32_t)r->velocity[d] * r->accent / 160u);
            strike(self, tick, d, velocity ? velocity : 1u);
        }
    }
}
