/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "reading.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void encoders(void)
{
    encoder_t e = {0};
    EXPECT("the first sight moves nothing", encoder_edges(&e, 1, 1000) == 0);
    EXPECT("and the next edge counts from it", encoder_edges(&e, 3, 21000) == 1);
    EXPECT("and back", encoder_edges(&e, 1, 41000) == -1);

    e = (encoder_t){.seen = 1, .heading = 1};
    EXPECT("two edges at once after a rest say no direction", encoder_edges(&e, 3, 200000) == 0);
    EXPECT("two edges at once right after that are the same way on", encoder_edges(&e, 0, 205000) == 2);

    e = (encoder_t){.seen = 1, .heading = 1, .moved_us = 1000, .speed = 200};
    EXPECT("turned back", encoder_edges(&e, 2, 6000) == -1);
    EXPECT("a turn back starts slow", e.speed == 0);
    e = (encoder_t){.seen = 1, .heading = 1, .moved_us = 1000, .speed = 200};
    EXPECT("on after a rest", encoder_edges(&e, 1, 101000) == 1);
    EXPECT("a turn after a rest starts slow", e.speed == 0);
    e = (encoder_t){.seen = 1, .heading = 1, .moved_us = 1000};
    EXPECT("very fast edge", encoder_edges(&e, 1, 1100) == 1);
    EXPECT("one edge counts for no more than twice the fastest", e.speed == 150);

    e = (encoder_t){.seen = 1, .heading = 1, .moved_us = 1000, .speed = 165};
    EXPECT("half way between slow and fast", encoder_turn(&e, 1, 7060) == 128);
    e = (encoder_t){.seen = 1, .heading = 1, .moved_us = 1000};
    EXPECT("slow is fine steps", encoder_turn(&e, 1, 100999) == TURN_SLOW);
    e = (encoder_t){.seen = 1, .heading = 1, .moved_us = 1000, .speed = 500};
    EXPECT("no faster than fast", encoder_turn(&e, 1, 3000) == 224);
}

static int32_t first_place(uint32_t raw) { fader_t f = {0}; return fader_place(&f, raw); }

static void faders(void)
{
    fader_t f = {0};
    EXPECT("a fader is where it is at first sight", fader_place(&f, 500) == 8003);
    EXPECT("two steps of noise move nothing", fader_place(&f, 502) == 8003);
    EXPECT("a move is followed, less half the noise", fader_place(&f, 510) == 8150);
    f = (fader_t){0};
    (void)fader_place(&f, 500);
    EXPECT("and downward", fader_place(&f, 490) == 7856);
    EXPECT("the low edge is nothing", first_place(0) == 0 && first_place(10) == 0);
    EXPECT("just above the edge", first_place(11) == 16);
    EXPECT("just below the top edge", first_place(1012) == 16366);
    EXPECT("the high edge is all", first_place(1013) == VALUE_TOP && first_place(1023) == VALUE_TOP && first_place(2000) == VALUE_TOP);

    EXPECT("a whole way of the fader is a whole way of the value", fader_glide(0, 0, VALUE_TOP) == 4194048);
    EXPECT("half of the way left", fader_glide(0, 0, 8192) == 2097152);
    EXPECT("down to the end", fader_glide(4194048, VALUE_TOP, 0) == 0);
    EXPECT("a still fader changes nothing", fader_glide(12345, 700, 700) == 12345);
}

static void wheels(void)
{
    wheel_t w;
    wheel_start(&w, 540, 460, 620);
    EXPECT("kept in fine steps", w.centre == 540 * 64 && w.low == 460 * 64 && w.high == 620 * 64);
    EXPECT("at rest no bend", wheel_bend(&w, 540, 0) == VALUE_MIDDLE);
    EXPECT("a hand soon after the start bends", wheel_bend(&w, 570, 10) == 11059);

    wheel_start(&w, 540, 460, 620);
    (void)wheel_bend(&w, 540, 0);
    (void)wheel_bend(&w, 550, 1000);
    (void)wheel_bend(&w, 550, 1300);
    EXPECT("not yet taken as the new rest", w.centre == 540 * 64);
    EXPECT("a wheel resting off centre is taken up, and read from there", wheel_bend(&w, 550, 1301) == 8566 && w.centre == 540 * 64 + 20);

    wheel_start(&w, 540, 480, 600);
    (void)wheel_bend(&w, 540, 0);
    (void)wheel_bend(&w, 560, 100);
    (void)wheel_bend(&w, 560, 1000);
    EXPECT("a sixth of the way up is a held bend, not a rest", w.centre == 540 * 64);
    wheel_start(&w, 540, 480, 600);
    (void)wheel_bend(&w, 540, 0);
    (void)wheel_bend(&w, 520, 100);
    (void)wheel_bend(&w, 520, 1000);
    EXPECT("and down", w.centre == 540 * 64);

    wheel_start(&w, 540, 460, 620);
    (void)wheel_bend(&w, 540, 0);
    EXPECT("past the known top is full", wheel_bend(&w, 700, 10) == VALUE_TOP);
    EXPECT("and the top is learnt", w.high == 700 * 64);
    EXPECT("past the known bottom is nothing", wheel_bend(&w, 380, 20) == 0);
    EXPECT("and the bottom is learnt", w.low == 380 * 64);

    EXPECT("small steps are taken at once", value_smooth(100, 108) == 108 && value_smooth(100, 92) == 92);
    EXPECT("large ones are eased", value_smooth(100, 109) == 101 && value_smooth(100, 91) == 99);
}

int main(void)
{
    encoders();
    faders();
    wheels();
    printf("reading audit: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
