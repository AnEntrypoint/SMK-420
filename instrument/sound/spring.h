/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

#ifdef __GNUC__
typedef float __attribute__((may_alias)) snd_coil_t;
#else
typedef float snd_coil_t;
#endif

enum { SND_SPRINGS = 2, SND_COILS = 40, SND_SPRING_LINE = 512, SND_SPRING_FLOATS = SND_SPRINGS * (SND_COILS + SND_SPRING_LINE) };
static const uint16_t SND_SPRING_LENGTH[SND_SPRINGS] = {367, 461};
static const float SND_SPRING_BEND = 0.55f, SND_SPRING_RATE = 11025.0f;

typedef struct {
    float low[SND_SPRINGS], deep[SND_SPRINGS], last[SND_SPRINGS], dark[SND_SPRINGS], crash, crash_fall, thud;
    uint32_t at, seed;
} snd_spring_t;

static void snd_spring_start(snd_spring_t *s) { *s = (snd_spring_t){.seed = 12345u, .crash_fall = 0.9f}; }

static void snd_spring_strike(snd_spring_t *s, int32_t value)
{
    float hard = snd_part_of(value);
    s->crash = 0.45f * hard * hard + 0.12f * hard;
    s->thud = 0.55f * hard;
    s->crash_fall = 0.93f + 0.05f * hard;
}

static inline snd_coil_t *snd_spring_memory(int16_t *memory) { return (snd_coil_t *)(void *)(((uintptr_t)memory + 3u) & ~(uintptr_t)3u); }

static void snd_coils(snd_coil_t *coil, float *x)
{
    const float a = SND_SPRING_BEND;
    for (uint32_t part = 0; SND_SEEN(part) < 2; part++) {
        float x0 = x[4u * part], x1 = x[4u * part + 1u], x2 = x[4u * part + 2u], x3 = x[4u * part + 3u];
        SND_TWO
        for (uint32_t c = 0; c < SND_COILS; c++) {
            float s = coil[c];
            float w0 = x0 - a * s, w1 = x1 - a * w0, w2 = x2 - a * w1, w3 = x3 - a * w2;
            x0 = s + a * w0;
            x1 = w0 + a * w1;
            x2 = w1 + a * w2;
            x3 = w2 + a * w3;
            coil[c] = w3;
        }
        x[4u * part] = x0; x[4u * part + 1u] = x1; x[4u * part + 2u] = x2; x[4u * part + 3u] = x3;
    }
}

static void snd_spring_steps(snd_spring_t *s, int16_t *memory, const float *in, const float *wide, float *left, float *right, float tail, float damp, int frozen, uint32_t n)
{
    enum { STEPS = 8 };
    snd_coil_t *floats = snd_spring_memory(memory);
    float fed[2][STEPS], out[2][STEPS];
    uint32_t steps = n / 2u;
    if (steps != STEPS) { for (uint32_t i = 0; i < n; i++) left[i] = right[i] = 0.0f; return; }
    float crash = s->crash, fall = s->crash_fall, thud = s->thud;
    for (uint32_t i = 0; i < STEPS; i++) {
        float mid = in[2u * i] + in[2u * i + 1u], side = wide[2u * i] + wide[2u * i + 1u], struck = crash * snd_noise(&s->seed) + thud;
        crash *= fall;
        thud *= 0.8f;
        fed[0][i] = 0.5f * (mid - side) + struck;
        fed[1][i] = 0.5f * (mid + side) - struck;
    }
    s->crash = snd_quiet(crash);
    s->thud = snd_quiet(thud);
    for (uint32_t k = 0; SND_SEEN(k) < SND_SPRINGS; k++) {
        uint32_t length = SND_SPRING_LENGTH[k], end = SND_SPRING_LINE - 1u;
        snd_coil_t *coil = floats + k * (SND_COILS + SND_SPRING_LINE), *line = coil + SND_COILS;
        float back = frozen ? 0.985f : snd_clamp(snd_pow2(-9.96578f * ((float)length + 0.6f * (float)SND_COILS) / (SND_SPRING_RATE * tail)), 0.0f, 0.93f);
        float low = s->low[k], deep = s->deep[k], dark = s->dark[k], x[STEPS];
        if (k) back = -back;
        for (uint32_t i = 0; i < STEPS; i++) {
            float heard = line[(s->at + i - length) & end];
            out[k][i] = heard;
            low += damp * (heard - low);
            deep += 0.05f * (low - deep);
            x[i] = (frozen ? 0.0f : fed[k][i]) + back * (low - deep);
        }
        snd_coils(coil, x);
        for (uint32_t i = 0; i < STEPS; i++) {
            dark += 0.8f * (snd_sat(x[i]) - dark);
            line[(s->at + i) & end] = dark;
        }
        s->low[k] = snd_quiet(low);
        s->deep[k] = snd_quiet(deep);
        s->dark[k] = snd_quiet(dark);
    }
    s->at = (s->at + STEPS) & (SND_SPRING_LINE - 1u);
    float was0 = s->last[0], was1 = s->last[1];
    for (uint32_t i = 0; i < STEPS; i++) {
        float a = 1.7f * out[0][i] + 0.6f * out[1][i], b = 1.7f * out[1][i] + 0.6f * out[0][i];
        left[2u * i] = 0.5f * (was0 + a);
        left[2u * i + 1u] = a;
        right[2u * i] = 0.5f * (was1 + b);
        right[2u * i + 1u] = b;
        was0 = a;
        was1 = b;
    }
    s->last[0] = was0;
    s->last[1] = was1;
}
