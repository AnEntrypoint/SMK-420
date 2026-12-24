/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "live.h"

static uint32_t bad;
#define CHECK(x) do { if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static loops_t loops;
static screen_live_t live;
static screen_view_t view;
static uint8_t volume[LOOP_COUNT];
static uint32_t used;

static void nothing(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part; (void)note; (void)velocity; (void)pad; }

static void fresh(void)
{
    loops_start(&loops, nothing, 0);
    memset(&live, 0, sizeof live);
    memset(&view, 0, sizeof view);
    for (uint32_t i = 0; i < LOOP_COUNT; i++) volume[i] = 127;
    used = 0;
}

static void loop_of(uint32_t pad, uint32_t state, uint32_t ticks)
{
    loops.loop[pad].state = (uint8_t)state;
    loops.loop[pad].chain = (uint8_t)pad;
    loops.loop[pad].content = (uint16_t)ticks;
    loops.loop[pad].copied = (uint16_t)ticks;
    loops.chain[pad].head = NO_NOTE;
    loops.chain[pad].count = 0;
}

static void struck(uint32_t pad, uint32_t of_part)
{
    uint32_t n = used++;
    loops.note[n] = (note_t){0, 120, loops.chain[pad].head, 60, 127, (uint8_t)of_part, 0};
    loops.chain[pad].head = (uint16_t)n;
    loops.chain[pad].count++;
}

static void seen(uint32_t now, uint32_t now_ms, uint32_t picked) { screen_loops(&live, &loops, now, now_ms, picked, volume, &view); }

static void signs(void)
{
    static const char SIGN[DRUM_PART + 1] = {'B', 'L', 'S', 'P', 'D'};
    fresh();
    for (uint32_t part = 0; part <= DRUM_PART; part++) { loop_of(part, LOOP_PLAYING, 3840); struck(part, part); }
    loop_of(5, LOOP_PLAYING, 3840);
    struck(5, DRUM_PART);
    struck(5, DRUM_PART);
    struck(5, 2);
    loop_of(6, LOOP_PLAYING, 3840);
    struck(6, 1);
    struck(6, 3);
    struck(6, 3);
    seen(0, 1000, 0);
    for (uint32_t part = 0; part <= DRUM_PART; part++) CHECK(view.loop[part].sign == SIGN[part]);
    CHECK(view.loop[5].sign == 'S');
    CHECK(view.loop[6].sign == 'P');
    CHECK(view.loop[7].sign == 0);
    CHECK(view.shapes != NULL && view.shapes[0] != 0);
    uint32_t before = view.shapes[0];
    struck(0, 1);
    struck(0, 1);
    seen(0, 1010, 0);
    CHECK(view.shapes[0] != before);
    CHECK(view.loop[0].sign == 'L');
}

static void told(void)
{
    fresh();
    loop_of(0, LOOP_PLAYING, 3840);
    struck(0, 0);
    seen(0, 1000, 0);
    CHECK(view.beat == 0 && view.now_ms == 1000 && view.runs == 1);
    CHECK(view.loop[0].state == SCR_PLAYS && view.loop[0].coming == SCR_PLAYS);
    CHECK(view.loop[0].level == 127 && view.loop[0].length == 256 && view.loop[0].start == 0);
    CHECK(view.loop[0].loud == 4);
    CHECK(view.loop[1].state == SCR_EMPTY && view.loop[1].loud == 0);
    CHECK(view.take == NO_PAD && view.picked == 0 && view.next_free == 1);
    CHECK(view.take_length == 0 && view.bars_of == 0 && view.bars_at == 1);
    CHECK(view.extra == &live.extra);
    seen(150, 1010, 3);
    CHECK(view.beat == 10 && view.now_ms == 1010 && view.picked == 3 && view.next_free == 3);
    loops.stopped = 1;
    seen(150, 1020, 3);
    CHECK(view.runs == 0);
}

static void levels_turn(void)
{
    fresh();
    loop_of(0, LOOP_PLAYING, 3840);
    struck(0, 0);
    seen(0, 1000, 0);
    CHECK(view.loop[0].loud == 4);
    volume[0] = 0;
    seen(0, 1049, 0);
    CHECK(view.loop[0].loud == 4);
    seen(0, 1050, 0);
    CHECK(view.loop[0].loud == 4);
    seen(0, 1060, 0);
    CHECK(view.loop[0].loud == 4);
    seen(0, 1100, 0);
    CHECK(view.loop[0].loud == 3);
}

static void waiting(void)
{
    fresh();
    loop_of(0, LOOP_PLAYING, 3840);
    loops.waits = 1;
    seen(0, 1000, 0);
    CHECK(view.loop[0].state == SCR_PLAYS && view.loop[0].coming == SCR_MUTED);
    loops.loop[0].state = LOOP_MUTED;
    seen(0, 1010, 0);
    CHECK(view.loop[0].state == SCR_MUTED && view.loop[0].coming == SCR_PLAYS);
    loops.waits = 2;
    seen(0, 1020, 0);
    CHECK(view.loop[0].coming == SCR_MUTED);
    loops.waits = 1;
    loops.loop[0].state = LOOP_PLAYING;
    loops.take = 0;
    seen(0, 1030, 5);
    CHECK(view.loop[0].state == SCR_RECORDS && view.loop[0].coming == SCR_RECORDS);
    CHECK(view.take == 0 && view.picked == 0 && view.take_length == 256);
}

static void starts(void)
{
    fresh();
    loop_of(0, LOOP_PLAYING, 3840);
    loops.top = 150;
    loops.loop[0].origin = 1650;
    seen(2000, 1000, 0);
    CHECK(view.loop[0].start == 100);
    loops.top = 0;
    loops.loop[0].origin = 1500;
    seen(1500, 1010, 0);
    CHECK(view.loop[0].start == 100);
    seen(1499, 1020, 0);
    CHECK(view.loop[0].start == (uint32_t)(100 - 256));
    seen(0, 1030, 0);
    CHECK(view.loop[0].start == (uint32_t)(100 - 256));
}

static void takes(void)
{
    fresh();
    loop_of(1, LOOP_RECORDING, 0);
    loops.loop[1].origin = 3840;
    seen(7680, 1000, 0);
    CHECK(view.loop[1].state == SCR_RECORDS && view.loop[1].length == 0);
    loops.take = 1;
    seen(7680, 1010, 0);
    CHECK(view.take == 1 && view.picked == 1 && view.take_length == 256);
    loops.loop[1].state = LOOP_WAITING;
    loops.take = NO_PAD;
    seen(7680, 1020, 0);
    CHECK(view.loop[1].state == SCR_RECORDS);
    loops.take = 1;
    seen(7680, 1030, 0);
    CHECK(view.take_length == 0 && view.loop[1].start == 512);
}

static void bars(uint32_t ticks, uint32_t beat, uint32_t of, uint32_t at)
{
    fresh();
    loop_of(0, LOOP_PLAYING, ticks);
    seen(beat * 15u, 1000, 0);
    CHECK(view.bars_of == of);
    CHECK(view.bars_at == at);
}

static void routes(void)
{
    for (uint32_t bits = 0; bits < 16u; bits++) {
        route_t r;
        route_start(&r);
        r.drums_low = (uint8_t)(bits & 1u);
        r.out = (uint8_t)(bits >> 1 & 1u);
        r.far = (uint8_t)(bits >> 2 & 1u);
        r.last_was_out = (uint8_t)(bits >> 3 & 1u);
        went_t high = route_key(&r, LOW_KEYS + 5u), low = route_key(&r, 0);
        uint32_t keys = high.goes == GOES_KO ? SCR_TO_KO : high.goes == GOES_FAR_KEYS ? SCR_TO_MC420 : SCR_TO_SMK;
        uint32_t under = low.goes == GOES_KO ? SCR_TO_KO : low.goes == GOES_FAR_DRUMS || low.goes == GOES_FAR_KEYS ? SCR_TO_MC420 : SCR_TO_SMK;
        memset(&view, 9, sizeof view);
        screen_route(&r, &view);
        CHECK(view.keys_to == keys);
        CHECK(view.low_to == under);
    }
}

int main(void)
{
    signs();
    told();
    levels_turn();
    waiting();
    starts();
    takes();
    bars(3840, 0, 0, 1);
    bars(3855, 0, 2, 1);
    bars(7680, 300, 2, 2);
    bars(30720, 600, 8, 3);
    bars(30720, 2348, 8, 2);
    routes();
    return bad != 0;
}
