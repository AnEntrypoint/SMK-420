/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include "chip_stub.h"
#include "../../controls/loops.h"
#include "../../controls/out.h"
#include "../../controls/beat.h"
#include "../../controls/play.h"

static uint32_t open_faults;
static void say(const char *no, const char *what, int faulty, const char *seen) { printf("%s %s: %s (%s)\n", faulty ? "OPEN  " : "closed", no, what, seen); open_faults += faulty != 0; }

static loops_t l;
static uint32_t starts, at_first;
static void hear(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)part; (void)note; (void)pad; if (velocity) { if (!starts++) at_first = tick; } }
static uint32_t record(uint32_t now, uint32_t ticks, uint32_t pad)
{
    loops_record(&l, pad, now, 0);
    loops_note(&l, 0, 60, 100, now + 0);
    loops_note(&l, 0, 60, 0, now + 100);
    loops_finish(&l, now + ticks, 0);
    return now + ticks;
}

static void clear_while_overdubbing(void)
{
    char text[120];
    loops_start(&l, hear, 0);
    uint32_t now = record(record(1000, 3840, 0), 3840, 1);
    loops_overdub(&l, 0);
    loops_note(&l, 0, 64, 100, now + 100);
    loops_note(&l, 0, 64, 0, now + 200);
    loops_clear(&l, now + 300);
    loops_undo(&l, NO_PAD, now + 400);
    int first = l.loop[0].state != LOOP_EMPTY, second = l.loop[1].state != LOOP_EMPTY;
    loops_undo(&l, NO_PAD, now + 500);
    uint32_t notes = l.loop[0].state != LOOP_EMPTY ? l.chain[l.loop[0].chain].count : 0u;
    snprintf(text, sizeof text, "after one undo pad 1 %s, pad 2 %s; after two pad 1 has %u of 2 notes", first ? "is back" : "stays empty", second ? "is back" : "stays empty", notes);
    say("L-CLEAR", "CLEAR ALL during an overdub, then one undo, brings both loops back", !first || !second, text);
}

static void days(int speed)
{
    {
        loops_start(&l, hear, 0);
        record(0, 3840, 0);
        l.loop[0].speed = (int8_t)speed;
        uint32_t turn = speed ? 1u << (32 - speed) : 0u, from = turn - 40000u;
        l.cursor[0].ready = 0;
        uint32_t before = 0, after = 0;
        starts = 0;
        for (uint32_t t = from; t != from + 38400u; t += 2) loops_run(&l, t, t + 2);
        before = starts;
        starts = 0;
        for (uint32_t t = from + 38400u; t != from + 80000u; t += 2) loops_run(&l, t, t + 2);
        after = starts;
        char text[120], no[16];
        snprintf(no, sizeof no, "L-DAYS%d", 1 << speed);
        snprintf(text, sizeof text, "%u notes in ten bars before, %u in the ten and a half after; %.1f days at 120", before, after, 4294967296.0 / (1 << speed) / 1920 / 86400);
        say(no, "a loop goes on playing when its own clock has run over", after + 2u * (1u << speed) < before, text);
    }
}

static uint32_t pulses, wrong_place, pulse_top;
static void byte_out(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; if (byte == 0xF8) { pulses++; if ((tick - pulse_top) % 40u) wrong_place++; } }
static void clock_for_days(void)
{
    out_t o;
    out_start(&o, byte_out, 0, 0);
    pulse_top = 0;
    uint32_t from = 0x80000000u - 4000u;
    for (uint32_t t = from; t != from + 8000u; t += 2) out_run(&o, t, t + 2);
    char text[96];
    snprintf(text, sizeof text, "%u of %u pulses beside their place, from %.1f days at 120 on", wrong_place, pulses, 2147483648.0 / 1920 / 86400);
    say("T-CLOCK", "the clock keeps its place against the beat", wrong_place != 0, text);
    beat_t b;
    beat_start(&b);
    b.at = 0xFFFFFFFFull << 32;
    b.bar = 0xFFFFFF00u;
    uint32_t was = (beat_now(&b) - b.bar) % BAR_TICKS;
    while (beat_now(&b) == 0xFFFFFFFFu) beat_run(&b, 1);
    uint32_t is = (beat_now(&b) - b.bar) % BAR_TICKS;
    snprintf(text, sizeof text, "place in the bar jumps from %u to %u after %.1f days at 120", was, is, 4294967296.0 / 1920 / 86400);
    say("T-BAR", "the bar goes on when the 32 bit tick runs over", is != (was + 1u) % BAR_TICKS, text);
}

static uint32_t strikes;
static void arp_heard(void *self, uint32_t tick, uint32_t note, uint32_t velocity) { (void)self; (void)tick; (void)note; strikes += velocity != 0; }
static void swing(void)
{
    char text[200] = "";
    uint32_t bad = 0;
    for (uint32_t rate = 7; rate < ARP_RATES; rate++) for (uint32_t much = 0; much <= 120; much += 20) {
        arp_t a;
        arp_start(&a, rate);
        a.on = 1; a.swing = (uint8_t)much;
        arp_press(&a, 60, 100);
        strikes = 0;
        for (uint32_t t = 0; t < 38400u; t += 2) arp_run(&a, 0, t, t + 2, arp_heard, 0);
        uint32_t want = 38400u / ARP_TICKS[rate];
        if (strikes + 1u < want && !bad++) snprintf(text, sizeof text, "from swing %u at %u ticks: %u of %u notes", much, ARP_TICKS[rate], strikes, want);
    }
    say("T-SWING", "ARP plays every note at every swing up to 120 ticks", bad != 0, bad ? text : "all there");
}

static void twice(void)
{
    loops_start(&l, hear, 0);
    loops_record(&l, 0, 1000, 0);
    loops_note(&l, 4, 36, 100, 1000);
    loops_note(&l, 4, 36, 0, 1050);
    loops_note(&l, 4, 38, 100, 1000 + 3825);
    loops_note(&l, 4, 38, 0, 1000 + 3828);
    loops_finish(&l, 1000 + 3830, 0);
    starts = 0;
    for (uint32_t t = 4830; t < 4840; t++) loops_run(&l, t, t + 1);
    uint32_t early = starts;
    for (uint32_t t = 4840; t < 4841; t++) loops_run(&l, t, t + 1);
    char text[96];
    snprintf(text, sizeof text, "%u strikes %u ticks after the hand's, 8 ms at 120", starts - early, 15u);
    say("L-TWICE", "a drum struck just before the end of the take does not sound again at once", starts - early > 1u, text);
}

static void jack_clock(void)
{
    uint32_t ticks = 0;
    for (uint32_t i = 0; i < 12; i++) smo_put(0x9u | 0x90u << 8 | (36u + i) << 16 | 100u << 24);
    smo_put(0xFu | 0xF8u << 8);
    for (;; ticks++) { uart_sent = 0; uart_free = ticks % 4u == 0; smo_tick(); if (uart_sent && uart_last == 0xF8) break; }
    char text[96];
    snprintf(text, sizeof text, "%.1f ms behind twelve notes", ticks / 10.0);
    say("T-JACK", "a clock pulse on the jack waits for one byte at most", ticks > 8u, text);
}

static void lost_link(void)
{
    char text[96];
    instrument_start();
    stub_play(400);
    stub_send(0x92, 60, 100);
    float held = stub_play(1378);
    midi_usb_lost = midi_ble_lost = 1;
    stub_play(60 * 1378);
    float after = stub_play(1378);
    snprintf(text, sizeof text, "level %.4f held, %.4f a minute after the loss", held, after);
    say("N-LOST", "a held note ends when USB or Bluetooth is lost", held > 0.01f && after > 0.001f, text);
}

static void days_plain(void) { days(0); }
static void days_double(void) { days(1); }
static void days_fourfold(void) { days(2); }

enum { SECONDS = 60, ENDED = 100 };
static void apart(const char *no, void (*look)(void))
{
    fflush(stdout);
    pid_t child = fork();
    if (!child) { signal(SIGALRM, SIG_DFL); alarm(SECONDS); look(); fflush(stdout); _exit(ENDED + (int)open_faults); }
    int how = 0;
    waitpid(child, &how, 0);
    if (WIFEXITED(how) && WEXITSTATUS(how) >= ENDED) { open_faults += WEXITSTATUS(how) - ENDED; return; }
    say(no, "comes to an end", 1, WIFSIGNALED(how) && WTERMSIG(how) == SIGALRM ? "still running after 60 seconds" : "stopped by a sanitizer or a signal");
}

int main(void)
{
    apart("L-CLEAR", clear_while_overdubbing);
    apart("L-DAYS1", days_plain);
    apart("L-DAYS2", days_double);
    apart("L-DAYS4", days_fourfold);
    apart("T-CLOCK", clock_for_days);
    apart("T-SWING", swing);
    apart("L-TWICE", twice);
    apart("T-JACK", jack_clock);
    apart("N-LOST", lost_link);
    printf("%u open\n", open_faults);
    return open_faults != 0;
}
