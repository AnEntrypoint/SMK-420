/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

typedef struct {
    float position, heard, target_resonance, resonance, wet, coefficient[8], state[2][4];
    float down, up, trim;
    int8_t side;
} snd_filter_t;

static float snd_octaves(float ratio)
{
    snd_bits_t b = {.f = ratio};
    float sum = (float)((int32_t)(b.u >> 23) - 127), bit = 0.5f;
    b.u = (b.u & 0x7FFFFFu) | 0x3F800000u;
    for (uint32_t i = 0; i < 16; i++, bit *= 0.5f) {
        b.f *= b.f;
        if (b.f >= 2.0f) { b.f *= 0.5f; sum += bit; }
    }
    return sum;
}

static void snd_filter_start(snd_filter_t *f, float floor_hertz, float ceiling_hertz)
{
    *f = (snd_filter_t){.down = snd_octaves(floor_hertz * (1.0f / 18000.0f)), .up = snd_octaves(ceiling_hertz * 0.05f), .trim = 1.0f};
}

static void snd_filter_set(snd_filter_t *f, int32_t value) { f->position = snd_two_sided(value); }
static void snd_filter_resonance(snd_filter_t *f, int32_t value) { f->target_resonance = snd_part_of(value); }

static void snd_filter_block(snd_filter_t *f, float *left, float *right, uint32_t n)
{
    f->heard += snd_clamp(snd_near(f->heard, f->position, 0.0045f * (float)n) - f->heard, -0.02f, 0.02f);
    f->resonance = snd_near(f->resonance, f->target_resonance, 0.0045f * (float)n);
    float size = snd_abs(f->heard), wet = snd_clamp(size * 25.0f - 1.0f, 0.0f, 1.0f);
    if (wet <= 0.0f && f->wet <= 0.0f) {
        f->side = 0;
        for (uint32_t i = 0; i < 4; i++) f->state[0][i] = f->state[1][i] = 0.0f;
        return;
    }
    int8_t side = f->heard < 0.0f ? -1 : 1;
    int fresh = f->side != side;
    f->side = side;
    float hertz = side < 0 ? 18000.0f * snd_pow2(f->down * size)
                           : 20.0f * snd_pow2(f->up * size);
    float g = snd_tan(snd_clamp(hertz * (1.0f / SND_RATE), 1e-5f, 0.45f)), r = f->resonance, peaked = r < 0.9f ? r * 1.1111f : 1.0f;
    float k0 = 1.848f, k1 = 0.765f * (1.0f - peaked * (1.9f - 0.94f * peaked)) - (r > 0.9f ? (r - 0.9f) * 1.0f : 0.0f);
    float a = 1.0f / (1.0f + g * (g + k0)), b = 1.0f / (1.0f + g * (g + k1));
    float goal[8] = {a, g * a, g * g * a, k0, b, g * b, g * g * b, k1}, c[8], up[8], over = 1.0f / (float)n;
    float trim = 1.0f / (1.0f + 0.45f * peaked);
    for (uint32_t i = 0; i < 8; i++) {
        c[i] = fresh ? goal[i] : f->coefficient[i];
        up[i] = (goal[i] - c[i]) * over;
        f->coefficient[i] = goal[i];
    }
    float gain = fresh ? trim : f->trim, gain_up = (trim - gain) * over, mix = fresh ? 0.0f : f->wet, mix_up = (wet - mix) * over;
    float *l = f->state[0], *q = f->state[1];
    for (uint32_t i = 0; i < n; i++) {
        for (uint32_t j = 0; j < 8; j++) c[j] += up[j];
        gain += gain_up;
        mix += mix_up;
        for (uint32_t channel = 0; channel < 2; channel++) {
            float *s = channel ? q : l, *io = channel ? right : left, x = io[i];
            float v3 = x - s[1], v1 = c[0] * s[0] + c[1] * v3, v2 = s[1] + c[1] * s[0] + c[2] * v3;
            s[0] = 2.0f * v1 - s[0];
            s[1] = 2.0f * v2 - s[1];
            float y = side < 0 ? v2 : x - c[3] * v1 - v2;
            v3 = y - s[3];
            v1 = c[4] * s[2] + c[5] * v3;
            v2 = s[3] + c[5] * s[2] + c[6] * v3;
            s[2] = 4.0f * snd_sat(0.25f * (2.0f * v1 - s[2]));
            s[3] = snd_clamp(2.0f * v2 - s[3], -8.0f, 8.0f);
            y = side < 0 ? v2 : y - c[7] * v1 - v2;
            io[i] = x + (y * gain - x) * mix;
        }
    }
    f->trim = trim;
    f->wet = wet;
    for (uint32_t i = 0; i < 4; i++) { l[i] = snd_quiet(l[i]); q[i] = snd_quiet(q[i]); }
}

typedef struct { float target, heard, low[2][2], cut; uint8_t thrown; } snd_send_t;

static void snd_send_start(snd_send_t *s, float cut_hertz)
{
    *s = (snd_send_t){.cut = cut_hertz > 0.0f ? 1.0f - snd_pow2(-9.0647f * cut_hertz / SND_RATE) : 0.0f};
}
static void snd_send_set(snd_send_t *s, int32_t value) { s->target = snd_part_of(value) * snd_part_of(value); }

static void snd_send_block(snd_send_t *s, const float *left, const float *right, float *to_left, float *to_right, uint32_t n)
{
    float now = snd_near(s->heard, s->thrown ? 1.0f : s->target, 0.0045f * (float)n), gain = s->heard, up = (now - gain) / (float)n;
    s->heard = now;
    if (gain <= 0.0f && now <= 0.0f && s->cut <= 0.0f) return;
    for (uint32_t i = 0; i < n; i++) {
        gain += up;
        for (uint32_t channel = 0; channel < 2; channel++) {
            float x = channel ? right[i] : left[i], *low = s->low[channel];
            low[0] += s->cut * (x - low[0]);
            x -= low[0];
            low[1] += s->cut * (x - low[1]);
            x -= low[1];
            if (channel) to_right[i] += x * gain; else to_left[i] += x * gain;
        }
    }
    for (uint32_t channel = 0; channel < 2; channel++) for (uint32_t i = 0; i < 2; i++) s->low[channel][i] = snd_quiet(s->low[channel][i]);
}
