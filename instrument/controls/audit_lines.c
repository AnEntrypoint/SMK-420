#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lines.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok) && ++bad < 30) printf("FAIL line %d: %s\n", __LINE__, what); } while (0)

static lines_t l;

static int whole(void)
{
    uint32_t held = 0, spare = 0;
    for (uint32_t k = 0; k < LINE_COUNT; k++) {
        const line_t *e = &l.line[k];
        if (!e->nodes) continue;
        held += e->nodes;
        if (held > LINE_NODES) return 0;
        uint32_t n = e->head;
        for (uint32_t i = 1; i < e->nodes; i++) { if (n >= LINE_NODES) return 0; n = l.node[n].next; }
        if (n != e->tail || n >= LINE_NODES || l.node[n].next != NO_NODE) return 0;
    }
    for (uint32_t n = l.free; n != NO_NODE && spare <= LINE_NODES; n = l.node[n].next) spare++;
    return l.used == held && spare + held == LINE_NODES;
}

static line_t *start(uint32_t span, uint32_t ticks, int32_t value)
{
    lines_start(&l);
    line_t *e = lines_begin(&l, 7, 3, value, 5000, 1);
    if (!e || !line_moves(&l, e, span, ticks, value)) { printf("FAIL no room\n"); exit(1); }
    return e;
}
static int put(line_t *e, uint32_t ticks, int32_t value)
{
    e->live = (int16_t)value;
    return line_goes_on(&l, e, ticks);
}
static int32_t played(line_t *e, uint32_t ticks)
{
    uint8_t was = e->touched;
    e->touched = HAND_OFF;
    int32_t v = line_value(&l, e, ticks);
    e->touched = was;
    return v;
}

static void the_store(void)
{
    memset(&l, 0xAA, sizeof l);
    lines_start(&l);
    EXPECT("all nodes free at the start", whole() && !l.used);
    for (uint32_t k = 0; k < LINE_COUNT; k++) EXPECT("all lines free", l.line[k].state == LINE_FREE);
    line_t *e = lines_begin(&l, 7, 3, 111, 222, 5);
    EXPECT("a new line", e && e->state == LINE_ON && e->key == 7 && e->pad == 3 && e->born == 5 && e->live == 111 && e->before == 222 && e->touched == HAND_WRITES && !e->nodes && e->head == NO_NODE && e->tail == NO_NODE && !line_runs(e));
    EXPECT("found by its key", lines_find(&l, 7) == e && !lines_find(&l, 8));
    EXPECT("without a move it is the live value", played(e, 0) == 111);
    line_t *o = lines_begin(&l, 7, 3, 333, 444, 6);
    EXPECT("a new touch puts the old one to sleep and keeps the value from before both", o && o != e && e->state == LINE_ASLEEP && e->gone == 6 && e->touched == HAND_OFF && o->before == 222 && lines_find(&l, 7) == o);
    o->taking = 1;
    line_sleeps(o, 9);
    EXPECT("asleep, not found, no take", !lines_find(&l, 7) && !o->taking && o->gone == 9);
    line_wakes(o, 12);
    EXPECT("woken: when it slept and when it woke", o->state == LINE_ON && o->slept == 9 && o->woke == 12);
    line_drop(&l, o);
    line_drop(&l, o);
    EXPECT("dropped", o->state == LINE_FREE && whole());
    o->kept = 1; EXPECT("kept", line_kept(o));
    o->kept = 0; EXPECT("not kept", !line_kept(o));
    o->kept = KEPT_ASIDE | 1u; EXPECT("set aside is not kept", !line_kept(o));
    o->kept = KEPT_ASLEEP | 1u; EXPECT("kept asleep is kept", line_kept(o));
}

static line_t *slots[LINE_COUNT];
static void fill(void)
{
    lines_start(&l);
    for (uint32_t k = 0; k < LINE_COUNT; k++) slots[k] = lines_begin(&l, k, 0, 0, 0, 1);
}

static void who_gives_up(void)
{
    fill();
    EXPECT("every place taken", slots[LINE_COUNT - 1] != 0);
    EXPECT("running moves are never given up", !lines_begin(&l, 500, 0, 0, 0, 2));
    line_sleeps(slots[1], 20);
    line_sleeps(slots[2], 10);
    line_sleeps(slots[3], 5); slots[3]->kept = 1;
    line_sleeps(slots[4], 30); slots[4]->kept = KEPT_ASIDE | 1u;
    EXPECT("the longest asleep first", lines_begin(&l, 500, 0, 0, 0, 40) == slots[2]);
    EXPECT("then the next", lines_begin(&l, 501, 0, 0, 0, 40) == slots[1]);
    EXPECT("one set aside before a kept one", lines_begin(&l, 502, 0, 0, 0, 40) == slots[4]);
    EXPECT("the kept one last", lines_begin(&l, 503, 0, 0, 0, 40) == slots[3]);
    EXPECT("then none", !lines_begin(&l, 504, 0, 0, 0, 40));
    fill();
    line_sleeps(slots[0], 1);
    line_sleeps(slots[1], 65535);
    EXPECT("older across the turn of the step count", lines_begin(&l, 500, 0, 0, 0, 2) == slots[1]);

    lines_start(&l);
    line_t *a = lines_begin(&l, 1, 0, 0, 0, 1), *b = lines_begin(&l, 2, 0, 0, 0, 1);
    uint32_t added = 0;
    while (added <= LINE_NODES && line_adds(&l, a, 0, 0)) added++;
    EXPECT("every node can be used", added == LINE_NODES && whole());
    EXPECT("no room for another", !line_moves(&l, b, 960, 0, 0) && !b->nodes);
    line_sleeps(a, 2);
    EXPECT("a sleeping move gives its room", line_moves(&l, b, 960, 0, 0) && a->state == LINE_FREE && l.used == 1 && whole());

    b = start(3840, 100, 1000);
    a = lines_begin(&l, 8, 0, 0, 0, 1);
    while (line_adds(&l, a, 0, 0)) {}
    EXPECT("full while turning: the move goes flat", !put(b, 200, 3000) && !b->nodes && l.used == LINE_NODES - 1u && whole());
    EXPECT("and then only follows the hand", put(b, 300, 4000) && !b->nodes && played(b, 300) == 4000);
}

static void the_curve_of_a_move(void)
{
    static const struct { uint32_t rest; int32_t by; int holds; } TURN[] = {
        {48, 300, 0}, {49, 300, 1}, {49, 256, 0}, {49, 257, 1}, {240, 100, 0}, {241, 100, 1}, {2, 1024, 0}, {2, 1025, 1}, {48, -300, 0}, {49, -300, 1}, {49, -256, 0}, {2, -1025, 1},
    };
    for (uint32_t n = 0; n < sizeof TURN / sizeof TURN[0]; n++) {
        line_t *e = start(3840, 100, 2000);
        uint32_t rest = TURN[n].rest, mid = 100 + rest / 2u;
        int32_t by = TURN[n].by;
        EXPECT("turned", put(e, 100 + rest, 2000 + by) && whole());
        int32_t ramp = 2000 + by * (int32_t)(rest / 2u) / (int32_t)rest;
        EXPECT("a jump or a turn after a rest holds, a turning hand ramps", played(e, mid) == (TURN[n].holds ? 2000 : ramp));
        EXPECT("the new value from its place on", played(e, 100 + rest) == 2000 + by && played(e, 100) == 2000);
    }
    line_t *e = start(3840, 100, 1000);
    EXPECT("no change, no bend", put(e, 200, 1000) && e->nodes == 1);
    EXPECT("no time, no bend", put(e, 200, 1000) && put(e, 200, 1000) && e->nodes == 1);
    e = start(3840, 100, 1000);
    EXPECT("same tick", put(e, 100, 2000) && e->nodes == 1 && played(e, 100) == 1000);
    EXPECT("while the hand writes, the hand is heard", line_value(&l, e, 100) == 2000);
    e = start(3840, 100, 1000);
    EXPECT("one tick on, a big jump needs no holding point", put(e, 101, 3000) && e->nodes == 2 && played(e, 100) == 1000 && played(e, 101) == 3000);

    e = start(3840, 3740, 1000);
    EXPECT("a jump on the loop's first tick", put(e, 3840, 3000) && whole());
    EXPECT("holds to the last tick", played(e, 3790) == 1000 && played(e, 3839) == 1000 && played(e, 3840) == 3000);

    e = start(3840, 100, 1000);
    e->steps = 1;
    EXPECT("places", put(e, 130, 1001) && put(e, 160, 1002) && e->nodes == 3);
    EXPECT("nothing between places", played(e, 129) == 1000 && played(e, 159) == 1001 && played(e, 160) == 1002);
}

static void one_bend(int32_t second, int32_t third, uint32_t nodes)
{
    line_t *e = start(3840, 0, 1000);
    int way = second < 1000 ? -1 : 1;
    (void)put(e, 10, 1000 + way * 100);
    (void)put(e, 20, second);
    if (third) (void)put(e, 30, third);
    EXPECT("a bend is kept only where the line would miss by more than 24", e->nodes == nodes);
}

static void the_tolerance(void)
{
    one_bend(1248, 0, 2); one_bend(1249, 0, 3); one_bend(1152, 0, 2); one_bend(1151, 0, 3);
    one_bend(752, 0, 2); one_bend(751, 0, 3); one_bend(848, 0, 2); one_bend(849, 0, 3);
    one_bend(1248, 1336, 2); one_bend(1248, 1335, 3); one_bend(1248, 1372, 2); one_bend(1248, 1373, 3);
    one_bend(1152, 1264, 2); one_bend(1152, 1265, 3); one_bend(1152, 1228, 2); one_bend(1152, 1227, 3);
}

static int32_t shape(uint32_t kind, uint32_t t)
{
    int32_t u = (int32_t)t - 100, m = u % 200;
    if (kind == 0) return 1000 + 2 * u;
    if (kind == 1) return 4000 + 10 * (m < 100 ? m : 200 - m);
    if (kind == 2) return 2000 + u * u / 16 + u;
    return 2000 + 4 * u + (t & 1u ? 10 : -10);
}

static void a_hand_is_followed(void)
{
    static const uint16_t MOST[4] = {3, 40, 80, 120};
    for (uint32_t kind = 0; kind < 4; kind++) {
        line_t *e = start(3840, 100, shape(kind, 100));
        for (uint32_t t = 101; t <= 500; t++) (void)put(e, t, shape(kind, t));
        int32_t away = 0;
        for (uint32_t t = 100; t <= 500; t++) { int32_t by = abs(played(e, t) - shape(kind, t)); if (by > away) away = by; }
        EXPECT("the repeat is what was played", away <= 28);
        EXPECT("kept in few bends", e->nodes <= MOST[kind] && whole());
    }
}

static void longer_than_the_loop(void)
{
    for (uint32_t every = 1; every <= 5; every += 4) {
        line_t *e = start(960, 0, 100);
        for (uint32_t t = every; t <= 900; t += every) (void)put(e, t, 100 + 4 * (int32_t)t);
        EXPECT("not yet round", !e->full);
        for (uint32_t t = 900 + every; t <= 2500; t += every) (void)put(e, t, 100 + 4 * (int32_t)t);
        EXPECT("round", e->full);
        int32_t away = 0;
        for (uint32_t p = 5; p <= 950; p++) {
            if (p > 570 && p < 590) continue;
            int32_t want = 100 + 4 * (int32_t)((p <= 570 ? 1920 : 960) + p), by = abs(played(e, p) - want);
            if (by > away) away = by;
        }
        EXPECT("the newest round replaces the oldest", away <= 32);
        EXPECT("old bends are given back", e->nodes <= 12 && whole());
    }
    line_t *e = start(960, 0, 100);
    for (uint32_t t = 1; t <= 1200; t++) (void)put(e, t, 100 + 4 * (int32_t)(t < 100 ? t : 100));
    int32_t away = 0;
    for (uint32_t p = 0; p < 960; p++) { int32_t by = abs(played(e, p) - 500); if (by > away) away = by; }
    EXPECT("a hand resting for a loop leaves one value", away == 0 && e->nodes <= 2 && whole());
    e = start(960, 0, 4000);
    for (uint32_t t = 1; t <= 2500; t++) (void)put(e, t, 4000 + 10 * (int32_t)(t % 100u < 50u ? t % 100u : 100u - t % 100u));
    away = 0;
    for (uint32_t t = 1580; t <= 2480; t++) { int32_t by = abs(played(e, t) - (4000 + 10 * (int32_t)(t % 100u < 50u ? t % 100u : 100u - t % 100u))); if (by > away) away = by; }
    EXPECT("a waving hand, the last loop of it", away <= 28 && whole());
}

static line_t *ramp(uint32_t span, uint32_t from, uint32_t ticks)
{
    line_t *e = start(span, from, 100);
    for (uint32_t t = 1; t <= ticks; t++) (void)put(e, from + t, 100 + (int32_t)t);
    return e;
}

static void a_place_that_jumps(void)
{
    static const struct { uint32_t span, written, on, at; int32_t want; } LEAP[] = {
        {3840, 3000, 1920, 500, 3100}, {3840, 3000, 1921, 500, 600}, {7680, 8000, 2400, 1500, 8100}, {7680, 8000, 2401, 1500, 1600},
    };
    for (uint32_t n = 0; n < 4; n++) {
        line_t *e = ramp(LEAP[n].span, 0, LEAP[n].written);
        EXPECT("goes on", put(e, LEAP[n].written + LEAP[n].on, 12000) && whole());
        EXPECT("a place moved by hand is written over, a place that leapt keeps what was there", abs(played(e, LEAP[n].at) - LEAP[n].want) <= 2);
        EXPECT("the hand's value at its place", played(e, LEAP[n].written + LEAP[n].on) == 12000);
        if (n == 1) EXPECT("a leap is not a turn of the loop", !e->full);
    }
}

static void cut_and_stretched(void)
{
    line_t *e = ramp(7680, 0, 7000);
    e->taking = 1;
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("cut to the length", e->span == 3840 && e->at == 7000 % 3840 && e->leaps && !e->taking && e->nodes == 2 && e->from == 0 && whole());
    int32_t away = 0;
    for (uint32_t t = 0; t < 3840; t++) { int32_t by = abs(played(e, t) - (100 + (int32_t)t)); if (by > away) away = by; }
    EXPECT("the part that plays stays, to its last tick", away <= 1);

    e = start(7680, 0, 1000);
    e->steps = 1;
    for (uint32_t k = 1; k <= 50; k++) (void)put(e, 100 * k, 1000 + 100 * (int32_t)k);
    for (uint32_t n = e->head, i = 0; i < e->nodes; i++, n = l.node[n].next) {
        e->reads = (uint16_t)n;
        EXPECT("the reading hint never changes the answer", played(e, 0) == 1000 && played(e, 2550) == 3500 && played(e, 5000) == 6000);
    }
    e->reads = NO_NODE;
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("places past the length are given back", e->nodes == 39 && l.used == 39 && whole());
    EXPECT("places are not drawn to the end", played(e, 3799) == 4700 && played(e, 3839) == 4800);

    e = ramp(7680, 0, 3000);
    (void)put(e, 3839, 9000);
    (void)put(e, 3900, 100);
    EXPECT("six bends", e->nodes == 6);
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("a bend on the last tick stays as it is", e->nodes == 4 && played(e, 3839) == 9000 && whole());

    e = ramp(7680, 0, 1000);
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("shorter than the length, nothing lost", e->span == 3840 && !e->leaps && e->at == 1000 && e->nodes == 2 && played(e, 500) == 600 && whole());
    e = ramp(7680, 0, 1000);
    line_fits(&l, e, 3840, 0, 1);
    EXPECT("nothing to stretch from", played(e, 500) == 600 && e->at == 1000);
    e = ramp(LONGEST, 0, 1000);
    line_fits(&l, e, 3840, 1920, 1);
    EXPECT("stretched with the take", e->at == 2000 && !e->leaps && played(e, 1000) == 600 && played(e, 2000) == 1100 && whole());
    e = ramp(7680, 500, 100);
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("it begins where it was begun", e->from == 500 && played(e, 500) == 100 && played(e, 550) == 150);

    e = ramp(7680, 5000, 100);
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("all past the length: flat", !e->nodes && !l.used && whole());
    e = start(7680, 3840, 100);
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("begun exactly at the length: flat", !e->nodes && !l.used && whole());
    lines_start(&l);
    e = lines_begin(&l, 7, 3, 100, 0, 1);
    e->taking = 1; e->span = 7680;
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("no move, only the take ends", !e->taking && !e->nodes && e->span == 7680);
}

static void the_span(void)
{
    line_t *e = start(0, 77, 5);
    EXPECT("never an empty span", e->span == 1 && e->at == 0 && e->from == 0);
    e = start(100000, 70000, 5);
    EXPECT("no longer than the longest", e->span == LONGEST && e->at == 70000 - LONGEST && e->from == e->at);
}

static line_t *at(uint32_t key, uint32_t pad, uint32_t born)
{
    line_t *e = lines_begin(&l, key, pad, 0, 0, born);
    if (!e) exit(1);
    return e;
}

static void one_step_back(void)
{
    lines_start(&l);
    line_t *new = at(5, 3, 9), *kept = at(37, 3, 9), *under = at(6, 3, 2);
    (void)line_moves(&l, new, 960, 0, 0);
    (void)line_moves(&l, kept, 960, 0, 0);
    kept->kept = 1;
    line_sleeps(under, 9);
    line_t *other = at(6, 4, 9), *woken = at(70, 3, 2), *gone = at(100, 5, 2), *apart = at(101, 2, 2), *high = at(38, 3, 2), *born = at(102, 3, 9), *early = at(103, 3, 2), *again = at(104, 3, 2);
    woken->woke = 9; woken->slept = 4;
    again->woke = 9; again->slept = 9;
    line_sleeps(gone, 9);
    gone->kept = KEPT_ASIDE | 1u;
    line_sleeps(apart, 9);
    line_sleeps(high, 9);
    line_sleeps(born, 9);
    line_sleeps(early, 8);
    line_t *first = at(200, 3, 2);
    line_sleeps(first, 9);
    line_t *second = at(200, 3, 2);
    line_sleeps(second, 9);
    uint32_t running = lines_step_back(&l, 9, 1u << 3 | 1u << 5);
    EXPECT("the pads with running moves", running == (1u << 3 | 1u << 4 | 1u << 5));
    EXPECT("a move begun by this step goes", new->state == LINE_FREE && whole());
    EXPECT("a stored one only sleeps", kept->state == LINE_ASLEEP && kept->gone == 9 && kept->nodes == 1);
    EXPECT("another pad's stays", other->state == LINE_ON);
    EXPECT("one woken by this step sleeps as before", woken->state == LINE_ASLEEP && woken->gone == 4 && woken->woke == 4);
    EXPECT("one not woken by it stays", again->state == LINE_ON);
    EXPECT("what the step put to sleep wakes", gone->state == LINE_ON && high->state == LINE_ON);
    EXPECT("and is no longer set aside", !gone->kept);
    EXPECT("not on a pad left alone", apart->state == LINE_ASLEEP);
    EXPECT("not what was born in it", born->state == LINE_ASLEEP);
    EXPECT("not what another step put to sleep", early->state == LINE_ASLEEP);
    EXPECT("not under a running move of the same knob", under->state == LINE_FREE);
    EXPECT("one move a knob", first->state == LINE_ON && second->state == LINE_FREE);
}

static line_t *bent(uint32_t span, uint32_t from, const uint16_t *since, const int16_t *value, uint32_t count)
{
    line_t *e = start(span, from, value[0]);
    for (uint32_t i = 1; i < count; i++) if (!line_adds(&l, e, (from + since[i]) % span, value[i])) exit(1);
    return e;
}

static void a_leap_cuts_the_move_open(void)
{
    static const uint16_t SINCE[4][4] = {{0, 100, 200, 300}, {0, 100, 200, 300}, {0, 100, 200, 598}, {0, 100, 200, 599}};
    static const int16_t VALUE[4] = {100, 1100, 600, 2100};
    static const struct { uint32_t shape, from, rel; } LEAP[] = {
        {0, 500, 100}, {0, 500, 150}, {0, 500, 199}, {0, 500, 200}, {0, 500, 201}, {0, 0, 150}, {2, 500, 150}, {3, 500, 150}, {2, 0, 250},
    };
    static int32_t before[600];
    for (uint32_t n = 0; n < sizeof LEAP / sizeof LEAP[0]; n++) {
        uint32_t from = LEAP[n].from, now = (from + LEAP[n].rel) % 600u;
        line_t *e = bent(600, from, SINCE[LEAP[n].shape], VALUE, 4);
        for (uint32_t p = 0; p < 600; p++) before[p] = played(e, p);
        e->base = e->head;
        e->leaps = 1;
        int ok = line_leaps(&l, e, now);
        EXPECT("a leap keeps a whole list", ok && whole() && !e->leaps && e->base == NO_NODE && e->at == now);
        EXPECT("it opens just past the place", e->from == (now + 1u) % 600u && l.node[e->head].at == e->from);
        uint32_t changed = 0;
        for (uint32_t p = 0; ok && whole() && p < 600; p++) if (p != now && abs(played(e, p) - before[p]) > 1) changed++;
        EXPECT("and plays everywhere else what it played", !changed);
        uint32_t past = 0;
        for (uint32_t i = 0, k = e->head; ok && whole() && i < e->nodes; i++, k = l.node[k].next) past += l.node[k].at >= e->span;
        EXPECT("every bend stays inside the loop", !past);
    }
    line_t *e = bent(600, 500, SINCE[0], VALUE, 4);
    line_t *o = lines_begin(&l, 8, 0, 0, 0, 1);
    while (line_adds(&l, o, 0, 0)) {}
    EXPECT("no room to cut: refused, nothing taken", !line_leaps(&l, e, (500 + 150) % 600) && whole() && e->nodes == 4);
}

static void the_parts_of_a_move(void)
{
    line_t *e = ramp(960, 0, 100);
    e->taking = 1;
    line_flat(&l, e);
    EXPECT("flat: no take goes on", !e->taking && !e->nodes && whole());
    static const uint16_t SINCE[3] = {0, 100, 200};
    static const int16_t VALUE[3] = {100, 1100, 600};
    e = bent(960, 0, SINCE, VALUE, 3);
    uint32_t second = l.node[e->head].next;
    EXPECT("between two bends, never past the far one", line_between(&l, e, e->head, second, 50) == 600 && line_between(&l, e, e->head, second, 150) == 1100);
    e->from = 40;
    e->base = e->head;
    line_starts(&l, e);
    EXPECT("the first bend moves to where the move begins", l.node[e->head].at == 40 && l.node[e->head].value == 500 && e->base == NO_NODE);
    e = start(960, 15, 100);
    line_t *o = lines_begin(&l, 8, 0, 0, 0, 1);
    while (line_adds(&l, o, 0, 0)) {}
    e->at = 10;
    e->from = 20;
    EXPECT("overtaking its only bend with no room is refused", !line_overtakes(&l, e, 60, 50) && e->nodes == 1 && whole());

    static const uint16_t NEAR[3] = {0, 3838, 4000};
    static const int16_t HIGH[3] = {100, 200, 1000};
    e = bent(7680, 0, NEAR, HIGH, 3);
    int32_t last = played(e, 3839);
    e->base = e->reads = e->head;
    line_fits(&l, e, 3840, 0, 0);
    EXPECT("a bend two ticks before the end still ramps to it", last > 200 && played(e, 3839) == last && whole());
    EXPECT("cutting forgets the old hints", e->base == NO_NODE && e->reads == NO_NODE);
}

int main(void)
{
    the_store();
    who_gives_up();
    the_curve_of_a_move();
    the_tolerance();
    a_hand_is_followed();
    longer_than_the_loop();
    a_place_that_jumps();
    cut_and_stretched();
    the_span();
    one_step_back();
    a_leap_cuts_the_move_open();
    the_parts_of_a_move();
    printf("audit lines: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
