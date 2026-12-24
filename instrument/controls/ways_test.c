/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "ways.h"
#include <stdio.h>

enum { ROOM = 64 };
typedef struct { uint32_t packet[ROOM], r, w, got, sounds[16][4]; int up; uint16_t bend[16]; } reader_way_t;
static reader_way_t way[3];
static way_t book[3];
static uint32_t checks, bad, seed = 11;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t chance(uint32_t most) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % most; }
static int ready(void *self) { return ((reader_way_t *)self)->up; }
static uint32_t room(void *self) { reader_way_t *q = self; return ROOM - (q->w - q->r); }
static int put(void *self, uint32_t packet) { reader_way_t *q = self; EXPECT("never into a full queue", q->w - q->r < ROOM); q->packet[q->w++ % ROOM] = packet; return 1; }
static const way_out_t OUT[3] = {{ready, room, put, &way[0]}, {ready, room, put, &way[1]}, {ready, room, put, &way[2]}};

static void reads(reader_way_t *q, uint32_t most)
{
    for (; most && q->r != q->w; most--) {
        uint32_t p = q->packet[q->r++ % ROOM], kind = p >> 12 & 15u, c = p >> 8 & 15u, one = p >> 16 & 127u, two = p >> 24;
        q->got++;
        if (kind == 9u && two) q->sounds[c][one / 32u] |= 1u << one % 32u;
        else if (kind == 8u || kind == 9u) q->sounds[c][one / 32u] &= ~(1u << one % 32u);
        else if (kind == 11u && one == ALL_NOTES_OFF) memset(q->sounds[c], 0, sizeof q->sounds[c]);
        else if (kind == 14u) q->bend[c] = (uint16_t)(one | two << 7);
    }
}
static uint32_t sounding(const reader_way_t *q) { uint32_t n = 0; for (uint32_t c = 0; c < 16; c++) for (uint32_t i = 0; i < 4; i++) n += (uint32_t)__builtin_popcount(q->sounds[c][i]); return n; }
static void sends(uint32_t packet) { for (uint32_t n = 0; n < 3; n++) way_sends(&book[n], &OUT[n], packet); }
static void pays(void) { for (uint32_t n = 0; n < 3; n++) way_pays(&book[n], &OUT[n]); }
static void fresh(void) { memset(way, 0, sizeof way); memset(book, 0, sizeof book); for (uint32_t n = 0; n < 3; n++) way[n].up = 1; }

int main(void)
{
    fresh();
    for (uint32_t n = 0; n < 100; n++) sends(voice_packet(9, n % 3u, n, 100));
    for (uint32_t n = 0; n < 100; n++) sends(voice_packet(8, n % 3u, n, 0));
    for (uint32_t turn = 0; turn < 100; turn++) { for (uint32_t q = 0; q < 3; q++) reads(&way[q], 4); pays(); }
    for (uint32_t q = 0; q < 3; q++) EXPECT("full of note-ons, all released, the reader comes back: nothing sounds", way[q].got > 20u && !sounding(&way[q]));

    fresh();
    for (uint32_t n = 0; n < 1000; n++) {
        uint32_t before = way[0].got;
        sends(voice_packet(n & 1u ? 8 : 9, 2, n / 2u % 100u, n & 1u ? 0 : 90));
        reads(&way[0], 64);
        reads(&way[2], 64);
        EXPECT("one way stalls, the others get everything in time", way[0].got == before + 1u && way[2].got == way[0].got);
    }
    for (uint32_t turn = 0; turn < 60; turn++) { reads(&way[1], 9); pays(); }
    EXPECT("and the stalled one ends silent", !sounding(&way[1]));

    fresh();
    sends(voice_packet(9, 5, 60, 100));
    reads(&way[1], 9);
    EXPECT("it sounds", sounding(&way[1]) == 1);
    way[1].up = 0;
    way[1].r = way[1].w;
    sends(voice_packet(8, 5, 60, 0));
    pays();
    way[1].up = 1;
    pays();
    reads(&way[1], 9);
    EXPECT("a link that went away with a note comes back silent", !sounding(&way[1]));

    fresh();
    sends(voice_packet(9, 5, 60, 100));
    reads(&way[1], 9);
    while (way[1].w - way[1].r < ROOM) way[1].packet[way[1].w++ % ROOM] = voice_packet(12, 0, 1, 0);
    sends(voice_packet(8, 5, 60, 0));
    EXPECT("a queue filled by others: the end is owed", sounding(&way[1]) == 1 && book[1].owes == 1);
    for (uint32_t turn = 0; turn < 20; turn++) { reads(&way[1], 9); pays(); }
    reads(&way[1], ROOM);
    EXPECT("and paid", !sounding(&way[1]) && !book[1].owes);

    for (uint32_t round = 0; round < 200; round++) {
        fresh();
        for (uint32_t n = 0; n < 2000; n++) {
            uint32_t c = chance(4), what = chance(20);
            if (what < 9) sends(voice_packet(9, c, chance(128), 1u + chance(127)));
            else if (what < 16) sends(voice_packet(8, c, chance(128), 0));
            else if (what < 18) sends(voice_packet(14, c, chance(128), chance(128)));
            else if (what < 19) sends(voice_packet(11, c, ALL_NOTES_OFF, 0));
            else { uint32_t q = chance(3); if (chance(8) == 0) { way[q].up ^= 1; if (!way[q].up) { way[q].r = way[q].w; pays(); } } }
            for (uint32_t q = 0; q < 3; q++) if (way[q].up && chance(4) == 0) reads(&way[q], chance(8));
            if (chance(3) == 0) pays();
            for (uint32_t q = 0; q < 3; q++) EXPECT("room is kept for every end", !book[q].owes);
        }
        for (uint32_t c = 0; c < 4; c++) { for (uint32_t n = 0; n < 128; n++) sends(voice_packet(8, c, n, 0)); sends(voice_packet(14, c, 0, 64)); }
        for (uint32_t q = 0; q < 3; q++) way[q].up = 1;
        for (uint32_t c = 0; c < 4; c++) sends(voice_packet(14, c, 0, 64));
        for (uint32_t turn = 0; turn < 200; turn++) { pays(); for (uint32_t q = 0; q < 3; q++) reads(&way[q], 5); }
        for (uint32_t q = 0; q < 3; q++) {
            EXPECT("whatever happened, all released means silence", !sounding(&way[q]) && !book[q].holds && !book[q].owes);
            for (uint32_t c = 0; c < 4; c++) EXPECT("and no bend is left", way[q].bend[c] == 8192u);
        }
    }
    printf("ways: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
