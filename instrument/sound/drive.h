/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

typedef struct {
    float target, heard, low[2][2], tone[2], power_in, power_out, held, ramp[5], split;
    uint8_t folds, fresh;
} snd_drive_t;

static void snd_drive_start(snd_drive_t *d, float clean_below_hertz, int folds)
{
    *d = (snd_drive_t){.held = 1.0f, .fresh = 1, .folds = folds != 0,
                       .split = clean_below_hertz > 0.0f ? 1.0f - snd_pow2(-9.0647f * clean_below_hertz / SND_RATE) : 0.0f};
}

static void snd_drive_set(snd_drive_t *d, int32_t value) { d->target = snd_part_of(value); }

static void snd_drive_block(snd_drive_t *d, float *left, float *right, uint32_t n)
{
    enum { WET, HOT, HARD, DARK, HELD };
    d->heard = snd_near(d->heard, d->target, 0.0045f * (float)n);
    float x = d->heard, over = 1.0f / (float)n;
    if (x <= 0.0f && d->ramp[WET] <= 0.0f) { d->fresh = 1; return; }
    float body = d->folds && x > 0.6f ? 0.6f : x;
    float goal[5] = {snd_clamp(x * 12.0f, 0.0f, 1.0f), snd_pow2(5.5f * body), d->folds ? snd_clamp((x - 0.6f) * 2.5f, 0.0f, 1.0f) : snd_clamp(x * 2.0f - 1.0f, 0.0f, 1.0f),
                     1.0f - 0.5f * x, d->held}, r[5], up[5];
    if (d->fresh) {
        d->tone[0] = d->tone[1] = d->low[0][0] = d->low[0][1] = d->low[1][0] = d->low[1][1] = 0.0f;
        goal[HELD] = d->held = 1.0f / goal[HOT];
        d->power_in = d->power_out = 0.0f;
    }
    for (uint32_t i = 0; i < 5; i++) {
        r[i] = d->fresh ? (i == WET ? 0.0f : goal[i]) : d->ramp[i];
        up[i] = (goal[i] - r[i]) * over;
        d->ramp[i] = goal[i];
    }
    d->fresh = 0;
    float before = 0.0f, after = 0.0f, bias_out = snd_sat(0.18f);
    for (uint32_t i = 0; i < n; i++) {
        for (uint32_t c = 0; c < 5; c++) r[c] += up[c];
        for (uint32_t channel = 0; channel < 2; channel++) {
            float *io = channel ? right : left, *low = d->low[channel], dry = io[i];
            low[0] += d->split * (dry - low[0]);
            low[1] += d->split * (low[0] - low[1]);
            float high = dry - low[1], pushed = high * r[HOT];
            float warm = snd_sat(pushed + 0.18f) - bias_out, torn;
            if (d->folds) torn = snd_sine((uint32_t)(int32_t)snd_clamp(pushed * (1.0f + 2.0f * r[HARD]) * 683565275.0f * 1.5f, -2.1e9f, 2.1e9f));
            else torn = snd_sat(warm * 3.0f);
            float y = warm + (torn - warm) * r[HARD];
            d->tone[channel] += r[DARK] * (y - d->tone[channel]);
            y = d->tone[channel];
            before += high * high;
            after += y * y;
            io[i] = dry + (low[1] + y * r[HELD] - dry) * r[WET];
        }
    }
    float slow = 0.0009f * (float)n;
    d->power_in = snd_quiet(d->power_in + slow * (before * over - d->power_in));
    d->power_out = snd_quiet(d->power_out + slow * (after * over - d->power_out));
    if (d->power_out > 1e-7f && d->power_in > 1e-8f) d->held += 0.3f * (snd_clamp(snd_root(d->power_in / d->power_out), 0.0f, 1.2f) - d->held);
    for (uint32_t c = 0; c < 2; c++) { d->tone[c] = snd_quiet(d->tone[c]); d->low[c][0] = snd_quiet(d->low[c][0]); d->low[c][1] = snd_quiet(d->low[c][1]); }
}

typedef struct { float level, reduction; } snd_limiter_t;

static void snd_limiter_start(snd_limiter_t *l) { *l = (snd_limiter_t){.level = 0.0f, .reduction = 1.0f}; }

static inline float snd_ceiling(float x)
{
    float size = snd_abs(x);
    if (size <= 0.6f) return x;
    float soft = 0.6f + 0.28f * snd_sat((size - 0.6f) * 3.5714286f);
    return x < 0.0f ? -soft : soft;
}

static void snd_limiter_block(snd_limiter_t *l, float *left, float *right, uint32_t n)
{
    float peak = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        float a = snd_abs(left[i]), b = snd_abs(right[i]);
        if (a > peak) peak = a;
        if (b > peak) peak = b;
    }
    float eased = l->level * snd_fall(1.0f, n);
    l->level = peak > eased ? peak : snd_quiet(eased);
    float goal = l->level > 0.7f ? 0.7f / l->level : 1.0f, gain = l->reduction, up = (goal - gain) / (float)n;
    l->reduction = goal;
    for (uint32_t i = 0; i < n; i++) {
        gain += up;
        left[i] = snd_ceiling(left[i] * gain);
        right[i] = snd_ceiling(right[i] * gain);
    }
}
