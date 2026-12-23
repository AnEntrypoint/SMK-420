/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { POINTS_A_BEAT = 16, POINTS_A_BAR = 64, LINE_BARS = 16, LINE_COUNT = 64, LINE_CHUNKS = 112, NO_CHUNK = 255, TOUCH_POINTS = POINTS_A_BEAT / 2, NEAR_START = 16384 / 20, GESTURE = 16384 * 8 / 100 };

typedef struct { uint64_t recorded; uint8_t value[POINTS_A_BAR]; } chunk_t;
enum { LINE_NEW, LINE_KEPT, LINE_ASLEEP, LINE_COMING };
typedef struct { uint8_t key, touched, bars, age, chunk[LINE_BARS]; uint16_t moved, still; int32_t live, last, first, reach; } line_t;
typedef struct { line_t line[LINE_COUNT]; chunk_t chunk[LINE_CHUNKS]; uint8_t taken[LINE_CHUNKS]; uint8_t used; } lines_t;

static void lines_start(lines_t *l) { memset(l, 0, sizeof *l); }

static int line_on(const line_t *e) { return e->bars && e->age < LINE_ASLEEP; }

static line_t *lines_find(lines_t *l, uint32_t key)
{
    for (uint32_t i = 0; i < LINE_COUNT; i++) if (line_on(&l->line[i]) && l->line[i].key == key) return &l->line[i];
    return 0;
}

static void lines_empty(lines_t *l, line_t *e)
{
    for (uint32_t b = 0; b < LINE_BARS; b++) if (e->bars && e->chunk[b] != NO_CHUNK) { l->taken[e->chunk[b]] = 0; l->used--; }
    memset(e->chunk, NO_CHUNK, sizeof e->chunk);
}

static void line_drop(lines_t *l, line_t *e) { lines_empty(l, e); e->bars = 0; }
static void line_rests(lines_t *l, line_t *e) { if (e->age == LINE_KEPT) e->age = LINE_ASLEEP; else line_drop(l, e); }

static void lines_free(lines_t *l, uint32_t key)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->bars && e->key == key && e->age != LINE_ASLEEP) line_rests(l, e);
}

static void lines_rest(lines_t *l) { for (uint32_t i = 0; i < LINE_COUNT; i++) if (l->line[i].bars && l->line[i].age != LINE_ASLEEP) line_rests(l, &l->line[i]); }

static void lines_keep(lines_t *l)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->bars && e->age == LINE_ASLEEP) line_drop(l, e);
        else if (line_on(e) && !e->touched) e->age = LINE_KEPT;
    }
}

static void lines_return(lines_t *l)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->bars && e->age == LINE_NEW) line_drop(l, e);
        else if (e->bars && e->age == LINE_ASLEEP) e->age = LINE_KEPT;
    }
}

static int lines_give_up_one(lines_t *l)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->bars && e->age == LINE_ASLEEP) { line_drop(l, e); return 1; }
    return 0;
}

static line_t *lines_slot(lines_t *l)
{
    do for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (!e->bars) return e; while (lines_give_up_one(l));
    return 0;
}

static uint32_t lines_chunk(lines_t *l)
{
    do for (uint32_t c = 0; c < LINE_CHUNKS; c++) if (!l->taken[c]) { l->taken[c] = 1; l->used++; l->chunk[c].recorded = 0; return c; } while (lines_give_up_one(l));
    return NO_CHUNK;
}

static int lines_touch(lines_t *l, uint32_t key, int32_t value, uint32_t bars)
{
    line_t *e = lines_find(l, key);
    if (e && !e->touched && e->age == LINE_KEPT) { e->age = LINE_ASLEEP; e = 0; }
    if (!e) {
        e = lines_slot(l);
        if (!e) return 0;
        *e = (line_t){.key = (uint8_t)key};
    }
    if (!e->touched) {
        lines_empty(l, e);
        e->bars = (uint8_t)(bars ? bars : 1u);
        e->moved = 0;
        e->first = value;
        e->reach = 0;
    }
    int32_t away = value < e->first ? e->first - value : value - e->first;
    if (away > e->reach) e->reach = away;
    e->touched = 1;
    e->still = 0;
    e->live = e->last = value;
    return 1;
}

static void line_ends(lines_t *l, line_t *e)
{
    int32_t away = e->last - e->first;
    e->touched = 0;
    if (e->moved - e->still < POINTS_A_BAR && (away > NEAR_START || away < -NEAR_START || e->reach < GESTURE)) lines_free(l, e->key);
}

static void lines_let_go(lines_t *l, uint32_t key)
{
    line_t *e = lines_find(l, key);
    if (e && e->touched) line_ends(l, e);
}

static void lines_record(lines_t *l, line_t *e, uint32_t point)
{
    if (e->moved >= e->bars * POINTS_A_BAR && e->bars < LINE_BARS) e->bars = (uint8_t)(e->bars < 2u ? 2u : e->bars * 2u);
    uint32_t at = point % (e->bars * POINTS_A_BAR), bar = at / POINTS_A_BAR;
    if (e->chunk[bar] == NO_CHUNK) {
        uint32_t c = lines_chunk(l);
        if (c == NO_CHUNK) return;
        e->chunk[bar] = (uint8_t)c;
    }
    chunk_t *c = &l->chunk[e->chunk[bar]];
    c->value[at % POINTS_A_BAR] = (uint8_t)(e->live >> 6);
    c->recorded |= 1ull << (at % POINTS_A_BAR);
    if (e->moved < 0xFFFFu) e->moved++;
}

static int lines_point(lines_t *l, uint32_t index, uint32_t point, int32_t *value)
{
    line_t *e = &l->line[index];
    if (!line_on(e)) return 0;
    if (e->touched) {
        lines_record(l, e, point);
        *value = e->live;
        if (++e->still >= TOUCH_POINTS) line_ends(l, e);
        return 1;
    }
    uint32_t at = point % (e->bars * POINTS_A_BAR), bar = at / POINTS_A_BAR, place = at % POINTS_A_BAR;
    if (e->chunk[bar] != NO_CHUNK && l->chunk[e->chunk[bar]].recorded >> place & 1u) {
        uint32_t fine = l->chunk[e->chunk[bar]].value[place];
        e->last = (int32_t)(fine << 6 | fine >> 2);
    }
    *value = e->last;
    return 1;
}
