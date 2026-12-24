/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "loops.h"

enum { POINT_TICKS = 15, CHUNK_POINTS = 64, LINE_PIECES = 64, LINE_POINTS = CHUNK_POINTS * LINE_PIECES, LINE_COUNT = 96, LINE_CHUNKS = 480, NO_CHUNK = 0xFFFF, HAND_MS = 120, TOUCH_MS = 500, JUMP = 1024 };
enum { LINE_FREE, LINE_ON, LINE_ASLEEP, LINE_COMING };
enum { HAND_OFF, HAND_RESTS, HAND_WRITES };

typedef struct { uint64_t recorded; int16_t value[CHUNK_POINTS]; } chunk_t;
typedef struct {
    uint32_t touched_ms, span;
    uint16_t key, born, gone, points, from, at, written;
    int16_t live, last, before, out;
    uint16_t passed;
    uint8_t state, touched, taking, pad, slide;
    uint16_t chunk[LINE_PIECES];
} line_t;
typedef struct { line_t line[LINE_COUNT]; chunk_t chunk[LINE_CHUNKS]; uint8_t taken[LINE_CHUNKS]; uint16_t used; } lines_t;

static void lines_start(lines_t *l) { memset(l, 0, sizeof *l); }

static line_t *lines_find(lines_t *l, uint32_t key)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_ON && e->key == key) return e;
    return 0;
}

static void line_empties(lines_t *l, line_t *e)
{
    for (uint32_t b = 0; b < LINE_PIECES; b++) if (e->chunk[b] != NO_CHUNK) { l->taken[e->chunk[b]] = 0; l->used--; }
    memset(e->chunk, 0xFF, sizeof e->chunk);
}

static void line_drop(lines_t *l, line_t *e) { if (e->state == LINE_FREE) return; line_empties(l, e); e->state = LINE_FREE; }
static void line_sleeps(line_t *e, uint32_t step) { e->state = LINE_ASLEEP; e->gone = (uint16_t)step; e->touched = e->taking = 0; }

static int lines_give_up_one(lines_t *l)
{
    line_t *oldest = 0;
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_ASLEEP && (!oldest || (int16_t)(e->gone - oldest->gone) < 0)) oldest = e;
    if (oldest) line_drop(l, oldest);
    return oldest != 0;
}

static line_t *lines_slot(lines_t *l)
{
    do for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_FREE) return e; while (lines_give_up_one(l));
    return 0;
}

static uint32_t lines_chunk(lines_t *l)
{
    do for (uint32_t c = 0; c < LINE_CHUNKS; c++) if (!l->taken[c]) { l->taken[c] = 1; l->used++; l->chunk[c].recorded = 0; return c; } while (lines_give_up_one(l));
    return NO_CHUNK;
}

static int line_recorded(const lines_t *l, const line_t *e, uint32_t point)
{
    uint32_t c = e->chunk[point / CHUNK_POINTS];
    return c != NO_CHUNK && l->chunk[c].recorded >> point % CHUNK_POINTS & 1u;
}
static int32_t line_kept(const lines_t *l, const line_t *e, uint32_t point) { return l->chunk[e->chunk[point / CHUNK_POINTS]].value[point % CHUNK_POINTS]; }

static int line_writes(lines_t *l, line_t *e, uint32_t point, int32_t value)
{
    uint16_t *piece = &e->chunk[point / CHUNK_POINTS];
    if (*piece == NO_CHUNK) {
        uint32_t c = lines_chunk(l);
        if (c == NO_CHUNK) return 0;
        *piece = (uint16_t)c;
    }
    l->chunk[*piece].value[point % CHUNK_POINTS] = (int16_t)value;
    l->chunk[*piece].recorded |= 1ull << point % CHUNK_POINTS;
    return 1;
}

static void line_flat(lines_t *l, line_t *e) { line_empties(l, e); e->points = 0; e->taking = 0; }

static line_t *lines_begin(lines_t *l, uint32_t key, uint32_t pad, int32_t value, int32_t before, uint32_t step)
{
    line_t *old = lines_find(l, key), *e;
    if (old) { before = old->before; line_sleeps(old, step); }
    e = lines_slot(l);
    if (!e) return 0;
    *e = (line_t){.key = (uint16_t)key, .born = (uint16_t)step, .pad = (uint8_t)pad, .live = (int16_t)value, .last = (int16_t)value, .before = (int16_t)before, .state = LINE_ON, .touched = HAND_WRITES};
    memset(e->chunk, 0xFF, sizeof e->chunk);
    return e;
}

static uint32_t line_point(const line_t *e, uint32_t ticks) { return ticks % e->span * e->points / e->span; }

static int line_moves(lines_t *l, line_t *e, uint32_t span, uint32_t ticks, int32_t value)
{
    e->span = span > LONGEST ? LONGEST : span < POINT_TICKS ? POINT_TICKS : span;
    e->points = (uint16_t)(e->span / POINT_TICKS);
    e->from = e->at = (uint16_t)line_point(e, ticks);
    e->written = 1;
    if (line_writes(l, e, e->at, value)) return 1;
    line_flat(l, e);
    return 0;
}

static int line_goes_on(lines_t *l, line_t *e, uint32_t ticks)
{
    enum { GAP = TOUCH_MS * 24 / 5 / POINT_TICKS };
    if (!e->points) { e->last = e->live; return 1; }
    uint32_t at = line_point(e, ticks);
    int32_t was = e->last, now = e->live;
    uint32_t steps = (at + e->points - e->at) % e->points;
    if (steps > GAP) { e->at = (uint16_t)at; steps = 0; }
    for (uint32_t n = 1; n <= steps; n++) {
        e->at = (uint16_t)((e->at + 1u) % e->points);
        if (!line_writes(l, e, e->at, n == steps ? now : was)) { line_flat(l, e); e->last = e->live; return 0; }
        if (e->written < e->points) e->written++;
        else e->from = (uint16_t)((e->at + 1u) % e->points);
    }
    if (!steps && !line_writes(l, e, e->at, now)) { line_flat(l, e); e->last = e->live; return 0; }
    e->last = e->live;
    return 1;
}

static int line_before(const lines_t *l, const line_t *e, uint32_t point)
{
    uint32_t piece = point / CHUNK_POINTS, place = point % CHUNK_POINTS, pieces = (e->points + CHUNK_POINTS - 1u) / CHUNK_POINTS;
    uint64_t mask = place == CHUNK_POINTS - 1u ? ~0ull : (1ull << (place + 1u)) - 1u;
    for (uint32_t n = 0; n <= pieces; n++, mask = ~0ull) {
        uint32_t c = e->chunk[piece];
        uint64_t there = c == NO_CHUNK ? 0u : l->chunk[c].recorded & mask;
        if (there) return (int)(piece * CHUNK_POINTS + 63u - (uint32_t)__builtin_clzll(there));
        piece = piece ? piece - 1u : pieces - 1u;
    }
    return -1;
}

static int line_holds(const lines_t *l, const line_t *e, uint32_t point, int32_t here, int32_t by)
{
    uint32_t last = point ? point - 1u : e->points - 1u;
    int32_t came = point == e->from || !line_recorded(l, e, last) ? 0 : here - line_kept(l, e, last);
    return (came < 0 ? -came : came) < (by < 0 ? -by : by) / 4;
}

static int32_t line_value(const lines_t *l, const line_t *e, uint32_t ticks, int in_steps)
{
    if (e->touched == HAND_WRITES) return e->live;
    if (!e->points) return e->live;
    uint32_t fine = ticks % e->span * e->points, point = fine / e->span, next = (point + 1u) % e->points;
    int found = line_before(l, e, point);
    if (found < 0) return e->last;
    int32_t here = line_kept(l, e, (uint32_t)found);
    if (in_steps || (uint32_t)found != point || next == e->from || !line_recorded(l, e, next)) return here;
    int32_t by = line_kept(l, e, next) - here;
    if ((by > JUMP || by < -JUMP) && line_holds(l, e, point, here, by)) return fine % e->span >= e->span / 5u * 4u ? here + by / 2 : here;
    return here + by * (int32_t)((fine % e->span) >> 6) / (int32_t)((e->span >> 6) + 1u);
}

static void line_fits(lines_t *l, line_t *e, uint32_t length, uint32_t since, int stretches)
{
    e->taking = 0;
    if (!e->points) return;
    e->span = length;
    e->points = (uint16_t)((stretches ? since : length) / POINT_TICKS);
    if (!e->points) e->points = 1;
    if (e->points > LINE_POINTS) e->points = LINE_POINTS;
    for (uint32_t b = (e->points + CHUNK_POINTS - 1u) / CHUNK_POINTS; b < LINE_PIECES; b++) if (e->chunk[b] != NO_CHUNK) { l->taken[e->chunk[b]] = 0; l->used--; e->chunk[b] = NO_CHUNK; }
    e->from = (uint16_t)(e->from % e->points);
    e->at = (uint16_t)(e->at % e->points);
    if (line_before(l, e, e->points - 1u) < 0) line_flat(l, e);
}

static void lines_step_back(lines_t *l, uint32_t step, uint32_t pads)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_ON && e->born == (uint16_t)step && pads >> e->pad % 32u & 1u) line_drop(l, e);
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state != LINE_ASLEEP || e->gone != (uint16_t)step || !(pads >> e->pad % 32u & 1u)) continue;
        if (lines_find(l, e->key)) line_drop(l, e);
        else e->state = LINE_ON;
    }
}

