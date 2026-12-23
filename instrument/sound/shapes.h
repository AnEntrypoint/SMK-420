/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum snd_shape { SND_SHAPE_PUMP, SND_SHAPE_GATE, SND_SHAPE_OFFBEAT, SND_SHAPE_GALLOP, SND_SHAPE_TREMOLO, SND_SHAPE_SHORTEN, SND_SHAPE_SWELL, SND_SHAPE_DROPS, SND_SHAPES };
enum { SND_SHAPED_LOOPS = 16, SND_SHAPED = SND_SHAPED_LOOPS + 5, SND_SHAPE_ROUND = 15360, SND_SHAPE_STEP = 240, SND_SHAPE_BEAT = 960, SND_SHAPE_BAR = 3840, SND_SHAPE_EDGE = SND_SHAPE_STEP / 2 };

typedef struct {
    float target[SND_SHAPED][SND_SHAPES], heard[SND_SHAPED][SND_SHAPES], gain[SND_SHAPED];
    uint16_t began[SND_SHAPED];
    uint32_t used, moving;
    uint8_t open[SND_SHAPED];
} snd_shapes_t;

static const float SND_UNSHAPED[SND_SHAPED] = {[0 ... SND_SHAPED - 1] = 1.0f};

static void snd_shapes_start(snd_shapes_t *s)
{
    __builtin_memset(s, 0, sizeof *s);
    for (uint32_t l = 0; l < SND_SHAPED; l++) s->gain[l] = 1.0f;
}

static void snd_shapes_heal(snd_shapes_t *s)
{
    s->moving = (1u << SND_SHAPED) - 1u;
    s->used = s->moving;
    for (uint32_t l = 0; l < SND_SHAPED; l++) {
        for (uint32_t k = 0; k < SND_SHAPES; k++) {
            if (!(s->target[l][k] >= 0.0f && s->target[l][k] <= 1.0f)) s->target[l][k] = 0.0f;
            s->heard[l][k] = s->target[l][k];
        }
        if (!(s->gain[l] >= 0.0f && s->gain[l] <= 1.0f)) s->gain[l] = 1.0f;
    }
}

static void snd_shape_set(snd_shapes_t *s, uint32_t loop, uint32_t shape, int32_t value)
{
    if (loop >= SND_SHAPED || shape >= SND_SHAPES) return;
    s->target[loop][shape] = snd_part_of(value);
    s->moving |= 1u << loop;
    if (value > 0) s->used |= 1u << loop;
}

static void snd_shape_hand(snd_shapes_t *s, uint32_t from, uint32_t to, uint32_t place)
{
    if (from >= SND_SHAPED || to >= SND_SHAPED) return;
    for (uint32_t k = 0; k < SND_SHAPES; k++) { s->target[to][k] = s->target[from][k]; s->heard[to][k] = s->heard[from][k]; }
    s->began[to] = (uint16_t)((s->began[from] + place) % SND_SHAPE_ROUND);
    s->gain[to] = s->gain[from];
    s->open[to] = s->open[from];
    s->used = (s->used & ~(1u << to)) | (s->used >> from & 1u) << to;
    s->moving |= 1u << to;
}

static inline float snd_shape_soft(float x) { return x * x * (3.0f - 2.0f * x); }
static inline float snd_shape_wave(float turns)
{
    float x = turns - (float)(int32_t)turns;
    return 1.0f - snd_shape_soft(x < 0.5f ? 2.0f * x : 2.0f - 2.0f * x);
}
static inline float snd_shape_most(float x) { return x < 1.0f ? x : 1.0f; }

static float snd_shape_raw(const float *x, uint32_t open, uint32_t whole, float rest)
{
    if (whole >= SND_SHAPE_ROUND) whole %= SND_SHAPE_ROUND;
    uint32_t slice = whole * 34953u >> 23, of_beat = slice & 3u;
    float gain = 1.0f, step = ((float)(whole - slice * SND_SHAPE_STEP) + rest) * (1.0f / SND_SHAPE_STEP), beat = ((float)of_beat + step) * 0.25f;
    if (open >> SND_SHAPE_PUMP & 1u) {
        float back = beat / (0.2f + 0.7f * x[SND_SHAPE_PUMP]);
        if (back < 1.0f) gain *= 1.0f - snd_shape_most(1.7f * x[SND_SHAPE_PUMP]) * (1.0f - snd_shape_soft(back));
    }
    if (open >> SND_SHAPE_GATE & 1u) {
        float hard = x[SND_SHAPE_GATE], open = snd_shape_wave(step);
        open += ((step < 0.5f ? 1.0f : 0.0f) - open) * hard;
        gain *= 1.0f - snd_shape_most(2.0f * hard) * (1.0f - open);
    }
    if (open >> SND_SHAPE_OFFBEAT & 1u && of_beat < 2u) gain *= 1.0f - snd_clamp(2.0f * x[SND_SHAPE_OFFBEAT] - (float)of_beat, 0.0f, 1.0f);
    if (open >> SND_SHAPE_GALLOP & 1u) {
        static const float quieter[4] = {0.0f, 0.65f, 0.4f, 0.0f};
        float deep = 2.0f * x[SND_SHAPE_GALLOP];
        gain *= 1.0f - (of_beat ? quieter[of_beat] * snd_clamp(deep - 1.0f, 0.0f, 1.0f) : snd_shape_most(deep));
    }
    if (open >> SND_SHAPE_TREMOLO & 1u) {
        float fast = snd_clamp(4.2f * x[SND_SHAPE_TREMOLO] - 1.2f, 0.0f, 3.0f);
        uint32_t rate = (uint32_t)fast;
        float turns = ((float)(slice & 7u) + step) * 0.125f * (float)(1u << rate), share = fast - (float)rate, wave = snd_shape_wave(turns);
        if (share > 0.0f) wave += (snd_shape_wave(2.0f * turns) - wave) * share;
        gain *= 1.0f - snd_shape_most(4.0f * x[SND_SHAPE_TREMOLO]) * (1.0f - wave);
    }
    if (open >> SND_SHAPE_SHORTEN & 1u) {
        float left = 1.0f / (1.0f + 32.0f * x[SND_SHAPE_SHORTEN] * x[SND_SHAPE_SHORTEN] * x[SND_SHAPE_SHORTEN] * step);
        left *= left;
        gain *= left * left;
    }
    if (open >> SND_SHAPE_SWELL & 1u) {
        float deep = 2.0f * x[SND_SHAPE_SWELL], bar = ((float)(slice & 15u) + step) * 0.0625f, up = beat * beat;
        if (deep > 1.0f) up += (bar * bar - up) * (deep - 1.0f);
        gain *= 1.0f - snd_shape_most(deep) * (1.0f - up);
    }
    if (open >> SND_SHAPE_DROPS & 1u) {
        uint32_t chance = (slice + 1u) * 2654435761u;
        chance = (chance ^ chance >> 15) * 0x85EBCA6Bu;
        chance = (chance ^ chance >> 13) * 0xC2B2AE35u;
        chance ^= chance >> 16;
        float stays = (float)(chance >> 16) * (1.0f / 65536.0f) * (slice & 15u ? 1.0f : 0.3f) + (slice & 15u ? 0.12f : 0.8f);
        gain *= 1.0f - snd_clamp(8.0f * (1.12f * x[SND_SHAPE_DROPS] - stays), 0.0f, 1.0f);
    }
    return gain;
}

static float snd_shape_at(const float *x, uint32_t open, float place, float length, float ticks, uint32_t began)
{
    if (place >= length) place -= length;
    uint32_t whole = (uint32_t)place, at = whole + began;
    if (at >= SND_SHAPE_ROUND) at %= SND_SHAPE_ROUND;
    float rest = place - (float)whole, edge = 2.0f * ticks, left = (float)(((at * 34953u >> 22) + 1u) * SND_SHAPE_EDGE - at) - rest, gain = snd_shape_raw(x, open, at, rest);
    int ends = length - place < left;
    if (ends) left = length - place;
    if (left >= edge) return gain;
    float then = snd_shape_raw(x, open, ends || !(place + left < length) ? began : at + (uint32_t)(left + rest + 0.5f), 0.0f);
    return then + (gain - then) * left * (1.0f / edge);
}

static void snd_shape_move(snd_shapes_t *s, uint32_t loop)
{
    uint32_t open = 0, moving = 0;
    float *heard = s->heard[loop], *target = s->target[loop];
    for (uint32_t k = 0; k < SND_SHAPES; k++) {
        heard[k] = snd_near(heard[k], target[k], 0.0045f * SND_BLOCK);
        moving |= heard[k] != target[k];
        open |= (uint32_t)(heard[k] > 0.0f) << k;
    }
    s->open[loop] = (uint8_t)open;
    if (moving) return;
    s->moving &= ~(1u << loop);
    if (!open) { s->used &= ~(1u << loop); s->gain[loop] = 1.0f; }
}

static void snd_shape_step(snd_shapes_t *s, uint32_t loop, float place, float length, float ticks)
{
    if (loop >= SND_SHAPED || !(s->used >> loop & 1u) || !(length > 0.0f)) return;
    if (s->moving >> loop & 1u) snd_shape_move(s, loop);
    if (s->open[loop]) s->gain[loop] = snd_shape_at(s->heard[loop], s->open[loop], place + ticks, length, ticks, s->began[loop]);
}
