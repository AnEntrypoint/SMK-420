/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include "loops.h"

static uint32_t bad;
#define EXPECT(ok) do { if (!(ok) && ++bad < 30) printf("FAIL line %d\n", __LINE__); } while (0)

typedef struct { uint32_t tick, part, note, velocity, pad; } heard_t;
static heard_t heard[4096];
static uint32_t heards;
static loops_t l;

static void hear(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    (void)self;
    if (heards < 4096u) heard[heards++] = (heard_t){tick, part, note, velocity, pad};
}

static void fresh(void) { loops_start(&l, hear, 0); heards = 0; }

static loop_t *made(uint32_t pad, uint32_t content, uint32_t origin)
{
    loop_t *p = &l.loop[pad];
    p->chain = (uint8_t)chain_new(&l);
    p->state = LOOP_PLAYING;
    p->content = p->copied = (uint16_t)content;
    p->origin = origin;
    p->quantise = 0;
    return p;
}

static void hit(uint32_t pad, uint32_t at, uint32_t note, uint32_t part) { (void)chain_add(&l, l.loop[pad].chain, (note_t){(uint16_t)at, 100, 0, (uint8_t)note, 90, (uint8_t)part, 0}); }

static const note_t *noted(uint32_t pad, uint32_t n)
{
    uint32_t i = l.chain[l.loop[pad].chain].head;
    while (n--) i = l.note[i].next;
    return &l.note[i];
}

static uint32_t count_of(uint32_t pad) { return l.chain[l.loop[pad].chain].count; }

static void runs(uint32_t from, uint32_t to) { for (uint32_t t = from; t != to; t++) loops_run(&l, t, t + 1u); }

static void the_start(void)
{
    fresh();
    EXPECT(TICKS_A_BEAT == 960 && TICKS_A_STEP == 240 && SHORTEST == 240 && LONGEST == 61440 && LOOP_COUNT == 16 && NOTE_COUNT == 2048 && CHAIN_COUNT == 56 && BACK_COUNT == 32 && SOUNDING_COUNT == 48 && DRUM_PART == 4);
    uint32_t spare = 0;
    for (uint32_t i = l.free; i != NO_NOTE && spare <= 4096u; i = l.note[i].next) spare++;
    EXPECT(spare == 2048 && !l.notes_used && l.take == NO_PAD);
    for (uint32_t i = 0; i < 16; i++) {
        const loop_t *p = &l.loop[i];
        EXPECT(p->state == LOOP_EMPTY && p->chain == NO_CHAIN && p->quantise == NATURAL && p->note_length == 256);
        EXPECT(p->own[OWN_LEVEL] == 12288 && p->own[OWN_FILTER] == 8192 && p->own[OWN_PITCH] == 8192 && p->own[OWN_DECAY] == 8192 && p->own[OWN_SPEED] == 8192 && p->own[OWN_NOTE_LENGTH] == 8192 && p->own[OWN_QUANTISE] == 8192);
        EXPECT(!p->own[OWN_DELAY] && !p->own[OWN_REVERB] && !p->own[OWN_DRIVE] && !p->own[OWN_START]);
    }
}

static void lengths(void)
{
    static const uint32_t POWERS[][2] = {{0, 240}, {240, 240}, {359, 240}, {360, 480}, {480, 480}, {959, 960}, {1000, 960}, {1439, 960}, {1440, 1920}, {61440, 61440}, {100000, 61440}};
    for (uint32_t i = 0; i < sizeof POWERS / sizeof POWERS[0]; i++) EXPECT(whole_length(POWERS[i][0], 0) == POWERS[i][1]);
    static const uint32_t BEATS[][2] = {{100, 240}, {479, 480}, {959, 960}, {960, 960}, {1439, 960}, {1440, 1920}, {2880, 2880}, {3359, 2880}, {3360, 3840}, {100000, 61440}};
    for (uint32_t i = 0; i < sizeof BEATS / sizeof BEATS[0]; i++) EXPECT(whole_length(BEATS[i][0], 1) == BEATS[i][1]);

    loop_t p = LOOP_NEW;
    p.content = 960; p.copied = 1440; p.room = 240;
    EXPECT(loop_copies(&p) == 2 && loop_period(&p) == 1680);
    EXPECT(loop_lap(&p, 0) == 0 && loop_lap(&p, 1) == 960 && loop_lap(&p, 2) == 1680 && loop_lap(&p, 3) == 2640);
    EXPECT(loop_lap_length(&p, 0) == 960 && loop_lap_length(&p, 1) == 480 && loop_lap_length(&p, 3) == 480);
    p.copied = 1920; EXPECT(loop_copies(&p) == 2 && loop_lap_length(&p, 1) == 960);
    p.copied = 480; EXPECT(loop_copies(&p) == 1 && loop_lap_length(&p, 0) == 480);
    p.origin = 100; p.start = 7;
    EXPECT(loop_position(&p, 1100) == 1000 && loop_read_at(&p, 1100) == 1007);
    p.speed = 1; EXPECT(loop_position(&p, 1100) == 2000 && loop_ticks(&p, 960) == 480);
    p.speed = -1; EXPECT(loop_position(&p, 1100) == 500 && loop_ticks(&p, 960) == 1920);
    p.speed = 2; p.held = 1; p.before = 77;
    loop_t u = loop_unheld(p);
    EXPECT(u.speed == 1 && u.origin == 77 && !u.held);
    p.held = 0; u = loop_unheld(p);
    EXPECT(u.speed == 2 && u.origin == 100);
    for (uint32_t s = LOOP_EMPTY; s <= LOOP_MUTED; s++) {
        p.state = (uint8_t)s;
        EXPECT(loop_sounds(&p) == (s == LOOP_PLAYING) && loop_full(&p) == (s == LOOP_PLAYING || s == LOOP_MUTED));
    }
}

static void free_pads(void)
{
    fresh();
    EXPECT(loops_free_pad(&l, 15) == 0 && loops_free_pad(&l, 0) == 1 && loops_offer(&l, 3) == 3 && !loops_playing(&l));
    l.loop[5].state = LOOP_PLAYING;
    EXPECT(loops_offer(&l, 5) == 6 && loops_offer(&l, NO_PAD) == 0 && loops_offer(&l, 16) == 0 && loops_playing(&l));
    l.stopped = 1;
    EXPECT(!loops_playing(&l));
    for (uint32_t i = 0; i < 16; i++) l.loop[i].state = LOOP_PLAYING;
    EXPECT(loops_free_pad(&l, 3) == NO_PAD && loops_offer(&l, 3) == NO_PAD);
    l.loop[3].state = LOOP_EMPTY;
    EXPECT(loops_free_pad(&l, 3) == 3);
}

static void chains_and_notes(void)
{
    fresh();
    made(0, 960, 0);
    hit(0, 500, 1, 0); hit(0, 100, 2, 1); hit(0, 500, 3, 4);
    EXPECT(count_of(0) == 3 && noted(0, 0)->note == 2 && noted(0, 1)->note == 1 && noted(0, 2)->note == 3 && l.notes_used == 3);
    EXPECT(l.chain[l.loop[0].chain].parts == (1 | 2 | 16));
    for (uint32_t i = 0; i < 7; i++) hit(0, 600 + i, 4, 0);
    back_keep(&l, 0, 0);
    loop_empty(&l, 0, 5);
    EXPECT(l.backs == 1 && l.notes_used == 10);
    uint32_t taken = 0;
    for (uint32_t i = 0; i < 2038; i++) taken += note_new(&l) != NO_NOTE;
    EXPECT(taken == 2038 && l.notes_used == 2048 && l.backs == 1);
    EXPECT(note_new(&l) != NO_NOTE && !l.backs && l.notes_used == 2039);
    for (uint32_t i = 0; i < 9; i++) (void)note_new(&l);
    EXPECT(note_new(&l) == NO_NOTE && l.notes_used == 2048);
    uint32_t chain = chain_new(&l);
    EXPECT(chain_add(&l, chain, (note_t){0, 1, 0, 1, 1, 0, 0}) == NO_NOTE && !l.chain[chain].count);

    fresh();
    for (uint32_t i = 0; i < 56; i++) EXPECT(chain_new(&l) == i);
    EXPECT(chain_new(&l) == NO_CHAIN && !loops_record(&l, 0, 1, 0) && l.take == NO_PAD);
    l.loop[1].state = LOOP_PLAYING; l.loop[1].chain = 3;
    back_keep(&l, 1, 0);
    EXPECT(l.chain[3].owners == 2);
    l.loop[1].chain = NO_CHAIN; l.chain[3].owners--;
    EXPECT(chain_new(&l) == 3 && !l.backs);

    fresh();
    for (uint32_t i = 0; i < 40; i++) { l.step = (uint16_t)i; back_keep(&l, 0, 0); }
    EXPECT(l.backs == 32 && l.back[0].step == 8 && l.back[31].step == 39);
}

static void a_take(void)
{
    enum { N = 100000 };
    fresh();
    EXPECT(!loops_note(&l, 1, 60, 100, N));
    EXPECT(loops_record(&l, 0, N, 1) && l.loop[0].state == LOOP_WAITING && l.loop[0].origin == N && l.take == 0);
    EXPECT(!loops_record(&l, 1, N, 0) && l.loop[1].state == LOOP_EMPTY);
    EXPECT(!loops_note(&l, 1, 60, 0, N + 20) && l.loop[0].state == LOOP_WAITING);
    EXPECT(loops_note(&l, 1, 60, 100, N + 50) == 1 && l.loop[0].state == LOOP_RECORDING && l.loop[0].origin == N + 50);
    EXPECT(loops_note(&l, 2, 60, 100, N + 150) == 1);
    EXPECT(noted(0, 0)->at == 0 && noted(0, 1)->at == 100 && noted(0, 0)->length == OPEN && noted(0, 0)->by_hand == 1 && noted(0, 0)->velocity == 100);
    EXPECT(loops_note(&l, 1, 61, 0, N + 200) == 1 && noted(0, 0)->length == OPEN);
    EXPECT(loops_note(&l, 1, 60, 0, N + 350) == 1 && noted(0, 0)->length == 300 && noted(0, 1)->length == OPEN);
    EXPECT(loops_note(&l, 2, 60, 0, N + 150) == 1 && noted(0, 1)->length == 1);
    EXPECT(!loops_note(&l, 1, 62, 100, N + 50 + 61440) && count_of(0) == 2);
    EXPECT(loops_note(&l, 1, 62, 100, N + 50 + 61439) == 1 && count_of(0) == 3);
    EXPECT(!loops_record(&l, 0, N, 0));

    fresh();
    l.step = 4;
    EXPECT(loops_record(&l, 0, N, 0) && l.loop[0].state == LOOP_RECORDING);
    loops_note(&l, 1, 60, 100, N + 10);
    loops_note(&l, 1, 61, 100, N + 959);
    loops_note(&l, 1, 62, 100, N + 960);
    l.fresh = 0;
    EXPECT(loops_finish(&l, N + 1000, 0) == 960);
    EXPECT(l.loop[0].state == LOOP_PLAYING && l.take == NO_PAD && l.loop[0].content == 960 && l.loop[0].copied == 960 && l.loop[0].origin == N);
    EXPECT(count_of(0) == 2 && noted(0, 0)->length == 990 && noted(0, 1)->length == 41 && l.notes_used == 2);
    EXPECT(l.step == 5 && l.loop[0].born == 5 && l.fresh == 1 && l.backs == 1 && l.back[0].loop.state == LOOP_EMPTY && !l.back[0].thrown);

    fresh();
    loops_record(&l, 0, N, 0);
    loops_note(&l, 1, 60, 100, N + 500);
    loops_note(&l, 1, 60, 0, N + 600);
    loops_note(&l, 1, 61, 100, N + 900);
    loops_note(&l, 1, 61, 0, N + 901);
    EXPECT(loops_finish(&l, N + 1000, 1) == 960);
    EXPECT(noted(0, 0)->at == 480 && noted(0, 0)->length == 96 && noted(0, 1)->at == 864 && noted(0, 1)->length == 1);
    EXPECT(l.loop[0].origin == N + 40 && l.top == N + 40);
    static const uint32_t TEMPO[][2] = {{1352, 960}, {1353, 1920}, {100, 240}, {70000, 61440}};
    for (uint32_t i = 0; i < 4; i++) {
        fresh();
        loops_record(&l, 0, N, 0);
        loops_note(&l, 1, 60, 100, N);
        EXPECT(loops_finish(&l, N + TEMPO[i][0], 1) == TEMPO[i][1]);
    }

    fresh();
    EXPECT(!loops_finish(&l, N, 0));
    loops_record(&l, 0, N, 1);
    EXPECT(!loops_finish(&l, N + 500, 0) && l.take == NO_PAD && l.loop[0].state == LOOP_EMPTY && !l.step);
    loops_record(&l, 0, N, 0);
    EXPECT(!loops_finish(&l, N, 0) && l.take == NO_PAD && l.loop[0].state == LOOP_EMPTY && !l.step);

    fresh();
    loops_record(&l, 0, N, 0);
    loops_note(&l, DRUM_PART, 38, 100, N);
    loops_note(&l, 1, 38, 100, N);
    loops_note(&l, DRUM_PART, 39, 100, N);
    loops_gated(&l, 38);
    EXPECT(noted(0, 0)->by_hand == 3 && noted(0, 1)->by_hand == 1 && noted(0, 2)->by_hand == 1);
}

static void over_a_loop(void)
{
    enum { N = 100000, AT = N + 960 * 3 + 700 };
    fresh();
    EXPECT(!loops_overdub(&l, 0) && !l.step);
    made(0, 960, N);
    hit(0, 0, 36, DRUM_PART);
    uint32_t was = l.loop[0].chain;
    EXPECT(loops_overdub(&l, 0) && l.take == 0 && l.step == 1 && l.backs == 1 && l.back[0].loop.state == LOOP_PLAYING && !l.back[0].thrown && l.loop[0].chain != was);
    EXPECT(!loops_overdub(&l, 0) && l.step == 1);
    loops_erase(&l, 0, AT);
    EXPECT(l.loop[0].state == LOOP_PLAYING && l.step == 1);
    loops_note(&l, 1, 60, 100, AT);
    EXPECT(noted(0, 1)->at == 700 && noted(0, 1)->length == OPEN && l.by_hand == 1 && l.by_hand_to[0] == AT + 1);
    loops_note(&l, 1, 60, 0, AT + 400);
    EXPECT(noted(0, 1)->length == 400);
    loops_note(&l, 1, 61, 100, AT);
    loops_overdub_end(&l, AT + 400);
    EXPECT(noted(0, 2)->length == 400 && l.take == NO_PAD);
    EXPECT(loops_overdub(&l, 0));
    loops_note(&l, 1, 62, 100, AT);
    EXPECT(loops_finish(&l, AT, 0) == 960 && noted(0, 3)->length == 1 && l.take == NO_PAD);

    static const struct { uint16_t copied, room, content, count; } WHOLE[] = {{1920, 0, 1920, 4}, {1440, 0, 1440, 3}, {960, 240, 1200, 2}};
    for (uint32_t i = 0; i < 3; i++) {
        fresh();
        loop_t *p = made(0, 960, N);
        p->copied = WHOLE[i].copied; p->room = WHOLE[i].room;
        hit(0, 0, 36, 4); hit(0, 500, 37, 4);
        EXPECT(loops_overdub(&l, 0));
        EXPECT(p->content == WHOLE[i].content && p->copied == WHOLE[i].content && !p->room && count_of(0) == WHOLE[i].count);
        EXPECT(noted(0, 0)->at == 0 && noted(0, 1)->at == 500 && l.back[0].loop.content == 960 && l.chain[l.back[0].loop.chain].count == 2);
        if (WHOLE[i].count > 2) EXPECT(noted(0, 2)->at == 960 && noted(0, 2)->note == 36);
        if (WHOLE[i].count > 3) EXPECT(noted(0, 3)->at == 1460 && noted(0, 3)->note == 37);
    }
    fresh();
    made(0, 960, N);
    uint32_t own = l.loop[0].chain;
    EXPECT(loop_own_chain(&l, 0) == own && l.loop[0].chain == own);
}

static void undone(void)
{
    enum { N = 100000 };
    fresh();
    EXPECT(!loops_undo(&l, NO_PAD, N) && !loops_undo(&l, 2, N));
    made(2, 960, N);
    hit(2, 0, 36, 4);
    loops_erase(&l, 2, N);
    EXPECT(l.step == 1 && l.backs == 1 && l.loop[2].state == LOOP_EMPTY);
    loops_erase(&l, 2, N);
    EXPECT(l.step == 1 && l.backs == 1);
    EXPECT(loops_undo(&l, NO_PAD, N) == 4 && l.undone == 1 && l.loop[2].state == LOOP_PLAYING && count_of(2) == 1 && l.chain[l.loop[2].chain].owners == 1);
    EXPECT(!loops_undo(&l, NO_PAD, N) && l.loop[2].state == LOOP_PLAYING);
    EXPECT(loops_undo(&l, 2, N) == 4 && l.loop[2].state == LOOP_EMPTY);

    fresh();
    made(0, 960, N); made(5, 960, N); made(7, 960, N);
    l.loop[7].state = LOOP_MUTED;
    loops_clear(&l, N);
    EXPECT(l.step == 1 && l.backs == 3 && l.loop[0].state == LOOP_EMPTY && l.loop[5].state == LOOP_EMPTY && l.loop[7].state == LOOP_EMPTY);
    EXPECT(loops_undo(&l, NO_PAD, N) == (1 | 32 | 128) && l.loop[7].state == LOOP_MUTED);

    fresh();
    loops_record(&l, 3, N, 0);
    loops_note(&l, 1, 60, 100, N + 100);
    loops_throw(&l, N + 1000);
    EXPECT(l.step == 1 && l.backs == 1 && l.back[0].thrown && l.loop[3].state == LOOP_EMPTY && l.take == NO_PAD);
    EXPECT(!loops_undo(&l, NO_PAD, N + 1000));
    EXPECT(loops_undo(&l, 3, N + 1000) == 8 && l.loop[3].state == LOOP_PLAYING && l.loop[3].content == 960 && noted(3, 0)->length == 900);

    fresh();
    loops_record(&l, 3, N, 0);
    loops_throw(&l, N + 1000);
    EXPECT(!l.step && !l.backs && l.loop[3].state == LOOP_EMPTY);
    loops_record(&l, 3, N, 0);
    EXPECT(loops_undo(&l, NO_PAD, N + 5) == 8 && l.take == NO_PAD && l.loop[3].state == LOOP_EMPTY);
}

static void mutes_and_changes(void)
{
    enum { N = 100000 };
    fresh();
    made(0, 960, N);
    note_t n = {0, 100, 0, 36, 90, 4, 0};
    loop_sound(&l, 0, &n, N, 0);
    loop_mute(&l, 0, N + 3);
    EXPECT(l.loop[0].state == LOOP_MUTED && !l.soundings && heards == 2 && !heard[1].velocity && heard[1].tick == N + 3);
    loop_mute(&l, 0, N);
    EXPECT(l.loop[0].state == LOOP_PLAYING);
    loop_mute(&l, 1, N);
    EXPECT(l.loop[1].state == LOOP_EMPTY);
    loop_mute_at(&l, 1, N);
    EXPECT(!l.waits);
    loop_mute_at(&l, 0, N + 500);
    EXPECT(l.waits == 1 && l.turn_at[0] == N + 500);
    loop_mute_at(&l, 0, N + 500);
    EXPECT(!l.waits);
    loop_mute_at(&l, 0, N + 500);
    loops_run(&l, N + 499, N + 500);
    EXPECT(l.loop[0].state == LOOP_PLAYING && l.waits == 1);
    loops_run(&l, N + 500, N + 501);
    EXPECT(l.loop[0].state == LOOP_MUTED && !l.waits);

    fresh();
    l.waits = l.changes = l.paced = 0xFFFF;
    l.cursor[2].ready = 1;
    loop_put(&l, 2, LOOP_NEW, N);
    EXPECT(l.waits == 0xFFFB && l.changes == 0xFFFB && l.paced == 0xFFFB && l.fresh == 4 && !l.cursor[2].ready);

    fresh();
    made(0, 960, N);
    hit(0, 0, 36, 4);
    loop_t to = loop_wanted(&l, 1);
    loop_change(&l, 1, to);
    EXPECT(!l.changes && !l.step && !l.backs);
    to = loop_wanted(&l, 0);
    to.transpose = 3;
    loop_change(&l, 0, to);
    EXPECT(l.step == 1 && l.backs == 1 && l.changes == 1 && loop_wanted(&l, 0).transpose == 3 && !l.loop[0].transpose);
    to.transpose = 5;
    loop_change(&l, 0, to);
    EXPECT(l.step == 1 && l.backs == 1 && loop_wanted(&l, 0).transpose == 5);
    loop_mute(&l, 0, N);
    loops_run(&l, N + 958, N + 959);
    EXPECT(!l.loop[0].transpose && l.changes == 1);
    loops_run(&l, N + 959, N + 960);
    EXPECT(l.loop[0].transpose == 5 && !l.changes && l.loop[0].origin == N + 960 && l.loop[0].state == LOOP_MUTED);

    for (int stays = 0; stays < 2; stays++) {
        fresh();
        loop_t *p = made(0, 960, 10000);
        p->speed = 1; p->held = 1; p->before = 9700;
        hit(0, 779, 36, DRUM_PART);
        heards = 0;
        to = *p;
        if (!stays) { to.speed = 0; to.held = 0; }
        loop_change(&l, 0, to);
        loops_run(&l, 10479, 10480);
        EXPECT(!l.changes && l.loop[0].origin == (stays ? 10480u : 9700u));
        EXPECT(stays ? !heards : heards == 1 && heard[0].note == 36 && heard[0].tick == 10479);
    }
}

static void from_the_top_and_far(void)
{
    fresh();
    loop_t *p = made(0, 2880, 4900);
    l.top = 5000;
    EXPECT(loop_since_top(&l, p) == 100 && loop_position_from_top(&l, p) == 100);
    p->origin = 5100; EXPECT(loop_since_top(&l, p) == 2780);
    p->origin = 5000; EXPECT(loop_since_top(&l, p) == 0);
    p->origin = 4900; p->speed = 1; EXPECT(loop_since_top(&l, p) == 100 && loop_position_from_top(&l, p) == 200);
    for (uint32_t i = 0; i < 2; i++) {
        fresh();
        p = made(0, 2880, 4900);
        p->state = LOOP_MUTED;
        p->speed = 1; p->held = 1; p->before = i ? 6000u : 4000u;
        l.top = 5000;
        l.headed = 0xFFFF;
        loops_top(&l, 20000);
        EXPECT(p->origin == 19900 && l.top == 20000 && !l.headed && p->before == (i ? 18120u : 19000u));
    }
    fresh();
    made(0, 960, 5);
    l.stopped = 1;
    loops_resume(&l, 7000);
    EXPECT(!l.stopped && l.top == 7000);
    loops_resume(&l, 8000);
    EXPECT(l.top == 7000);

    fresh();
    loops_nearer(&l, (1u << 30) - 1u);
    EXPECT(!l.top);
    loops_nearer(&l, (1u << 30) + 5u);
    EXPECT(l.top == 17476u * 61440u);
    fresh();
    p = made(0, 960, 0);
    loops_nearer(&l, (1u << 28) - 1u);
    EXPECT(!p->origin);
    loops_nearer(&l, 1u << 28);
    EXPECT(p->origin == 279619u * 960u && loop_position(p, 1u << 28) == 1216);
    p->origin = 0; p->speed = 1; p->state = LOOP_MUTED;
    loops_nearer(&l, 1u << 27);
    EXPECT(p->origin == 279619u * 960u / 2u);
}

static int32_t shifted(uint32_t at, uint32_t part) { note_t n = {(uint16_t)at, 1, 0, 1, 1, (uint8_t)part, 0}; return loop_shift(&l, &l.loop[0], &n); }

static void shifts(void)
{
    fresh();
    loop_t *p = made(0, 960, 1000);
    l.top = 1000;
    p->quantise = NATURAL;
    EXPECT(shifted(100, DRUM_PART) == -100 && shifted(100, 0) == -50);
    p->quantise = 64; EXPECT(shifted(100, DRUM_PART) == -50);
    p->quantise = 0; EXPECT(shifted(100, DRUM_PART) == 0);
    p->quantise = 128; p->swing = 30;
    EXPECT(shifted(250, DRUM_PART) == 20 && shifted(100, DRUM_PART) == -100);
    l.groove = 50; EXPECT(shifted(250, DRUM_PART) == 40);
    l.groove = 0; p->swing = 0;
    p->origin = 900; EXPECT(shifted(0, DRUM_PART) == 100);
    p->origin = 1100; EXPECT(shifted(0, DRUM_PART) == -100);
    p->origin = 1000; p->start = 240; EXPECT(shifted(100, DRUM_PART) == -100);

    fresh();
    EXPECT(!loop_just_sounded(&l, 0, 5, 1000) && !loop_just_sounded(&l, 0, 5, 1001));
    loop_shifts(&l, 0, 1000);
    EXPECT(l.shifted == 1 && l.shifted_at[0] == 1000);
    EXPECT(loop_just_sounded(&l, 0, 5, 1100) && !loop_just_sounded(&l, 0, 6, 1100));
    EXPECT(!loop_just_sounded(&l, 0, 5, 1241));
    EXPECT(loop_just_sounded(&l, 0, 5, 1480) && l.shifted == 1);
    EXPECT(!loop_just_sounded(&l, 0, 5, 1481) && !l.shifted);
    fresh();
    for (uint32_t i = 0; i < 5; i++) (void)loop_just_sounded(&l, 0, i, 1000);
    loop_shifts(&l, 0, 1000);
    EXPECT(loop_just_sounded(&l, 0, 4, 1001) && loop_just_sounded(&l, 0, 1, 1001) && !loop_just_sounded(&l, 0, 0, 1001));

    fresh();
    made(3, 960, 0);
    loops_groove(&l, 0, 50);
    EXPECT(!l.shifted);
    loops_groove(&l, 20, 50);
    EXPECT(l.groove == 20 && l.shifted == 8 && l.shifted_at[3] == 50);
}

static void sounds_and_ends(void)
{
    fresh();
    loop_t *p = made(0, 960, 0);
    note_t n = {0, 100, 0, 0, 90, 1, 0};
    loop_sound(&l, 0, &n, 10, 0);
    EXPECT(l.soundings == 1 && heard[0].note == 0 && heard[0].velocity == 90 && heard[0].part == 1 && l.sounding[0].off == 110);
    p->transpose = -1; loop_sound(&l, 0, &n, 10, 0);
    EXPECT(heards == 1);
    p->transpose = 0; n.note = 127; loop_sound(&l, 0, &n, 10, 0);
    EXPECT(heards == 2 && heard[1].note == 127);
    p->transpose = 1; loop_sound(&l, 0, &n, 10, 0);
    EXPECT(heards == 2);
    n.note = 40; p->transpose = 3; l.moved = 2; loop_sound(&l, 0, &n, 10, 0);
    EXPECT(heard[2].note == 45);
    n.part = DRUM_PART; loop_sound(&l, 0, &n, 10, 0);
    EXPECT(heard[3].note == 40);
    static const struct { uint16_t length, stretch; int8_t speed; uint32_t lasts; } LASTS[] = {{100, 512, 0, 200}, {100, 256, 1, 50}, {100, 256, -1, 200}, {OPEN, 256, 0, 240}, {1, 32, 0, 1}};
    for (uint32_t i = 0; i < 5; i++) {
        fresh();
        p = made(0, 960, 0);
        p->note_length = LASTS[i].stretch;
        n = (note_t){0, LASTS[i].length, 0, 50, 90, 1, 0};
        loop_sound(&l, 0, &n, 1000, LASTS[i].speed);
        EXPECT(l.sounding[0].off == 1000 + LASTS[i].lasts);
    }
    fresh();
    made(0, 960, 0);
    n = (note_t){0, 100, 0, 38, 90, DRUM_PART, BY_GATE};
    loop_sound(&l, 0, &n, 1000, 0);
    EXPECT(l.sounding[0].part == (DRUM_PART | GATED) && heard[0].part == DRUM_PART);
    loop_sound(&l, 0, &n, 1010, 0);
    EXPECT(l.soundings == 1 && heards == 3 && !heard[1].velocity && heard[1].note == 38 && heard[1].tick == 1010 && heard[2].velocity == 90);
    loop_offs(&l, 1110);
    EXPECT(l.soundings == 1 && heards == 3);
    loop_offs(&l, 1111);
    EXPECT(!l.soundings && heards == 4 && heard[3].tick == 1110 && !heard[3].velocity);

    fresh();
    made(0, 960, 0);
    for (uint32_t i = 0; i < 48; i++) {
        n = (note_t){0, (uint16_t)(i == 20 ? 500 : 1000), 0, (uint8_t)i, 90, 1, 0};
        loop_sound(&l, 0, &n, 100, 0);
    }
    EXPECT(l.soundings == 48 && heards == 48);
    n.note = 100;
    loop_sound(&l, 0, &n, 101, 0);
    EXPECT(l.soundings == 48 && heards == 50 && !heard[48].velocity && heard[48].note == 20 && heard[49].note == 100);
}

static uint32_t starts(uint32_t note, uint32_t *at, uint32_t most)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < heards; i++) if (heard[i].velocity && heard[i].note == note) { if (n < most) at[n] = heard[i].tick; n++; }
    return n;
}

static void running(void)
{
    enum { N = 100000 };
    uint32_t at[8];
    fresh();
    loop_t *p = made(0, 960, N);
    p->copied = 1440; p->room = 240;
    hit(0, 0, 36, 4); hit(0, 500, 37, 4);
    runs(N, N + 1700);
    EXPECT(starts(36, at, 8) == 3 && at[0] == N && at[1] == N + 960 && at[2] == N + 1680);
    EXPECT(starts(37, at, 8) == 1 && at[0] == N + 500);

    fresh();
    p = made(0, 960, N);
    p->copied = 1440; p->room = 240;
    hit(0, 0, 36, 4); hit(0, 500, 37, 4);
    runs(N + 1680 * 5 + 490, N + 1680 * 5 + 520);
    EXPECT(starts(37, at, 8) == 1 && at[0] == N + 1680 * 5 + 500 && !starts(36, at, 8));

    static const uint32_t CLOCK[] = {N, 0x50000000u};
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t now = CLOCK[i];
        fresh();
        made(0, 960, now + 1000);
        hit(0, 0, 36, 4);
        loops_run(&l, now, now + 10);
        EXPECT(!heards);
        loops_run(&l, now + 995, now + 1000);
        EXPECT(!heards);
        loops_run(&l, now + 1000, now + 1005);
        EXPECT(starts(36, at, 8) == 1 && at[0] == now + 1000);
        fresh();
        made(0, 960, now + 5);
        hit(0, 0, 36, 4);
        loops_run(&l, now, now + 10);
        EXPECT(starts(36, at, 8) == 1 && at[0] == now + 5);
    }

    fresh();
    made(0, 960, N);
    hit(0, 0, 36, 4);
    l.stopped = 1;
    runs(N, N + 20);
    EXPECT(!heards);

    fresh();
    l.by_hand = 1;
    l.by_hand_to[0] = 1000;
    loops_run(&l, 1000 + 61440, 1000 + 61441);
    EXPECT(l.by_hand == 1);
    loops_run(&l, 1000 + 61441, 1000 + 61442);
    EXPECT(!l.by_hand);

    fresh();
    l.top = 777;
    loops_record(&l, 0, N, 0);
    loops_note(&l, 1, 60, 100, N);
    loops_run(&l, N + 61438, N + 61439);
    EXPECT(l.loop[0].state == LOOP_RECORDING && l.take == 0);
    loops_run(&l, N + 61439, N + 61440);
    EXPECT(l.loop[0].state == LOOP_PLAYING && l.take == NO_PAD && l.loop[0].content == 61440 && l.loop[0].origin == N && l.top == 777);

    fresh();
    made(0, 960, N);
    hit(0, 0, 36, 4); hit(0, 240, 37, 4);
    l.paced = 1;
    l.pace[0] = -1;
    runs(N, N + 1000);
    EXPECT(starts(37, at, 8) == 1 && at[0] >= N + 480 && at[0] <= N + 482);
    EXPECT(starts(36, at, 8) == 2 && at[0] <= N + 2 && at[1] >= N + 960 && at[1] <= N + 962);

    fresh();
    made(0, 960, N);
    hit(0, 240, 37, 4);
    l.paced = 1;
    l.pace[0] = 1;
    runs(N, N + 950);
    EXPECT(starts(37, at, 8) == 2 && at[0] >= N + 119 && at[0] <= N + 121 && at[1] >= N + 599 && at[1] <= N + 601);
}

int main(void)
{
    the_start();
    lengths();
    free_pads();
    chains_and_notes();
    a_take();
    over_a_loop();
    undone();
    mutes_and_changes();
    from_the_top_and_far();
    shifts();
    sounds_and_ends();
    running();
    if (bad) printf("audit_loops: %u failed\n", bad);
    return bad != 0;
}
