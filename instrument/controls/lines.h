/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "loops.h"

enum { LINE_COUNT = 96, LINE_NODES = 3072, NO_NODE = 0xFFFF, HAND_MS = 120, TOUCH_MS = 500, JUMP = 1024, SMALL_STEP = 256, REST_TICKS = 48, LONG_REST_TICKS = 240, LINE_AWAY = 24, CONE = 4096, SEAM_TICKS = 15, LINE_KEYS = 1344, LINE_FINE = 32 };
enum { KEPT_ASIDE = 1u << 15, KEPT_ASLEEP = 1u << 14 };
enum { LINE_FREE, LINE_ON, LINE_ASLEEP, LINE_COMING };
enum { HAND_OFF, HAND_RESTS, HAND_WRITES };

typedef struct { uint16_t at; int16_t value; uint16_t next; } node_t;
typedef struct {
    uint32_t touched_ms;
    int32_t low, high;
    uint16_t key, born, gone, woke, slept, kept, loop_born, span, head, tail, base, reads, from, at, nodes, passed, read_at, rests, due;
    int16_t live, before, out;
    uint8_t state, touched, pad, slide, seen, taking : 1, steps : 1, full : 1, leaps : 1;
} line_t;
typedef struct { line_t line[LINE_COUNT]; node_t node[LINE_NODES]; uint16_t free, used; } lines_t;

static void lines_start(lines_t *l)
{
    memset(l, 0, sizeof *l);
    for (uint32_t n = 0; n < LINE_NODES; n++) l->node[n].next = (uint16_t)(n + 1u < LINE_NODES ? n + 1u : NO_NODE);
}

static line_t *lines_find(lines_t *l, uint32_t key)
{
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_ON && e->key == key) return e;
    return 0;
}

static int line_runs(const line_t *e) { return e->nodes != 0u; }

static void line_flat(lines_t *l, line_t *e)
{
    if (line_runs(e)) { l->node[e->tail].next = l->free; l->free = e->head; l->used = (uint16_t)(l->used - e->nodes); }
    e->head = e->tail = e->base = e->reads = NO_NODE;
    e->nodes = 0;
    e->taking = 0;
    e->full = 0;
    e->leaps = 0;
}

static void line_drop(lines_t *l, line_t *e) { if (e->state == LINE_FREE) return; line_flat(l, e); e->state = LINE_FREE; }
static void line_sleeps(line_t *e, uint32_t step) { e->state = LINE_ASLEEP; e->gone = (uint16_t)step; e->touched = 0; e->taking = 0; }
static int line_kept(const line_t *e) { return e->kept && !(e->kept & KEPT_ASIDE); }
static void line_wakes(line_t *e, uint32_t step) { e->state = LINE_ON; e->slept = e->gone; e->woke = (uint16_t)step; }

static int lines_give_up_one(lines_t *l)
{
    line_t *oldest = 0;
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_ASLEEP && (!oldest || line_kept(e) < line_kept(oldest) || (line_kept(e) == line_kept(oldest) && (int16_t)(e->gone - oldest->gone) < 0))) oldest = e;
    if (oldest) line_drop(l, oldest);
    return oldest != 0;
}

static line_t *lines_slot(lines_t *l)
{
    do for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) if (e->state == LINE_FREE) return e; while (lines_give_up_one(l));
    return 0;
}

static uint32_t node_new(lines_t *l, uint32_t at, int32_t value)
{
    while (l->free == NO_NODE) if (!lines_give_up_one(l)) return NO_NODE;
    uint32_t n = l->free;
    l->free = l->node[n].next;
    l->used++;
    l->node[n] = (node_t){(uint16_t)at, (int16_t)value, NO_NODE};
    return n;
}
static void node_free(lines_t *l, uint32_t n) { if (n == NO_NODE) return; l->node[n].next = l->free; l->free = (uint16_t)n; l->used--; }

static uint32_t line_since(const line_t *e, uint32_t place, uint32_t from) { return place >= from ? place - from : place + e->span - from; }

static int line_adds(lines_t *l, line_t *e, uint32_t at, int32_t value)
{
    uint32_t n = node_new(l, at, value);
    if (n == NO_NODE) return 0;
    if (e->nodes) l->node[e->tail].next = (uint16_t)n; else e->head = e->reads = (uint16_t)n;
    e->base = e->nodes ? e->tail : (uint16_t)NO_NODE;
    e->tail = (uint16_t)n;
    e->nodes++;
    return 1;
}

static int32_t line_between(const lines_t *l, const line_t *e, uint32_t a, uint32_t b, uint32_t place)
{
    const node_t from = l->node[a];
    if (b >= LINE_NODES || e->steps) return from.value;
    const node_t to = l->node[b];
    int32_t wide = (int32_t)line_since(e, to.at, from.at), since = (int32_t)line_since(e, place, from.at);
    if (!wide) return to.value;
    if (since > wide) since = wide;
    return from.value + (to.value - from.value) * since / wide;
}

static uint32_t line_node_at(const lines_t *l, const line_t *e, uint32_t place)
{
    uint32_t from = e->from, since = line_since(e, place, from), n = e->reads < LINE_NODES && line_since(e, l->node[e->reads].at, from) <= since ? e->reads : e->head;
    for (uint32_t left = LINE_NODES; left; left--) {
        uint32_t next = l->node[n].next;
        if (next >= LINE_NODES || line_since(e, l->node[next].at, from) > since) break;
        n = next;
    }
    return n;
}

static int32_t line_value(const lines_t *l, const line_t *e, uint32_t ticks)
{
    if (e->touched == HAND_WRITES || !line_runs(e)) return e->live;
    uint32_t place = ticks % e->span, n = line_node_at(l, e, place);
    return line_between(l, e, n, l->node[n].next, place);
}

static line_t *lines_begin(lines_t *l, uint32_t key, uint32_t pad, int32_t value, int32_t before, uint32_t step)
{
    line_t *old = lines_find(l, key), *e;
    if (old) { before = old->before; line_sleeps(old, step); }
    e = lines_slot(l);
    if (!e) return 0;
    *e = (line_t){.key = (uint16_t)key, .born = (uint16_t)step, .pad = (uint8_t)pad, .live = (int16_t)value, .before = (int16_t)before, .state = LINE_ON, .touched = HAND_WRITES};
    line_flat(l, e);
    return e;
}

static int line_moves(lines_t *l, line_t *e, uint32_t span, uint32_t ticks, int32_t value)
{
    e->span = (uint16_t)(span > LONGEST ? (uint32_t)LONGEST : span ? span : 1u);
    e->from = e->at = (uint16_t)(ticks % e->span);
    return line_adds(l, e, e->at, value);
}

static int line_overtakes(lines_t *l, line_t *e, uint32_t now, uint32_t passed)
{
    uint32_t before = line_since(e, e->from, e->at);
    if (!before || before > passed) return 1;
    e->from = (uint16_t)((now + 1u) % e->span);
    e->full = 1;
    for (;;) {
        uint32_t head = e->head, alone = head == e->tail, next = alone ? head : l->node[head].next, since = line_since(e, l->node[next].at, e->at);
        if (e->base == head) e->base = NO_NODE;
        if (alone ? before != since && since > passed : !since || since > passed + 1u) return 1;
        if (alone) {
            uint32_t n = node_new(l, e->from, l->node[head].value);
            if (n == NO_NODE) return 0;
            l->node[n].next = (uint16_t)head;
            e->head = (uint16_t)n;
            e->base = NO_NODE;
            e->nodes++;
            return 1;
        }
        e->head = (uint16_t)next;
        e->nodes--;
        node_free(l, head);
    }
}

static void line_starts(lines_t *l, line_t *e)
{
    node_t *head = &l->node[e->head];
    if (head->at == e->from) return;
    head->value = (int16_t)line_between(l, e, e->head, head->next, e->from);
    head->at = e->from;
    e->base = NO_NODE;
}

static void line_opens(const lines_t *l, line_t *e)
{
    const node_t *b = &l->node[e->base], *t = &l->node[e->tail];
    int32_t wide = (int32_t)line_since(e, t->at, b->at), by = t->value - b->value;
    e->low = (by - LINE_AWAY) * CONE / wide;
    e->high = (by + LINE_AWAY) * CONE / wide;
}

static int line_bends(lines_t *l, line_t *e, uint32_t now)
{
    node_t *t = &l->node[e->tail];
    uint32_t rest = line_since(e, now, t->at);
    int32_t value = e->live, by = value - t->value;
    if (!by || !rest) return 1;
    if (e->steps) return line_adds(l, e, now, value);
    if (by < 0) by = -by;
    if (by > JUMP || rest > LONG_REST_TICKS || (rest > REST_TICKS && by > SMALL_STEP)) {
        if (rest > 1u && !line_adds(l, e, now ? now - 1u : e->span - 1u, t->value)) return 0;
    } else if (e->base != NO_NODE) {
        const node_t *b = &l->node[e->base];
        int32_t wide = (int32_t)line_since(e, now, b->at), far = value - b->value, slope = far * CONE / wide;
        if (slope >= e->low && slope <= e->high) {
            int32_t low = (far - LINE_AWAY) * CONE / wide, high = (far + LINE_AWAY) * CONE / wide;
            t->at = (uint16_t)now;
            t->value = (int16_t)value;
            if (low > e->low) e->low = low;
            if (high < e->high) e->high = high;
            return 1;
        }
    }
    if (!line_adds(l, e, now, value)) return 0;
    line_opens(l, e);
    return 1;
}

SND_RARE static int line_leaps(lines_t *l, line_t *e, uint32_t now)
{
    line_starts(l, e);
    uint32_t head = e->head, tail = e->tail, from = e->from;
    if (line_since(e, now, from) < line_since(e, l->node[tail].at, from)) {
        uint32_t a = line_node_at(l, e, now), b = l->node[a].next, last = now ? now - 1u : e->span - 1u, next = (now + 1u) % e->span;
        uint32_t ends = node_new(l, last, line_between(l, e, a, b, last)), goes = node_new(l, next, line_between(l, e, a, b, next)), seam = node_new(l, from ? from - 1u : e->span - 1u, l->node[tail].value);
        if (ends == NO_NODE || goes == NO_NODE || seam == NO_NODE) { node_free(l, ends); node_free(l, goes); node_free(l, seam); return 0; }
        e->nodes = (uint16_t)(e->nodes + 3u);
        if (line_since(e, from, l->node[tail].at) > 1u) { l->node[tail].next = (uint16_t)seam; l->node[seam].next = (uint16_t)head; }
        else { l->node[tail].next = (uint16_t)head; node_free(l, seam); e->nodes--; }
        if (line_since(e, l->node[b].at, now) > 1u) l->node[goes].next = (uint16_t)b;
        else { node_free(l, goes); e->nodes--; goes = b; }
        if (l->node[a].at != now && l->node[a].at != last) { l->node[a].next = (uint16_t)ends; a = ends; }
        else { node_free(l, ends); e->nodes--; }
        l->node[a].next = NO_NODE;
        e->tail = (uint16_t)a;
        e->head = (uint16_t)goes;
        e->from = l->node[goes].at;
    }
    e->base = NO_NODE;
    e->at = (uint16_t)now;
    e->leaps = 0;
    return 1;
}

static int line_goes_on(lines_t *l, line_t *e, uint32_t ticks)
{
    enum { GAP = TOUCH_MS * 24 / 5 };
    if (!line_runs(e)) return 1;
    uint32_t now = ticks % e->span, passed = line_since(e, now, e->at), most = e->span / 2u < GAP ? e->span / 2u : (uint32_t)GAP;
    e->reads = NO_NODE;
    if (passed > most || e->leaps) { if (!line_leaps(l, e, now)) { line_flat(l, e); return 0; } passed = 0; }
    if (!line_overtakes(l, e, now, passed) || !line_bends(l, e, now)) { line_flat(l, e); return 0; }
    e->at = (uint16_t)now;
    return 1;
}

SND_RARE static void line_fits(lines_t *l, line_t *e, uint32_t length, uint32_t since, int stretches)
{
    e->taking = 0;
    if (!line_runs(e)) return;
    line_starts(l, e);
    if (stretches && since) {
        for (uint32_t n = e->head; n != NO_NODE; n = l->node[n].next) l->node[n].at = (uint16_t)((uint64_t)l->node[n].at * length / since > LONGEST ? LONGEST : (uint64_t)l->node[n].at * length / since);
        e->at = (uint16_t)((uint64_t)e->at * length / since > LONGEST ? LONGEST : (uint64_t)e->at * length / since);
    }
    e->leaps = e->at >= length;
    if (l->node[e->head].at >= length) { line_flat(l, e); return; }
    uint32_t n = e->head, kept = 1;
    while (l->node[n].next != NO_NODE && l->node[l->node[n].next].at < length) { n = l->node[n].next; kept++; }
    uint32_t over = l->node[n].next;
    if (over != NO_NODE) {
        int32_t ends = line_between(l, e, n, over, length - 1u);
        uint32_t old = e->tail, count = e->nodes;
        if (l->node[n].at < length - 1u && !e->steps) { l->node[over].at = (uint16_t)(length - 1u); l->node[over].value = (int16_t)ends; n = over; kept++; }
        uint32_t rest = l->node[n].next;
        if (rest != NO_NODE) { l->node[old].next = l->free; l->free = (uint16_t)rest; l->used = (uint16_t)(l->used - (count - kept)); }
        l->node[n].next = NO_NODE;
        e->tail = (uint16_t)n;
        e->nodes = (uint16_t)kept;
    }
    e->span = (uint16_t)length;
    e->at = (uint16_t)(e->at % length);
    e->from = l->node[e->head].at;
    e->base = e->reads = NO_NODE;
}

SND_RARE static uint32_t lines_step_back(lines_t *l, uint32_t step, uint32_t pads)
{
    uint32_t on[LINE_KEYS / 32] = {0}, running = 0;
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state != LINE_ON) continue;
        if (pads >> e->pad % 32u & 1u) {
            if (e->born == (uint16_t)step) { if (line_kept(e)) line_sleeps(e, step); else line_drop(l, e); continue; }
            if (e->woke == (uint16_t)step && e->woke != e->slept) { line_sleeps(e, e->slept); e->woke = e->slept; continue; }
        }
        on[e->key / 32u % (LINE_KEYS / 32)] |= 1u << (e->key & 31u);
        running |= 1u << e->pad % 32u;
    }
    for (line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state != LINE_ASLEEP || e->gone != (uint16_t)step || e->born == (uint16_t)step || !(pads >> e->pad % 32u & 1u)) continue;
        uint32_t *there = &on[e->key / 32u % (LINE_KEYS / 32)], bit = 1u << (e->key & 31u);
        if (*there & bit) { line_drop(l, e); continue; }
        if (e->kept & KEPT_ASIDE) e->kept = 0;
        e->state = LINE_ON;
        *there |= bit;
        running |= 1u << e->pad % 32u;
    }
    return running;
}
