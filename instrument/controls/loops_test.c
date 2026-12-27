/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
static unsigned long chain_steps;
#define CHAIN_STEP() ((void)chain_steps++)
#include "loops.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok) && ++bad < 20) printf("FAIL line %d: %s\n", __LINE__, what); } while (0)

enum { HEARD = 1 << 20 };
typedef struct { uint32_t tick; uint8_t part, note, velocity, pad; } heard_t;
static heard_t heard[HEARD];
static uint32_t heards, on[8][128];
static loops_t l;
static uint32_t now, seed = 1;

static uint32_t any(uint32_t below) { seed = seed * 1664525u + 1013904223u; return (uint32_t)((uint64_t)(seed >> 4) * below >> 28); }

static void hear(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    (void)self;
    if (velocity) { EXPECT("never two starts without an end", !on[part][note]); on[part][note]++; }
    else { EXPECT("an end has its start", on[part][note] == 1); on[part][note] = 0; }
    if (heards < HEARD) heard[heards++] = (heard_t){tick, (uint8_t)part, (uint8_t)note, (uint8_t)velocity, (uint8_t)pad};
}

static uint32_t hanging(void) { uint32_t n = 0; for (uint32_t p = 0; p < 8; p++) for (uint32_t i = 0; i < 128; i++) n += on[p][i]; return n; }

static void fresh(void) { loops_start(&l, hear, 0); memset(on, 0, sizeof on); heards = 0; now = 100000; }

static void run(uint32_t ticks) { for (uint32_t end = now + ticks; now != end;) { uint32_t step = end - now > 1 ? 1 : end - now; loops_run(&l, now, now + step); now += step; } }

static void counts_agree(void)
{
    uint32_t notes = 0, owners[CHAIN_COUNT] = {0};
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) if (l.chain[c].owners) {
        uint32_t n = 0, last = 0;
        for (uint32_t i = l.chain[c].head; i != NO_NOTE; i = l.note[i].next, n++) { EXPECT("in order", l.note[i].at >= last); last = l.note[i].at; }
        EXPECT("count", n == l.chain[c].count);
        notes += n;
    }
    for (uint32_t i = 0; i < LOOP_COUNT; i++) if (l.loop[i].chain != NO_CHAIN) owners[l.loop[i].chain]++;
    for (uint32_t i = 0; i < l.backs; i++) if (l.back[i].loop.chain != NO_CHAIN) owners[l.back[i].loop.chain]++;
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) EXPECT("every chain has its owners", owners[c] == l.chain[c].owners);
    uint32_t spare = 0;
    for (uint32_t i = l.free; i != NO_NOTE && spare <= NOTE_COUNT; i = l.note[i].next) spare++;
    EXPECT("no note is lost", spare + notes == NOTE_COUNT && l.notes_used == notes);
}

static void take(uint32_t pad, uint32_t ticks, uint32_t notes)
{
    EXPECT("records", loops_record(&l, pad, now, 0));
    for (uint32_t i = 0; i < notes; i++) {
        uint32_t part = any(5), note = 36 + any(40);
        loops_note(&l, part, note, 1 + any(127), now);
        run(ticks / notes / 2);
        loops_note(&l, part, note, 0, now);
        run(ticks / notes - ticks / notes / 2);
    }
    run(l.loop[pad].origin + ticks - now);
}

static void the_first_take_makes_the_tempo(void)
{
    fresh();
    loops_record(&l, 0, now, 1);
    run(5000);
    EXPECT("waits for the first key", l.loop[0].state == LOOP_WAITING);
    uint32_t begun = now;
    loops_note(&l, 4, 36, 100, now); run(100); loops_note(&l, 4, 36, 0, now);
    run(3500);
    uint32_t since = now - begun, length = loops_finish(&l, now, 1);
    EXPECT("four beats for about four", length == 4 * TICKS_A_BEAT && since == 3600);
    heards = 0;
    run(1);
    EXPECT("comes round at once", heards == 1 && heard[0].tick == begun + since && heard[0].velocity == 100);
}

static void later_takes_take_the_nearest_length(void)
{
    static const uint32_t in[][2] = {{100, 240}, {350, 240}, {370, 480}, {900, 960}, {3000, 3840}, {2800, 1920}, {30000, 30720}, {70000, 61440}};
    for (uint32_t i = 0; i < sizeof in / sizeof in[0]; i++) { fresh(); take(0, in[i][0], 1); EXPECT("nearest", loops_finish(&l, now, 0) == in[i][1] || (in[i][0] > LONGEST && l.loop[0].content == LONGEST)); }
    fresh(); l.any_beat = 1; take(0, 2900, 1); EXPECT("any beat", loops_finish(&l, now, 0) == 2880);
}

static void every_note_at_its_time_for_hours(void)
{
    for (uint32_t round = 0; round < 60; round++) {
        fresh();
        uint32_t pads = 1 + any(4);
        for (uint32_t pad = 0; pad < pads; pad++) {
            take(pad, 240u << any(6), 1 + any(12));
            loops_finish(&l, now, 0);
            loop_t *p = &l.loop[pad];
            p->swing = (uint8_t)any(121);
            if (any(2)) p->quantise = (uint8_t)any(129);
            p->speed = (int8_t)((int32_t)any(5) - 2);
            if (any(3) == 0) p->copied = (uint16_t)(p->content * (1 + any(3)));
            if (any(3) == 0) p->copied = (uint16_t)(p->content / 2);
            if (any(3) == 0) p->room = TICKS_A_BEAT;
            l.cursor[pad].ready = 0;
        }
        loop_quiet(&l, NO_PAD, now);
        l.by_hand = 0;
        heards = 0;
        uint32_t begin = now, length = round ? 200000 : 14400000;
        for (uint32_t at = now; at != begin + length;) { uint32_t s = 1 + any(6); if (s > begin + length - at) s = begin + length - at; loops_run(&l, at, at + s); at += s; }
        now = begin + length;
        for (uint32_t pad = 0; pad < pads; pad++) {
            const loop_t *p = &l.loop[pad];
            uint32_t wanted = 0, got = 0, near = 0, search = 0;
            int64_t from = loop_position(p, begin), to = loop_position(p, now);
            for (uint32_t i = 0; i < heards; i++) got += heard[i].pad == pad && heard[i].velocity;
            uint32_t slow = p->speed < 0 ? 1u << -p->speed : 1u;
            for (uint32_t lap = 0; loop_lap(p, lap) < to + EARLIEST; lap++) for (uint32_t i = l.chain[p->chain].head; i != NO_NOTE; i = l.note[i].next) {
                const note_t *n = &l.note[i];
                int64_t t = (int64_t)loop_lap(p, lap) + n->at + loop_shift(&l, p, n);
                if (n->at >= loop_lap_length(p, lap) || t < from || t >= to) continue;
                wanted++;
                uint32_t tick = p->origin + loop_ticks(p, (uint32_t)t);
                if (round && heards < HEARD) for (uint32_t h = 0; h < heards; h++) {
                    const heard_t *e = &heard[h];
                    if (e->pad == pad && e->velocity == n->velocity && e->note == n->note && e->part == n->part && e->tick + slow >= tick && e->tick <= tick + slow) { near++; break; }
                }
                search++;
            }
            if (heards < HEARD) EXPECT("as many as written", wanted == got);
            if (round && heards < HEARD) EXPECT("each at its time", near == wanted);
        }
        loops_stop(&l, now);
        EXPECT("stop leaves nothing", !hanging() && !l.soundings);
    }
}

static void undo_brings_everything_back(void)
{
    fresh();
    take(3, 3840, 8);
    loops_finish(&l, now, 0);
    loop_t one = l.loop[3];
    loops_erase(&l, 3, now);
    EXPECT("erased", l.loop[3].state == LOOP_EMPTY);
    EXPECT("back", loops_undo(&l, NO_PAD, now) == 8 && l.loop[3].chain == one.chain && l.loop[3].origin == one.origin && l.loop[3].state == LOOP_PLAYING);
    EXPECT("the take undone", loops_undo(&l, NO_PAD, now) == 8 && l.loop[3].state == LOOP_EMPTY);
    EXPECT("held undo and its pad: there again", loops_undo(&l, 3, now) == 8 && l.loop[3].state == LOOP_PLAYING);
    take(4, 1920, 4);
    loops_undo(&l, NO_PAD, now);
    EXPECT("a running take is thrown", l.loop[4].state == LOOP_EMPTY && l.take == NO_PAD && l.loop[3].state == LOOP_PLAYING);
    EXPECT("and comes back", loops_undo(&l, 4, now) == 16 && l.loop[4].state == LOOP_PLAYING && l.chain[l.loop[4].chain].count == 4);
    loops_clear(&l, now);
    EXPECT("all empty", !loops_playing(&l));
    EXPECT("one undo for all", loops_undo(&l, NO_PAD, now) == 24);
    counts_agree();
    fresh();
    take(1, 1920, 2); loops_finish(&l, now, 0);
    take(2, 1920, 2); loops_finish(&l, now, 0);
    EXPECT("the last take first", loops_undo(&l, NO_PAD, now) == 4);
    EXPECT("then the one before, not the last again", loops_undo(&l, NO_PAD, now) == 2 && !loops_playing(&l));
    counts_agree();
}

static void overdub_keeps_the_old(void)
{
    fresh();
    take(0, 3840, 4);
    loops_finish(&l, now, 0);
    EXPECT("overdubs", loops_overdub(&l, 0));
    run(1000); loops_note(&l, 1, 60, 99, now); run(300); loops_note(&l, 1, 60, 0, now);
    loops_overdub_end(&l, now);
    EXPECT("one more", l.chain[l.loop[0].chain].count == 5);
    loops_undo(&l, NO_PAD, now);
    EXPECT("four again", l.chain[l.loop[0].chain].count == 4);
    counts_agree();
}

static void changes_land_when_it_comes_round(void)
{
    fresh();
    take(0, 3840, 4);
    loops_finish(&l, now, 0);
    run(1000);
    loop_t to = loop_wanted(&l, 0);
    to.copied = 7680; to.speed = 1;
    loop_change(&l, 0, to);
    run(2000);
    EXPECT("not yet", l.loop[0].copied == 3840 && l.loop[0].speed == 0);
    uint32_t round = l.loop[0].origin + 2 * 3840;
    run(1000);
    EXPECT("now", l.loop[0].copied == 7680 && l.loop[0].speed == 1 && l.loop[0].origin == round);
}

static void from_the_top(void)
{
    fresh();
    take(0, 3840, 4); loops_finish(&l, now, 0); l.top = l.loop[0].origin;
    run(777); take(1, 1920, 4); loops_finish(&l, now, 0);
    uint32_t apart = (l.loop[1].origin - l.loop[0].origin) % 1920;
    run(12345);
    loops_stop(&l, now);
    EXPECT("silent", !hanging());
    heards = 0; run(5000); EXPECT("stays silent", !heards);
    loops_resume(&l, now);
    EXPECT("the first loop at its top", l.loop[0].origin == now);
    uint32_t top = l.top;
    loops_erase(&l, 1, now);
    run(777); loops_stop(&l, now); run(1234); loops_top_moves(&l, now - 55u); run(333);
    EXPECT("a top that moves takes the resting loops along", l.top != top && l.loop[0].origin - l.top == 0u);
    loops_resume(&l, now);
    EXPECT("so PLAY still begins at the first loop's top", l.loop[0].origin == now);
    EXPECT("an erased loop comes back", loops_undo(&l, NO_PAD, now) == 2);
    EXPECT("the others where they belong", (l.loop[1].origin - now) % 1920 == apart % 1920 || (now - l.loop[1].origin) % 1920 == (1920 - apart) % 1920);
}

enum { PLAYED = 400000 };
static uint32_t told[PLAYED];

static uint32_t heard_sum(void)
{
    uint32_t sum = heards;
    for (uint32_t i = 0; i < heards; i++) sum = (sum ^ heard[i].tick ^ (uint32_t)heard[i].part << 28 ^ (uint32_t)heard[i].note << 20 ^ (uint32_t)heard[i].velocity << 12 ^ (uint32_t)heard[i].pad << 8) * 16777619u;
    return sum;
}

static void a_random_player(uint32_t most, int rests)
{
    uint32_t apart = 0;
    seed = 7;
    fresh();
    for (uint32_t i = 0; i < PLAYED; i++) {
        uint32_t pad = any(16);
        if (any(20) == 0 && loop_full(&l.loop[pad])) { loop_t *p = &l.loop[pad]; switch (any(4)) { case 0: p->quantise = (uint8_t)any(130); break; case 1: p->swing = (uint8_t)any(121); break; case 2: p->start = (uint16_t)(any(loop_period(p) / TICKS_A_STEP + 1u) * TICKS_A_STEP); break; default: p->origin += TICKS_A_STEP; } }
        switch (any(most < 5u ? 140 : 14)) {
        case 0: case 1: if (l.take == pad) loops_finish(&l, now, any(8) == 0); else if (l.loop[pad].state == LOOP_EMPTY) { if (l.take != NO_PAD) { loops_overdub_end(&l, now); loops_finish(&l, now, 0); } loops_record(&l, pad, now, any(2)); } else loop_mute(&l, pad, now); break;
        case 2: case 3: case 4: case 5: loops_note(&l, any(6), 30 + any(60), any(2) ? 1 + any(127) : 0, now); break;
        case 6: loops_erase(&l, pad, now); break;
        case 7: if (any(4) == 0) loops_undo(&l, any(2) ? NO_PAD : pad, now); break;
        case 8: if (any(60) == 0) loops_clear(&l, now); break;
        case 9: if (l.stopped) loops_resume(&l, now); else if (any(10) == 0) loops_stop(&l, now); break;
        case 10: { loop_t t = loop_wanted(&l, pad); if (!loop_full(&t)) break; t.transpose = (int8_t)((int32_t)any(49) - 24); t.note_length = (uint16_t)(32 + any(993)); t.speed = (int8_t)((int32_t)any(5) - 2); if (loop_period(&t) <= LONGEST / 2) { if (any(2)) t.copied = (uint16_t)(t.copied * 2); else t.room = (uint16_t)(t.room + TICKS_A_BEAT); } loop_change(&l, pad, t); break; }
        case 11: loops_overdub(&l, pad); break;
        case 12: loop_mute_at(&l, pad, now + any(3000)); break;
        case 13: if (any(20) == 0) loops_top(&l, now); break;
        }
        uint32_t s = any(most);
        if (!rests) for (uint32_t p = 0; p < LOOP_COUNT; p++) l.rest[p].due = 0;
        loops_run(&l, now, now + s);
        now += s;
        if (rests) told[i] = heard_sum(); else apart += told[i] != heard_sum();
        if (i % 512 == 0) counts_agree();
        if (l.stopped) EXPECT("stopped is silent", !hanging());
        EXPECT("the list of what sounds is right", hanging() == l.soundings);
        heards = 0;
    }
    loops_stop(&l, now);
    EXPECT("nothing hangs after hours", !hanging());
    if (!rests) EXPECT("a loop with nothing due is looked at later and sounds the same", !apart);
}

static uint32_t lap_heard(uint32_t ticks)
{
    uint32_t sum = 0, from = now;
    heards = 0;
    run(ticks);
    for (uint32_t i = 0; i < heards; i++) sum += (heard[i].tick - from + 1u) * (heard[i].note + 131u * heard[i].part + (heard[i].velocity ? 7u : 0u));
    return sum;
}

static void a_paced_loop_begins_at_play(void)
{
    fresh();
    take(0, 3840, 4);
    loops_finish(&l, now, 0);
    l.paced = 1;
    l.pace[0] = 1;
    l.top = l.loop[0].origin;
    run(1500);
    loops_stop(&l, now);
    run(100);
    loops_resume(&l, now);
    run(8);
    EXPECT("after PLAY a loop whose speed moves begins at its beginning", l.head[0] == 64u);
    fresh();
    take(0, 3840, 4);
    loops_finish(&l, now, 0);
    uint32_t first = l.note[l.chain[l.loop[0].chain].head].note, laps = 0;
    l.paced = 1;
    l.pace[0] = -1;
    run(3840u - (now - l.loop[0].origin) % 3840u);
    heards = 0;
    run(3840u * 6u);
    for (uint32_t i = 0; i < heards; i++) laps += heard[i].velocity && heard[i].note == first;
    EXPECT("each lap of a slowed loop begins at its beginning", laps >= 6u);
}

static void a_paced_loop_unmuted_is_read_where_it_is(void)
{
    for (int pace = -1; pace <= 1; pace += 2)
        for (uint32_t at = 100; at < 3800; at += 370) {
            fresh();
            take(0, 3840, 8);
            loops_finish(&l, now, 0);
            l.paced = 1;
            l.pace[0] = (int8_t)pace;
            l.top = l.loop[0].origin;
            run(3840 + at);
            loop_mute(&l, 0, now);
            run(1234);
            loop_mute(&l, 0, now);
            run(8);
            uint32_t here = loop_position(&l.loop[0], now) % loop_period(&l.loop[0]), read = l.head[0] / 4u;
            if (here >= 32u) EXPECT("an unmuted loop whose speed moves is read where the loop is", read + 16u >= here && read <= here + 16u);
        }
}

static void months(void)
{
    static const int8_t SPEEDS[] = {0, 2, -2};
    for (uint32_t s = 0; s < 3; s++) {
        fresh();
        take(0, 4 * TICKS_A_BEAT, 6);
        loops_finish(&l, now, 0);
        loop_t t = loop_wanted(&l, 0);
        t.speed = SPEEDS[s];
        loop_change(&l, 0, t);
        uint32_t whole = 64 * TICKS_A_BEAT, wraps = 0;
        run(whole);
        uint32_t first = lap_heard(whole), again = lap_heard(whole);
        EXPECT("the laps are alike", first && first == again);
        for (uint32_t i = 0; i < 80; i++) {
            uint32_t was = now;
            now += 2048u * whole;
            wraps += now < was;
            loop_quiet(&l, NO_PAD, now);
            run(whole);
        }
        EXPECT("the clock ran over twice", wraps == 2);
        EXPECT("months later still the same", lap_heard(whole) == first);
    }
}

static void clear_while_overdubbing(void)
{
    fresh();
    take(3, 4 * TICKS_A_BEAT, 4);
    loops_finish(&l, now, 0);
    loops_overdub(&l, 3);
    loops_note(&l, 1, 60, 100, now);
    run(200);
    loops_clear(&l, now);
    EXPECT("cleared", l.loop[3].state == LOOP_EMPTY);
    loops_undo(&l, NO_PAD, now);
    EXPECT("one undo brings it back with what was added", l.loop[3].state == LOOP_PLAYING && l.chain[l.loop[3].chain].count == 5);
}

static void a_tap_shorter_than_a_block_is_heard_once(void)
{
    fresh();
    l.top = now;
    EXPECT("records", loops_record(&l, 0, now, 0));
    loops_note(&l, DRUM_PART, 40, 100, now);
    run(100);
    loops_note(&l, DRUM_PART, 40, 0, now);
    run(3740);
    loops_finish(&l, now, 0);
    run(3840);
    EXPECT("overdubs", loops_overdub(&l, 0));
    run(l.loop[0].origin + 3840u * 2u + 860u - now);
    loops_note(&l, DRUM_PART, 36, 100, now);
    loops_note(&l, DRUM_PART, 36, 0, now);
    heards = 0;
    loops_run(&l, now, now + 480u);
    now += 480u;
    uint32_t mine = 0;
    for (uint32_t i = 0; i < heards; i++) mine += heard[i].velocity && heard[i].note == 36;
    EXPECT("a tap that begins and ends before one long block is not heard again", !mine);
    run(3840);
    for (uint32_t i = 0; i < heards; i++) mine += heard[i].velocity && heard[i].note == 36;
    EXPECT("and comes round once", mine == 1);
    fresh();
    l.top = now;
    EXPECT("records", loops_record(&l, 0, now, 0));
    loops_note(&l, 1, 40, 100, now);
    run(100);
    loops_note(&l, 1, 40, 0, now);
    run(LONGEST - 60u - 100u);
    loops_note(&l, 1, 41, 100, now);
    loops_note(&l, 1, 41, 0, now);
    heards = 0;
    loops_run(&l, now, now + 480u);
    now += 480u;
    uint32_t first = 0, last = 0;
    for (uint32_t i = 0; i < heards; i++) if (heard[i].velocity) { first += heard[i].note == 40; last += heard[i].note == 41; }
    EXPECT("the longest take ends inside a block, and its last note is not heard again there", l.take == NO_PAD && first == 1 && !last);
}

static uint32_t heard_of(uint32_t note)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < heards; i++) n += heard[i].velocity && heard[i].note == note;
    return n;
}

static void a_hit_before_the_next_note_of_a_loop_counts(void)
{
    fresh();
    l.top = now;
    EXPECT("records", loops_record(&l, 0, now, 0));
    run(3000);
    loops_note(&l, DRUM_PART, 40, 100, now);
    run(20);
    loops_note(&l, DRUM_PART, 40, 0, now);
    run(820);
    loops_finish(&l, now, 0);
    run(3840 + 800);
    EXPECT("overdubs", loops_overdub(&l, 0));
    run(60);
    loops_note(&l, DRUM_PART, 36, 100, now);
    run(20);
    loops_note(&l, DRUM_PART, 36, 0, now);
    run(3840 + 40);
    heards = 0;
    loops_note(&l, DRUM_PART, 41, 100, now);
    run(20);
    loops_note(&l, DRUM_PART, 41, 0, now);
    run(300);
    EXPECT("a hit beside it doesn't silence the one from the round before", heard_of(36) == 1 && !heard_of(41));
    run(1000);
    loops_note(&l, DRUM_PART, 42, 100, now);
    run(200);
    loops_unstrike(&l, DRUM_PART, 42, 0);
    heards = 0;
    run(1500);
    EXPECT("one taken back leaves the notes after it", heard_of(40) == 1 && !heard_of(42));
    heards = 0;
    run(3840);
    EXPECT("and every note comes round once", heard_of(36) == 1 && heard_of(40) == 1 && heard_of(41) == 1 && !heard_of(42));
}

static void the_last_hit_is_heard_once(void)
{
    fresh();
    l.any_beat = 1;
    l.top = now;
    EXPECT("records", loops_record(&l, 0, now, 0));
    loops_note(&l, DRUM_PART, 36, 100, now);
    run(100);
    loops_note(&l, DRUM_PART, 36, 0, now);
    run(3725);
    loops_note(&l, DRUM_PART, 40, 100, now);
    run(15);
    loops_note(&l, DRUM_PART, 40, 0, now);
    uint32_t top = l.loop[0].origin + 3840u;
    loops_finish(&l, now, 0);
    heards = 0;
    run(3700);
    uint32_t first = 0, late = 0;
    for (uint32_t i = 0; i < heards; i++) if (heard[i].velocity) { first += heard[i].note == 36; late += heard[i].note == 40; }
    EXPECT("a hit the hand made at the end is not heard again at the top", first == 1 && !late);
    run(300);
    for (uint32_t i = 0; i < heards; i++) if (heard[i].velocity && heard[i].note == 40) { late++; EXPECT("next round it is on the beat", heard[i].tick == top + 3840u); }
    EXPECT("and it is there every round after", late == 1);
}

static void an_early_hit_over_a_loop_is_heard_once(void)
{
    fresh();
    l.any_beat = 1;
    l.top = now;
    EXPECT("records", loops_record(&l, 0, now, 0));
    loops_note(&l, DRUM_PART, 40, 100, now);
    run(100);
    loops_note(&l, DRUM_PART, 40, 0, now);
    run(750);
    loops_note(&l, DRUM_PART, 41, 100, now);
    run(20);
    loops_note(&l, DRUM_PART, 41, 0, now);
    run(2970);
    loops_finish(&l, now, 0);
    run(3840);
    uint32_t begin = l.loop[0].origin + 3840u * 2u;
    EXPECT("overdubs", loops_overdub(&l, 0));
    heards = 0;
    run(begin + 860u - now);
    loops_note(&l, DRUM_PART, 36, 100, now);
    run(20);
    loops_note(&l, DRUM_PART, 36, 0, now);
    run(300);
    uint32_t mine = 0, older = 0;
    for (uint32_t i = 0; i < heards; i++) if (heard[i].velocity) { mine += heard[i].note == 36; older += heard[i].note == 41; }
    EXPECT("an early hit over a loop is not heard again on the beat", !mine);
    EXPECT("an older early hit beside it is", older == 1);
    heards = 0;
    run(3840);
    loops_overdub_end(&l, now);
    run(3840);
    for (uint32_t i = 0; i < heards; i++) if (heard[i].velocity) mine += heard[i].note == 36;
    EXPECT("and in every round after", mine == 2);
}

static void a_change_that_lands_keeps_the_downbeat(void)
{
    fresh();
    l.top = now;
    take(0, TICKS_A_BEAT, 1);
    loops_finish(&l, now, 0);
    l.loop[0].quantise = 0;
    uint32_t period = loop_period(&l.loop[0]), next = l.loop[0].origin + ((now - l.loop[0].origin) / period + 2u) * period;
    run(next - 1u - now);
    loop_change(&l, 0, l.loop[0]);
    heards = 0;
    loops_run(&l, now, now + 3u);
    now += 3u;
    loops_run(&l, now, now + 3u);
    now += 3u;
    uint32_t started = 0;
    for (uint32_t i = 0; i < heards; i++) started += heard[i].velocity != 0;
    EXPECT("a change that lands inside a block keeps the first note", started == 1);}

static int chain_is_whole(uint32_t pad, uint32_t notes)
{
    const chain_t *c = &l.chain[l.loop[pad].chain];
    uint32_t seen = 0, was = 0;
    for (uint32_t i = c->head; i != NO_NOTE && seen <= NOTE_COUNT; i = l.note[i].next, seen++) { if (l.note[i].at < was) return 0; was = l.note[i].at; }
    return seen == notes && c->count == notes;
}

static void hear_nothing(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part; (void)note; (void)velocity; (void)pad; }

static void a_place_found_before_is_the_place(void)
{
    static loops_t found, sought;
    uint32_t same = 0, near = 0, tries = 0;
    for (uint32_t round = 0; round < 40u; round++) {
        fresh();
        take(0, SHORTEST << any(4), 4u + any(40));
        loops_finish(&l, now, 0);
        run(30);
        loop_t *p = &l.loop[0];
        if (!loop_full(p)) continue;
        p->speed = (int8_t)((int32_t)any(5) - 2);
        p->start = (uint16_t)any(loop_period(p));
        p->swing = (uint8_t)any(100);
        l.play = hear_nothing;
        uint32_t period = loop_ticks(p, loop_period(p)), origin = p->origin;
        for (uint32_t n = 0; n < 50u; n++) {
            uint32_t early = now + any(4u * period), late = early + any(any(4) ? 40u : 3u * period);
            p->origin = early - (early - origin) % period;
            cursor_t before = cursor_before(&l, p, early);
            p->origin = late - (late - origin) % period;
            found = sought = l;
            found.cursor[0] = before;
            sought.cursor[0].ready = CURSOR_NOWHERE;
            uint32_t from = loop_read_at(p, late);
            near += cursor_at(&l, p, before) < (int64_t)from - LATEST;
            loop_run(&found, 0, late, from, from + 1u, p->speed);
            loop_run(&sought, 0, late, from, from + 1u, p->speed);
            tries++;
            same += found.cursor[0].lap == sought.cursor[0].lap && found.cursor[0].note == sought.cursor[0].note && found.cursor[0].ready == CURSOR_STANDS && found.rest[0].due == sought.rest[0].due;
        }
    }
    EXPECT("a place found some blocks before leads to the same note", tries >= 1000u && same == tries);
    EXPECT("mostly it lies before the note", near > tries / 3u && near < tries);
}

static void a_long_take_costs_no_more_a_hit(void)
{
    enum { DRUMS = 9, HITS = 100, APART = 60, HOLDS = 30 };
    fresh();
    loops_record(&l, 0, now, 0);
    unsigned long most = 0;
    for (uint32_t hit = 0; hit < HITS; hit++) for (uint32_t d = 0; d < DRUMS; d++) {
        uint32_t at = now + hit * APART;
        unsigned long was = chain_steps;
        EXPECT("a hit is taken", loops_note(&l, DRUM_PART, d, 100, at));
        loops_gated(&l, d);
        (void)loops_note(&l, DRUM_PART, d, 0, at + HOLDS);
        if (chain_steps - was > most) most = chain_steps - was;
    }
    EXPECT("a hit finds its place without the notes before it", most <= DRUMS);
    EXPECT("all in order", chain_is_whole(0, HITS * DRUMS));
    uint32_t right = 0;
    for (uint32_t i = l.chain[l.loop[0].chain].head; i != NO_NOTE; i = l.note[i].next) right += l.note[i].length == HOLDS && l.note[i].by_hand & BY_GATE;
    EXPECT("each as long as it was held, and gated", right == HITS * DRUMS);
    (void)loops_note(&l, DRUM_PART, 3, 100, now + 10);
    EXPECT("an earlier one is put in its place", chain_is_whole(0, HITS * DRUMS + 1u));
    fresh();
    loops_record(&l, 1, now, 0);
    for (uint32_t n = 0; n < OPENS + 20u; n++) (void)loops_note(&l, 1, n, 100, now + n);
    loops_unstrike(&l, 1, 7, 0);
    loops_unstrike(&l, 1, OPENS + 8u, 0);
    for (uint32_t n = 0; n < OPENS + 20u; n++) (void)loops_note(&l, 1, n, 0, now + 200u);
    right = 0;
    for (uint32_t i = l.chain[l.loop[1].chain].head; i != NO_NOTE; i = l.note[i].next) right += l.note[i].length == 200u - l.note[i].at;
    EXPECT("more keys at once than are remembered all end", right == OPENS + 18u && chain_is_whole(1, OPENS + 18u));
    fresh();
    loops_record(&l, 2, now, 0);
    for (uint32_t n = 0; n < 3u; n++) { (void)loops_note(&l, 1, n, 100, now + 10u * n); (void)loops_note(&l, 1, n, 0, now + 10u * n + 5u); }
    (void)loops_note(&l, 1, 9, 100, now + 40u);
    loops_unstrike(&l, 1, 9, 0);
    uint32_t closed = l.closed;
    (void)loops_note(&l, 1, 9, 0, now + 45u);
    EXPECT("one taken back is not ended", l.closed == closed);
    (void)loops_note(&l, 1, 10, 100, now + 50u);
    EXPECT("the next one stands behind those that stayed", chain_is_whole(2, 4));
}

int main(void)
{
    a_long_take_costs_no_more_a_hit();
    a_place_found_before_is_the_place();
    a_change_that_lands_keeps_the_downbeat();
    an_early_hit_over_a_loop_is_heard_once();
    a_tap_shorter_than_a_block_is_heard_once();
    a_hit_before_the_next_note_of_a_loop_counts();
    the_last_hit_is_heard_once();
    months();
    a_paced_loop_begins_at_play();
    a_paced_loop_unmuted_is_read_where_it_is();
    clear_while_overdubbing();
    the_first_take_makes_the_tempo();
    later_takes_take_the_nearest_length();
    undo_brings_everything_back();
    overdub_keeps_the_old();
    changes_land_when_it_comes_round();
    from_the_top();
    every_note_at_its_time_for_hours();
    for (uint32_t most = 3; most <= 30; most += 27) for (int rests = 1; rests >= 0; rests--) a_random_player(most, rests);
    printf("loops: %u of %u checks failed; %u bytes\n", bad, checks, (unsigned)sizeof l);
    return bad != 0;
}
