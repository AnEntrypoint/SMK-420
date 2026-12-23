/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "../../controls/loops.h"

#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "SHIFT: %s, line %d\n", what, __LINE__); abort(); } } while (0)
enum { EVENTS = 1 << 15 };
typedef struct { uint32_t tick, what; } event_t;
typedef struct { loops_t l; uint32_t zero, count; event_t event[EVENTS]; uint8_t on[8][128]; } side_t;
static side_t side[2];

static void hear(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    side_t *s = self;
    MUST("in range", part < 8 && note < 128 && velocity < 128 && pad < LOOP_COUNT);
    MUST("starts and ends in turn", s->on[part][note] == !velocity);
    s->on[part][note] = velocity != 0;
    if (s->count < EVENTS) s->event[s->count++] = (event_t){tick - s->zero, pad << 24 | part << 16 | note << 8 | velocity};
}

static void whole(const loops_t *l)
{
    uint32_t notes = 0, owners[CHAIN_COUNT] = {0}, spare = 0, on = 0;
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) if (l->chain[c].owners) {
        uint32_t n = 0;
        for (uint32_t i = l->chain[c].head, last = 0; i != NO_NOTE; i = l->note[i].next, n++) { MUST("order", l->note[i].at >= last && n < NOTE_COUNT); last = l->note[i].at; }
        MUST("count", n == l->chain[c].count);
        notes += n;
    }
    for (uint32_t i = 0; i < LOOP_COUNT; i++) if (l->loop[i].chain != NO_CHAIN) owners[l->loop[i].chain]++;
    for (uint32_t i = 0; i < l->backs; i++) if (l->back[i].loop.chain != NO_CHAIN) owners[l->back[i].loop.chain]++;
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) MUST("owners", owners[c] == l->chain[c].owners);
    for (uint32_t i = l->free; i != NO_NOTE; i = l->note[i].next) MUST("free list", ++spare <= NOTE_COUNT);
    MUST("no note lost", spare + notes == NOTE_COUNT && l->notes_used == notes);
    for (uint32_t i = 0; i < 8 * 128; i++) on += ((const side_t *)l)->on[i / 128][i % 128];
    MUST("what sounds is known", on == l->soundings);
}

static void act(loops_t *l, uint32_t now, uint32_t op, uint32_t a, uint32_t b)
{
    uint32_t pad = a % LOOP_COUNT;
    switch (op) {
    case 0: loops_record(l, pad, now, b & 1); break;
    case 1: loops_finish(l, now, b < 64); break;
    case 2: case 3: case 4: loops_note(l, a % 5, 24 + b % 64, 1 + a % 127, now); break;
    case 5: case 6: loops_note(l, a % 5, 24 + b % 64, 0, now); break;
    case 7: loops_overdub(l, pad); break;
    case 8: loops_erase(l, pad, now); break;
    case 9: if (b & 1) loop_mute(l, pad, now); else loop_mute_at(l, pad, now + b * 16); break;
    case 10: loops_undo(l, b & 1 ? NO_PAD : pad, now); break;
    case 11: if (l->stopped) loops_resume(l, now); else loops_stop(l, now); break;
    case 12: if (b < 40) loops_top(l, now); break;
    case 13: if (b < 16) loops_clear(l, now); l->any_beat = b & 1; break;
    case 14: {
        loop_t t = loop_wanted(l, pad);
        if (!loop_full(&t)) break;
        t.transpose = (int8_t)((int32_t)(b % 49) - 24);
        t.speed = (int8_t)((int32_t)(b % 5) - 2);
        t.quantise = b & 1 ? (uint8_t)(b % 129) : NATURAL;
        t.swing = (uint8_t)(b % 121);
        t.note_length = (uint16_t)(32 + b * 3);
        if (loop_period(&t) <= LONGEST / 2) { if (b & 2) t.copied = (uint16_t)(t.copied * 2); else t.room = (uint16_t)(t.room + TICKS_A_BEAT); }
        else if (b & 4) { t.copied = (uint16_t)(t.content / 2 ? t.content / 2 : 1); t.room = 0; }
        loop_change(l, pad, t);
        break;
    }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) return 0;
    uint32_t zero[2] = {1u << 20, 0u - (1u + data[0] * 1024u + data[1])}, now = 0;
    for (uint32_t k = 0; k < 2; k++) {
        side[k].zero = zero[k];
        side[k].count = 0;
        memset(side[k].on, 0, sizeof side[k].on);
        loops_start(&side[k].l, hear, &side[k]);
        side[k].l.top = zero[k];
    }
    for (size_t i = 2; i + 2 < size; i += 3) {
        uint32_t op = data[i] & 15u, ticks = op == 15 ? data[i + 1] * 32u + data[i + 2] : data[i] >> 4;
        for (uint32_t k = 0; k < 2; k++) {
            act(&side[k].l, zero[k] + now, op, data[i + 1], data[i + 2]);
            loops_run(&side[k].l, zero[k] + now, zero[k] + now + ticks);
            whole(&side[k].l);
        }
        now += ticks;
        MUST("as many over the turn of the clock", side[0].count == side[1].count);
        MUST("the same over the turn of the clock", !memcmp(side[0].event, side[1].event, side[0].count * sizeof(event_t)));
        side[0].count = side[1].count = 0;
    }
    for (uint32_t k = 0; k < 2; k++) { loops_stop(&side[k].l, zero[k] + now); MUST("nothing hangs", !side[k].l.soundings); whole(&side[k].l); }
    return 0;
}
