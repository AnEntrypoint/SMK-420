/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower
 * The ladder is modelled on FMini-1's, by Guilherme Ruppert, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Its calibration is the CA-72 project's (github.com/idlefoundry/ca-72), GPL-3.0-or-later */
#pragma once
#include "fast.h"

enum { SND_POLES = 120, SND_POLE_FIRST = 16 };
static float snd_pole[SND_POLES][2];

typedef struct { float stage[4], lag, moving[5], pole, lag_pole, input, loop; } snd_ladder_t;

SND_RARE static void snd_poles_start(void)
{
    if (snd_pole[0][0] != 0.0f) return;
    for (uint32_t i = 0; i < SND_POLES; i++) {
        float g = snd_tan(snd_note_turns(snd_clamp((float)(i + SND_POLE_FIRST), 16.0f, 134.0f))) * 1.4568765f;
        snd_pole[i][0] = g / (1.0f + g);
        snd_pole[i][1] = g * 0.7587f / (1.0f + g * 0.7587f);
    }
}

#define SND_LADDER_UNIT 0.42190046f

static inline float snd_sat_low(float x) { return x - x * x * x; }

static inline float snd_sat_in(float x)
{
    x = snd_clamp(x, -1.875f * SND_LADDER_UNIT, 1.875f * SND_LADDER_UNIT);
    float z = x * x;
    return x - x * z * (1.0653350f - z * 0.5107221f);
}

static inline __attribute__((always_inline)) float snd_ladder_steps(snd_ladder_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up, float band, float band_up, int banded)
{
    enum { POLE, LAG, INPUT, LOOP, SPAN = 8 };
    const float bias = 0.0457764f * SND_LADDER_UNIT, bias_out = 0.0457582f * SND_LADDER_UNIT;
    float now[4] = {v->pole, v->lag_pole, v->input, v->loop}, share = 0.5f * (float)SPAN / (float)n, y4 = 0.0f, v1 = 0.0f, v2 = 0.0f, v3 = 0.0f, v4 = 0.0f, v5 = 0.0f;
    float s0 = v->stage[0] + bias_out, s1 = v->stage[1] + bias_out, s2 = v->stage[2] + bias_out, s3 = v->stage[3] + bias_out, lag = v->lag + bias_out;
    float up[4];
    amp *= 1.0f / SND_LADDER_UNIT;
    amp_up *= 1.0f / SND_LADDER_UNIT;
    for (uint32_t c = 0; c < 4; c++) {
        up[c] = (goal[c] - now[c]) * share;
        now[c] += up[c];
        up[c] += up[c];
    }
    uint32_t spans = (n == SND_BLOCK ? SND_BLOCK : SND_BLOCK / 2) / SPAN;
    for (;;) {
        spans = SND_SEEN(spans);
        if (spans > SND_BLOCK / SPAN) spans = SND_BLOCK / SPAN;
        if (!spans) break;
        float a = now[POLE], b = now[LAG], gain = now[INPUT] * SND_LADDER_UNIT, loop = now[LOOP], a2 = a * a, twice = b + b;
        float back = loop * b * (1.0f - a), kept = loop * (1.0f - b), still = bias + bias_out * (kept + loop * b * (1.0f - a2 * a2));
        SND_FOUR
        for (uint32_t i = 0;;) {
            i = SND_SEEN(i);
            if (i >= SPAN) break;
            float x = in[i] * gain - back * (s3 + a * (s2 + a * (s1 + a * s0))) - kept * lag + still;
            v1 = a * (snd_sat_in(x) - s0);
            float y1 = v1 + s0;
            s0 = y1 + v1;
            v2 = a * (snd_sat_low(y1) - s1);
            float y2 = v2 + s1;
            s1 = y2 + v2;
            v3 = a * (snd_sat_low(y2) - s2);
            float y3 = v3 + s2;
            s2 = y3 + v3;
            v4 = a * (snd_sat_low(y3) - s3);
            y4 = v4 + s3;
            s3 = y4 + v4;
            v5 = twice * (y4 - lag);
            lag += v5;
            amp += amp_up;
            if (banded == 2) band += band_up;
            if (banded) y4 = (y4 - bias_out + band * (3.0f * (y2 - y3 - y3 + y4) - y4 + bias_out)) * amp;
            else y4 = (y4 - bias_out) * amp;
            to[i] += y4;
            i++;
        }
        in += SPAN;
        to += SPAN;
        for (uint32_t c = 0; c < 4; c++) now[c] += up[c];
        spans--;
    }
    v->stage[0] = snd_quiet(s0 - bias_out);
    v->stage[1] = snd_quiet(s1 - bias_out);
    v->stage[2] = snd_quiet(s2 - bias_out);
    v->stage[3] = snd_quiet(s3 - bias_out);
    v->lag = snd_quiet(lag - bias_out);
    v->moving[0] = v1;
    v->moving[1] = v2;
    v->moving[2] = v3;
    v->moving[3] = v4;
    v->moving[4] = 0.5f * v5;
    v->pole = goal[POLE];
    v->lag_pole = goal[LAG];
    v->input = goal[INPUT];
    v->loop = goal[LOOP];
    return y4;
}

static float snd_ladder_band(snd_ladder_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up, float band) { return snd_ladder_steps(v, in, to, n, goal, amp, amp_up, band, 0.0f, 1); }
static __attribute__((noinline)) float snd_ladder_glide(snd_ladder_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up, float from, float band)
{
    float up = (band - from) / (float)n;
    return snd_ladder_steps(v, in, to, n, goal, amp, amp_up, from, up, 2);
}
static float snd_ladder(snd_ladder_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up) { return snd_ladder_steps(v, in, to, n, goal, amp, amp_up, 0.0f, 0.0f, 0); }

static void snd_resonant(float pushed, float r, float *loop, float *push, float *trim)
{
    float x = r < 0.9f ? r * (1.0f / 0.9f) : 1.0f, turns = 2.86f * x * (1.6f - 0.6f * x) + (r > 0.9f ? (r - 0.9f) * 6.0f : 0.0f);
    *loop = turns;
    *push = 0.25f * pushed * (1.0f + 0.55f * turns);
    *trim = 4.0f / (pushed * (1.0f + 0.18f * turns));
}
