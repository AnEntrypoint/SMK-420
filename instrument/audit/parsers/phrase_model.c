/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../controls/phrase.h"
enum { MOST = 40000, KEYS = 8 };
typedef struct { uint32_t tick, note, on; } event_t;
static event_t got[MOST], want[MOST];
static uint32_t gots, wants, seed;
static uint32_t some(uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; }
static void strikes(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity)
{
    if (part != 2u || note > 127u || velocity > 127u || gots >= MOST) { printf("OPEN   PHRASE: part %u note %u velocity %u\n", part, note, velocity); exit(1); }
    got[gots++] = (event_t){tick - *(uint32_t *)self, note, velocity != 0u};
}
static int by_place(const void *a, const void *b) { const event_t *x = a, *y = b; return x->on != y->on ? (int)x->on - (int)y->on : x->tick != y->tick ? (x->tick < y->tick ? -1 : 1) : (int)x->note - (int)y->note; }
static void wants_one(uint32_t tick, uint32_t note, uint32_t on) { want[wants++] = (event_t){tick, note, on}; }

int main(void)
{
    for (uint32_t round = 1; round <= 20000u; round++) {
        phrase_t p = {.sound = 2};
        phrase_player_t players[PHRASE_PLAYERS] = {0};
        struct { uint32_t began, on; int32_t shift; } held[KEYS] = {0};
        seed = round;
        gots = wants = 0;
        uint32_t zero = round & 1u ? 0u - some(9000) : some(1u << 20), now = zero, before = zero, count = round % 50u ? 1u + some(12) : (uint32_t)PHRASE_NOTES, at = 0;
        for (uint32_t n = 0; n < count; n++) { (void)phrase_add(&p, at, 1u + some(900), 20u + some(90), some(128)); at += some(300); }
        for (uint32_t step = 0; step < 300u; step++) {
            uint32_t to = now + 1u + some(round & 2u ? 6u : 70u), key = some(KEYS), chance = some(12);
            if (step > 290u) { for (key = 0; key < KEYS && !held[key].on; key++) { } chance = 0; }
            if (key < KEYS && !chance) {
                uint32_t ends = held[key].on, stolen = key, playing = 0;
                if (!ends) {
                    for (uint32_t k = 0; k < KEYS; k++) if (held[k].on) { playing++; if (stolen == key || (int32_t)(held[k].began - held[stolen].began) < 0) stolen = k; }
                    ends = playing == PHRASE_PLAYERS;
                }
                if (ends) {
                    for (uint32_t n = 0; n < p.count; n++) {
                        uint32_t from = held[stolen].began + p.note[n].at, till = from + p.note[n].length;
                        int32_t note = p.note[n].note + held[stolen].shift;
                        if (note < 0 || note > 127 || (int32_t)(from - now) >= 0) continue;
                        wants_one(from - zero, (uint32_t)note, 1);
                        wants_one(((int32_t)(till - now) < 0 && (int32_t)(from - before) < 0 ? till : now) - zero, (uint32_t)note, 0);
                    }
                    held[stolen].on = 0;
                }
                if (key != stolen || !ends) {
                    held[key].on = 1; held[key].began = now; held[key].shift = (int32_t)some(100) - 50;
                    phrase_begins(&p, players, key, held[key].shift, 1u + some(127), now, strikes, &zero);
                } else for (uint32_t y = 0; y < PHRASE_PLAYERS; y++) if (players[y].on && players[y].key == key) phrase_lets_go(&p, &players[y], now, strikes, &zero);
            }
            phrase_run(&p, players, now, to, strikes, &zero);
            before = now;
            now = to;
        }
        int same = gots == wants && !phrase_sounds(players);
        qsort(got, gots, sizeof *got, by_place);
        qsort(want, wants, sizeof *want, by_place);
        for (uint32_t n = 0; same && n < gots; n++) if (got[n].on != want[n].on || got[n].note != want[n].note || got[n].tick != want[n].tick) { same = 0; printf("wanted %s of note %u at %u, got %u at %u\n", want[n].on ? "start" : "end", want[n].note, want[n].tick, got[n].note, got[n].tick); }
        if (!same) { printf("OPEN   PHRASE: round %u, %u events, %u wanted, still on %d\n", round, gots, wants, phrase_sounds(players)); return 1; }
    }
    puts("every note of a phrase starts once and ends once, at its place");
    return 0;
}
