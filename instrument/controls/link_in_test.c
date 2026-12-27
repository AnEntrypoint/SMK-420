/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "test_homes.h"
#include "lights.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad, starts, start_tick, clock_ports, on_counts[256], worst_block_strikes, block_strikes;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self;
    if (byte == 0xF8) clock_ports = ports;
    if (byte == 0xFA && (ports & PORT_JACK)) { starts++; start_tick = tick; }
}

static void counted(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    if (!(part & GATED)) {
        uint32_t at = (part & 1u) * 128u + (note & 127u);
        if (velocity) { on_counts[at]++; block_strikes++; }
        else if (on_counts[at]) on_counts[at]--;
    }
    loop_plays(self, tick, part, note, velocity, pad);
}

static struct { int on; uint32_t micros; double origin_beat; uint64_t origin_us; uint16_t peers; uint32_t every, next; uint64_t clock_offset; int32_t at_late; } net;

static uint64_t platform_us(void) { return net.clock_offset + (uint64_t)frames * 68u / 3u; }
static double session_beat_at(uint64_t us) { return net.origin_beat + (double)(int64_t)(us - net.origin_us) / net.micros; }
static double session_beat(void) { return session_beat_at(platform_us()); }

static void hands(void)
{
    if (!net.on || frames < net.next) return;
    net.next = frames + net.every;
    uint64_t at = platform_us() - net.at_late;
    struct link_view v = {1, net.peers, net.micros, (int64_t)(session_beat_at(at) * 1e6), at};
    link_in_view(&in.follow, &v, platform_us());
}

static struct { int on; double per_pulse, next; uint32_t port, pulses; } midi;

static void clocks(void)
{
    while (midi.on && (double)frames >= midi.next) {
        link_in_midi(&in.follow, midi.port, 0xF8, 0, 0);
        midi.next += midi.per_pulse;
        midi.pulses++;
    }
}

static double speeds_most, speeds_least;
static int watch_speed;

static void turn(void)
{
    hands();
    clocks();
    uint64_t was = in.beat.at;
    block_strikes = 0;
    instrument_run(&in, ms_whole, SND_BLOCK);
    static float left[SND_BLOCK], right[SND_BLOCK];
    snd_rig_block(&rig, left, right, SND_BLOCK);
    if (block_strikes > worst_block_strikes) worst_block_strikes = block_strikes;
    if (watch_speed) {
        double went = (double)(int64_t)(in.beat.at - was) / 4294967296.0, nominal = (double)SND_BLOCK * 68 / 3 / 1e6 * (in.beat.follows ? in.beat.far_bpm : in.beat.bpm) / 60000 * BEAT_TICKS;
        double ratio = went / nominal;
        if (ratio > speeds_most) speeds_most = ratio;
        if (ratio < speeds_least) speeds_least = ratio;
    }
    frames += SND_BLOCK;
    ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u);
}
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void fresh(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    in.loops.play = counted;
    memset(&net, 0, sizeof net);
    memset(&midi, 0, sizeof midi);
    memset(on_counts, 0, sizeof on_counts);
    ms_whole = frames = starts = clock_ports = worst_block_strikes = 0;
    watch_speed = 0;
    wait(1000);
}
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void beat_loop(uint32_t pad) { tap_pad(pad); for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); } tap_pad(pad); }

static void session(double bpm, double origin_beat, uint16_t peers)
{
    net.on = 1;
    net.micros = (uint32_t)(60e6 / bpm + 0.5);
    net.origin_us = platform_us();
    net.origin_beat = origin_beat;
    net.peers = peers;
    net.every = 256;
}
static void tempo_of_session(double bpm)
{
    double here = session_beat();
    net.origin_us = platform_us();
    net.origin_beat = here;
    net.micros = (uint32_t)(60e6 / bpm + 0.5);
}

static double away_ms(uint32_t of_beats)
{
    double ours = (double)(int32_t)(instrument_tick(&in) - in.loops.top) / BEAT_TICKS + (double)(uint32_t)in.beat.at / 4294967296.0 / BEAT_TICKS;
    double d = ours - session_beat();
    d -= of_beats * (double)(int64_t)(d / of_beats);
    if (d > of_beats / 2.0) d -= of_beats;
    if (d < -(of_beats / 2.0)) d += of_beats;
    return (d < 0 ? -d : d) * net.micros / 1000.0;
}

static uint32_t tempo_value(void) { return BPM_LOWEST + 100u * job_place(J_TEMPO, in.now.value[0][J_TEMPO]); }

static void nothing_handed_changes_nothing(void)
{
    fresh();
    beat_loop(0);
    wait(3000);
    uint64_t at = in.beat.at;
    uint32_t top = in.loops.top, bpm = in.beat.bpm, state = in.loops.loop[0].state;
    fresh();
    beat_loop(0);
    wait(3000);
    EXPECT("the same twice", in.beat.at == at && in.loops.top == top);
    fresh();
    struct link_view off = {0, 3, 400000, 123456789, 0};
    for (uint32_t n = 0; n < 5000; n++) { link_in_view(&in.follow, &off, platform_us()); turn(); }
    EXPECT("a view that is not valid is nothing", !in.follow.on && !in.beat.follows && in.beat.bpm == 120000 );
    EXPECT("nothing is asked without a session", !link_in_tempo_request(&in.follow));
    fresh();
    beat_loop(0);
    wait(3000);
    EXPECT("the loop runs as before", in.beat.at == at && in.loops.top == top && in.beat.bpm == bpm && in.loops.loop[0].state == state);
    for (uint32_t n = 0; n < 10; n++) { instrument_turn(&in, K3, 60); wait(20); }
    EXPECT("no request ever", !link_in_tempo_request(&in.follow));
}

static void follows_a_session(void)
{
    fresh();
    net.clock_offset = 0x123456789ull;
    session(127.3, 1234567.4, 2);
    net.at_late = 40000;
    wait(500);
    EXPECT("follows within half a second", in.follow.on && in.beat.follows && in.beat.far_bpm >= 127250 && in.beat.far_bpm <= 127350);
    EXPECT("jumps onto the grid of sixteen beats while free", away_ms(16) < 12);
    EXPECT("the bar with it", away_ms(4) < 12);
    EXPECT("the tempo is shown", tempo_value() >= 127200 && tempo_value() <= 127400);
    EXPECT("the session is not told a tempo", !link_in_tempo_request(&in.follow));
    wait(60000);
    EXPECT("stays within 5 ms", away_ms(16) < 5);
    tempo_of_session(96);
    wait(20000);
    EXPECT("a tempo of the session is taken", in.beat.far_bpm >= 95950 && in.beat.far_bpm <= 96050);
    EXPECT("and the grid holds", away_ms(16) < 8);
    EXPECT("still nothing asked", !link_in_tempo_request(&in.follow));
    session(131, -23.25, 2);
    wait(600);
    EXPECT("a negative beat of the session", away_ms(16) < 12);
    net.peers = 0;
    wait(200);
    EXPECT("alone again with the last tempo", !in.follow.on && !in.beat.follows && in.beat.bpm >= 130900 && in.beat.bpm <= 131100);
    net.peers = 1;
    wait(200);
    EXPECT("and back", in.follow.on);
    net.on = 0;
    wait(2500);
    EXPECT("a platform that stops handing is left", !in.follow.on && !in.beat.follows);
    session(20, 0, 1);
    wait(500);
    EXPECT("a tempo out of range is not followed", !in.follow.on && in.beat.bpm >= 130900);
}

static void first_loops_land_on_the_grid(void)
{
    fresh();
    session(120, 7.0, 3);
    wait(2000);
    uint32_t top = in.loops.top;
    beat_loop(0);
    EXPECT("the first loop does not set the tempo", in.beat.far_bpm == 120000 && !link_in_tempo_request(&in.follow));
    EXPECT("nor the top", (in.loops.top - top) % LINK_IN_PHRASE == 0);
    wait(20000);
    EXPECT("the KO starts once", starts == 1);
    EXPECT("grid held", away_ms(16) < 8);
    tap(PLAY);
    wait(3000);
    EXPECT("stopped", in.loops.stopped);
    starts = 0;
    tap(PLAY);
    wait(10);
    EXPECT("resumes on the grid of the session", !in.loops.stopped && away_ms(16) < 8 && in.loops.loop[0].state == LOOP_PLAYING);
    wait(12000);
    EXPECT("the KO again on a bar of the session", starts == 1 && (start_tick - in.loops.top) % BAR_TICKS == 0 && away_ms(16) < 8);
    tap(PLAY);
    wait(2000);
    uint32_t held = 0;
    for (uint32_t n = 0; n < 256; n++) held += on_counts[n];
    EXPECT("no note left of a loop", !held);
}

static void the_grid_shifts_under_a_playing_loop(void)
{
    fresh();
    beat_loop(0);
    tap_pad(1);
    for (uint32_t n = 0; n < 8; n++) { key(4 + n, 90); wait(160); }
    tap_pad(1);
    wait(4000);
    uint32_t origin = in.loops.loop[0].origin;
    worst_block_strikes = 0;
    watch_speed = 1;
    speeds_most = speeds_least = 1;
    session(122, 0.0, 2);
    net.origin_beat = (double)(int32_t)(instrument_tick(&in) - in.loops.top) / BEAT_TICKS + 9.7;
    wait(150000);
    EXPECT("never faster or slower than two in a hundred", speeds_most < 1.0215 && speeds_least > 0.9785);
    EXPECT("no burst", worst_block_strikes <= 2);
    EXPECT("arrives on the grid", away_ms(16) < 8);
    EXPECT("the loops keep their places", in.loops.loop[0].origin == origin);
    net.origin_beat += 4.0;
    wait(3000);
    EXPECT("a shift of a bar moves the grid at once", away_ms(16) < 8 && speeds_most < 1.0215 && speeds_least > 0.9785);
    net.origin_beat -= 1.5;
    wait(150000);
    EXPECT("and a shift inside a bar arrives too", away_ms(16) < 8 && speeds_most < 1.0215 && speeds_least > 0.9785 && worst_block_strikes <= 2);
    tap(PLAY);
    wait(2000);
    uint32_t held = 0;
    for (uint32_t n = 0; n < 256; n++) held += on_counts[n];
    EXPECT("no note left after all of it", !held);
}

static void the_player_asks_the_tempo(void)
{
    fresh();
    session(120, 3.0, 2);
    wait(1000);
    EXPECT("nothing asked by itself", !link_in_tempo_request(&in.follow));
    press(GLOBE);
    for (uint32_t n = 0; n < 12; n++) { instrument_turn(&in, K3, TURN_SLOW); wait(20); }
    let(GLOBE);
    uint32_t asked = link_in_tempo_request(&in.follow);
    EXPECT("a turn of the tempo knob asks", asked && asked < 500000);
    EXPECT("only once", !link_in_tempo_request(&in.follow));
    uint32_t set = in.beat.far_bpm;
    EXPECT("and is heard at once", set > 120000 && in.follow.on);
    wait(500);
    EXPECT("not pulled back while the session is not told yet", in.beat.far_bpm == set);
    tempo_of_session(60e6 / asked);
    wait(1000);
    EXPECT("the session has it", in.beat.far_bpm + 100 >= set && in.beat.far_bpm <= set + 100 && !link_in_tempo_request(&in.follow));
    press(GLOBE);
    for (uint32_t n = 0; n < 12; n++) { instrument_turn(&in, K3, TURN_SLOW); wait(20); }
    let(GLOBE);
    (void)link_in_tempo_request(&in.follow);
    wait(2500);
    EXPECT("a session that keeps its tempo wins after two seconds", in.beat.far_bpm + 100 >= set && in.beat.far_bpm <= set + 100);
    for (uint32_t n = 0; n < 4; n++) { tap(GLOBE); wait(350); }
    uint32_t tapped = link_in_tempo_request(&in.follow);
    EXPECT("a tapped tempo asks", tapped > 370000 && tapped < 420000);
    wait(2500);
    tempo_of_session(100);
    wait(500);
    press(BACK);
    press(GLOBE);
    let(GLOBE);
    let(BACK);
    EXPECT("BACK and GLOBE ask for 120", link_in_tempo_request(&in.follow) == 500000);
    net.peers = 0;
    wait(3000);
    for (uint32_t n = 0; n < 4; n++) { tap(GLOBE); wait(300); }
    EXPECT("alone, a hand's tempo is still told", link_in_tempo_request(&in.follow));
}

static void a_start_waits_no_longer_than_alone(void)
{
    for (uint32_t followed = 0; followed < 2u; followed++) {
        fresh();
        if (followed) session(120, 1.0, 3);
        wait(2000);
        beat_loop(0);
        uint32_t ended = instrument_tick(&in);
        const loop_t *p = &in.loops.loop[0];
        uint32_t turn = loop_ticks(p, loop_period(p));
        wait(20000);
        EXPECT("the first start at the next turn of the loop", starts == 1 && (int32_t)(start_tick - ended) <= (int32_t)turn && (start_tick - p->origin) % turn == 0);
        tap(PLAY);
        wait(3000);
        while ((instrument_tick(&in) - in.loops.top) % LINK_IN_PHRASE / BEAT_TICKS != 1u) wait(10);
        starts = 0;
        uint32_t pressed = instrument_tick(&in);
        tap(PLAY);
        wait(12000);
        EXPECT("after PLAY the start is at most a bar away", starts == 1 && (int32_t)(start_tick - pressed) <= BAR_TICKS + BEAT_TICKS / 8);
        EXPECT("and on a bar", (start_tick - in.loops.top) % BAR_TICKS == 0 && (!followed || away_ms(4) < 12));
    }
}

static void alone_the_first_loop_is_told(void)
{
    fresh();
    session(120, 0, 0);
    wait(1000);
    EXPECT("not followed alone", !in.follow.on);
    tap_pad(0);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(400); }
    tap_pad(0);
    uint32_t asked = link_in_tempo_request(&in.follow);
    EXPECT("the first loop's tempo is told", asked && asked == (uint32_t)long_divided(60000000000ull + in.beat.bpm / 2u, in.beat.bpm));
}

static void the_mc_420_comes_first(void)
{
    fresh();
    session(127, 0, 2);
    wait(1000);
    EXPECT("followed", in.follow.on);
    in.link.up = 1;
    in.link.room[0] = 64;
    static const uint8_t ANNOUNCE[] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, FAR_ANNOUNCE, 0, 21, 1, 0, 0, 0xF7};
    for (uint32_t n = 0; n < sizeof ANNOUNCE; n++) link_in_byte(&in.link_in[0], ANNOUNCE[n]);
    for (uint32_t n = 0; n < 40; n++) { in.link.room[0] = 64; in.link.r = in.link.w; turn(); }
    EXPECT("the MC-420 is there", mc_there(&in));
    EXPECT("the session is left to it", !in.follow.on && !in.beat.follows);
    for (uint32_t n = 0; n < 4; n++) { tap(GLOBE); wait(300); }
    EXPECT("nothing asked while it is there", !link_in_tempo_request(&in.follow));
}

static void midi_clock_is_followed(void)
{
    fresh();
    double pulse = 60.0 / 124 / 24 * 750000 / 17;
    midi.port = PORT_USB;
    midi.per_pulse = pulse;
    midi.next = frames;
    midi.on = 1;
    wait(3000);
    EXPECT("tempo of the clock", in.follow.on && in.beat.follows && in.beat.far_bpm >= 123800 && in.beat.far_bpm <= 124200);
    EXPECT("no clock back to where it came from", !(clock_ports & PORT_USB) && (clock_ports & PORT_JACK));
    EXPECT("nothing asked of a session", !link_in_tempo_request(&in.follow));
    link_in_midi(&in.follow, PORT_USB, 0xFA, 0, 0);
    uint64_t began = platform_us() + (uint64_t)((midi.next - frames) * 68 / 3);
    session(124, 0, 2);
    net.on = 0;
    net.origin_us = began;
    wait(1000);
    EXPECT("the start of the clock is the start of a phrase", away_ms(16) < 12);
    wait(100000);
    EXPECT("and it stays", away_ms(16) < 8);
    link_in_midi(&in.follow, PORT_USB, 0xFC, 0, 0);
    wait(1000);
    EXPECT("a stop of the clock stops nothing", in.follow.on && in.beat.follows);
    link_in_midi(&in.follow, PORT_USB, 0xF2, 8, 0);
    link_in_midi(&in.follow, PORT_USB, 0xFB, 0, 0);
    began = platform_us() + (uint64_t)((midi.next - frames) * 68 / 3);
    net.origin_us = began;
    net.origin_beat = 2.0;
    wait(150000);
    EXPECT("song position and continue give the place", away_ms(16) < 12);
    link_in_midi(&in.follow, PORT_RADIO, 0xFA, 0, 0);
    wait(100);
    EXPECT("one clock at a time", in.follow.clock.port == PORT_USB && away_ms(16) < 12);
    midi.on = 0;
    wait(700);
    EXPECT("a clock that ends leaves us alone", !in.follow.on && !in.beat.follows && in.beat.bpm >= 123800 && in.beat.bpm <= 124200 && !in.out.hears);
    fresh();
    beat_loop(0);
    uint32_t top = in.loops.top, bpm = in.beat.bpm;
    midi.port = PORT_RADIO;
    midi.per_pulse = 60.0 / 120 / 24 * 750000 / 17;
    midi.next = frames;
    midi.on = 1;
    wait(3000);
    EXPECT("a clock without a start gives only the tempo", in.follow.on && (in.loops.top - top) % LINK_IN_PHRASE == 0 && bpm < 121000);
    EXPECT("not echoed to the radio", !(clock_ports & PORT_RADIO) && (clock_ports & PORT_USB));
    session(133, 5, 1);
    wait(500);
    EXPECT("a session comes before a clock", in.beat.far_bpm > 132900 && in.beat.far_bpm < 133100 && !in.out.hears);
}

int main(void)
{
    nothing_handed_changes_nothing();
    follows_a_session();
    first_loops_land_on_the_grid();
    a_start_waits_no_longer_than_alone();
    the_grid_shifts_under_a_playing_loop();
    the_player_asks_the_tempo();
    alone_the_first_loop_is_told();
    the_mc_420_comes_first();
    midi_clock_is_followed();
    printf("following a session: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
