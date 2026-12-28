/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "../live.h"
#include "../stage.h"

enum { BENCH_MS_OF_64_BEATS = 30968 };
static loops_t loops;
static controls_t controls;
static screen_live_t live;
static screen_view_t view;
screen_t screen;
screen_rect_t rect;
uint16_t pixels[SCR_PIXELS];
static int32_t kept[2][BUTTON_COUNT + 1][CONTROL_COUNT];
static uint8_t volume[LOOP_COUNT];
static uint32_t ran;
static route_t route;

void *memset(void *to, int value, size_t bytes) { uint8_t *at = to; while (bytes--) *at++ = (uint8_t)value; return to; }
void *memcpy(void *to, const void *from, size_t bytes) { uint8_t *at = to; const uint8_t *take = from; while (bytes--) *at++ = *take++; return to; }
void *memmove(void *to, const void *from, size_t bytes)
{
    uint8_t *at = to;
    const uint8_t *take = from;
    if (at < take) while (bytes--) *at++ = *take++;
    else while (bytes--) at[bytes] = take[bytes];
    return to;
}

uint64_t __udivdi3(uint64_t whole, uint64_t by)
{
    uint64_t left = 0, times = 0;
    for (int bit = 63; bit >= 0; bit--) {
        left = left << 1 | (whole >> bit & 1u);
        if (left >= by) { left -= by; times |= 1ull << bit; }
    }
    return times;
}

static void silent(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part; (void)note; (void)velocity; (void)pad; }
static uint32_t row(uint32_t hold) { return hold == NO_HOLD ? BUTTON_COUNT : hold; }
static int32_t get(void *self, uint32_t hold, uint32_t control) { return ((int32_t (*)[CONTROL_COUNT])self)[row(hold)][control]; }
static void set(void *self, uint32_t hold, uint32_t control, int32_t value) { ((int32_t (*)[CONTROL_COUNT])self)[row(hold)][control] = value; }
static void hold(void *self, uint32_t button, int on) { (void)self; (void)button; (void)on; }
static void tap(void *self, uint32_t button) { (void)self; (void)button; }
static const provider_t BOTH[2] = {{kept[0], get, set, hold, tap}, {kept[1], get, set, hold, tap}};

static uint32_t bench_ticks(uint32_t ms) { return ms * (64u * TICKS_A_BEAT / 32u) / (BENCH_MS_OF_64_BEATS / 32u); }

static void loop_made(uint32_t pad, uint32_t beats, uint32_t part, uint32_t notes, uint32_t *now)
{
    uint32_t length = beats * TICKS_A_BEAT, every = length / notes;
    loops_record(&loops, pad, *now, 0);
    for (uint32_t i = 0; i < notes; i++) {
        uint32_t note = part == DRUM_PART ? i * 5u % 12u : 40u + i * 7u % 24u;
        loops_note(&loops, part, note, 70u + i * 13u % 50u, *now + i * every);
        loops_note(&loops, part, note, 0, *now + i * every + every / 2u);
    }
    *now += length;
    loops_finish(&loops, *now, 0);
}

void bench_start(uint32_t count)
{
    static const uint8_t PART[8] = {DRUM_PART, 0, 2, 1, 3, 0, DRUM_PART, 2}, BEATS[8] = {4, 8, 16, 8, 32, 16, 8, 4}, NOTES[8] = {16, 12, 8, 14, 6, 24, 32, 4};
    uint32_t now = 0;
    loops_start(&loops, silent, 0);
    for (uint32_t pad = 0; pad < count; pad++) loop_made(pad, BEATS[pad % 8u], PART[pad % 8u], NOTES[pad % 8u], &now);
    loops.top = 0;
    for (uint32_t pad = 0; pad < count; pad++) loops.loop[pad].origin = 0;
    if (count > 3u) loop_mute(&loops, 3, 0);
    for (uint32_t i = 0; i < LOOP_COUNT; i++) volume[i] = 97;
    for (uint32_t side = 0; side < 2u; side++) for (uint32_t button = 0; button <= BUTTON_COUNT; button++) for (uint32_t i = 0; i < CONTROL_COUNT; i++)
        kept[side][button][i] = job_base(job_at(button == BUTTON_COUNT ? PAGE_FIXED : PAGE_OF[button], side, i));
    kept[0][BUTTON_COUNT][K4] = 5200;
    kept[0][BUTTON_COUNT][K1] = kept[1][BUTTON_COUNT][K2] = 4200;
    controls_start(&controls, &BOTH[0], &BOTH[1], 0);
    memset(&view, 0, sizeof view);
    memset(&live, 0, sizeof live);
    live.extra.loop = SCR_NOBODY;
    view.tempo = 1240;
    view.link = SCR_LINK_THERE;
    view.erases = SCR_NOBODY;
    view.sound = "ROUND";
    view.family = "BASS";
    view.flags = "C MINOR";
    view.loud[0] = 80; view.loud[1] = 95; view.loud[2] = 110;
    route_start(&route);
    screen_start(&screen);
    ran = 0;
}

void bench_button(uint32_t button, uint32_t down, uint32_t ms) { controls_button(&controls, button, (int)down, ms); }
void bench_side(uint32_t side) { controls_side(&controls, side); route_far(&route, (int)side); }
void bench_knob(uint32_t knob, uint32_t turn, uint32_t ms) { controls_knob_in(&controls, controls_hold(&controls), knob, (int32_t)turn); screen_touch(&live, knob, ms); }
void bench_lane(uint32_t on)
{
    live.extra.lanes = on ? LANE_MOVE : LANE_NONE;
    live.extra.lane_written = SCREEN_LANE;
    for (uint32_t i = 0; i < SCREEN_LANE; i++) live.extra.lane[i] = (int16_t)(i * 733u % 1024u);
}

void bench_volumes(uint32_t automation, uint32_t loop)
{
    live.extra.automation = (uint8_t)automation;
    live.extra.loop = (uint8_t)loop;
    for (uint32_t i = 0; i < 17u; i++) for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) live.extra.volumes[i][k] = (int16_t)((i + k) % 3u ? 0u : 300u + i * 41u);
}
void bench_take(uint32_t ms) { loops_record(&loops, loops_free_pad(&loops, 0), bench_ticks(ms), 0); loops_note(&loops, 0, 48, 100, bench_ticks(ms)); }

void bench_loops(uint32_t ms)
{
    uint32_t now = bench_ticks(ms);
    if (now != ran) loops_run(&loops, ran, now);
    ran = now;
}

void bench_view(uint32_t ms)
{
    screen_loops(&live, &loops, bench_ticks(ms), ms, 1, volume, &view);
    screen_controls(&live, &controls, ms, &view);
    live.extra.lane_at = (uint8_t)(ms / 16u % 238u);
    screen_route(&route, &view);
}

uint32_t bench_piece(void) { uint32_t drew = (uint32_t)screen_next(&screen, &view, &rect, pixels); return drew | (uint32_t)screen_busy(&screen) << 1; }
