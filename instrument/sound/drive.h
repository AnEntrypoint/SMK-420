/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "sine.h"

enum { SND_CURVE = 512, SND_CURVE_STEP = 32 };

typedef struct {
    float target, heard, low[2][2], tone[2], power_in, power_out, held, ramp[5], split, lean[2];
    uint8_t folds, fresh;
    uint16_t made;
    float shape, curve[SND_CURVE + 1];
} snd_drive_t;

static void snd_drive_start(snd_drive_t *d, float clean_below_hertz, int folds)
{
    snd_sines_start();
    __builtin_memset(d, 0, sizeof *d);
    d->held = 1.0f;
    d->fresh = 1;
    d->folds = folds != 0;
    d->split = clean_below_hertz > 0.0f ? 1.0f - snd_pow2(-9.0647f * clean_below_hertz / SND_RATE) : 0.0f;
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

enum { SND_TORN_NOT, SND_TORN_FLAT, SND_TORN_FOLDED };
typedef struct { float wet, hot, hard, dark, amount, low0, low1, last, before, after, sum; } snd_glow_t;

static inline __attribute__((always_inline)) float snd_drive_step(snd_glow_t *g, const snd_heat_t *h, float dry, float share, int moving, int split, int torn, int counted)
{
    const float bias = 0.18f, bias_out = 0.17889714f;
    if (moving) { g->wet += h->wet_up; g->hot += h->hot_up; g->hard += h->hard_up; g->dark += h->dark_up; }
    float high = dry;
    if (split) {
        g->low0 += share * (dry - g->low0);
        g->low1 += share * (g->low0 - g->low1);
        high = dry - g->low1;
    }
    float pushed = high * g->hot, y = snd_sat(pushed + bias) - bias_out;
    if (torn) {
        float other = torn == SND_TORN_FOLDED ? (float)snd_sine_of((uint32_t)(int32_t)snd_clamp(pushed * (1.0f + 2.0f * g->hard) * 1025347912.5f, -2.1e9f, 2.1e9f)) * (1.0f / 32767.0f) : snd_sat(y * 3.0f);
        y += (other - y) * g->hard;
    }
    g->last += g->dark * (y - g->last);
    if (counted) {
        g->before += high * high;
        g->after += g->last * g->last;
        g->sum += g->last;
    }
    g->amount += h->amount_up;
    if (split) dry += (g->low1 - dry) * g->wet;
    else dry -= dry * g->wet;
    return dry + (g->last - h->lean) * g->amount;
}

static inline float snd_drive_curve(float pushed, float hard, int folds)
{
    const float bias = 0.18f, bias_out = 0.17889714f;
    float y = snd_sat(pushed + bias) - bias_out;
    if (hard <= 0.0f) return y;
    float other = folds ? (float)snd_sine_of((uint32_t)(int32_t)snd_clamp(pushed * (1.0f + 2.0f * hard) * 1025347912.5f, -2.1e9f, 2.1e9f)) * (1.0f / 32767.0f) : snd_sat(y * 3.0f);
    return y + (other - y) * hard;
}

static void snd_drive_ahead(snd_drive_t *d, float x, float hard)
{
    if (d->shape != x) { d->shape = x; d->made = 0; }
    if (d->made > SND_CURVE) return;
    uint32_t end = d->made + SND_CURVE_STEP;
    if (end > SND_CURVE + 1u) end = SND_CURVE + 1u;
    for (uint32_t i = d->made; i < end; i++) d->curve[i] = snd_drive_curve(((float)(int32_t)i - (float)(SND_CURVE / 2)) * (2.112f / (float)(SND_CURVE / 2)), hard, d->folds);
    d->made = (uint16_t)end;
}

static inline __attribute__((always_inline)) void snd_drive_drawn(const float *curve, float share, snd_heat_t *h, float *io, float *low, float *tone, uint32_t n, int split)
{
    float scale = h->hot * ((float)(SND_CURVE / 2) / 2.112f), dark = h->dark, amount = h->amount, amount_up = h->amount_up, lean = h->lean;
    float low0 = low[0], low1 = low[1], last = *tone, before = h->before, after = h->after, sum = 0.0f, scaled = scale * scale;
    before *= scaled;
    SND_TWO
    for (uint32_t i = 0; i < n; i++) {
        float dry = io[i], high = dry;
        if (split) {
            low0 += share * (dry - low0);
            low1 += share * (low0 - low1);
            high = dry - low1;
        }
        high *= scale;
        float at = snd_clamp(high, -255.99f, 255.99f) + (float)(SND_CURVE / 2);
        int32_t place = (int32_t)at;
        const float *near = &curve[place];
        float one = near[0];
        last += dark * (one + (near[1] - one) * (at - (float)place) - last);
        if (!(i & 1u)) {
            before += high * high;
            after += last * last;
            sum += last;
        }
        amount += amount_up;
        float wet = (last - lean) * amount;
        io[i] = split ? low1 + wet : wet;
    }
    low[0] = snd_quiet(low0);
    low[1] = snd_quiet(low1);
    *tone = snd_quiet(last);
    h->before = before / scaled;
    h->after = after;
    h->sum = sum;
}

static inline __attribute__((always_inline)) void snd_drive_side(float share, snd_heat_t *h, float *io, float *low, float *tone, uint32_t n, int moving, int split, int torn)
{
    snd_glow_t g = {h->wet, h->hot, h->hard, h->dark, h->amount, low[0], low[1], *tone, h->before, h->after, 0.0f};
    uint32_t i = 0;
    for (; i + 1u < n; i += 2u) {
        io[i] = snd_drive_step(&g, h, io[i], share, moving, split, torn, 1);
        io[i + 1u] = snd_drive_step(&g, h, io[i + 1u], share, moving, split, torn, 0);
    }
    if (i < n) io[i] = snd_drive_step(&g, h, io[i], share, moving, split, torn, 1);
    low[0] = snd_quiet(g.low0);
    low[1] = snd_quiet(g.low1);
    *tone = snd_quiet(g.last);
    h->before = g.before;
    h->after = g.after;
    h->sum = g.sum;
}

static void snd_drive_steps(snd_drive_t *d, float *left, float *right, uint32_t n, uint32_t thin)
{
    enum { WET, HOT, HARD, DARK, HELD };
    float time = (float)(n * thin), x = d->heard = snd_near(d->heard, d->target, 0.0045f * time), over = 1.0f / (float)n;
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
    float share = thin == 2u ? d->split * (2.0f - d->split) : d->split;
    if (thin == 2u) { r[DARK] *= 2.0f - r[DARK]; goal[DARK] *= 2.0f - goal[DARK]; }
    float heard = 1.0f / (float)((n + 1u) / 2u);
    int torn = r[HARD] > 0.0f || goal[HARD] > 0.0f;
    snd_heat_t h = {r[WET], r[HOT], r[HARD], r[DARK], r[WET] * r[HELD], (goal[WET] - r[WET]) * over, (goal[HOT] - r[HOT]) * over, (goal[HARD] - r[HARD]) * over,
                    (goal[DARK] - r[DARK]) * over, (goal[WET] * goal[HELD] - r[WET] * r[HELD]) * over, 0.0f, 0.0f, 0.0f, 0.0f};
    if (moving) d->made = 0;
    else snd_drive_ahead(d, x, goal[HARD]);
    int drawn = d->made > SND_CURVE && r[WET] == 1.0f;
    for (uint32_t channel = 0; channel < (right ? 2u : 1u); channel++) {
        float *io = channel ? right : left, *low = d->low[channel], *tone = &d->tone[channel];
        h.lean = d->lean[channel];
        if (drawn && d->split > 0.0f) snd_drive_drawn(d->curve, share, &h, io, low, tone, n, 1);
        else if (drawn) snd_drive_drawn(d->curve, share, &h, io, low, tone, n, 0);
        else if (moving && d->folds) snd_drive_side(share, &h, io, low, tone, n, 1, 1, SND_TORN_FOLDED);
        else if (moving) snd_drive_side(share, &h, io, low, tone, n, 1, 1, SND_TORN_FLAT);
        else if (torn && d->folds) snd_drive_side(share, &h, io, low, tone, n, 0, 1, SND_TORN_FOLDED);
        else if (d->split > 0.0f && torn) snd_drive_side(share, &h, io, low, tone, n, 0, 1, SND_TORN_FLAT);
        else if (d->split > 0.0f) snd_drive_side(share, &h, io, low, tone, n, 0, 1, SND_TORN_NOT);
        else if (torn) snd_drive_side(share, &h, io, low, tone, n, 0, 0, SND_TORN_FLAT);
        else snd_drive_side(share, &h, io, low, tone, n, 0, 0, SND_TORN_NOT);
        d->lean[channel] = snd_quiet(h.lean + 0.0002f * time * (h.sum * heard - h.lean));
    }
    if (!right) {
        d->low[1][0] = d->low[0][0];
        d->low[1][1] = d->low[0][1];
        d->tone[1] = d->tone[0];
        d->lean[1] = d->lean[0];
        h.before += h.before;
        h.after += h.after;
    }
    float slow = 0.0009f * time;
    d->power_in = snd_quiet(d->power_in + slow * (h.before * heard - d->power_in));
    d->power_out = snd_quiet(d->power_out + slow * (h.after * heard - d->power_out));
    if (d->power_out > 1e-7f && d->power_in > 1e-8f) d->held += 0.3f * (snd_clamp(snd_root(d->power_in / d->power_out), 0.0f, 1.2f) - d->held);
}

static void snd_drive_block(snd_drive_t *d, float *left, float *right, uint32_t n) { snd_drive_steps(d, left, right, n, 1); }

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
