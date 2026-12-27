/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "controls.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static const uint8_t ring[4] = {0, 1, 3, 2};

static int32_t turned(double edges_per_second, int32_t edges, double scan_us, uint32_t missed_percent, uint32_t chatter, int32_t *counted)
{
    encoder_t e = {0};
    double at = 0, end = edges * 1e6 / edges_per_second;
    int32_t sum = 0;
    *counted = 0;
    encoder_edges(&e, 0, 0);
    for (double now = 200000; now < 200000 + end + 400000; now += scan_us) {
        if ((uint32_t)rand() % 100u < missed_percent) continue;
        at = (now - 200000) * edges_per_second / 1e6;
        int32_t whole = at < 0 ? 0 : at > edges ? edges : (int32_t)at;
        if (chatter && whole && whole < edges && (at - whole) < 0.25 && rand() & 1) whole--;
        encoder_t before = e;
        *counted += encoder_edges(&before, ring[whole & 3], (uint32_t)now);
        sum += encoder_turn(&e, ring[whole & 3], (uint32_t)now);
    }
    return sum;
}

static void knobs_lose_nothing_and_feel_like_a_pot(void)
{
    int32_t counted;
    for (double speed = 2; speed <= 600; speed *= 1.3) {
        turned(speed, 960, 1600, 0, 0, &counted);
        EXPECT("every edge counts up to 6 turns a second", counted == 960);
    }
    for (double speed = 650; speed <= 1100; speed += 50) {
        turned(speed, 960, 1600, 0, 0, &counted);
        EXPECT("above that skipped scans are made up", counted >= 950 && counted <= 960);
    }
    for (double speed = 5; speed <= 300; speed *= 1.5) {
        turned(speed, 960, 1600, 0, 1, &counted);
        EXPECT("chatter adds nothing", counted == 960);
        turned(speed, 960, 1600, 20, 0, &counted);
        EXPECT("missed scans lose nothing", counted >= 956 && counted <= 960);
    }
    EXPECT("a slow click is one part in 128", turned(12, 4, 1600, 0, 0, &counted) == 128);
    int32_t slow = turned(20, 96, 1600, 0, 0, &counted), quick = turned(290, 96, 1600, 0, 0, &counted);
    EXPECT("a slow turn moves a fifth", slow > VALUE_TOP / 7 && slow < VALUE_TOP / 4);
    EXPECT("a quick turn moves all the way", quick >= VALUE_TOP);
    int32_t before = 0;
    for (double speed = 10; speed < 500; speed *= 1.1) {
        int32_t way = turned(speed, 96, 1600, 0, 0, &counted);
        EXPECT("faster never moves less", way >= before - 300);
        before = way;
    }
    printf("a turn: %d slow, %d quick, of %d\n", slow, quick, VALUE_TOP);
}

static int32_t noise(int32_t size) { return rand() % (2 * size + 1) - size; }

static void faders_are_quiet_and_reach_the_ends(void)
{
    fader_t f = {0};
    int32_t first = fader_place(&f, 500), changes = 0, last = first;
    for (uint32_t i = 0; i < 20000; i++) {
        int32_t place = fader_place(&f, (uint32_t)(500 + noise(1)));
        changes += place != last;
        last = place;
    }
    EXPECT("a resting fader is still", changes <= 1);
    int32_t late = 0;
    for (int32_t raw = 500; raw <= 1023; raw++) {
        int32_t place = fader_place(&f, (uint32_t)raw), true_place = (raw - PLACE_EDGE) * VALUE_TOP / (1023 - 2 * PLACE_EDGE);
        if (true_place > VALUE_TOP) true_place = VALUE_TOP;
        EXPECT("moves one way only", place >= last);
        if (true_place - place > late) late = true_place - place;
        last = place;
    }
    EXPECT("never more than 3 readings behind", late <= 3 * VALUE_TOP / 1003 + 1);
    EXPECT("reaches the top", last == VALUE_TOP);
    for (int32_t raw = 1023; raw >= 0; raw--) last = fader_place(&f, (uint32_t)raw);
    EXPECT("reaches the bottom", last == 0);
}

static void a_fader_glides_into_line(void)
{
    for (uint32_t round = 0; round < 4000; round++) {
        int32_t from = rand() % (VALUE_TOP + 1), value = (rand() % (VALUE_TOP + 1)) << VALUE_BITS, apart = abs((value >> VALUE_BITS) - from);
        int up = rand() & 1;
        for (int32_t place = from; place != (up ? VALUE_TOP : 0);) {
            int32_t step = 1 + rand() % 300, next = up ? place + step : place - step, before = value;
            if (next > VALUE_TOP) next = VALUE_TOP;
            if (next < 0) next = 0;
            value = fader_glide(value, place, next);
            int32_t now_apart = abs((value >> VALUE_BITS) - next);
            EXPECT("goes with the hand", up ? value >= before : value <= before);
            EXPECT("closes the difference", now_apart <= apart + 1);
            apart = now_apart;
            place = next;
        }
        EXPECT("ends in the end", value >> VALUE_BITS == (up ? VALUE_TOP : 0));
    }
}

static void a_wheel_has_a_true_centre(void)
{
    wheel_t w;
    uint32_t now = 0;
    wheel_start(&w, 545, 450, 640);
    EXPECT("bent while switching on is bent", wheel_bend(&w, 600, now) > VALUE_MIDDLE + 1000);
    for (; now < 2000; now++) wheel_bend(&w, 600, now);
    for (; now < 6000; now++) wheel_bend(&w, (uint32_t)(549 + noise(1)), now);
    for (uint32_t i = 0; i < 1000; i++, now++) EXPECT("rests in the exact middle", wheel_bend(&w, (uint32_t)(549 + noise(2)), now) == VALUE_MIDDLE);
    int32_t last = VALUE_MIDDLE;
    for (int32_t raw = 549; raw <= 640; raw++, now++) {
        int32_t bend = wheel_bend(&w, (uint32_t)raw, now);
        EXPECT("rises evenly", bend >= last && bend - last < 400);
        last = bend;
    }
    EXPECT("full up", last == VALUE_TOP);
    for (int32_t raw = 640; raw >= 440; raw--, now++) last = wheel_bend(&w, (uint32_t)raw, now);
    EXPECT("full down", last == 0);
    for (uint32_t i = 0; i < 10; i++, now++) last = wheel_bend(&w, 549, now);
    EXPECT("back in the middle at once", last == VALUE_MIDDLE);
}

static void a_bend_held_in_steps_lets_go(void)
{
    static const int32_t WAY[2][4] = {{560, 580, 600, 615}, {520, 500, 480, 466}};
    for (uint32_t way = 0; way < 2; way++) {
        wheel_t w;
        uint32_t now = 0;
        int32_t bend = 0;
        wheel_start(&w, BEND_MIDDLE, BEND_LOW, BEND_HIGH);
        for (; now < 1000; now++) wheel_bend(&w, BEND_MIDDLE, now);
        for (uint32_t step = 0; step < 4; step++) for (uint32_t i = 0; i < 1500; i++, now++) {
            bend = wheel_bend(&w, (uint32_t)WAY[way][step], now);
            EXPECT("a held bend stays in range", bend >= 0 && bend <= VALUE_TOP);
        }
        for (uint32_t i = 0; i < 3000; i++, now++) bend = wheel_bend(&w, BEND_MIDDLE, now);
        EXPECT("let go, the wheel rests in the middle", bend == VALUE_MIDDLE);
    }
    for (uint32_t trial = 0; trial < 2000; trial++) {
        wheel_t w;
        uint32_t now = 0;
        int32_t raw = BEND_MIDDLE, bend = VALUE_MIDDLE, out = 0;
        wheel_start(&w, BEND_MIDDLE, BEND_LOW, BEND_HIGH);
        for (; now < 1000; now++) wheel_bend(&w, BEND_MIDDLE, now);
        for (uint32_t turn = 0; turn < 30; turn++) {
            raw += noise(20);
            raw = raw < BEND_LOW ? BEND_LOW : raw > BEND_HIGH ? BEND_HIGH : raw;
            if (!(rand() % 3)) raw = BEND_MIDDLE + noise(2);
            for (uint32_t i = 0, n = (uint32_t)rand() % 800u; i < n; i++, now++) { bend = wheel_bend(&w, (uint32_t)raw, now); out |= bend < 0 || bend > VALUE_TOP; }
        }
        for (uint32_t i = 0; i < 3000; i++, now++) bend = wheel_bend(&w, BEND_MIDDLE, now);
        EXPECT("any hand leaves the bend in range", !out);
        EXPECT("and the wheel rests in the middle after it", bend == VALUE_MIDDLE);
    }
}

static void the_wheels_reach_their_ends_on_any_unit(void)
{
    static const struct { int32_t low, middle, high, rest, top; } UNIT[] = {{445, 535, 640, 629, 474}, {455, 545, 625, 600, 480}, {430, 515, 610, 640, 460}};
    for (uint32_t u = 0; u < 3u; u++) {
        wheel_t bend, up;
        uint32_t now = 0;
        wheel_start(&bend, BEND_MIDDLE, BEND_LOW, BEND_HIGH);
        wheel_start(&up, 0, UP_TOP, UP_REST);
        for (; now < 50; now++) {
            EXPECT("the bend rests in the middle from the first reading", wheel_bend(&bend, (uint32_t)UNIT[u].middle, now) == VALUE_MIDDLE);
            EXPECT("the other wheel rests at nothing from the first reading", wheel_up(&up, (uint32_t)UNIT[u].rest) == 0);
        }
        int32_t least = VALUE_TOP, last = 0;
        for (int32_t raw = UNIT[u].middle; raw >= UNIT[u].low; raw--, now++) least = wheel_bend(&bend, (uint32_t)raw, now);
        EXPECT("the first bend down is a whole one", least < VALUE_TOP / 50);
        for (int32_t raw = UNIT[u].low; raw <= UNIT[u].high; raw++, now++) least = wheel_bend(&bend, (uint32_t)raw, now);
        EXPECT("the first bend up is a whole one", least > VALUE_TOP - VALUE_TOP / 50);
        for (int32_t raw = UNIT[u].rest; raw >= UNIT[u].top; raw--) { int32_t value = wheel_up(&up, (uint32_t)raw); EXPECT("up is more", value >= last); last = value; }
        EXPECT("the whole way up is everything", last > VALUE_TOP - VALUE_TOP / 50);
    }
}

static void smoothing_has_no_steps(void)
{
    int32_t heard = 0, largest = 0, ticks = 0;
    for (; heard != VALUE_TOP && ticks < 200; ticks++) {
        int32_t next = value_smooth(heard, VALUE_TOP);
        if (next - heard > largest) largest = next - heard;
        heard = next;
    }
    EXPECT("arrives exactly, soon", heard == VALUE_TOP && ticks < 80);
    EXPECT("in parts", largest <= VALUE_TOP / 8);
}

typedef struct { int32_t value[BUTTON_COUNT + 1][CONTROL_COUNT]; int32_t holding[BUTTON_COUNT], taps[BUTTON_COUNT], sets, biggest; } engine_t;
static uint32_t row(uint32_t hold) { return hold == NO_HOLD ? BUTTON_COUNT : hold; }
static int32_t engine_get(void *self, uint32_t hold, uint32_t control) { return ((engine_t *)self)->value[row(hold)][control]; }
static void engine_set(void *self, uint32_t hold, uint32_t control, int32_t value)
{
    engine_t *e = self;
    int32_t jump = abs(value - e->value[row(hold)][control]);
    if (jump > e->biggest) e->biggest = jump;
    e->value[row(hold)][control] = value;
    e->sets++;
}
static void engine_hold(void *self, uint32_t button, int on) { ((engine_t *)self)->holding[button] += on ? 1 : -1; }
static void engine_tap(void *self, uint32_t button) { ((engine_t *)self)->taps[button]++; }

enum { FX = 14, SEQ = 15, ARP = 6 };
static engine_t own, other;
static provider_t both[2];
static controls_t c;

static void begin(void)
{
    memset(&own, 0, sizeof own);
    memset(&other, 0, sizeof other);
    for (uint32_t h = 0; h <= BUTTON_COUNT; h++) for (uint32_t k = 0; k < CONTROL_COUNT; k++) {
        own.value[h][k] = rand() % (VALUE_TOP + 1);
        other.value[h][k] = rand() % (VALUE_TOP + 1);
    }
    both[0] = (provider_t){&own, engine_get, engine_set, engine_hold, engine_tap};
    both[1] = (provider_t){&other, engine_get, engine_set, engine_hold, engine_tap};
    controls_start(&c, &both[0], &both[1], 1u << SEQ);
}

static void a_held_button_owns_the_knobs_until_release(void)
{
    begin();
    engine_t before = own;
    controls_button(&c, FX, 1, 1000);
    EXPECT("told at the press", own.holding[FX] == 1);
    controls_knob_in(&c, controls_hold(&c), 2, 100);
    controls_button(&c, FX, 0, 1100);
    EXPECT("its knob moved", own.value[FX][2] != before.value[FX][2]);
    EXPECT("the knob under it did not", own.value[BUTTON_COUNT][2] == before.value[BUTTON_COUNT][2]);
    EXPECT("a hold with a turn is no tap", !own.taps[FX] && !own.holding[FX]);
    controls_button(&c, FX, 1, 2000);
    controls_button(&c, FX, 0, 2100);
    EXPECT("a short press is one", own.taps[FX] == 1);
    controls_button(&c, FX, 1, 3000);
    controls_button(&c, FX, 0, 3400);
    EXPECT("a long one is not", own.taps[FX] == 1);
}

static void faders_come_back_without_a_jump(void)
{
    begin();
    controls_fader(&c, 0, 4000);
    int32_t level = own.value[BUTTON_COUNT][8];
    EXPECT("nothing moves at switch-on", own.sets == 0);
    controls_button(&c, FX, 1, 0);
    for (int32_t place = 4000; place <= 9000; place += 50) controls_fader(&c, 0, place);
    controls_button(&c, FX, 0, 5000);
    EXPECT("the level stayed", own.value[BUTTON_COUNT][8] == level);
    own.biggest = 0;
    for (int32_t place = 9000; place >= 0; place -= 50) controls_fader(&c, 0, place);
    EXPECT("then it glides", own.biggest < 400 && own.value[BUTTON_COUNT][8] == 0);
}

static void holds_survive_everything(void)
{
    begin();
    controls_button(&c, FX, 1, 0);
    controls_button(&c, ARP, 1, 10);
    controls_knob_in(&c, controls_hold(&c), 0, 50);
    int32_t fx = own.value[FX][0];
    controls_button(&c, ARP, 0, 20);
    controls_knob_in(&c, controls_hold(&c), 0, own.value[FX][0] > 8000 ? -50 : 50);
    EXPECT("the other hold goes on", own.value[FX][0] != fx);
    controls_side(&c, 1);
    EXPECT("a hold moves over with the side", !own.holding[FX] && other.holding[FX] == 1);
    controls_button(&c, FX, 0, 30);
    EXPECT("and ends there, without a tap", !other.holding[FX] && !other.taps[FX] && !own.taps[FX] && !own.taps[ARP]);
    controls_side(&c, 0);
    controls_button(&c, FX, 1, 40);
    controls_side(&c, 1);
    controls_button(&c, FX, 0, 60);
    EXPECT("a side switched while held is no tap", !own.taps[FX] && !other.taps[FX]);
    controls_button(&c, SEQ, 1, 100);
    controls_knob_in(&c, controls_hold(&c), 1, 10);
    controls_side(&c, 0);
    controls_side(&c, 1);
    EXPECT("SEQ is the keyboard's on both sides", own.holding[SEQ] == 1 && !other.holding[SEQ]);
    controls_button(&c, SEQ, 0, 200);
    controls_button(&c, SEQ, 0, 210);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) EXPECT("all let go", !own.holding[b] && !other.holding[b]);
}

static void random_hands_never_jump_or_stick(void)
{
    begin();
    uint32_t down = 0, now = 0;
    int32_t place[CONTROL_FADERS] = {0};
    for (uint32_t f = 0; f < CONTROL_FADERS; f++) controls_fader(&c, f, 0);
    for (uint32_t i = 0; i < 2000000; i++) {
        uint32_t what = (uint32_t)rand() % 100u, which;
        now += (uint32_t)rand() % 20u;
        if (what < 20) { which = (uint32_t)rand() % BUTTON_COUNT; down ^= 1u << which; controls_button(&c, which, down >> which & 1u, now); }
        else if (what < 22) controls_side(&c, (uint32_t)rand() & 1u);
        else if (what < 60) controls_knob_in(&c, controls_hold(&c), (uint32_t)rand() % CONTROL_KNOBS, noise(224));
        else {
            which = (uint32_t)rand() % CONTROL_FADERS;
            place[which] += noise(60);
            if (place[which] < 0) place[which] = 0;
            if (place[which] > VALUE_TOP) place[which] = VALUE_TOP;
            controls_fader(&c, which, place[which]);
        }
        EXPECT("one hold, one owner", (uint32_t)__builtin_popcount(c.held) == c.depth);
    }
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) controls_button(&c, b, 0, now);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) EXPECT("all let go", !own.holding[b] && !other.holding[b]);
    for (uint32_t h = 0; h <= BUTTON_COUNT; h++) for (uint32_t k = 0; k < CONTROL_COUNT; k++)
        EXPECT("in range", own.value[h][k] >= 0 && own.value[h][k] <= VALUE_TOP && other.value[h][k] >= 0 && other.value[h][k] <= VALUE_TOP);
    printf("largest single change %d\n", own.biggest > other.biggest ? own.biggest : other.biggest);
}

int main(void)
{
    srand(420);
    knobs_lose_nothing_and_feel_like_a_pot();
    faders_are_quiet_and_reach_the_ends();
    a_fader_glides_into_line();
    a_wheel_has_a_true_centre();
    the_wheels_reach_their_ends_on_any_unit();
    a_bend_held_in_steps_lets_go();
    smoothing_has_no_steps();
    a_held_button_owns_the_knobs_until_release();
    faders_come_back_without_a_jump();
    holds_survive_everything();
    random_hands_never_jump_or_stick();
    printf("controls: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
