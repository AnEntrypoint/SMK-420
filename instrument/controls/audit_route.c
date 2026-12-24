/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "route.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static int is(went_t w, uint32_t goes, uint32_t note, uint32_t sound) { return w.goes == goes && w.note == note && w.sound == sound; }

int main(void)
{
    route_t r;
    route_start(&r);
    EXPECT("thirty seven keys, each remembered", KEY_COUNT == 37 && sizeof r.went / sizeof r.went[0] == 37);
    r.sound = 2;
    EXPECT("the low octave is drums from power-on", is(route_key(&r, 0), GOES_DRUM, 0, 0) && is(route_key(&r, 11), GOES_DRUM, 11, 0));
    EXPECT("the other keys are the sound in hand", is(route_key(&r, 12), GOES_SOUND, 36, 2));
    route_out(&r, 1);
    EXPECT("drum keys on the KO", is(route_key(&r, 0), GOES_KO, 36, 0) && is(route_key(&r, 11), GOES_KO, 47, 0));
    route_start(&r);
    r.sound = 2;
    route_far(&r, 1);
    EXPECT("drum keys on the MC-420", is(route_key(&r, 0), GOES_FAR_DRUMS, 52, 0) && is(route_key(&r, 11), GOES_FAR_DRUMS, 63, 0));

    route_start(&r);
    r.sound = 2;
    for (uint32_t n = 0; n < 3; n++) route_octave(&r, 1);
    EXPECT("three octaves up are reached", r.octave == 3);
    route_octave(&r, 1);
    EXPECT("and no more", r.octave == 3);
    for (uint32_t n = 0; n < 6; n++) route_octave(&r, -1);
    EXPECT("three octaves down are reached", r.octave == -3);
    route_octave(&r, -1);
    EXPECT("and no more down", r.octave == -3);
    EXPECT("the lowest note sounds", is(route_key(&r, 12), GOES_SOUND, 0, 2));
    r.drums_low = 0;
    EXPECT("below the lowest note goes nowhere", is(route_key(&r, 0), GOES_NOWHERE, 0, 0));
    route_out(&r, 1);
    EXPECT("the KO's lowest note goes to the KO", is(route_key(&r, 0), GOES_KO, 0, 0));
    route_start(&r);
    r.drums_low = 0;
    r.sound = 2;
    r.octave = 8;
    EXPECT("the highest note sounds", is(route_key(&r, 7), GOES_SOUND, 127, 2));
    EXPECT("above the highest note goes nowhere", is(route_key(&r, 8), GOES_NOWHERE, 0, 0));

    route_start(&r);
    r.drums_low = 0;
    route_far(&r, 1);
    route_out(&r, 1);
    EXPECT("with both lit the keys play what was lit last: the KO", route_key(&r, 0).goes == GOES_KO);
    route_far(&r, 0);
    route_far(&r, 1);
    EXPECT("and the MC-420 when it was lit after", route_key(&r, 0).goes == GOES_FAR_KEYS);

    route_start(&r);
    went_t w = route_press(&r, 36);
    route_octave(&r, 1);
    EXPECT("a release goes where the press went", is(route_release(&r, 36), w.goes, 60, 0) && is(route_release(&r, 36), GOES_NOWHERE, 0, 0));
    printf("route audit: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
