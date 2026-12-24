/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "hands.h"
#include "lines_sound.h"
static void tap(uint32_t button, uint32_t ms) { press(button); wait(ms); let(button); wait(40); }
static void tap_pad(uint32_t pad, uint32_t ms) { instrument_pad(&in, pad, 100); wait(ms); instrument_pad(&in, pad, 0); }
static void tap_key(uint32_t key, uint32_t ms) { instrument_key(&in, key, 100); wait(ms); instrument_key(&in, key, 0); }
static int stands(void) { if (!in.loops.stopped) tap(PLAY, 40); wait(3000); return in.loops.stopped != 0; }
static int stores_by_hand(void)
{
    if (!stands()) { printf("  the loops do not stop\n"); return 0; }
    press(OCTAVE_DOWN); wait(10); press(OCTAVE_UP);
    wait(STORE_HOLD_MS + 60u);
    let(OCTAVE_DOWN); let(OCTAVE_UP); wait(60);
    if (in.store.state != STORE_OPEN) { printf("  STORE does not open\n"); return 0; }
    press(OCTAVE_UP); wait(40); let(OCTAVE_UP);
    for (uint32_t n = 0; n < 4000u && in.store.state == STORE_WRITES; n++) turn();
    if (in.store.state != STORE_DONE) { printf("  STORE does not take the set, state %u\n", in.store.state); return 0; }
    wait(STORE_TOLD_MS + 200u);
    return 1;
}
static int loads_by_hand(void)
{
    in.notice = SAYS_NOTHING;
    press(GLOBE); wait(HOLD_MS + 70u);
    tap_key(LOW_A, 60);
    let(GLOBE);
    for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
    int loaded = in.notice == SAYS_LOADED;
    wait(200);
    return loaded;
}
static uint32_t loops_there(uint32_t *notes)
{
    uint32_t full = 0;
    *notes = 0;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&in.loops.loop[pad])) { full++; *notes += in.loops.chain[in.loops.loop[pad].chain].count; }
    return full;
}
static uint32_t moves_there(void) { uint32_t on = 0; for (uint32_t n = 0; n < LINE_COUNT; n++) on += in.lines.line[n].state == LINE_ON && line_runs(&in.lines.line[n]); return on; }
static void a_first_loop(uint32_t ms) { tap_pad(0, 40); for (uint32_t at = 0; at + 200u < ms; at += 450u) { tap_key(20, 120); wait(ms - at < 330u ? ms - at : 330u); } tap_pad(0, 40); wait(700); }
