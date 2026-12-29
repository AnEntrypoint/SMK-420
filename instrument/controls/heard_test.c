/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "heard.h"
#include <stdio.h>

static uint32_t sounds[HEARD_PARTS][HEARD_WORDS], checks, bad;
static heard_t h;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void off(void *self, uint32_t part, uint32_t note) { (void)self; sounds[part][note / 32u] &= ~(1u << note % 32u); }
static void plays(uint32_t from, uint32_t at, uint32_t part, uint32_t note, uint32_t velocity)
{
    if (heard_stale(&h, from, at)) return;
    heard_note(&h, from, part, note, velocity);
    if (velocity) sounds[part][note / 32u] |= 1u << note % 32u; else off(0, part, note);
}
static uint32_t sounding(void) { uint32_t n = 0; for (uint32_t p = 0; p < HEARD_PARTS; p++) for (uint32_t w = 0; w < HEARD_WORDS; w++) n += (uint32_t)__builtin_popcount(sounds[p][w]); return n; }

int main(void)
{
    EXPECT("nothing is held at first", !heard_any(&h));
    plays(3, 0, 3, 60, 100);
    EXPECT("a key struck is known at once", heard_any(&h));
    plays(3, 1, 3, 127, 100);
    plays(1, 2, 0, 36, 100);
    heard_lost(&h, 3, 5, off, 0);
    EXPECT("what is held is known", heard_any(&h));
    EXPECT("the link that dropped lets its notes go, the other keeps its own", sounding() == 1);
    plays(3, 4, 3, 64, 100);
    EXPECT("what it had still in the queue is not played", sounding() == 1);
    plays(3, 5, 3, 64, 100);
    EXPECT("what comes after it is back is", sounding() == 2);
    plays(1, 6, 3, 64, 100);
    heard_lost(&h, 3, 7, off, 0);
    EXPECT("a note two of them hold stays with the other", sounding() == 2);
    heard_lost(&h, 1, 8, off, 0);
    EXPECT("and ends with it", sounding() == 0 && !heard_any(&h));
    plays(1, 9, 2, 60, 100);
    plays(1, 10, 1, 62, 100);
    plays(3, 11, 2, 61, 100);
    EXPECT("three keys are held", heard_any(&h));
    heard_part_off(&h, 1, 2, off, 0);
    EXPECT("all notes off ends what that link holds on that part, nothing else", sounding() == 2 && heard_from(&h, 1) && heard_from(&h, 3));
    heard_part_off(&h, 3, 2, off, 0);
    heard_part_off(&h, 1, 1, off, 0);
    EXPECT("and all of it once each part has said so", sounding() == 0 && !heard_any(&h));
    printf("heard: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
