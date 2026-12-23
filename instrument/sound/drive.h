/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

typedef struct {
    float target, heard, low[2][2], tone[2], power_in, power_out, held, ramp[5], split, lean[2];
    uint8_t folds, fresh;
} snd_drive_t;

static void snd_drive_start(snd_drive_t *d, float clean_below_hertz, int folds)
{
    *d = (snd_drive_t){.held = 1.0f, .fresh = 1, .folds = folds != 0,
                       .split = clean_below_hertz > 0.0f ? 1.0f - snd_pow2(-9.0647f * clean_below_hertz / SND_RATE) : 0.0f};
}

static void snd_drive_heal(snd_drive_t *d)
{
    if (!snd_sound_number(d->target)) d->target = 0.0f;
    d->heard = d->target;
    d->held = d->fresh = 1;
    for (uint32_t i = 0; i < 5; i++) d->ramp[i] = 0.0f;
}

static void snd_drive_set(snd_drive_t *d, int32_t value) { d->target = snd_part_of(value); }

typedef struct { float wet, hot, hard, dark, amount, wet_up, hot_up, hard_up, dark_up, amount_up, before, after, lean, sum; } snd_heat_t;

static inline __attribute__((always_inline)) void snd_drive_side(const snd_drive_t *d, snd_heat_t *h, float *io, float *low, float *tone, uint32_t n, int moving, int split, int torn, int folds)
{
    float wet = h->wet, hot = h->hot, hard = h->hard, dark = h->dark, amount = h->amount, amount_up = h->amount_up, before = h->before, after = h->after;
    float low0 = low[0], low1 = low[1], last = *tone, share = d->split, lean = h->lean, sum = 0.0f;
    const float bias = 0.18f, bias_out = 0.17889714f;
    for (uint32_t i = 0; i < n; i++) {
        if (moving) { wet += h->wet_up; hot += h->hot_up; hard += h->hard_up; dark += h->dark_up; }
        float dry = io[i], high = dry;
        if (split) {
            low0 += share * (dry - low0);
            low1 += share * (low0 - low1);
            high = dry - low1;
        }
        float pushed = high * hot, y = snd_sat(pushed + bias) - bias_out;
        if (torn) {
            float other = folds ? snd_sine((uint32_t)(int32_t)snd_clamp(pushed * (1.0f + 2.0f * hard) * 1025347912.5f, -2.1e9f, 2.1e9f)) : snd_sat(y * 3.0f);
            y += (other - y) * hard;
        }
        last += dark * (y - last);
        before += high * high;
        after += last * last;
        sum += last;
        amount += amount_up;
        if (split) dry += (low1 - dry) * wet;
        else dry -= dry * wet;
        io[i] = dry + (last - lean) * amount;
    }
    low[0] = snd_quiet(low0);
    low[1] = snd_quiet(low1);
    *tone = snd_quiet(last);
    h->before = before;
    h->after = after;
    h->sum = sum;
}

static void snd_drive_block(snd_drive_t *d, float *left, float *right, uint32_t n)
{
    enum { WET, HOT, HARD, DARK, HELD };
    d->heard = snd_near(d->heard, d->target, 0.0045f * (float)n);
    float x = d->heard, over = 1.0f / (float)n;
    if (x <= 0.0f && d->ramp[WET] <= 0.0f) { d->fresh = 1; return; }
    float body = d->folds && x > 0.6f ? 0.6f : x;
    float goal[5] = {snd_clamp(x * 12.0f, 0.0f, 1.0f), snd_pow2(5.5f * body), d->folds ? snd_clamp((x - 0.6f) * 2.5f, 0.0f, 1.0f) : snd_clamp(x * 2.0f - 1.0f, 0.0f, 1.0f),
                     1.0f - 0.5f * x, d->held}, r[5];
    if (d->fresh) {
        d->lean[0] = d->lean[1] = d->tone[0] = d->tone[1] = d->low[0][0] = d->low[0][1] = d->low[1][0] = d->low[1][1] = 0.0f;
        goal[HELD] = d->held = 1.0f / goal[HOT];
        d->power_in = d->power_out = 0.0f;
    }
    int moving = 0;
    for (uint32_t i = 0; i < 5; i++) {
        r[i] = d->fresh ? (i == WET ? 0.0f : goal[i]) : d->ramp[i];
        moving |= i != HELD && r[i] != goal[i];
        d->ramp[i] = goal[i];
    }
    d->fresh = 0;
    int torn = r[HARD] > 0.0f || goal[HARD] > 0.0f;
    snd_heat_t h = {r[WET], r[HOT], r[HARD], r[DARK], r[WET] * r[HELD], (goal[WET] - r[WET]) * over, (goal[HOT] - r[HOT]) * over, (goal[HARD] - r[HARD]) * over,
                    (goal[DARK] - r[DARK]) * over, (goal[WET] * goal[HELD] - r[WET] * r[HELD]) * over, 0.0f, 0.0f, 0.0f, 0.0f};
    for (uint32_t channel = 0; channel < (right ? 2u : 1u); channel++) {
        float *io = channel ? right : left, *low = d->low[channel], *tone = &d->tone[channel];
        h.lean = d->lean[channel];
        if (moving || (torn && d->folds) || (torn && d->split > 0.0f)) snd_drive_side(d, &h, io, low, tone, n, 1, 1, 1, d->folds);
        else if (torn) snd_drive_side(d, &h, io, low, tone, n, 0, 0, 1, 0);
        else if (d->split > 0.0f) snd_drive_side(d, &h, io, low, tone, n, 0, 1, 0, 0);
        else snd_drive_side(d, &h, io, low, tone, n, 0, 0, 0, 0);
        d->lean[channel] = snd_quiet(h.lean + 0.0002f * (h.sum - h.lean * (float)n));
    }
    if (!right) {
        d->low[1][0] = d->low[0][0];
        d->low[1][1] = d->low[0][1];
        d->tone[1] = d->tone[0];
        d->lean[1] = d->lean[0];
        h.before += h.before;
        h.after += h.after;
    }
    float slow = 0.0009f * (float)n;
    d->power_in = snd_quiet(d->power_in + slow * (h.before * over - d->power_in));
    d->power_out = snd_quiet(d->power_out + slow * (h.after * over - d->power_out));
    if (d->power_out > 1e-7f && d->power_in > 1e-8f) d->held += 0.3f * (snd_clamp(snd_root(d->power_in / d->power_out), 0.0f, 1.2f) - d->held);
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
    l->level = snd_clamp(peak > eased ? peak : snd_quiet(eased), 0.0f, 16.0f);
    float goal = l->level > 0.7f ? 0.7f / l->level : 1.0f, gain = snd_clamp(l->reduction, 0.0f, 1.0f), up = (goal - gain) / (float)n;
    if (gain >= 1.0f && goal >= 1.0f && peak <= 0.6f) return;
    l->reduction = goal;
    for (uint32_t i = 0; i < n; i++) {
        gain += up;
        left[i] = snd_ceiling(left[i] * gain);
        right[i] = snd_ceiling(right[i] * gain);
    }
}
