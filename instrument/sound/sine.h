/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_SINE_BITS = 12 };
#ifndef SND_TABLE
#define SND_TABLE
#endif
SND_TABLE static int16_t snd_sines[(1u << SND_SINE_BITS) + 1u];

enum { SND_TURNS = 137, SND_POLES = 120, SND_POLE_FIRST = 16 };
static float snd_turns[SND_TURNS], snd_pole[SND_POLES][2];

static inline float snd_turns_at(float note)
{
    uint32_t whole = (uint32_t)note;
    float x = (note - (float)whole) * 0.057762265f;
    return snd_turns[whole] * (1.0f + x * (1.0f + x * (0.5f + x * 0.16666667f)));
}

SND_RARE static void snd_sines_start(void)
{
    if (snd_sines[1]) return;
    for (uint32_t i = 0; i <= 1u << SND_SINE_BITS; i++) snd_sines[i] = (int16_t)(int32_t)(snd_sine(i << (32 - SND_SINE_BITS)) * 32767.0f);
    for (uint32_t i = 0; i < SND_TURNS; i++) snd_turns[i] = snd_note_turns((float)i);
    for (uint32_t i = 0; i < SND_POLES; i++) {
        float g = snd_tan(snd_note_turns(snd_clamp((float)(i + SND_POLE_FIRST), 16.0f, 134.0f))) * 1.4568765f;
        snd_pole[i][0] = g / (1.0f + g);
        snd_pole[i][1] = g * 0.7587f / (1.0f + g * 0.7587f);
    }
}

static inline int32_t snd_sine_near(uint32_t phase) { return snd_sines[(phase + (1u << (31 - SND_SINE_BITS))) >> (32 - SND_SINE_BITS)]; }

static inline int32_t snd_sine_of(uint32_t phase)
{
    const int16_t *at = &snd_sines[phase >> (32 - SND_SINE_BITS)];
    int32_t a = at[0], b = at[1];
    return a + ((b - a) * (int32_t)(phase >> (17 - SND_SINE_BITS) & 0x7FFFu) >> 15);
}
