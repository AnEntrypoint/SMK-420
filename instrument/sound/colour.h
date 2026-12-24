/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_COMB = 256 };

typedef struct {
    float target, heard, stage[2][4], back[2], sway[2], hold[2], count, crush, crush_heard;
    uint32_t phase, at, filled;
    int16_t comb[SND_COMB];
    uint8_t thin;
} snd_colour_t;

static void snd_colour_start(snd_colour_t *c) { *c = (snd_colour_t){.count = 1.0f, .thin = 1}; }
static void snd_colour_heal(snd_colour_t *c)
{
    if (!snd_sound_number(c->target)) c->target = 0.0f;
    if (!snd_sound_number(c->crush)) c->crush = 0.0f;
    c->heard = c->crush_heard = 0.0f;
    c->count = 1.0f;
    c->filled = 0;
    for (uint32_t k = 0; k < 2; k++) {
        c->back[k] = c->sway[k] = c->hold[k] = 0.0f;
        for (uint32_t i = 0; i < 4; i++) c->stage[k][i] = 0.0f;
    }
}

static void snd_colour_set(snd_colour_t *c, int32_t value) { c->target = snd_two_sided(value); }
static void snd_colour_crush(snd_colour_t *c, int32_t value) { c->crush = snd_part_of(value) * snd_part_of(value); }

static void snd_crush_block(snd_colour_t *c, float *left, float *right, uint32_t n)
{
    float was = c->crush_heard, x = snd_near(was, c->crush, 0.0045f * (float)n);
    c->crush_heard = x;
    if (x <= 0.0f && was <= 0.0f) { c->count = 1.0f; return; }
    float pace = snd_pow2(-4.5f * x), steps = snd_pow2(11.0f - 7.5f * x), size = 1.0f / steps, over = 1.0f / (float)n;
    float wet = snd_clamp(was * 20.0f, 0.0f, 1.0f), up = (snd_clamp(x * 20.0f, 0.0f, 1.0f) - wet) * over;
    for (uint32_t i = 0; i < n; i++) {
        c->count += pace;
        wet += up;
        if (c->count >= 1.0f) {
            c->count -= 1.0f;
            float l = snd_clamp(left[i], -8.0f, 8.0f) * steps, r = snd_clamp(right[i], -8.0f, 8.0f) * steps;
            c->hold[0] = (float)(int32_t)(l < 0.0f ? l - 0.5f : l + 0.5f) * size;
            c->hold[1] = (float)(int32_t)(r < 0.0f ? r - 0.5f : r + 0.5f) * size;
        }
        left[i] += (c->hold[0] - left[i]) * wet;
        right[i] += (c->hold[1] - right[i]) * wet;
    }
}

static void snd_colour_comb(snd_colour_t *c, uint32_t thin)
{
    int16_t *comb = c->comb;
    uint32_t last = c->at - 1u, end = SND_COMB - 1u;
    if (thin == 2u) for (uint32_t i = 0; i < SND_COMB / 2u; i++) comb[(last - i) & end] = comb[(last - 2u * i) & end];
    else for (uint32_t i = SND_COMB / 2u; i--;) {
        int32_t one = comb[(last - i) & end], two = comb[(last - i - 1u) & end];
        comb[(last - 2u * i - 1u) & end] = (int16_t)((one + two) / 2);
        comb[(last - 2u * i) & end] = (int16_t)one;
    }
}

static inline int snd_colour_rests(const snd_colour_t *c) { return c->heard == 0.0f && c->target == 0.0f; }

static void snd_colour_steps(snd_colour_t *c, float *left, float *right, float hertz, uint32_t n, uint32_t thin)
{
    if (!snd_sound_number(c->heard)) c->heard = 0.0f;
    float was = c->heard, x = was + snd_clamp(snd_near(was, c->target, 0.0045f * (float)(n * thin)) - was, -0.05f, 0.05f);
    int turned = c->thin != thin;
    c->thin = (uint8_t)thin;
    if ((was < 0.0f && x > 0.0f) || (was > 0.0f && x < 0.0f)) x = 0.0f;
    c->heard = x;
    c->phase += snd_step(hertz * (1.0f / SND_RATE)) * n * thin;
    float over = 1.0f / (float)n, amount = snd_abs(was), up = (snd_abs(x) - amount) * over;
    if (was <= 0.0f && x <= 0.0f) {
        if (was >= 0.0f && x >= 0.0f) {
            for (uint32_t i = 0; i < 4; i++) c->stage[0][i] = c->stage[1][i] = 0.0f;
            c->back[0] = c->back[1] = 0.0f;
            c->filled = 0;
            return;
        }
        c->filled = 0;
        float g = snd_tan(snd_note_turns(74.0f + 24.0f * snd_sine(c->phase)) * (float)thin), goal = (1.0f - g) / (1.0f + g), *s = c->stage[0];
        float own = snd_tan(snd_note_turns(62.0f + 20.0f * snd_sine(c->phase + 0x40000000u)) * (float)thin), own_goal = (1.0f - own) / (1.0f + own);
        if (turned && c->sway[0] < 0.999f && c->sway[1] < 0.999f) {
            float scale = (1.0f - c->sway[0]) / (1.0f - goal);
            for (uint32_t m = 0; m < 4; m++) s[m] *= scale;
            c->stage[1][0] *= (1.0f - c->sway[1]) / (1.0f - own_goal);
        }
        float second = turned || c->sway[1] > 1.0f ? own_goal : c->sway[1], second_up = (own_goal - second) * over;
        float pole = turned || c->sway[0] > 1.0f ? goal : c->sway[0], pole_up = (goal - pole) * over, wet = 0.8f * amount, wet_up = 0.8f * up, fed = 0.55f * amount;
        float s0 = s[0], s1 = s[1], s2 = s[2], s3 = s[3], s4 = c->stage[1][0], back = c->back[0];
        c->sway[0] = goal;
        c->sway[1] = own_goal;
        SND_TWO
        for (uint32_t i = 0; i < n; i++) {
            float l = left[i], r = right[i], y = 0.5f * (l + r) + fed * back;
            pole += pole_up;
            second += second_up;
            wet += wet_up;
            float v0 = y + pole * s0;
            y = s0 - pole * v0;
            s0 = v0;
            float v1 = y + pole * s1;
            y = s1 - pole * v1;
            s1 = v1;
            float v2 = y + pole * s2;
            y = s2 - pole * v2;
            s2 = v2;
            float v3 = y + pole * s3;
            y = s3 - pole * v3;
            s3 = v3;
            back = snd_sat(y);
            float v4 = y + second * s4, other = s4 - second * v4;
            s4 = v4;
            left[i] = l + wet * y;
            right[i] = r + wet * other;
        }
        s[0] = snd_quiet(s0);
        s[1] = snd_quiet(s1);
        s[2] = snd_quiet(s2);
        s[3] = snd_quiet(s3);
        c->stage[1][0] = snd_quiet(s4);
        c->back[0] = snd_quiet(back);
        return;
    }
    if (turned) snd_colour_comb(c, thin);
    if (c->filled < SND_COMB) {
        c->heard = 0.0f;
        c->filled += n * thin;
        for (uint32_t i = 0; i < n; i++) {
            c->comb[c->at] = (int16_t)(int32_t)snd_clamp(4096.0f * (left[i] + right[i]), -32767.0f, 32767.0f);
            c->at = (c->at + 1u) & (SND_COMB - 1u);
        }
        return;
    }
    float d[2], d_up[2], fed = 0.7f * amount;
    for (uint32_t k = 0; k < 2; k++) {
        float goal = 12.0f + 105.0f * (1.0f + snd_sine(c->phase + k * 0x30000000u)), pace = thin == 2u ? 0.5f : 1.0f;
        d[k] = (c->sway[k] < 10.0f ? goal : c->sway[k]) * pace;
        d_up[k] = (goal * pace - d[k]) * over;
        c->sway[k] = goal;
    }
    for (uint32_t i = 0; i < n; i++) {
        amount += up;
        float y[2];
        for (uint32_t k = 0; k < 2; k++) {
            d[k] += d_up[k];
            uint32_t whole = (uint32_t)d[k];
            float near_one = (float)c->comb[(c->at - whole) & (SND_COMB - 1u)], far_one = (float)c->comb[(c->at - whole - 1u) & (SND_COMB - 1u)];
            y[k] = (near_one + (far_one - near_one) * (d[k] - (float)whole)) * (1.0f / 8192.0f);
        }
        float in = snd_clamp((0.5f * (left[i] + right[i]) + fed * snd_sat(y[0])) * 8192.0f, -32767.0f, 32767.0f);
        c->comb[c->at] = (int16_t)(int32_t)in;
        c->at = (c->at + 1u) & (SND_COMB - 1u);
        left[i] += amount * 0.7f * y[0];
        right[i] += amount * 0.7f * y[1];
    }
}

static void snd_colour_block(snd_colour_t *c, float *left, float *right, float hertz, uint32_t n) { snd_colour_steps(c, left, right, hertz, n, 1); }
