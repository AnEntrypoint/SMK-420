/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum {
    TICKS_A_BEAT = 960, TICKS_A_STEP = TICKS_A_BEAT / 4, SHORTEST = TICKS_A_BEAT / 4, LONGEST = 64 * TICKS_A_BEAT, EARLIEST = TICKS_A_STEP / 2, LATEST = TICKS_A_STEP,
    LOOP_COUNT = 16, NOTE_COUNT = 2048, CHAIN_COUNT = 56, BACK_COUNT = 32, SOUNDING_COUNT = 48,
    NO_NOTE = 0xFFFF, NO_CHAIN = 0xFF, NO_PAD = 0xFF, OPEN = 0xFFFF, NATURAL = 0xFF, LENGTH_ONE = 256, DRUM_PART = 4,
    TOP_STEP = 64 * TICKS_A_BEAT, TOP_FAR = 1 << 30, POSITION_FAR = 1 << 28
};
enum { LOOP_EMPTY, LOOP_WAITING, LOOP_RECORDING, LOOP_PLAYING, LOOP_MUTED };
enum { OWN_LEVEL, OWN_FILTER, OWN_DELAY, OWN_REVERB, OWN_PITCH, OWN_DECAY, OWN_DRIVE, OWN_START, OWN_SHAPES, OWN_SPEED = OWN_SHAPES + 8, OWN_NOTE_LENGTH, OWN_QUANTISE, OWN_SWING, OWN_COUNT };
enum { OWN_MIDDLE = 8192, OWN_NO_GAIN = 12288, GATED = 128, BY_HAND = 1, BY_GATE = 2, SHIFTED_TICKS = 2 * TICKS_A_STEP, JUST_COUNT = 4, OPENS = 32 };
#ifndef CHAIN_STEP
#define CHAIN_STEP() ((void)0)
#endif

typedef struct { uint16_t at, length, next; uint8_t note, velocity, part, by_hand; } note_t;
typedef struct { uint16_t head, count; uint8_t owners, parts; } chain_t;
typedef struct {
    uint32_t origin;
    uint16_t content, copied, room, note_length;
    uint8_t state, chain, quantise, swing;
    int8_t speed, transpose, held;
    uint32_t before;
    uint16_t start, born;
    int16_t own[OWN_COUNT];
} loop_t;
#define LOOP_PLAIN {.chain = NO_CHAIN, .quantise = NATURAL, .note_length = LENGTH_ONE, .own = {[OWN_LEVEL] = OWN_NO_GAIN, [OWN_FILTER] = OWN_MIDDLE, [OWN_PITCH] = OWN_MIDDLE, [OWN_DECAY] = OWN_MIDDLE, [OWN_SPEED] = OWN_MIDDLE, [OWN_NOTE_LENGTH] = OWN_MIDDLE, [OWN_QUANTISE] = OWN_MIDDLE}}
#define LOOP_NEW ((loop_t)LOOP_PLAIN)
typedef struct { loop_t loop; uint16_t step; uint8_t pad, thrown; } back_t;
typedef struct { uint32_t off; uint8_t part, note, pad; } sounding_t;
enum { CURSOR_NOWHERE, CURSOR_STANDS, CURSOR_BEFORE };
typedef struct { uint32_t lap; uint16_t note; uint8_t ready; } cursor_t;
typedef struct { uint32_t due, after, laps, made, shift; } rest_t;
typedef struct { uint32_t tick; uint16_t note; } just_t;
typedef void (*play_t)(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad);

typedef struct {
    note_t note[NOTE_COUNT];
    chain_t chain[CHAIN_COUNT];
    loop_t loop[LOOP_COUNT], coming[LOOP_COUNT];
    cursor_t cursor[LOOP_COUNT];
    rest_t rest[LOOP_COUNT];
    back_t back[BACK_COUNT];
    sounding_t sounding[SOUNDING_COUNT];
    uint32_t top, turn_at[LOOP_COUNT], by_hand_to[LOOP_COUNT], read_to[LOOP_COUNT], head[LOOP_COUNT], shifted_at[LOOP_COUNT];
    just_t just[LOOP_COUNT][JUST_COUNT];
    int8_t pace[LOOP_COUNT];
    uint8_t groove;
    uint8_t just_at[LOOP_COUNT];
    uint16_t paced, headed, shifted, fresh, undone;
    uint16_t free, notes_used, step, waits, changes, by_hand, last, open[OPENS];
    int8_t moved;
    uint32_t heard_raw, heard_held;
    uint8_t heard_gate;
    uint8_t backs, soundings, take, stopped, any_beat, closed, last_in, opens, opens_lost;
    play_t play;
    void *self;
} loops_t;

static void loops_start(loops_t *l, play_t play, void *self)
{
    memset(l, 0, sizeof *l);
    for (uint32_t i = 0; i < NOTE_COUNT; i++) l->note[i].next = (uint16_t)(i + 1u < NOTE_COUNT ? i + 1u : NO_NOTE);
    for (uint32_t i = 0; i < LOOP_COUNT; i++) l->loop[i] = LOOP_NEW;
    l->take = NO_PAD;
    l->last = NO_NOTE;
    l->play = play;
    l->self = self;
}

static uint32_t loop_copies(const loop_t *p) { return p->copied > p->content ? (p->copied + p->content - 1u) / p->content : 1u; }
static uint32_t loop_period(const loop_t *p) { return (uint32_t)p->copied + p->room; }
static uint32_t loop_lap(const loop_t *p, uint32_t lap)
{
    uint32_t copies = loop_copies(p);
    return lap / copies * loop_period(p) + lap % copies * p->content;
}
static uint32_t loop_lap_length(const loop_t *p, uint32_t lap)
{
    uint32_t left = p->copied - lap % loop_copies(p) * p->content;
    return left < p->content ? left : p->content;
}
static uint32_t loop_position(const loop_t *p, uint32_t now)
{
    uint32_t since = now - p->origin;
    return p->speed >= 0 ? since << p->speed : since >> -p->speed;
}
static uint32_t loop_read_at(const loop_t *p, uint32_t now) { return loop_position(p, now) + p->start; }
static uint32_t ticks_at(int32_t speed, uint32_t inside) { return speed >= 0 ? inside >> speed : inside << -speed; }
static void loops_top_moves(loops_t *l, uint32_t top);
static uint32_t loop_ticks(const loop_t *p, uint32_t inside) { return ticks_at(p->speed, inside); }
static loop_t loop_unheld(loop_t p)
{
    if (!p.held) return p;
    p.speed = (int8_t)(p.speed - p.held);
    p.origin = p.before;
    p.held = 0;
    return p;
}
static int loop_sounds(const loop_t *p) { return p->state == LOOP_PLAYING; }
static int loop_full(const loop_t *p) { return p->state == LOOP_PLAYING || p->state == LOOP_MUTED; }

static void chain_drop(loops_t *l, uint32_t chain)
{
    if (chain == NO_CHAIN || --l->chain[chain].owners) return;
    if (l->last_in == chain) l->last = NO_NOTE;
    for (uint32_t i = l->chain[chain].head; i != NO_NOTE;) {
        uint32_t next = l->note[i].next;
        l->note[i].next = l->free;
        l->free = (uint16_t)i;
        l->notes_used--;
        i = next;
    }
}

static void back_remove(loops_t *l, uint32_t at)
{
    chain_drop(l, l->back[at].loop.chain);
    l->backs--;
    memmove(&l->back[at], &l->back[at + 1u], (l->backs - at) * sizeof l->back[0]);
}

static uint32_t chain_new(loops_t *l)
{
    for (;;) {
        for (uint32_t c = 0; c < CHAIN_COUNT; c++) if (!l->chain[c].owners) { l->chain[c] = (chain_t){NO_NOTE, 0, 1, 0}; return c; }
        if (!l->backs) return NO_CHAIN;
        back_remove(l, 0);
    }
}

static uint32_t note_new(loops_t *l)
{
    while (l->free == NO_NOTE && l->backs) back_remove(l, 0);
    uint32_t i = l->free;
    if (i != NO_NOTE) { l->free = l->note[i].next; l->notes_used++; }
    return i;
}

static uint32_t chain_add(loops_t *l, uint32_t chain, note_t note)
{
    uint32_t i = note_new(l);
    if (i == NO_NOTE) return NO_NOTE;
    uint16_t *link = l->last != NO_NOTE && l->last_in == chain && l->note[l->last].at <= note.at ? &l->note[l->last].next : &l->chain[chain].head;
    while (*link != NO_NOTE && l->note[*link].at <= note.at) { CHAIN_STEP(); link = &l->note[*link].next; }
    note.next = *link;
    l->note[i] = note;
    *link = l->last = (uint16_t)i;
    l->last_in = (uint8_t)chain;
    l->chain[chain].count++;
    l->chain[chain].parts |= (uint8_t)(1u << (note.part & 7u));
    return i;
}

static void back_keep(loops_t *l, uint32_t pad, int thrown)
{
    if (l->backs == BACK_COUNT) back_remove(l, 0);
    l->back[l->backs++] = (back_t){.loop = l->loop[pad], .step = l->step, .pad = (uint8_t)pad, .thrown = (uint8_t)thrown};
    if (l->loop[pad].chain != NO_CHAIN) l->chain[l->loop[pad].chain].owners++;
}

static void loop_quiet(loops_t *l, uint32_t pad, uint32_t now)
{
    for (uint32_t i = 0; i < l->soundings;) {
        sounding_t *s = &l->sounding[i];
        if (pad != NO_PAD && s->pad != pad) { i++; continue; }
        l->play(l->self, now, s->part, s->note, 0, s->pad);
        *s = l->sounding[--l->soundings];
    }
}

static void loop_put(loops_t *l, uint32_t pad, loop_t to, uint32_t now)
{
    uint32_t old = l->loop[pad].chain;
    if (to.chain != NO_CHAIN) l->chain[to.chain].owners++;
    l->loop[pad] = to;
    chain_drop(l, old);
    l->cursor[pad].ready = 0;
    l->waits &= (uint16_t)~(1u << pad);
    l->changes &= (uint16_t)~(1u << pad);
    l->paced &= (uint16_t)~(1u << pad);
    l->fresh |= (uint16_t)(1u << pad);
    loop_quiet(l, pad, now);
}

static void loop_empty(loops_t *l, uint32_t pad, uint32_t now)
{
    loop_put(l, pad, LOOP_NEW, now);
}

static uint32_t whole_length(uint32_t ticks, int any_beat)
{
    if (ticks >= LONGEST) return LONGEST;
    if (any_beat && ticks >= TICKS_A_BEAT) return (ticks + TICKS_A_BEAT / 2u) / TICKS_A_BEAT * TICKS_A_BEAT;
    uint32_t low = SHORTEST;
    while (low * 2u <= ticks) low *= 2u;
    return ticks > low && ticks - low >= low * 2u - ticks ? low * 2u : low;
}

static uint32_t loops_free_pad(const loops_t *l, uint32_t after)
{
    for (uint32_t i = 1; i <= LOOP_COUNT; i++) if (l->loop[(after + i) % LOOP_COUNT].state == LOOP_EMPTY) return (after + i) % LOOP_COUNT;
    return NO_PAD;
}

static uint32_t loops_offer(const loops_t *l, uint32_t picked) { return picked < LOOP_COUNT && l->loop[picked].state == LOOP_EMPTY ? picked : loops_free_pad(l, picked < LOOP_COUNT ? picked : LOOP_COUNT - 1u); }

static int loops_playing(const loops_t *l)
{
    for (uint32_t i = 0; i < LOOP_COUNT && !l->stopped; i++) if (loop_full(&l->loop[i])) return 1;
    return 0;
}

static int loops_record(loops_t *l, uint32_t pad, uint32_t now, int first_key_starts)
{
    if (l->take != NO_PAD || l->loop[pad].state != LOOP_EMPTY) return 0;
    uint32_t chain = chain_new(l);
    if (chain == NO_CHAIN) return 0;
    l->loop[pad].chain = (uint8_t)chain;
    l->loop[pad].origin = now;
    l->loop[pad].state = first_key_starts ? LOOP_WAITING : LOOP_RECORDING;
    l->take = (uint8_t)pad;
    l->opens = l->opens_lost = 0;
    return 1;
}

SND_RARE static void chain_lets_go(loops_t *l, uint32_t chain, uint16_t *link)
{
    uint16_t gone = *link;
    if (l->last == gone) l->last = NO_NOTE;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (l->cursor[pad].note == gone) l->cursor[pad].ready = 0;
    for (uint32_t n = 0; n < l->opens; n++) if (l->open[n] == gone) l->open[n--] = l->open[--l->opens];
    *link = l->note[gone].next;
    l->note[gone].next = l->free;
    l->free = gone;
    l->notes_used--;
    l->chain[chain].count--;
}

SND_RARE static void chain_cut(loops_t *l, uint32_t chain, uint32_t length)
{
    for (uint16_t *link = &l->chain[chain].head; *link != NO_NOTE;) if (l->note[*link].at < length) link = &l->note[*link].next; else chain_lets_go(l, chain, link);
}

SND_RARE static void loops_unstrike(loops_t *l, uint32_t part, uint32_t note, int first_key_starts)
{
    if (l->take == NO_PAD) return;
    loop_t *p = &l->loop[l->take];
    if (p->state == LOOP_WAITING) return;
    for (uint16_t *link = &l->chain[p->chain].head; *link != NO_NOTE; link = &l->note[*link].next) {
        const note_t *n = &l->note[*link];
        if (n->length != OPEN || n->note != note || n->part != part) continue;
        uint32_t began = !n->at;
        chain_lets_go(l, p->chain, link);
        if (first_key_starts && began && !l->chain[p->chain].count) p->state = LOOP_WAITING;
        return;
    }
}

static void loops_throw(loops_t *l, uint32_t now)
{
    if (l->take == NO_PAD) return;
    uint32_t pad = l->take;
    loop_t *p = &l->loop[pad];
    l->take = NO_PAD;
    if (p->state == LOOP_RECORDING && l->chain[p->chain].count) {
        uint32_t length = whole_length(now - p->origin, l->any_beat);
        p->content = p->copied = (uint16_t)length;
        p->state = LOOP_PLAYING;
        for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next)
            if (l->note[i].length == OPEN) l->note[i].length = (uint16_t)(now - p->origin - l->note[i].at ? now - p->origin - l->note[i].at : 1u);
        chain_cut(l, p->chain, length);
        l->step++;
        back_keep(l, pad, 1);
    }
    loop_empty(l, pad, now);
}

static void loops_overdub_end(loops_t *l, uint32_t now)
{
    if (l->take == NO_PAD || !loop_full(&l->loop[l->take])) return;
    loop_t *p = &l->loop[l->take];
    uint32_t at = loop_read_at(p, now) % p->content;
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next)
        if (l->note[i].length == OPEN) { uint32_t held = (at + p->content - l->note[i].at) % p->content; l->note[i].length = (uint16_t)(held ? held : 1u); l->closed++; }
    l->take = NO_PAD;
}

static int32_t loop_shift(const loops_t *l, const loop_t *p, const note_t *n);
SND_RARE static void loop_by_hand(loops_t *l, uint32_t pad, uint32_t from, uint32_t to)
{
    const loop_t *p = &l->loop[pad];
    l->by_hand_to[pad] = to;
    l->by_hand |= (uint16_t)(1u << pad);
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next) l->note[i].by_hand = (uint8_t)((l->note[i].by_hand & BY_GATE) | ((int64_t)l->note[i].at + loop_shift(l, p, &l->note[i]) >= (int64_t)loop_position(p, from)));
}

SND_RARE static uint32_t loops_finish(loops_t *l, uint32_t now, uint32_t sets_tempo)
{
    if (l->take == NO_PAD) return 0;
    if (loop_full(&l->loop[l->take])) { uint32_t length = l->loop[l->take].content; loops_overdub_end(l, now); return length; }
    uint32_t pad = l->take, since = now - l->loop[pad].origin;
    loop_t *p = &l->loop[pad];
    if (p->state == LOOP_WAITING || !since) { l->take = NO_PAD; loop_empty(l, pad, now); return 0; }
    uint32_t length = whole_length(since, l->any_beat), from = since;
    if (sets_tempo) for (length = SHORTEST; length < LONGEST && (uint64_t)length * 100u < (uint64_t)since * 71u; ) length *= 2u;
    for (uint32_t i = l->chain[p->chain].head; i != NO_NOTE; i = l->note[i].next) {
        note_t *n = &l->note[i];
        if (n->length == OPEN) n->length = (uint16_t)(since - n->at > 1u ? since - n->at : 1u);
        if (sets_tempo) {
            n->at = (uint16_t)((uint32_t)n->at * length / from);
            uint32_t long_now = (uint32_t)n->length * length / from;
            n->length = (uint16_t)(long_now ? long_now : 1u);
        }
    }
    chain_cut(l, p->chain, length);
    if (sets_tempo) { p->origin = now - length; loops_top_moves(l, p->origin); }
    l->take = NO_PAD;
    loop_t done = *p;
    done.content = done.copied = (uint16_t)length;
    done.state = LOOP_PLAYING;
    l->step++;
    done.born = l->step;
    l->fresh |= (uint16_t)(1u << pad);
    loop_t *slot = &l->loop[pad];
    uint8_t chain = slot->chain;
    *slot = LOOP_NEW;
    back_keep(l, pad, 0);
    *slot = done;
    slot->chain = chain;
    l->cursor[pad].ready = 0;
    loop_by_hand(l, pad, now, now);
    return length;
}

static uint32_t loop_own_chain(loops_t *l, uint32_t pad)
{
    loop_t *p = &l->loop[pad];
    l->changes &= (uint16_t)~(1u << pad);
    uint32_t copies = loop_copies(p), whole = loop_period(p);
    if (l->chain[p->chain].owners == 1u && copies == 1u && whole == p->content) return p->chain;
    uint32_t old = p->chain, chain = chain_new(l);
    if (chain == NO_CHAIN) return NO_CHAIN;
    for (uint32_t c = 0; c < copies; c++) for (uint32_t i = l->chain[old].head; i != NO_NOTE; i = l->note[i].next) {
        note_t n = l->note[i];
        if (n.at >= loop_lap_length(p, c)) continue;
        n.at = (uint16_t)(n.at + c * p->content);
        if (chain_add(l, chain, n) == NO_NOTE) { chain_drop(l, chain); return NO_CHAIN; }
    }
    p->chain = (uint8_t)chain;
    p->content = p->copied = (uint16_t)whole;
    p->room = 0;
    chain_drop(l, old);
    l->cursor[pad].ready = 0;
    return chain;
}

static int loops_overdub(loops_t *l, uint32_t pad)
{
    if (!loop_full(&l->loop[pad]) || l->take != NO_PAD) return 0;
    l->step++;
    back_keep(l, pad, 0);
    if (loop_own_chain(l, pad) == NO_CHAIN) { if (l->backs) back_remove(l, l->backs - 1u); return 0; }
    l->take = (uint8_t)pad;
    l->opens = l->opens_lost = 0;
    return 1;
}

static int note_ends(loops_t *l, const loop_t *p, note_t *n, uint32_t part, uint32_t note, uint32_t at)
{
    if (n->length != OPEN || n->note != note || n->part != part) return 0;
    uint32_t held = loop_full(p) ? (at + p->content - n->at) % p->content : at - n->at;
    n->length = (uint16_t)(held ? held : 1u);
    l->closed++;
    return 1;
}

static void cursor_sees(loops_t *l, uint32_t pad, uint32_t note, uint32_t lap);
static int loops_note(loops_t *l, uint32_t part, uint32_t note, uint32_t velocity, uint32_t now)
{
    if (l->take == NO_PAD) return 0;
    loop_t *p = &l->loop[l->take];
    if (p->state == LOOP_WAITING) {
        if (!velocity) return 0;
        p->state = LOOP_RECORDING;
        p->origin = now;
    }
    uint32_t at = now - p->origin;
    if (loop_full(p)) at = loop_read_at(p, now) % p->content;
    else if (at >= LONGEST) return 0;
    if (velocity && loop_full(p)) { l->by_hand_to[l->take] = now + 1u; l->by_hand |= (uint16_t)(1u << l->take); }
    if (velocity) {
        uint32_t i = chain_add(l, p->chain, (note_t){(uint16_t)at, OPEN, 0, (uint8_t)note, (uint8_t)velocity, (uint8_t)part, 1});
        if (i == NO_NOTE) return 0;
        if (loop_full(p)) cursor_sees(l, l->take, i, loop_read_at(p, now) / p->content);
        if (l->opens < OPENS) l->open[l->opens++] = (uint16_t)i; else l->opens_lost = 1;
        return 1;
    }
    for (uint32_t n = 0; n < l->opens;) if (note_ends(l, p, &l->note[l->open[n]], part, note, at)) l->open[n] = l->open[--l->opens]; else n++;
    for (uint32_t i = l->opens_lost ? l->chain[p->chain].head : (uint32_t)NO_NOTE; i != NO_NOTE; i = l->note[i].next) { CHAIN_STEP(); (void)note_ends(l, p, &l->note[i], part, note, at); }
    return 1;
}

static void loops_gather(loops_t *l, uint32_t part, uint32_t note, uint32_t velocity)
{
    loop_t *p = &l->loop[l->take];
    if (p->state == LOOP_WAITING) return;
    uint32_t raw = (int32_t)(l->heard_raw - p->origin) < 0 ? p->origin : l->heard_raw, at = raw - p->origin;
    if (loop_full(p)) at = loop_read_at(p, raw) % p->content;
    else if (at >= LONGEST) return;
    uint32_t i = chain_add(l, p->chain, (note_t){(uint16_t)at, (uint16_t)(l->heard_held > LONGEST ? LONGEST : l->heard_held), 0, (uint8_t)note, (uint8_t)velocity, (uint8_t)part, l->heard_gate});
    if (i == NO_NOTE || !loop_full(p)) return;
    l->by_hand_to[l->take] = raw + 1u;
    l->by_hand |= (uint16_t)(1u << l->take);
    cursor_sees(l, l->take, i, loop_read_at(p, raw) / p->content);
}

static void note_gated(note_t *n, uint32_t drum) { if (n->length == OPEN && n->part == DRUM_PART && n->note == drum) n->by_hand |= BY_GATE; }

SND_RARE static void loops_gated(loops_t *l, uint32_t drum)
{
    if (l->take == NO_PAD) return;
    for (uint32_t n = 0; n < l->opens; n++) note_gated(&l->note[l->open[n]], drum);
    for (uint32_t i = l->opens_lost ? l->chain[l->loop[l->take].chain].head : (uint32_t)NO_NOTE; i != NO_NOTE; i = l->note[i].next) { CHAIN_STEP(); note_gated(&l->note[i], drum); }
}

static void loop_lands(loops_t *l, uint32_t pad, uint32_t rounds)
{
    loop_t *p = &l->loop[pad], next = l->coming[pad];
    uint32_t period = loop_period(p);
    next.origin = p->origin + loop_ticks(p, rounds * period);
    if (p->held && !next.held) { uint32_t own = ticks_at(p->speed - p->held, period), since = next.origin - p->before; next.origin -= (int32_t)since >= 0 ? since % own : (own - (0u - since) % own) % own; }
    if (p->held && next.held) next.before = p->before;
    next.state = p->state;
    *p = next;
    l->cursor[pad].ready = 0;
    l->changes &= (uint16_t)~(1u << pad);
}

static void loop_changes_now(loops_t *l, uint32_t pad, uint32_t now)
{
    loop_t *p = &l->loop[pad];
    if (l->waits >> pad & 1u) { l->waits &= (uint16_t)~(1u << pad); p->state = loop_sounds(p) ? LOOP_MUTED : LOOP_PLAYING; }
    if (l->changes >> pad & 1u) loop_lands(l, pad, (int32_t)(p->origin - now) > 0 ? 0u : loop_position(p, now) / loop_period(p));
}

static void loops_erase(loops_t *l, uint32_t pad, uint32_t now)
{
    if (!loop_full(&l->loop[pad]) || l->loop[pad].chain == NO_CHAIN || l->take == pad) return;
    loop_changes_now(l, pad, now);
    l->step++;
    back_keep(l, pad, 0);
    loop_empty(l, pad, now);
}

static void loops_clear(loops_t *l, uint32_t now)
{
    loops_overdub_end(l, now);
    loops_throw(l, now);
    l->step++;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&l->loop[pad])) { loop_changes_now(l, pad, now); back_keep(l, pad, 0); loop_empty(l, pad, now); }
}

SND_RARE static uint32_t loops_undo(loops_t *l, uint32_t pad, uint32_t now)
{
    if (l->take != NO_PAD) loops_overdub_end(l, now);
    if (l->take != NO_PAD) { uint32_t was = l->take; loops_throw(l, now); return 1u << was; }
    uint32_t done = 0, step = 0, found = 0;
    for (uint32_t i = l->backs; i-- && !found;) if (pad == NO_PAD ? !l->back[i].thrown : l->back[i].pad == pad) { step = l->back[i].step; found = 1; }
    if (!found) return 0;
    l->undone = (uint16_t)step;
    for (uint32_t i = l->backs, left = l->backs; left--;) {
        back_t b = l->back[--i];
        if (b.step != step || (pad == NO_PAD ? b.thrown : b.pad != pad) || done >> b.pad & 1u) continue;
        loop_t now_there = l->loop[b.pad];
        if (now_there.chain != NO_CHAIN) l->chain[now_there.chain].owners++;
        loop_put(l, b.pad, b.loop, now);
        chain_drop(l, b.loop.chain);
        memmove(&l->back[i], &l->back[i + 1u], (l->backs - 1u - i) * sizeof l->back[0]);
        l->back[l->backs - 1u] = (back_t){.loop = now_there, .step = b.step, .pad = b.pad, .thrown = !b.thrown};
        done |= 1u << b.pad;
    }
    return done;
}

static void loop_mute(loops_t *l, uint32_t pad, uint32_t now)
{
    loop_t *p = &l->loop[pad];
    if (!loop_full(p)) return;
    p->state = p->state == LOOP_PLAYING ? LOOP_MUTED : LOOP_PLAYING;
    l->cursor[pad].ready = 0;
    if (p->state == LOOP_MUTED) loop_quiet(l, pad, now);
}

static void loop_mute_at(loops_t *l, uint32_t pad, uint32_t tick)
{
    if (!loop_full(&l->loop[pad])) return;
    l->waits ^= (uint16_t)(1u << pad);
    l->turn_at[pad] = tick;
}

static void loop_change(loops_t *l, uint32_t pad, loop_t to)
{
    if (!loop_full(&l->loop[pad])) return;
    if (!(l->changes >> pad & 1u)) { l->step++; back_keep(l, pad, 0); }
    l->coming[pad] = to;
    l->changes |= (uint16_t)(1u << pad);
}

static loop_t loop_wanted(const loops_t *l, uint32_t pad) { return l->changes >> pad & 1u ? l->coming[pad] : l->loop[pad]; }

static uint32_t loop_since_top(const loops_t *l, const loop_t *p)
{
    uint32_t period = loop_ticks(p, loop_period(p)), ahead = (p->origin - l->top) % period;
    if ((int32_t)(p->origin - l->top) < 0) ahead = (period - (l->top - p->origin) % period) % period;
    return (period - ahead) % period;
}
static uint32_t loop_position_from_top(const loops_t *l, const loop_t *p) { return loop_position(p, p->origin + loop_since_top(l, p)); }

static void loop_to_top(const loops_t *l, loop_t *p, uint32_t now)
{
    p->origin = now - loop_since_top(l, p);
    if (p->held) { uint32_t own = ticks_at(p->speed - p->held, loop_period(p)); p->before = l->top - p->before; p->before = now - ((int32_t)p->before >= 0 ? p->before % own : (own - (0u - p->before) % own) % own); }
}

SND_RARE static void loops_top(loops_t *l, uint32_t now)
{
    loop_quiet(l, NO_PAD, now);
    l->headed = 0;
    for (uint32_t i = 0; i < LOOP_COUNT; i++) if (loop_full(&l->loop[i])) { loop_to_top(l, &l->loop[i], now); l->cursor[i].ready = 0; }
    for (uint32_t i = 0; i < l->backs; i++) if (loop_full(&l->back[i].loop)) loop_to_top(l, &l->back[i].loop, now);
    l->top = now;
}

SND_RARE static void loops_top_moves(loops_t *l, uint32_t top)
{
    uint32_t by = top - l->top;
    for (uint32_t i = 0; by && i < l->backs; i++) { l->back[i].loop.origin += by; l->back[i].loop.before += by; }
    for (uint32_t i = 0; by && l->stopped && i < LOOP_COUNT; i++) { l->loop[i].origin += by; l->loop[i].before += by; }
    l->top = top;
}

static void loops_stop(loops_t *l, uint32_t now) { l->stopped = 1; loop_quiet(l, NO_PAD, now); }
static void loops_resume(loops_t *l, uint32_t now) { if (!l->stopped) return; l->stopped = 0; loops_top(l, now); }

static int32_t loop_shift(const loops_t *l, const loop_t *p, const note_t *n)
{
    uint32_t after = p->origin - l->top, beats = 2u * TICKS_A_STEP;
    uint32_t place = ((int32_t)after < 0 ? (beats - (0u - after) % beats) % beats : after % beats) + n->at + LONGEST - p->start, step = (place + TICKS_A_STEP / 2u) / TICKS_A_STEP;
    int32_t away = (int32_t)(step * TICKS_A_STEP) - (int32_t)place, by = p->quantise == NATURAL ? n->part == DRUM_PART ? 128 : 64 : p->quantise;
    return away * by / 128 + (step & 1u ? p->swing > l->groove ? p->swing : l->groove : 0);
}

static int loop_just_sounded(loops_t *l, uint32_t pad, uint32_t note, uint32_t tick)
{
    if (l->shifted >> pad & 1u) {
        if (tick - l->shifted_at[pad] > SHIFTED_TICKS && (int32_t)(tick - l->shifted_at[pad]) > 0) l->shifted &= (uint16_t)~(1u << pad);
        else for (uint32_t n = 0; n < JUST_COUNT; n++) if (l->just[pad][n].note == note + 1u && tick - l->just[pad][n].tick < TICKS_A_STEP) return 1;
    }
    l->just[pad][l->just_at[pad]++ % JUST_COUNT] = (just_t){tick, (uint16_t)(note + 1u)};
    return 0;
}

static void loop_shifts(loops_t *l, uint32_t pad, uint32_t now) { l->shifted |= (uint16_t)(1u << pad); l->shifted_at[pad] = now; }

SND_RARE static void loops_groove(loops_t *l, uint32_t groove, uint32_t now)
{
    if (l->groove == groove) return;
    l->groove = (uint8_t)groove;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&l->loop[pad])) loop_shifts(l, pad, now);
}

static void loop_sound(loops_t *l, uint32_t pad, const note_t *n, uint32_t tick, int32_t speed)
{
    const loop_t *p = &l->loop[pad];
    int32_t note = n->note + (n->part == DRUM_PART ? 0 : p->transpose + l->moved);
    if (note < 0 || note > 127) return;
    uint32_t held = (uint32_t)((uint64_t)(n->length == OPEN ? TICKS_A_STEP : n->length) * p->note_length / LENGTH_ONE);
    held = ticks_at(speed, held);
    uint32_t at = l->soundings, first = 0;
    for (uint32_t i = 0; i < l->soundings; i++) {
        if ((l->sounding[i].part & ~GATED) == n->part && l->sounding[i].note == note) at = i;
        if ((int32_t)(l->sounding[i].off - l->sounding[first].off) < 0) first = i;
    }
    if (at == SOUNDING_COUNT) at = first;
    if (at < l->soundings) l->play(l->self, tick, l->sounding[at].part, l->sounding[at].note, 0, l->sounding[at].pad);
    else l->soundings++;
    l->sounding[at] = (sounding_t){tick + (held ? held : 1u), (uint8_t)(n->part | (n->by_hand & BY_GATE ? GATED : 0)), (uint8_t)note, (uint8_t)pad};
    l->heard_held = held ? held : 1u;
    l->heard_gate = (uint8_t)(n->by_hand & BY_GATE);
    l->play(l->self, tick, n->part, (uint32_t)note, n->velocity, pad);
}

static void loop_offs(loops_t *l, uint32_t to)
{
    for (uint32_t i = 0; i < l->soundings;) {
        sounding_t s = l->sounding[i];
        if ((int32_t)(s.off - to) >= 0) { i++; continue; }
        l->sounding[i] = l->sounding[--l->soundings];
        l->play(l->self, s.off, s.part, s.note, 0, s.pad);
    }
}

static cursor_t cursor_next(const loops_t *l, const loop_t *p, cursor_t c)
{
    c.note = l->note[c.note].at < loop_lap_length(p, c.lap) ? l->note[c.note].next : NO_NOTE;
    if (c.note == NO_NOTE) { c.note = l->chain[p->chain].head; c.lap++; }
    return c;
}

static int64_t cursor_at(const loops_t *l, const loop_t *p, cursor_t c) { return (int64_t)loop_lap(p, c.lap) + (l->note[c.note].at < loop_lap_length(p, c.lap) ? l->note[c.note].at : 0); }

static void cursor_sees(loops_t *l, uint32_t pad, uint32_t note, uint32_t lap)
{
    cursor_t new_one = {lap, (uint16_t)note, CURSOR_STANDS};
    if (l->cursor[pad].ready == CURSOR_STANDS && cursor_at(l, &l->loop[pad], l->cursor[pad]) > cursor_at(l, &l->loop[pad], new_one)) l->cursor[pad] = new_one;
}

static cursor_t cursor_first(const loops_t *l, const loop_t *p, int64_t begin)
{
    uint32_t whole = begin > LATEST ? (uint32_t)(begin - LATEST) / loop_period(p) : 0;
    return (cursor_t){whole * loop_copies(p), l->chain[p->chain].head, CURSOR_STANDS};
}

static cursor_t cursor_before(const loops_t *l, const loop_t *p, uint32_t now)
{
    if (!l->chain[p->chain].count) return (cursor_t){0, 0, CURSOR_NOWHERE};
    int64_t begin = loop_read_at(p, now);
    cursor_t c = cursor_first(l, p, begin);
    for (cursor_t next = c; cursor_at(l, p, next) < begin - LATEST; next = cursor_next(l, p, next)) c = next;
    c.ready = CURSOR_BEFORE;
    return c;
}

static int played_by_hand(const loops_t *l, uint32_t pad, const note_t *n, uint32_t from, int64_t since)
{
    return n->by_hand & BY_HAND && l->by_hand >> pad & 1u && since <= 0 && (int32_t)(from - loop_ticks(&l->loop[pad], (uint32_t)-since) - l->by_hand_to[pad]) < 0;
}

static rest_t loop_rests(const loops_t *l, const loop_t *p)
{
    return (rest_t){0, p->origin - l->top, (uint32_t)p->copied << 16 | p->room, (uint32_t)p->content << 16 | l->chain[p->chain].count, (uint32_t)p->start << 16 | (uint32_t)p->quantise << 8 | (p->swing > l->groove ? p->swing : l->groove)};
}

static int loop_same_rest(const rest_t *a, const rest_t *b) { return a->after == b->after && a->laps == b->laps && a->made == b->made && a->shift == b->shift; }

static void loop_run(loops_t *l, uint32_t pad, uint32_t from, uint32_t read_from, uint32_t read_to, int32_t speed)
{
    loop_t *p = &l->loop[pad];
    cursor_t *c = &l->cursor[pad];
    if (!l->chain[p->chain].count) return;
    int64_t begin = read_from, end = read_to;
    if (l->read_to[pad] != read_from && c->ready == CURSOR_STANDS) c->ready = CURSOR_NOWHERE;
    l->read_to[pad] = read_to;
    rest_t rest = loop_rests(l, p);
    if (c->ready == CURSOR_STANDS && read_to <= l->rest[pad].due && loop_same_rest(&rest, &l->rest[pad])) return;
    int64_t due = INT64_MAX;
    if (c->ready == CURSOR_NOWHERE || (c->ready == CURSOR_BEFORE && cursor_at(l, p, *c) >= begin - LATEST)) *c = cursor_first(l, p, begin);
    c->ready = CURSOR_STANDS;
    while (cursor_at(l, p, *c) < begin - LATEST) *c = cursor_next(l, p, *c);
    for (cursor_t w = *c;;) {
        const note_t *n = &l->note[w.note];
        int there = n->at < loop_lap_length(p, w.lap);
        int64_t at = (int64_t)loop_lap(p, w.lap) + (there ? n->at : 0);
        if (at >= end + EARLIEST) { if (at - EARLIEST < due) due = at - EARLIEST; break; }
        int64_t heard = at + loop_shift(l, p, n);
        if (heard >= end && there && heard < due) due = heard;
        if (heard >= begin && heard < end && there) {
            int again = !(l->take == pad && n->length == OPEN) && !played_by_hand(l, pad, n, from, at - begin);
            l->note[w.note].by_hand &= BY_GATE;
            uint32_t tick = from + ticks_at(speed, (uint32_t)(heard - begin));
            l->heard_raw = heard >= at ? tick - ticks_at(speed, (uint32_t)(heard - at)) : tick + ticks_at(speed, (uint32_t)(at - heard));
            if (again && !loop_just_sounded(l, pad, w.note, tick)) loop_sound(l, pad, n, tick, speed);
        }
        w = cursor_next(l, p, w);
    }
    rest.due = due <= 0 ? 0u : due < (int64_t)UINT32_MAX ? (uint32_t)due : UINT32_MAX;
    l->rest[pad] = rest;
}

static void loop_reads(loops_t *l, uint32_t pad, uint32_t from, uint32_t to)
{
    const loop_t *p = &l->loop[pad];
    uint32_t period = loop_period(p), begin = loop_position(p, from), end = loop_position(p, to);
    if (!(l->paced >> pad & 1u)) { l->headed &= (uint16_t)~(1u << pad); loop_run(l, pad, from, begin + p->start, end + p->start, p->speed); return; }
    int32_t pace = l->pace[pad] + p->held;
    uint32_t lap = begin / period * period;
    if (!(l->headed >> pad & 1u)) { l->headed |= (uint16_t)(1u << pad); l->head[pad] = (begin - lap) * 4u; }
    uint32_t turn = end / period * period, till = turn != lap ? from + loop_ticks(p, turn - begin) : to;
    if ((int32_t)(till - to) > 0) till = to;
    for (uint32_t part = 0; part < 2u; part++) {
        uint32_t ticks = part ? to - till : till - from, on = pace >= 0 ? (ticks * 4u) << pace : (ticks * 4u) >> -pace, base = part ? turn : lap;
        if (ticks) loop_run(l, pad, part ? till : from, base + l->head[pad] / 4u + p->start, base + (l->head[pad] + on) / 4u + p->start, pace);
        l->head[pad] += on;
        if (turn == lap) return;
        if (!part) l->head[pad] = 0;
    }
}

static void loops_nearer(loops_t *l, uint32_t now)
{
    if ((int32_t)(now - l->top) >= TOP_FAR) l->top += (now - l->top) / TOP_STEP * TOP_STEP;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        loop_t *p = &l->loop[pad];
        if (!loop_full(p) || (int32_t)(now - p->origin) <= 0) continue;
        uint32_t at = loop_position(p, now), period = loop_period(p);
        if (at < POSITION_FAR) continue;
        p->origin += loop_ticks(p, (at / period - 1u) * period);
        l->cursor[pad].ready = 0;
    }
}

static void loops_run(loops_t *l, uint32_t from, uint32_t to)
{
    loops_nearer(l, from);
    loop_offs(l, to);
    if (l->take != NO_PAD && l->loop[l->take].state == LOOP_RECORDING && to - l->loop[l->take].origin >= LONGEST) { uint32_t pad = l->take; (void)loops_finish(l, l->loop[pad].origin + LONGEST, 0); loop_by_hand(l, pad, from, from + 1u); }
    if (l->stopped) return;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        loop_t *p = &l->loop[pad];
        if (l->by_hand >> pad & 1u && (int32_t)(from - l->by_hand_to[pad]) > LONGEST) l->by_hand &= (uint16_t)~(1u << pad);
        if (!loop_full(p)) continue;
        if (l->waits >> pad & 1u && (int32_t)(l->turn_at[pad] - to) < 0) { l->waits &= (uint16_t)~(1u << pad); loop_mute(l, pad, from); }
        if (l->changes >> pad & 1u) {
            uint32_t period = loop_period(p), begin = loop_position(p, from), end = loop_position(p, to);
            if (begin / period != end / period) loop_lands(l, pad, end / period);
        }
        if ((int32_t)(p->origin - from) > 0) { if ((int32_t)(p->origin - to) >= 0) continue; }
        if (loop_sounds(p)) loop_reads(l, pad, (int32_t)(p->origin - from) > 0 ? p->origin : from, to);
        else l->headed &= (uint16_t)~(1u << pad);
    }
}
