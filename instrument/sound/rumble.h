/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower
 * The rumble is modelled on DUB-1's (github.com/sbegueria/fm1-dub), GPL-3.0-only */
#pragma once
#include "fast.h"

#define SND_RUMBLES 1

typedef struct {
    float follow, build, low[3], high[2], peak, down, from, to, sum, amount, heard;
    uint32_t count, seed;
} snd_rumble_t;

static void snd_rumble_start(snd_rumble_t *r) { r->seed = 0x2545F491u; }

SND_RARE static void snd_rumble_heal(snd_rumble_t *r)
{
    r->amount = r->heard = snd_sound_number(r->amount) ? r->amount : 0.0f;
    r->follow = r->build = r->peak = r->down = r->from = r->to = r->sum = r->low[0] = r->low[1] = r->low[2] = r->high[0] = r->high[1] = 0.0f;
}

static void snd_rumble_block(snd_rumble_t *r, const float *kick, float *out, uint32_t n)
{
    r->heard = snd_near(r->heard, r->amount, 0.0045f * (float)n);
    if (r->heard <= 0.0f) return;
    float gain = r->heard * 60.0f;
    uint32_t counted = r->count & 15u;
    for (uint32_t i = 0; i < n && i < SND_BLOCK;) {
        uint32_t span = 16u - counted < n - i ? 16u - counted : n - i;
        float up = (r->to - r->from) * 0.0625f * gain, at = r->from * gain + up * (float)counted, sum = r->sum;
        r->count = counted + span;
        for (; span && i < SND_BLOCK; span--, i++) {
            float x = kick[i];
            sum += snd_abs(x);
            out[i] += at;
            at += up;
        }
        r->sum = sum;
        if (r->count < 16u) break;
        r->count = counted = 0;
        float x = r->sum * 0.0625f;
        r->sum = 0.0f;
        r->follow = r->follow * 0.99928f + x * 0.00072f;
        r->build += (r->follow - r->build) * 0.01f;
        r->low[0] += 0.1667f * (snd_noise(&r->seed) - r->low[0]);
        r->low[1] += 0.1667f * (r->low[0] - r->low[1]);
        r->low[2] += 0.1667f * (r->low[1] - r->low[2]);
        r->high[0] += 0.0704f * (r->low[2] - r->high[0]);
        r->high[1] += 0.0704f * (r->low[2] - r->high[0] - r->high[1]);
        r->peak = x > r->peak * 0.99982f ? x : r->peak * 0.99982f;
        float strike = r->peak > 1e-6f ? x / r->peak : 0.0f;
        r->down = strike > r->down * 0.99855f ? strike : r->down * 0.99855f;
        r->from = r->to;
        r->to = (r->low[2] - r->high[0] - r->high[1]) * r->build * (1.0f - 0.9f * r->down);
    }
    r->follow = r->follow < 1e-7f ? 0.0f : r->follow;
    r->build = r->build < 1e-7f ? 0.0f : r->build;
    r->peak = r->peak < 1e-7f ? 0.0f : r->peak;
}
