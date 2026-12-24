/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "by_hand.h"
static void from_nothing(void) { memset(stub_chip, 0xFF, sizeof stub_chip); power_on(); wait(500); }

static void a_take_thrown_and_brought_back(void)
{
    uint32_t lost = 0, tried = 0, idle = 0, shortest = 0;
    for (uint32_t ms = 300; ms <= 5000u; ms += 137u) {
        uint32_t notes, back, loops;
        from_nothing();
        a_first_loop(1900);
        tap_pad(1, 40);
        tap_key(20, 100);
        wait(ms);
        tap_key(22, 60);
        wait(30);
        tap(BACK, 60);
        wait(300);
        if (loop_full(&in.loops.loop[1])) { idle++; continue; }
        press(BACK); wait(60); tap_pad(1, 40); let(BACK);
        wait(300);
        if (!loop_full(&in.loops.loop[1])) { idle++; continue; }
        if (!stores_by_hand()) { idle++; continue; }
        loops = loops_there(&notes);
        power_on(); wait(300);
        int loaded = loads_by_hand();
        tried++;
        if (loaded && loops_there(&back) == loops && back == notes) continue;
        if (!lost++) { shortest = ms; printf("  power on, empty: pad 1, notes for 1.9 s, pad 1; pad 2, a key 0.1 s, %u ms, a key 60 ms, 30 ms; tap BACK; hold BACK, pad 2, let go; PLAY; OCT- and OCT+ together 1 s, let go, OCT+; off and on; GLOBE held, key A: %u of %u loops, notice %u\n", ms, loops_there(&back), loops, in.notice); }
    }
    printf("  %u tried, %u steps that did not do it, %u lost, the first at %u ms\n", tried, idle, lost, shortest);
    told("A70: a take thrown away and brought back, by buttons alone: the stored set loads", tried > 20u && !lost);
}

static void a_knob_past_its_loop(void)
{
    static const uint32_t LONG[] = {300, 500, 1000, 1900}, TURN[] = {60, 170, 500, 1100}, REST[] = {0, 130, 300, 480};
    uint32_t lost = 0, tried = 0, idle = 0;
    for (uint32_t l = 0; l < 4u; l++) for (uint32_t t = 0; t < 4u; t++) for (uint32_t r = 0; r < 4u; r++) {
        from_nothing();
        tap_pad(0, 40); tap_key(20, 60); wait(LONG[l]); tap_pad(0, 40); wait(700);
        if (!loop_full(&in.loops.loop[0])) { idle++; continue; }
        for (uint32_t part = 0; part < 2u; part++) { for (uint32_t at = 0; at < TURN[t]; at += 20u) { instrument_turn(&in, K4, at / 200u & 1u ? -300 : 300); wait(20); } if (!part) wait(REST[r]); }
        wait(700);
        for (uint32_t knob = K1; knob <= K2; knob++) { for (uint32_t at = 0; at < 200u; at += 20u) { instrument_turn(&in, knob, 300); wait(20); } wait(700); }
        uint32_t there = moves_there(), length = in.loops.loop[0].content;
        if (!there || !stores_by_hand()) { idle++; continue; }
        power_on(); wait(300);
        int loaded = loads_by_hand();
        tried++;
        if (loaded && moves_there() == there) continue;
        if (lost++ < 3u) printf("  power on, empty: pad 1, a key, %u ms, pad 1 (a loop of %u ticks); K4 for %u ms, rest %u ms, K4 on for as long; K1, K2 for 0.2 s each; PLAY, STORE, off and on, load: %u of %u moves\n", LONG[l], length, TURN[t], REST[r], moves_there(), there);
    }
    printf("  %u tried, %u steps that did not do it, %u lost\n", tried, idle, lost);
    told("A71: a knob turned past the end of its loop, by hand: every move comes back", tried > 40u && !lost);
}

static void a_loop_with_its_own_echo(void)
{
    static const uint32_t OWN[] = {OWN_DELAY, OWN_REVERB}, KNOB[] = {K3, K4};
    uint32_t odd = 0, set = 0;
    for (uint32_t n = 0; n < 2u; n++) {
        from_nothing();
        a_first_loop(1900);
        for (uint32_t at = 0; at < 300u; at += 20u) { instrument_turn(&in, K4, 300); wait(20); }
        wait(700);
        uint32_t moves = moves_there();
        int32_t was = value_at(&in, own_key(0, OWN[n]));
        instrument_pad(&in, 0, 100); wait(60);
        for (uint32_t at = 0; at < 400u; at += 20u) { instrument_turn(&in, KNOB[n], 400); wait(20); }
        instrument_pad(&in, 0, 0);
        wait(700);
        int32_t is = value_at(&in, own_key(0, OWN[n]));
        if (is == was || !stores_by_hand()) { printf("  value %u is not set by hand\n", OWN[n]); continue; }
        set++;
        power_on(); wait(300);
        int loaded = loads_by_hand();
        int32_t back = value_at(&in, own_key(0, OWN[n]));
        if (loaded && back == is && moves_there() == moves) continue;
        odd++;
        printf("  power on, empty: pad 1, notes for 1.9 s, pad 1; K4 for 0.3 s; pad 1 held, K%u for 0.4 s; PLAY, STORE, off and on, load: %d was %d, %u of %u moves\n", KNOB[n] + 1u, back, is, moves_there(), moves);
    }
    told("A73: DELAY and REVERB of one loop, by hand: they come back and cost no move", set == 2u && !odd);
}

int main(void)
{
    a_take_thrown_and_brought_back();
    a_knob_past_its_loop();
    a_loop_with_its_own_echo();
    return wrong != 0;
}
