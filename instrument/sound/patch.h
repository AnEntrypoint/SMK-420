/* SPDX-License-Identifier: GPL-3.0-only OR MIT
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>

enum snd_wave { SND_WAVE_SINE, SND_WAVE_DOWN, SND_WAVE_UP, SND_WAVE_SQUARE, SND_WAVE_RANDOM, SND_WAVES };
enum snd_kind { SND_BASS, SND_LEAD, SND_STAB, SND_PAD, SND_KINDS };
enum snd_family { SND_FAMILY_PSY, SND_FAMILY_PSYDUB, SND_FAMILY_ROOTS, SND_FAMILY_DEEP, SND_FAMILIES, SND_FAMILY_PLACES = 4 };
#define SND_HOME(family, place) (1u + (uint32_t)(family) * SND_FAMILY_PLACES + (uint32_t)(place))

typedef struct { float sine, saw, pulse, duty, sub, noise, bite, open; } snd_tone_t;

typedef struct {
    snd_tone_t tone;
    float cutoff, resonance, contour, track;
    float attack, decay, sustain, release;
    float open_attack, open_decay, open_sustain;
    float detune, interval, spread;
    float motion, speed, motion_open, motion_duty, motion_pitch;
    float motion_shape, motion_level, motion_pan, motion_bite, motion_width;
    float ratio, glide, push, level, full;
    float press, strike, puff, bend, bend_time, band;
    float squelch, squelch_time, vary, wander, wander_speed, grow, strum, uneven;
    float vowel, mouth[2], mouth_to[2], mouth_time, motion_mouth, beats, dirt;
    uint8_t kind, width, mono, sync, restart, sub_down, wave;
    uint16_t delay;
} snd_patch_t;
