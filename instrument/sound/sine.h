/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_SINE_BITS = 10 };
static int16_t snd_sines[(1u << SND_SINE_BITS) + 1u];

static void snd_sines_start(void)
{
    if (snd_sines[1]) return;
    for (uint32_t i = 0; i <= 1u << SND_SINE_BITS; i++) snd_sines[i] = (int16_t)(int32_t)(snd_sine(i << (32 - SND_SINE_BITS)) * 32767.0f);
}

static inline int32_t snd_sine_of(uint32_t phase)
{
    const int16_t *at = &snd_sines[phase >> (32 - SND_SINE_BITS)];
    int32_t a = at[0], b = at[1];
    return a + ((b - a) * (int32_t)(phase >> (17 - SND_SINE_BITS) & 0x7FFFu) >> 15);
}
