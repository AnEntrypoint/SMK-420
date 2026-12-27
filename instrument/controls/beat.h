/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { BEAT_TICKS = 960, BAR_TICKS = 4 * BEAT_TICKS, BPM_LOWEST = 40000, BPM_HIGHEST = 240000, LATE_COUNT = 16, STEER_MOST = 20000, STEER_SECONDS = 2 };

typedef struct {
    uint64_t at, step, plain;
    uint32_t bpm, far_bpm, bar;
    int64_t slewed;
    int32_t late[LATE_COUNT], steer;
    uint8_t lates, late_at, follows, moved;
} beat_t;

static uint64_t beat_step(uint32_t bpm) { return long_divided(((uint64_t)bpm * 34u << 32) + 46875000u, 93750000u); }

static void beat_speed(beat_t *b)
{
    uint32_t bpm = b->follows ? b->far_bpm : b->bpm;
    uint64_t step = b->plain = beat_step(bpm);
    b->step = b->follows ? step + (uint64_t)((int64_t)long_divided(step, 1000000u) * b->steer) : step;
}

static void beat_tempo(beat_t *b, uint32_t bpm)
{
    b->bpm = bpm < BPM_LOWEST ? BPM_LOWEST : bpm > BPM_HIGHEST ? BPM_HIGHEST : bpm;
    beat_speed(b);
}

static void beat_start(beat_t *b) { *b = (beat_t){.at = (uint64_t)BAR_TICKS << 32, .bar = BAR_TICKS}; beat_tempo(b, 120000); }
static uint32_t beat_now(const beat_t *b) { return (uint32_t)(b->at >> 32); }

static int32_t beat_apart(int32_t ticks)
{
    ticks %= BAR_TICKS;
    return ticks >= BAR_TICKS / 2 ? ticks - BAR_TICKS : ticks < -BAR_TICKS / 2 ? ticks + BAR_TICKS : ticks;
}

static uint32_t beat_run(beat_t *b, uint32_t frames)
{
    b->at += b->step * frames;
    if ((int32_t)(beat_now(b) - b->bar) >= 1 << 20) b->bar += (beat_now(b) - b->bar) / BAR_TICKS * BAR_TICKS;
    if (b->follows) b->slewed += (int64_t)(b->step - b->plain) * frames;
    return beat_now(b);
}

static void beat_heard(beat_t *b, uint32_t bpm, uint32_t beat_1024, int may_jump)
{
    if (bpm < BPM_LOWEST || bpm > BPM_HIGHEST) return;
    if (!b->follows || bpm != b->far_bpm) { b->lates = b->late_at = 0; b->slewed = 0; }
    b->follows = 1;
    b->far_bpm = b->bpm = bpm;
    int32_t late = beat_apart((int32_t)(beat_now(b) - b->bar) % BAR_TICKS - (int32_t)(beat_1024 % 4096u * 15u / 16u));
    int steps = 0;
    if (may_jump && !b->lates) {
        b->at -= (uint64_t)(int64_t)late << 32;
        late = 0;
        b->moved = 0;
    }
    if (b->lates) {
        int32_t moved = beat_apart(late - (int32_t)(b->slewed >> 32) - b->late[(b->late_at + LATE_COUNT - 1u) % LATE_COUNT]);
        if ((uint32_t)(moved < 0 ? -moved : moved) > bpm * 21u / 4000u) { b->lates = b->late_at = 0; b->moved = 1; steps = 1; }
    }
    b->late[b->late_at] = late - (int32_t)(b->slewed >> 32);
    b->late_at = (uint8_t)((b->late_at + 1u) % LATE_COUNT);
    if (b->lates < LATE_COUNT) b->lates++;
    int32_t least = b->late[0];
    for (uint32_t i = 1; i < b->lates; i++) if (beat_apart(b->late[i] - least) < 0) least = b->late[i];
    int32_t away = beat_apart(least + (int32_t)(b->slewed >> 32));
    if (may_jump && b->moved && (!steps || late < -(int32_t)(bpm * 21u / 4000u))) {
        b->at -= (uint64_t)(int64_t)away << 32;
        for (uint32_t i = 0; i < b->lates; i++) b->late[i] -= away;
        away = 0;
        b->moved = 0;
    }
    int64_t steer = (int64_t)long_divided((uint64_t)(away < 0 ? -away : away) * 60000000000u, bpm * BEAT_TICKS * STEER_SECONDS);
    if (away > 0) steer = -steer;
    b->steer = steer > STEER_MOST ? STEER_MOST : steer < -STEER_MOST ? -STEER_MOST : (int32_t)steer;
    beat_speed(b);
}

static void beat_top_at(beat_t *b, uint32_t tick)
{
    uint32_t now = beat_now(b);
    while ((int32_t)(tick - now) > 0) tick -= BAR_TICKS;
    b->bar = tick;
    b->lates = b->late_at = b->moved = 0;
    b->slewed = 0;
}

static void beat_alone(beat_t *b) { b->follows = 0; b->steer = 0; beat_speed(b); }
