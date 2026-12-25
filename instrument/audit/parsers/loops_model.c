/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "../../controls/loops.h"

enum { NOTES = 300, PUSHES = 28, EVENTS = 60000 };
typedef struct { uint32_t at, length, struck; uint8_t note, velocity, part, open; } model_note_t;
typedef struct { int state; uint32_t origin, content, count; model_note_t note[NOTES]; } model_pad_t;
typedef struct { uint32_t step, pad; model_pad_t before; } model_back_t;
typedef struct { uint32_t tick, what, just_struck; } event_t;

#ifndef PAST
#define PAST 0
#endif
static loops_t real;
static uint32_t struck_last;
static model_pad_t pads[LOOP_COUNT];
static model_back_t back[PUSHES + LOOP_COUNT];
static event_t got[EVENTS], wanted[EVENTS];
static uint32_t gots, wanteds, backs, step, top, now, take, stopped, pushes, notes_made, sounding_on[8][128];

#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "MODEL: %s, line %d\n", what, __LINE__); abort(); } } while (0)

static void hear(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    (void)self;
    if (!velocity) { MUST("an end without a start", sounding_on[part][note] == 1); sounding_on[part][note] = 0; return; }
    MUST("two starts without an end", !sounding_on[part][note]);
    sounding_on[part][note] = 1;
    if (gots < EVENTS) got[gots++] = (event_t){tick, pad << 24 | part << 16 | note << 8 | velocity};
}

static int64_t floor_mod(int64_t a, int64_t b) { int64_t m = a % b; return m < 0 ? m + b : m; }
static int full(uint32_t pad) { return pads[pad].state == LOOP_PLAYING || pads[pad].state == LOOP_MUTED; }
static void empty(uint32_t pad) { pads[pad].state = LOOP_EMPTY; pads[pad].origin = pads[pad].content = pads[pad].count = 0; }
static void push(uint32_t pad) { back[backs++] = (model_back_t){step, pad, pads[pad]}; pushes++; }

static uint32_t nearest(uint32_t ticks)
{
    uint32_t best = 0, away = ~0u;
    for (uint32_t length = 240; length <= 61440; length *= 2) {
        uint32_t d = length > ticks ? length - ticks : ticks - length;
        if (d <= away) { away = d; best = length; }
    }
    return best;
}

static void model_close(uint32_t pad)
{
    model_pad_t *p = &pads[pad];
    uint32_t at = (now - p->origin) % p->content;
    for (uint32_t i = 0; i < p->count; i++) if (p->note[i].open) { uint32_t held = (uint32_t)floor_mod((int64_t)at - p->note[i].at, p->content); p->note[i].length = held ? held : 1; p->note[i].open = 0; }
    take = NO_PAD;
}

static void model_finish(uint32_t when)
{
    if (take == NO_PAD) return;
    if (full(take)) { model_close(take); return; }
    uint32_t pad = take, since = when - pads[pad].origin;
    model_pad_t *p = &pads[pad];
    take = NO_PAD;
    if (p->state == LOOP_WAITING || !since) { empty(pad); return; }
    model_pad_t done = *p;
    uint32_t kept = 0, length = nearest(since);
    for (uint32_t i = 0; i < done.count; i++) {
        model_note_t n = done.note[i];
        if (n.open) { n.length = since > n.at + 1 ? since - n.at : 1; n.open = 0; }
        if (n.at < length) done.note[kept++] = n;
    }
    done.count = kept;
    done.content = length;
    done.state = LOOP_PLAYING;
    step++;
    empty(pad);
    push(pad);
    pads[pad] = done;
}

static void model_top(void)
{
    for (uint32_t i = 0; i < LOOP_COUNT; i++) if (full(i)) {
        uint32_t ahead = (uint32_t)floor_mod((int32_t)(pads[i].origin - top), pads[i].content);
        pads[i].origin = ahead ? now - (pads[i].content - ahead) : now;
    }
    for (uint32_t n = 0; n < backs; n++) if (back[n].before.state == LOOP_PLAYING || back[n].before.state == LOOP_MUTED) {
        model_pad_t *p = &back[n].before;
        uint32_t ahead = (uint32_t)floor_mod((int32_t)(p->origin - top), p->content);
        p->origin = ahead ? now - (p->content - ahead) : now;
    }
    top = now;
}

static void model_run(uint32_t from, uint32_t to)
{
    if (take != NO_PAD && pads[take].state == LOOP_RECORDING && to - pads[take].origin >= 61440) model_finish(pads[take].origin + 61440);
    if (stopped) return;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (pads[pad].state == LOOP_PLAYING) for (uint32_t i = 0; i < pads[pad].count; i++) {
        const model_pad_t *p = &pads[pad];
        const model_note_t *n = &p->note[i];
        if (n->open) continue;
        int64_t place = floor_mod((int32_t)(p->origin - top), 480) + n->at, line = (place + 120) / 240 * 240, away = line - place;
        int64_t first = (int64_t)n->at + (n->part == 4 ? away : away / 2), begin = from - p->origin, end = to - p->origin;
        for (int64_t at = first; at < end; at += p->content) if (at >= begin && wanteds < EVENTS)
            wanted[wanteds++] = (event_t){p->origin + (uint32_t)at, pad << 24 | (uint32_t)n->part << 16 | (uint32_t)n->note << 8 | n->velocity, p->origin + (uint32_t)at - n->struck <= 120u};
    }
}

static int by_tick(const void *a, const void *b)
{
    const event_t *x = a, *y = b;
    int32_t d = (int32_t)(x->tick - y->tick);
    if (d) return d < 0 ? -1 : 1;
    if (x->what != y->what) return x->what < y->what ? -1 : 1;
    return (int)x->just_struck - (int)y->just_struck;
}

static void compare(void)
{
    MUST("which pad records", real.take == take);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &real.loop[pad];
        const model_pad_t *m = &pads[pad];
        MUST("state of a pad", p->state == m->state);
        if (p->state == LOOP_EMPTY) continue;
        if (p->state != LOOP_WAITING) MUST("origin of a pad", p->origin == m->origin);
        if (full(pad)) MUST("length of a pad", p->content == m->content && p->copied == m->content && !p->room);
        uint32_t k = 0;
        for (uint32_t i = real.chain[p->chain].head; i != NO_NOTE; i = real.note[i].next, k++) {
            const note_t *a = &real.note[i];
            const model_note_t *b = &m->note[k];
            MUST("notes of a pad", k < m->count && a->at == b->at && a->note == b->note && a->part == b->part && a->velocity == b->velocity && (a->length == OPEN) == b->open && (b->open || a->length == b->length));
        }
        MUST("number of notes of a pad", k == m->count);
    }
}

static void note(uint32_t part, uint32_t key, uint32_t velocity)
{
    loops_note(&real, part, key, velocity, now);
    if (take == NO_PAD) return;
    model_pad_t *p = &pads[take];
    if (p->state == LOOP_WAITING) { if (!velocity) return; p->state = LOOP_RECORDING; p->origin = now; }
    uint32_t at = full(take) ? (now - p->origin) % p->content : now - p->origin;
    if (velocity) {
        uint32_t i = p->count++;
        struck_last = now;
        while (i && p->note[i - 1].at > at) { p->note[i] = p->note[i - 1]; i--; }
        p->note[i] = (model_note_t){at, 0, now, (uint8_t)key, (uint8_t)velocity, (uint8_t)part, 1};
        notes_made++;
        return;
    }
    for (uint32_t i = 0; i < p->count; i++) if (p->note[i].open && p->note[i].note == key && p->note[i].part == part) {
        uint32_t held = full(take) ? (uint32_t)floor_mod((int64_t)at - p->note[i].at, p->content) : at - p->note[i].at;
        p->note[i].length = held ? held : 1;
        p->note[i].open = 0;
    }
}

static void undo(void)
{
    loops_undo(&real, NO_PAD, now);
    if (take != NO_PAD && full(take)) model_close(take);
    if (take != NO_PAD) { if (pads[take].state == LOOP_RECORDING && pads[take].count) { step++; pushes++; } empty(take); take = NO_PAD; return; }
    if (!backs) return;
    uint32_t which = back[backs - 1].step;
    while (backs && back[backs - 1].step == which) { backs--; pads[back[backs].pad] = back[backs].before; }
}

static void run(uint32_t ticks)
{
    gots = wanteds = 0;
    loops_run(&real, now, now + ticks);
    model_run(now, now + ticks);
    now += ticks;
    qsort(got, gots, sizeof *got, by_tick);
    qsort(wanted, wanteds, sizeof *wanted, by_tick);
    uint32_t k = 0;
    if (getenv("AUDIT_TALKS")) {
        fprintf(stderr, "run %u to %u, loop 0 begins at %u\n", now - ticks, now, pads[0].origin);
        for (uint32_t i = 0; i < gots; i++) fprintf(stderr, "  heard  at %u: %08x\n", got[i].tick, got[i].what);
        for (uint32_t i = 0; i < wanteds; i++) fprintf(stderr, "  wanted at %u: %08x%s\n", wanted[i].tick, wanted[i].what, wanted[i].just_struck ? " or not, just struck" : "");
    }
    for (uint32_t i = 0; i < gots; i++, k++) {
        while (k < wanteds && (wanted[k].just_struck || (PAST && wanted[k].tick - struck_last <= 240u)) && (got[i].tick != wanted[k].tick || got[i].what != wanted[k].what)) k++;
        MUST("which note sounds when", k < wanteds && got[i].tick == wanted[k].tick && got[i].what == wanted[k].what);
    }
    for (; k < wanteds; k++) MUST("a note is missing", wanted[k].just_struck || (PAST && wanted[k].tick - struck_last <= 240u));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) return 0;
    now = data[0] & 1 ? 0xFFFFF000u - data[1] * 256u : 100000u;
    loops_start(&real, hear, 0);
    memset(sounding_on, 0, sizeof sounding_on);
    for (uint32_t i = 0; i < LOOP_COUNT; i++) empty(i);
    real.top = top = now;
    take = NO_PAD;
    backs = step = stopped = pushes = notes_made = 0;
    for (size_t i = 2; i + 1 < size && pushes < PUSHES - LOOP_COUNT && notes_made < NOTES - 1; i += 2) {
        uint32_t op = data[i] & 15u, high = data[i] >> 4, b = data[i + 1], pad = b & 3u;
        if (getenv("AUDIT_TALKS")) fprintf(stderr, "%u: op %u, %u\n", now, op, b);
        switch (op) {
        case 0: { int may = take == NO_PAD && pads[pad].state == LOOP_EMPTY; MUST("record", loops_record(&real, pad, now, b >> 7) == may); if (may) { take = pad; pads[pad].state = b >> 7 ? LOOP_WAITING : LOOP_RECORDING; pads[pad].origin = now; } break; }
        case 1: loops_finish(&real, now, 0); model_finish(now); break;
        case 2: case 3: case 4: note(high % 5u, 36 + (b & 7u), 1 + (b >> 1)); break;
        case 5: case 6: note(high % 5u, 36 + (b & 7u), 0); break;
        case 7: { int may = take == NO_PAD && full(pad); if (may) { step++; push(pad); } MUST("overdub", loops_overdub(&real, pad) == may); if (may) take = pad; break; }
        case 8: if (full(pad) && take != pad) { step++; push(pad); empty(pad); } loops_erase(&real, pad, now); break;
        case 9: loop_mute(&real, pad, now); if (full(pad)) pads[pad].state = pads[pad].state == LOOP_PLAYING ? LOOP_MUTED : LOOP_PLAYING; break;
        case 10: undo(); break;
        case 11: if (stopped) { loops_resume(&real, now); stopped = 0; model_top(); } else { loops_stop(&real, now); stopped = 1; } break;
        case 12: loops_top(&real, now); model_top(); break;
        case 13: if (b < 32 && (take == NO_PAD || !full(take))) { loops_clear(&real, now); if (take != NO_PAD) { if (full(take)) take = NO_PAD; else { if (pads[take].state == LOOP_RECORDING && pads[take].count) { step++; pushes++; } empty(take); take = NO_PAD; } } step++; for (uint32_t k = 0; k < LOOP_COUNT; k++) if (full(k)) { push(k); empty(k); } } break;
        case 14: run(b * 64u + high); break;
        case 15: run(b + 1u); break;
        }
        compare();
    }
    loops_stop(&real, now);
    MUST("nothing hangs", !real.soundings);
    return 0;
}
