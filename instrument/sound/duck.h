/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

typedef struct { float depth, length, gain, from, at; uint8_t moving; } snd_duck_t;

static void snd_duck_start(snd_duck_t *d) { *d = (snd_duck_t){.length = 0.3f, .gain = 1.0f, .from = 1.0f}; }
static void snd_duck_set(snd_duck_t *d, int32_t value) { d->depth = snd_part_of(value); }
static void snd_duck_length(snd_duck_t *d, float seconds) { d->length = snd_clamp(seconds, 0.05f, 4.0f); }
static void snd_duck_hit(snd_duck_t *d) { d->from = d->gain; d->at = 0.0f; d->moving = 1; }

static void snd_duck_step(snd_duck_t *d, uint32_t n)
{
    float floor = 1.0f - d->depth, fall = 0.010f, x;
    if (d->moving) {
        d->at += (float)n * (1.0f / SND_RATE);
        if (d->at < fall) {
            x = d->at / fall;
            d->gain = d->from + ((floor < d->from ? floor : d->from) - d->from) * x * x * (3.0f - 2.0f * x);
        } else {
            x = snd_clamp((d->at - fall) / d->length, 0.0f, 1.0f);
            d->gain = snd_near(d->gain, floor + d->depth * x * x * (3.0f - 2.0f * x), 0.4f);
            if (x >= 1.0f && d->gain > 0.9999f) { d->gain = 1.0f; d->moving = 0; }
        }
    }
}

static void snd_duck_apply(const snd_duck_t *d, float was, float depth_share, float *left, float *right, uint32_t n)
{
    float gain = 1.0f + (was - 1.0f) * depth_share, up = ((d->gain - was) * depth_share) / (float)n;
    if (gain >= 1.0f && up == 0.0f) return;
    for (uint32_t i = 0; i < n; i++) { gain += up; left[i] *= gain; right[i] *= gain; }
}

static void snd_duck_block(snd_duck_t *d, float depth_share, float *left, float *right, uint32_t n)
{
    float was = d->gain;
    snd_duck_step(d, n);
    snd_duck_apply(d, was, depth_share, left, right, n);
}
