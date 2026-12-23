/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_PULSES = 10, SND_PULSE_BASE = 3, SND_MODS = 9, SND_MOD_BASE = 2, SND_OCTAVE = 2048 };
static const float SND_PULSE_BEATS[SND_PULSES] = {4.0f, 2.0f, 1.3333333f, 1.0f, 0.6666667f, 0.5f, 0.3333333f, 0.25f, 0.1666667f, 0.125f};
static const float SND_MOD_BEATS[SND_MODS] = {32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f};

typedef struct { float gate, pump, chop, gate_heard, pump_heard; uint8_t pulse; } snd_pulse_t;

static void snd_pulse_start(snd_pulse_t *p) { *p = (snd_pulse_t){.gate_heard = 1.0f, .pump_heard = 1.0f, .pulse = SND_PULSE_BASE}; }
static void snd_pulse_set(snd_pulse_t *p, int32_t value)
{
    float both = snd_two_sided(value);
    p->gate = both < 0.0f ? -both : 0.0f;
    p->pump = both > 0.0f ? both : 0.0f;
}

static inline float snd_part_of_beat(float position, float beats) { float x = position / beats; return x - (float)(int32_t)x; }

static void snd_pulse_gate(snd_pulse_t *p, float position, float *left, float *right, uint32_t n)
{
    float open = 1.0f;
    if (p->gate > 0.0f && snd_part_of_beat(position, SND_PULSE_BEATS[p->pulse]) >= 0.5f) open = 1.0f - p->gate;
    if (p->chop > 0.0f && snd_part_of_beat(position, 0.25f) >= 0.5f) open = 0.0f;
    float g = p->gate_heard;
    if (g >= 1.0f && open >= 1.0f) return;
    for (uint32_t i = 0; i < n; i++) { g += 0.012f * (open - g); left[i] *= g; right[i] *= g; }
    p->gate_heard = open >= 1.0f && g > 0.9999f ? 1.0f : snd_quiet(g);
}

static void snd_pulse_pump(snd_pulse_t *p, float position, float *left, float *right, uint32_t n)
{
    float x = snd_clamp(snd_part_of_beat(position, SND_PULSE_BEATS[p->pulse]) * 1.25f, 0.0f, 1.0f);
    float open = 1.0f - p->pump * (1.0f - x * x * (3.0f - 2.0f * x)), g = p->pump_heard;
    if (g >= 1.0f && open >= 1.0f) return;
    for (uint32_t i = 0; i < n; i++) { g += 0.004f * (open - g); left[i] *= g; right[i] *= g; }
    p->pump_heard = open >= 1.0f && g > 0.9999f ? 1.0f : snd_quiet(g);
}

typedef struct { int16_t memory[SND_OCTAVE]; uint32_t at, turn; float low, deep[2]; } snd_octave_t;

static void snd_octave_block(snd_octave_t *o, const float *left, const float *right, float *up, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        o->low += 0.5f * (0.5f * (left[i] + right[i]) - o->low);
        o->deep[0] += 0.02f * (o->low - o->deep[0]);
        float thin = o->low - o->deep[0];
        o->deep[1] += 0.02f * (thin - o->deep[1]);
        o->memory[o->at] = (int16_t)(int32_t)(snd_clamp(thin - o->deep[1], -1.9f, 1.9f) * 16384.0f);
        float sum = 0.0f;
        for (uint32_t head = 0; head < 2; head++) {
            uint32_t gone = (o->turn + head * (SND_OCTAVE / 2u)) & (SND_OCTAVE - 1u), behind = SND_OCTAVE - 1u - gone;
            float window = snd_sine(gone * (0x80000000u / SND_OCTAVE));
            sum += window * window * (float)o->memory[(o->at - behind) & (SND_OCTAVE - 1u)];
        }
        up[i] = sum * (1.0f / 16384.0f);
        o->at = (o->at + 1u) & (SND_OCTAVE - 1u);
        o->turn++;
    }
    o->low = snd_quiet(o->low);
    o->deep[0] = snd_quiet(o->deep[0]);
    o->deep[1] = snd_quiet(o->deep[1]);
}
