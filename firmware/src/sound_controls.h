/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>

enum { SOUND_TOP = 16383, SOUND_MIDDLE = 8192, SOUND_TRACKS = 4 };

enum sound_control {
    SOUND_REVERB, SOUND_DELAY, SOUND_TIME, SOUND_FILTER,
    SOUND_RESONANCE, SOUND_DRIVE, SOUND_PITCH, SOUND_SHAPE,
    SOUND_TAIL, SOUND_FEEDBACK, SOUND_FEEL, SOUND_SLOPE,
    SOUND_WOBBLE, SOUND_TONE, SOUND_WARBLE, SOUND_WOBBLE_RATE,
    SOUND_DUCK, SOUND_DUCK_LENGTH,
    SOUND_CONTROLS
};

static void sound_set(uint32_t track, uint32_t control, uint32_t value);
static uint32_t sound_get(uint32_t track, uint32_t control);
static uint32_t sound_base(uint32_t track, uint32_t control);
static int sound_is_shared(uint32_t control);
static void sound_bass(uint32_t track, int on);
static void sound_all_to_base(void);
static uint32_t sound_delay_longest_ms(void);
