/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "beat.h"
#include "out.h"
#include "route.h"
#include "play.h"

static uint32_t bad, checks, seed = 3;
#define EXPECT(what, ok) do { checks++; if (!(ok) && ++bad < 20) printf("FAIL line %d: %s\n", __LINE__, what); } while (0)
static uint32_t any(uint32_t below) { seed = seed * 1664525u + 1013904223u; return (uint32_t)((uint64_t)(seed >> 4) * below >> 28); }

static uint32_t pulses, starts, stops, last_pulse, start_at, uneven, on_jack;
static void byte_out(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self;
    if (byte == 0xF8) { pulses++; uneven += tick - last_pulse != PULSE_TICKS; last_pulse = tick; on_jack += ports & PORT_JACK; }
    if (byte == 0xFA) { starts++; start_at = tick; }
    if (byte == 0xFC) stops++;
}

static void divides(void)
{
    static const uint32_t by[] = {1, 3, 1000000, 93750000, 460800000, 2147483647};
    for (uint32_t i = 0; i < 6; i++) for (uint32_t n = 0; n < 2000; n++) {
        uint64_t value = ((uint64_t)any(1u << 27) << 37 | (uint64_t)any(1u << 27) << 10 | any(1024)) >> any(60);
        EXPECT("the long division", long_divided(value, by[i]) == value / by[i]);
    }
}

static void a_day_without_drift(void)
{
    static const uint32_t speeds[] = {40000, 73300, 120000, 137100, 174500, 240000};
    for (uint32_t i = 0; i < 6; i++) {
        beat_t b;
        beat_start(&b);
        beat_tempo(&b, speeds[i]);
        uint64_t from = b.at, blocks = 24ull * 3600 * 750000 / 17 / 32;
        for (uint64_t k = 0; k < blocks; k += 1000) b.at += b.step * 32 * (blocks - k < 1000 ? blocks - k : 1000);
        double ticks = (double)(b.at - from) / 4294967296.0, want = (double)blocks * 32 * 17 / 750000 * speeds[i] / 60000 * BEAT_TICKS;
        EXPECT("under a millisecond a day", ticks - want < speeds[i] * 960 / 6e7 && want - ticks < speeds[i] * 960 / 6e7);
    }
}

static void follows_a_radio(void)
{
    beat_t b;
    beat_start(&b);
    double far = 0, worst = 0;
    uint32_t next = 0, frames = 0, bpm = 127300;
    struct { uint32_t due, beat; } way[8];
    uint32_t w = 0, r = 0;
    for (uint32_t block = 0; block < 44118u / 32 * 600; block++) {
        frames += 32;
        far += 32.0 * 17 / 750000 * bpm / 60000 * (1 + 30e-6);
        if (frames >= next) {
            next += 22182;
            if (any(10)) { way[w % 8].due = frames + 200 + any(any(8) ? 400 : 1500); way[w++ % 8].beat = (uint32_t)(far * 1024) & 131071; }
        }
        beat_run(&b, 32);
        while (r != w && way[r % 8].due <= frames) beat_heard(&b, bpm, way[r++ % 8].beat, block < 2000);
        if (block > 44118u / 32 * 20) {
            double away = (double)(b.at % ((uint64_t)BAR_TICKS << 32)) / 4294967296.0 / BEAT_TICKS - (far - 4 * (uint64_t)(far / 4));
            if (away > 2) away -= 4;
            if (away < -2) away += 4;
            if (away < 0) away = -away;
            if (away > worst) worst = away;
        }
    }
    printf("following by radio, ten minutes: at most %.2f ms away\n", worst * 60000000 / bpm);
    EXPECT("within 10 ms", worst * 60000000 / bpm < 10.0);
    EXPECT("steered and never faster than two in a hundred", b.steer <= STEER_MOST && b.steer >= -STEER_MOST);
}

static void the_ko_starts_with_the_first_loop(void)
{
    out_t o;
    uint32_t now = 5000;
    out_start(&o, byte_out, 0, now);
    pulses = starts = stops = 0;
    out_run(&o, now, now + 4000); now += 4000;
    EXPECT("the clock runs from power-on", pulses == 100 && !starts && on_jack == 100);
    out_first_loop(&o, now + 13);
    out_run(&o, now, now + 400); now += 400;
    EXPECT("one start, on the top", starts == 1 && start_at == 9013);
    out_first_loop(&o, now + 5);
    out_run(&o, now, now + 400); now += 400;
    EXPECT("only once", starts == 1);
    out_stop(&o, now);
    EXPECT("one stop", stops == 1);
    out_stop(&o, now);
    EXPECT("only one stop", stops == 1);
    out_first_loop(&o, now);
    out_run(&o, now, now + 1); now += 1;
    EXPECT("again after a stop", starts == 2);
    uneven = 0;
    for (uint32_t i = 0; i < 400000; i++) { uint32_t s = any(9); out_run(&o, now, now + s); now += s; }
    EXPECT("even for hours", !uneven);
    on_jack = 0;
    out_link(&o, 1, 1, 1000); out_run(&o, now, now + 4000); now += 4000;
    EXPECT("silent while the MC-420 clocks it", !on_jack);
    out_link(&o, 0, 0, 2000); out_run(&o, now, now + 4000); now += 4000;
    out_play_pressed(&o, 20000); out_run(&o, now, now + 4000); now += 4000;
    EXPECT("and for 30 s after the radio went", !on_jack);
    out_play_pressed(&o, 32001); out_run(&o, now, now + 4000); now += 4000;
    EXPECT("then PLAY takes over", on_jack);
    out_link(&o, 1, 0, 40000); on_jack = 0; out_run(&o, now, now + 4000);
    EXPECT("passes the MC-420's time on", on_jack);
}

static void notes_end_where_they_began(void)
{
    route_t r;
    route_start(&r);
    int32_t held[6][128] = {{0}};
    uint8_t down[KEY_COUNT] = {0};
    for (uint32_t i = 0; i < 300000; i++) {
        uint32_t key = any(KEY_COUNT);
        switch (any(8)) {
        case 0: route_out(&r, any(2)); break;
        case 1: route_far(&r, any(2)); break;
        case 2: route_octave(&r, any(2) ? 1 : -1); break;
        case 3: r.drums_low ^= 1; break;
        case 4: r.sound = (uint8_t)any(4); break;
        default: {
            went_t w = down[key] ? route_release(&r, key) : route_press(&r, key);
            if (w.goes) held[w.goes][w.note] += down[key] ? -1 : 1;
            EXPECT("never below none", held[w.goes][w.note] >= 0);
            down[key] ^= 1;
        } }
    }
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (down[k]) { went_t w = route_release(&r, k); if (w.goes) held[w.goes][w.note]--; }
    for (uint32_t g = 0; g < 6; g++) for (uint32_t n = 0; n < 128; n++) EXPECT("nothing left", !held[g][n]);
    route_start(&r);
    route_out(&r, 1); route_far(&r, 1);
    EXPECT("both lit: drums to the KO, keys to the MC-420", route_key(&r, 0).goes == GOES_KO && route_key(&r, 0).note == 36 && route_key(&r, 12).goes == GOES_FAR_KEYS);
    r.drums_low = 0;
    EXPECT("all keys: the last pressed", route_key(&r, 0).goes == GOES_FAR_KEYS);
    route_far(&r, 0);
    EXPECT("37 keys play groups A to D", route_key(&r, 0).note == 36 && route_key(&r, 36).note == 72);
}

static uint32_t struck[128], sounding, at_tick[4096], hits;
static void strike(void *self, uint32_t tick, uint32_t note, uint32_t velocity)
{
    (void)self;
    if (velocity) { struck[note]++; sounding++; if (hits < 4096) at_tick[hits++] = tick; } else sounding--;
}

static void the_players(void)
{
    arp_t a;
    arp_start(&a, 0);
    a.on = 1;
    hits = sounding = 0;
    arp_press(&a, 36, 100);
    for (uint32_t t = 1000; t < 1000 + 4 * 960; t += 3) arp_run(&a, 1000, t, t + 3, strike, 0);
    EXPECT("ROLL plays three sixteenths between the kicks", hits == 12 && at_tick[0] == 1240 && at_tick[2] == 1720 && at_tick[3] == 2200);
    arp_release(&a, 36);
    for (uint32_t t = 4840; t < 8000; t += 3) arp_run(&a, 1000, t, t + 3, strike, 0);
    EXPECT("and ends", !sounding);
    for (uint32_t i = 0; i < 200000; i++) {
        if (any(6) == 0) arp_press(&a, 30 + any(60), 1 + any(127));
        if (any(6) == 0) arp_release(&a, 30 + any(60));
        if (any(50) == 0) { a.rate = (uint8_t)any(ARP_RATES); a.octaves = (uint8_t)(1 + any(4)); a.direction = (uint8_t)any(5); a.gate = (uint16_t)(13 + any(371)); a.latch = (uint8_t)any(2); a.on = (uint8_t)any(2); a.transpose = (int8_t)((int32_t)any(49) - 24); a.swing = (uint8_t)any(121); }
        arp_run(&a, 1000, 8000 + i * 5, 8005 + i * 5, strike, 0);
        EXPECT("one note at most", sounding <= 1);
    }
    arp_clear(&a, 0, strike, 0);
    EXPECT("nothing hangs", !sounding);
    repeat_t r = {.on = 1, .accent = 48};
    memset(struck, 0, sizeof struck);
    for (uint32_t d = 0; d < 11; d++) repeat_press(&r, d, 100);
    for (uint32_t t = 0; t < 4 * 3840; t += 7) repeat_run(&r, 0, t, t + 7 > 4 * 3840 ? 4 * 3840 : t + 7, strike, 0);
    EXPECT("kick on four, clap on two", struck[0] == 16 && struck[3] == 8);
    EXPECT("the closed hat leaves the open one room", struck[6] == 32 && struck[10] == 16);
    for (uint32_t s = 0; s < SCALES; s++) for (uint32_t root = 0; root < 12; root++) for (uint32_t n = 24; n < 100; n++) {
        uint32_t f = scale_fit(s, root, n);
        EXPECT("in the scale", f <= n && n - f < 4 && scale_fit(s, root, f) == f);
        EXPECT("a step up and down", scale_step(s, root, scale_step(s, root, (int32_t)f, 5), -5) == (int32_t)f);
    }
    uint8_t c[CHORD_NOTES];
    for (uint32_t k = 0; k < CHORDS; k++) for (uint32_t i = 0; i < 4; i++) for (uint32_t s = 0; s < 3; s++) for (uint32_t n = 0; n < 128; n++) {
        uint32_t many = chord_notes(k, i, s, n, c);
        EXPECT("three to five notes", many >= 3 && many <= 5);
        for (uint32_t j = 0; j < many; j++) EXPECT("real notes", c[j] < 128);
    }
}

static uint32_t strokes;
static void count_strikes(void *self, uint32_t tick, uint32_t note, uint32_t velocity) { (void)self; (void)tick; (void)note; strokes += velocity != 0; }
static void full_swing_loses_nothing(void)
{
    for (uint32_t rate = 1; rate < ARP_RATES; rate++) {
        arp_t a;
        arp_start(&a, 0);
        a.on = 1; a.rate = (uint8_t)rate; a.swing = 120;
        arp_press(&a, 60, 100);
        strokes = 0;
        for (uint32_t t = 0; t < 40 * 3840; t += 3) arp_run(&a, 0, t, t + 3, count_strikes, 0);
        EXPECT("every ARP note is struck", strokes == 40u * 3840u / ARP_TICKS[rate]);
    }
    for (uint32_t rate = 1; rate < REPEAT_RATES; rate++) {
        repeat_t r = {.on = 1, .rate = (uint8_t)rate, .swing = 120};
        repeat_press(&r, 0, 100);
        strokes = 0;
        for (uint32_t t = 0; t < 40 * 3840; t += 3) repeat_run(&r, 0, t, t + 3, count_strikes, 0);
        EXPECT("every REPEAT stroke is struck", strokes == 40u * 3840u / REPEAT_TICKS[rate]);
    }
}

static void a_clock_for_months(void)
{
    out_t o;
    beat_t b;
    beat_start(&b);
    out_start(&o, byte_out, 0, beat_now(&b));
    uint32_t at = beat_now(&b);
    for (uint32_t i = 0; i < 9000; i++) {
        out_run(&o, at, at + 7);
        at += 1000000;
    }
    b.step = 0;
    for (uint32_t i = 0; i < 200000; i++) { b.at += (uint64_t)48000 << 32; beat_run(&b, 1); }
    EXPECT("the bar stays where it was", (beat_now(&b) - b.bar) % BAR_TICKS == 0);
    out_start(&o, byte_out, 0, 0u - 4000u);
    last_pulse = 0u - 4000u - PULSE_TICKS;
    uneven = 0;
    for (uint32_t t = 0u - 4000u; t != 4000u; t += 5u) out_run(&o, t, t + 5u);
    EXPECT("the clock runs over evenly", uneven == 0);
}

static void a_top_a_moment_ahead(void)
{
    static const uint32_t AHEAD[4] = {1, 2, 500, 3840};
    for (uint32_t n = 0; n < 4; n++) for (uint32_t rate = 1; rate < ARP_RATES; rate++) {
        uint32_t top = 1u << 20, every = ARP_TICKS[rate];
        arp_t a;
        arp_start(&a, 0);
        a.on = 1; a.rate = (uint8_t)rate;
        arp_press(&a, 60, 100);
        hits = sounding = 0;
        for (uint32_t t = top - AHEAD[n]; t < top + 4u * 3840u; t += 3) arp_run(&a, top, t, t + 3, strike, 0);
        int on_top = 0, off_grid = 0;
        for (uint32_t h = 0; h < hits; h++) { on_top |= at_tick[h] == top; off_grid |= (int32_t)(at_tick[h] - top) % (int32_t)every != 0; }
        EXPECT("ARP strikes a top that lies just ahead", on_top);
        EXPECT("and keeps its grid on the way there", !off_grid);
    }
    for (uint32_t n = 0; n < 4; n++) for (uint32_t rate = 1; rate < REPEAT_RATES; rate++) {
        uint32_t top = 1u << 20, every = REPEAT_TICKS[rate];
        repeat_t r = {.on = 1, .rate = (uint8_t)rate};
        repeat_press(&r, 0, 100);
        hits = sounding = 0;
        for (uint32_t t = top - AHEAD[n]; t < top + 4u * 3840u; t += 3) repeat_run(&r, top, t, t + 3, strike, 0);
        int on_top = 0, off_grid = 0;
        for (uint32_t h = 0; h < hits; h++) { on_top |= at_tick[h] == top; off_grid |= (int32_t)(at_tick[h] - top) % (int32_t)every != 0; }
        EXPECT("REPEAT strikes a top that lies just ahead", on_top);
        EXPECT("and keeps its grid on the way there", !off_grid);
    }
}

typedef struct { beat_t b; double far; uint32_t frames, next; } rests_t;

static double rests_away(const rests_t *r)
{
    double away = (double)(r->b.at % ((uint64_t)BAR_TICKS << 32)) / 4294967296.0 / BEAT_TICKS - (r->far - 4 * (uint64_t)(r->far / 4));
    while (away > 2) away -= 4;
    while (away < -2) away += 4;
    return away < 0 ? -away : away;
}

static void rests_heard(rests_t *r, double late_seconds, int may_jump) { beat_heard(&r->b, 120000, (uint32_t)((r->far - late_seconds * 2) * 1024) & 131071, may_jump); }

static double rests_run(rests_t *r, double seconds, int may_jump)
{
    double worst = 0;
    for (uint32_t until = r->frames + (uint32_t)(seconds * 750000 / 17); r->frames < until;) {
        r->frames += 32;
        r->far += 32.0 * 17 / 750000 * 2;
        beat_run(&r->b, 32);
        if (r->frames >= r->next) { r->next += 22182; rests_heard(r, 0, may_jump); }
        if (rests_away(r) > worst) worst = rests_away(r);
    }
    return worst;
}

static void a_resting_keyboard_goes_where_the_beat_went(void)
{
    rests_t r = {.far = 8};
    beat_start(&r.b);
    rests_run(&r, 10, 1);
    EXPECT("with the far beat", rests_away(&r) < 0.02);
    r.far += 1.7;
    rests_run(&r, 0.52, 1);
    EXPECT("a far beat that jumped ahead is taken with its first message", rests_away(&r) < 0.02);
    rests_run(&r, 10, 1);
    r.far -= 1.7;
    rests_run(&r, 1.2, 1);
    EXPECT("one that fell back is taken when a second message says so", rests_away(&r) < 0.02);
    rests_run(&r, 10, 1);
    rests_heard(&r, 0.6, 1);
    EXPECT("one late message moves nothing", rests_run(&r, 3, 1) < 0.05);
    rests_heard(&r, 0.9, 1);
    rests_heard(&r, 0.4, 1);
    EXPECT("nor does a radio that held two back", rests_run(&r, 3, 1) < 0.05);
    r.far += 1.7;
    rests_run(&r, 3, 0);
    EXPECT("while it plays the beat is only steered", rests_away(&r) > 1.5);
    rests_run(&r, 0.6, 1);
    EXPECT("and jumps as soon as it rests", rests_away(&r) < 0.02);
}

int main(void)
{
    a_top_a_moment_ahead();
    a_resting_keyboard_goes_where_the_beat_went();
    divides();
    a_day_without_drift();
    follows_a_radio();
    the_ko_starts_with_the_first_loop();
    notes_end_where_they_began();
    the_players();
    full_swing_loses_nothing();
    a_clock_for_months();
    printf("beat, out, route and players: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
