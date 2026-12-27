/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum {
    VALUE_TOP = 16383, VALUE_MIDDLE = 8192, VALUE_BITS = 8,
    TURN_SLOW = 32, TURN_FAST = 224, TURN_SLOW_EDGES = 30, TURN_FAST_EDGES = 300, TURN_FORGET_US = 100000, TURN_SKIP_US = 12000,
    PLACE_BITS = 6, PLACE_STILL = 2 << PLACE_BITS, PLACE_EDGE = 10
};

typedef struct { uint8_t contacts, seen; int8_t heading; uint32_t moved_us; int32_t speed; } encoder_t;

static int32_t encoder_edges(encoder_t *e, uint32_t contacts, uint32_t now_us)
{
    static const uint8_t place[4] = {0, 1, 3, 2};
    uint32_t step = (place[contacts & 3u] - place[e->contacts]) & 3u, since = now_us - e->moved_us;
    int32_t edges = step == 1u ? 1 : step == 3u ? -1 : 0;
    if (!e->seen) { e->seen = 1; e->contacts = contacts & 3u; e->moved_us = now_us - TURN_FORGET_US; return 0; }
    if (!step) return 0;
    if (step == 2u) edges = since < TURN_SKIP_US ? 2 * e->heading : 0;
    e->contacts = contacts & 3u;
    if (!edges) { e->moved_us = now_us; return 0; }
    int32_t size = edges < 0 ? -edges : edges, heading = edges < 0 ? -1 : 1;
    int32_t fresh = since >= TURN_FORGET_US || heading != e->heading ? 0 : size * 1000000 / (int32_t)(since ? since : 1u);
    if (fresh > 2 * TURN_FAST_EDGES) fresh = 2 * TURN_FAST_EDGES;
    e->speed = fresh ? (3 * e->speed + fresh) / 4 : 0;
    e->heading = (int8_t)heading;
    e->moved_us = now_us;
    return edges;
}

static int32_t encoder_turn(encoder_t *e, uint32_t contacts, uint32_t now_us)
{
    int32_t edges = encoder_edges(e, contacts, now_us), speed = e->speed;
    if (speed < TURN_SLOW_EDGES) speed = TURN_SLOW_EDGES;
    if (speed > TURN_FAST_EDGES) speed = TURN_FAST_EDGES;
    return edges * (TURN_SLOW + (speed - TURN_SLOW_EDGES) * (TURN_FAST - TURN_SLOW) / (TURN_FAST_EDGES - TURN_SLOW_EDGES));
}

typedef struct { int32_t level, place; uint8_t seen; } fader_t;

static int32_t fader_place(fader_t *f, uint32_t raw)
{
    int32_t fine = (int32_t)(raw > 1023u ? 1023u : raw) << PLACE_BITS;
    if (!f->seen) { f->seen = 1; f->level = fine; f->place = -1; }
    int32_t away = fine - f->level, size = away < 0 ? -away : away;
    if (size > PLACE_STILL) f->level += away - (away < 0 ? -PLACE_STILL : PLACE_STILL) / 2;
    else if (f->place >= 0 && raw > PLACE_EDGE && raw < 1023 - PLACE_EDGE) return f->place;
    int32_t low = PLACE_EDGE << PLACE_BITS, high = (1023 - PLACE_EDGE) << PLACE_BITS;
    int32_t inside = raw <= PLACE_EDGE ? low : raw >= 1023 - PLACE_EDGE ? high : f->level < low ? low : f->level > high ? high : f->level;
    f->place = (int32_t)((inside - low) * VALUE_TOP / (high - low));
    return f->place;
}

static int32_t fader_glide(int32_t value, int32_t from, int32_t to)
{
    int32_t top = VALUE_TOP << VALUE_BITS;
    if (to > from) return value + (int32_t)long_divided((uint64_t)(top - value) * (uint32_t)(to - from), (uint32_t)(VALUE_TOP - from));
    if (to < from) return value - (int32_t)long_divided((uint64_t)value * (uint32_t)(from - to), (uint32_t)from);
    return value;
}

typedef struct { int32_t centre, origin, low, high, still_at; uint32_t still_since; uint8_t seen; } wheel_t;

enum { BEND_MIDDLE = 540, BEND_LOW = 460, BEND_HIGH = 620, UP_REST = 615, UP_TOP = 485 };
static void wheel_start(wheel_t *w, int32_t centre, int32_t low, int32_t high)
{
    *w = (wheel_t){centre << PLACE_BITS, centre << PLACE_BITS, low << PLACE_BITS, high << PLACE_BITS, 0, 0, 0};
}

enum { WHEEL_STRAYS = 40, WHEEL_RESTS = 12 };

static int32_t wheel_bend(wheel_t *w, uint32_t raw, uint32_t now_ms)
{
    int32_t fine = (int32_t)raw << PLACE_BITS, near = (w->high - w->low) / 6, rest = (w->high - w->low) / 24;
    if (!w->seen && fine - w->centre < (WHEEL_STRAYS << PLACE_BITS) && w->centre - fine < (WHEEL_STRAYS << PLACE_BITS)) { w->low += fine - w->centre; w->high += fine - w->centre; w->centre = w->origin = fine; }
    int32_t moved = fine - w->still_at, away = fine - w->centre;
    if (!w->seen || moved > (3 << PLACE_BITS) || moved < -(3 << PLACE_BITS)) { w->seen = 1; w->still_at = fine; w->still_since = now_ms; }
    if (fine - w->origin < near && w->origin - fine < near && now_ms - w->still_since > 300u) w->centre += away / 32;
    if (fine < w->low) w->low = fine;
    if (fine > w->high) w->high = fine;
    away = fine - w->centre;
    if (away > rest) {
        int32_t span = w->high - w->centre - 2 * rest, bend = VALUE_MIDDLE + (int32_t)((away - rest) * (VALUE_TOP - VALUE_MIDDLE) / (span > 0 ? span : 1));
        return bend > VALUE_TOP ? VALUE_TOP : bend;
    }
    if (away < -rest) {
        int32_t span = w->centre - w->low - 2 * rest, bend = VALUE_MIDDLE - (int32_t)((-away - rest) * VALUE_MIDDLE / (span > 0 ? span : 1));
        return bend < 0 ? 0 : bend;
    }
    return VALUE_MIDDLE;
}

static int32_t wheel_up(wheel_t *w, uint32_t raw)
{
    int32_t fine = (int32_t)raw << PLACE_BITS;
    if (!w->seen) { w->seen = 1; if (w->high - fine < (WHEEL_STRAYS << PLACE_BITS)) w->high = fine; }
    if (fine > w->high) w->high = fine;
    if (fine < w->low) w->low = fine;
    int32_t up = w->high - (WHEEL_RESTS << PLACE_BITS) - fine, value = up * VALUE_TOP / (w->high - w->low - (WHEEL_RESTS << PLACE_BITS));
    return value < 0 ? 0 : value > VALUE_TOP ? VALUE_TOP : value;
}

static int32_t value_smooth(int32_t heard, int32_t target)
{
    int32_t away = target - heard;
    return away > 8 || away < -8 ? heard + away / 8 : target;
}
