/* SPDX-License-Identifier: GPL-3.0-only OR MIT
 * Copyright (C) 2026 lanmower */
#pragma once
#include "drums.h"

static const char SND_KIT_NAME[SND_KITS][13] = {"TECHNO", "PSYTRANCE", "DUB", "BROKEN", "PERCUSSIVE", "PSYDUB", SND_PASSED_KIT_NAME};
static const uint16_t SND_KIT_NUMBER[SND_KITS] = {1, 2, 3, 4, 5, 6, SND_PASSED_KIT_NUMBER};
static const uint8_t SND_KIT_HOME[SND_KITS] = {0, 0, 0, 0, 0, 0, SND_PASSED_KIT_HOME};
static const uint8_t SND_KIT_LOOK[SND_KITS][3] = {{0}, {0}, {0}, {0}, {0}, {0}, SND_PASSED_KIT_LOOK};
static const uint16_t SND_KIT_START[SND_KITS][2] = {{0}, {0}, {0}, {0}, {0}, {0}, SND_PASSED_KIT_START};
static const uint16_t SND_KIT_ECHO[SND_KITS][3] = {{0}, {0}, {0}, {0}, {0}, {0}, SND_PASSED_KIT_ECHO};
static const uint16_t SND_KIT_SPRING[SND_KITS][2] = {{0}, {0}, {0}, {0}, {0}, {0}, SND_PASSED_KIT_SPRING};
static const snd_drum_t SND_KIT[SND_KITS][SND_DRUMS] = {
    {
        [SND_KICK] = {.note = 31.0f, .drop = 3.2f, .drop_time = 0.09f, .snap = 9.0f, .hold = 0.6f, .decay = 0.55f, .tone = 1.0f, .push = 1.4f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.525f},
        [SND_RIM] = {.note = 69.0f, .drop_time = 0.05f, .snap = 1.5f, .decay = 0.045f, .tone = 0.7f, .push = 1.6f, .click = 0.3f, .ring = 0.5f, .ratio = 1.62f, .noise = 0.5f, .air = 92.0f, .air_width = 0.8f, .air_decay = 0.03f, .side = 0.18f, .level = 0.771f},
        [SND_SNARE] = {.note = 55.0f, .drop = 0.5f, .drop_time = 0.05f, .snap = 1.0f, .decay = 0.16f, .tone = 0.55f, .push = 1.2f, .click = 0.2f, .ratio = 1.0f, .noise = 0.8f, .air = 88.0f, .air_width = 1.2f, .air_high = 0.4f, .air_decay = 0.22f, .level = 0.805f},
        [SND_CLAP] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.6f, .air = 84.0f, .air_width = 0.7f, .air_high = 0.1f, .air_decay = 0.28f, .bursts = 3.0f, .side = 0.0f, .level = 1.045f},
        [SND_KICK_SHORT] = {.note = 36.0f, .drop = 4.0f, .drop_time = 0.07f, .snap = 6.0f, .hold = 0.3f, .decay = 0.2f, .tone = 1.0f, .push = 1.8f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.594f},
        [SND_LOW_PERC] = {.note = 50.0f, .drop = 0.4f, .drop_time = 0.08f, .snap = 1.0f, .decay = 0.24f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.25f, .ratio = 1.5f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = -0.28f, .level = 0.395f},
        [SND_CLOSED_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.8f, .noise = 1.0f, .air = 116.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.06f, .side = 0.18f, .level = 0.513f},
        [SND_HIGH_PERC] = {.note = 74.0f, .drop = 0.2f, .drop_time = 0.03f, .snap = 0.5f, .decay = 0.14f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.4f, .ratio = 2.76f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = 0.35f, .level = 0.327f},
        [SND_SHAKER] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 113.0f, .air_width = 0.9f, .air_high = 0.35f, .air_decay = 0.09f, .side = -0.28f, .level = 0.522f},
        [SND_TOM] = {.note = 43.0f, .drop = 0.9f, .drop_time = 0.12f, .snap = 1.0f, .hold = 0.1f, .decay = 0.38f, .tone = 1.0f, .push = 1.2f, .ratio = 1.0f, .noise = 0.08f, .air = 80.0f, .air_width = 1.2f, .air_decay = 0.08f, .side = 0.18f, .level = 0.374f},
        [SND_OPEN_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.8f, .noise = 1.0f, .air = 115.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.42f, .side = -0.15f, .level = 0.274f},
        [SND_RIDE] = {.note = 67.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.95f, .noise = 1.0f, .air = 117.0f, .air_width = 0.8f, .air_high = 0.75f, .air_decay = 1.1f, .side = -0.15f, .level = 0.151f},
    },
    {
        [SND_KICK] = {.note = 33.0f, .drop = 6.0f, .drop_time = 0.09f, .snap = 18.0f, .hold = 0.35f, .decay = 0.3f, .tone = 1.0f, .push = 1.45f, .click = 0.6f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.643f},
        [SND_RIM] = {.note = 69.0f, .drop_time = 0.05f, .snap = 1.5f, .decay = 0.045f, .tone = 0.7f, .push = 1.6f, .click = 0.3f, .ring = 0.5f, .ratio = 1.62f, .noise = 0.5f, .air = 92.0f, .air_width = 0.8f, .air_decay = 0.03f, .side = 0.18f, .level = 0.771f},
        [SND_SNARE] = {.note = 60.0f, .drop = 0.5f, .drop_time = 0.05f, .snap = 1.0f, .decay = 0.1f, .tone = 0.55f, .push = 1.2f, .click = 0.2f, .ratio = 1.0f, .noise = 0.8f, .air = 94.0f, .air_width = 1.2f, .air_high = 0.4f, .air_decay = 0.16f, .level = 0.953f},
        [SND_CLAP] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.6f, .air = 86.0f, .air_width = 0.7f, .air_high = 0.1f, .air_decay = 0.2f, .bursts = 3.0f, .side = 0.0f, .level = 1.136f},
        [SND_KICK_SHORT] = {.note = 36.0f, .drop = 4.0f, .drop_time = 0.07f, .snap = 6.0f, .hold = 0.3f, .decay = 0.2f, .tone = 1.0f, .push = 1.8f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.594f},
        [SND_LOW_PERC] = {.note = 50.0f, .drop = 1.5f, .drop_time = 0.08f, .snap = 1.0f, .decay = 0.24f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.7f, .ratio = 2.3f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = -0.28f, .level = 0.384f},
        [SND_CLOSED_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.8f, .noise = 1.0f, .air = 117.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.045f, .side = 0.18f, .level = 0.582f},
        [SND_HIGH_PERC] = {.note = 79.0f, .drop = 0.2f, .drop_time = 0.03f, .snap = 0.5f, .decay = 0.14f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 1.0f, .ratio = 3.4f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = 0.35f, .level = 0.289f},
        [SND_SHAKER] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 114.0f, .air_width = 0.9f, .air_high = 0.35f, .air_decay = 0.09f, .side = -0.28f, .level = 0.517f},
        [SND_TOM] = {.note = 43.0f, .drop = 2.0f, .drop_time = 0.2f, .snap = 1.0f, .hold = 0.1f, .decay = 0.38f, .tone = 1.0f, .push = 1.2f, .ratio = 1.0f, .noise = 0.08f, .air = 80.0f, .air_width = 1.2f, .air_decay = 0.08f, .side = 0.18f, .level = 0.359f},
        [SND_OPEN_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.8f, .noise = 1.0f, .air = 116.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.26f, .side = -0.15f, .level = 0.348f},
        [SND_RIDE] = {.note = 67.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.95f, .noise = 1.0f, .air = 117.0f, .air_width = 0.8f, .air_high = 0.75f, .air_decay = 1.1f, .side = -0.15f, .level = 0.151f},
    },
    {
        [SND_KICK] = {.note = 29.0f, .drop = 2.0f, .drop_time = 0.12f, .snap = 3.0f, .hold = 0.9f, .decay = 0.75f, .tone = 1.0f, .push = 1.1f, .click = 0.04f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.49f},
        [SND_RIM] = {.note = 72.0f, .drop_time = 0.05f, .snap = 1.5f, .decay = 0.06f, .tone = 0.7f, .push = 1.6f, .click = 0.3f, .ring = 0.3f, .ratio = 1.62f, .noise = 0.3f, .air = 92.0f, .air_width = 0.8f, .air_decay = 0.03f, .side = 0.18f, .level = 0.682f},
        [SND_SNARE] = {.note = 52.0f, .drop = 0.5f, .drop_time = 0.05f, .snap = 1.0f, .decay = 0.16f, .tone = 0.55f, .push = 1.2f, .click = 0.2f, .ratio = 1.0f, .noise = 0.8f, .air = 83.0f, .air_width = 1.2f, .air_high = 0.15f, .air_decay = 0.3f, .level = 0.931f},
        [SND_CLAP] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.6f, .air = 79.0f, .air_width = 0.7f, .air_high = 0.1f, .air_decay = 0.42f, .bursts = 3.0f, .side = 0.0f, .level = 1.01f},
        [SND_KICK_SHORT] = {.note = 36.0f, .drop = 4.0f, .drop_time = 0.07f, .snap = 6.0f, .hold = 0.3f, .decay = 0.2f, .tone = 1.0f, .push = 1.8f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.594f},
        [SND_LOW_PERC] = {.note = 46.0f, .drop = 0.4f, .drop_time = 0.08f, .snap = 1.0f, .decay = 0.4f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.25f, .ratio = 1.5f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = -0.28f, .level = 0.316f},
        [SND_CLOSED_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.5f, .noise = 1.0f, .air = 111.0f, .air_width = 1.7f, .air_high = 0.6f, .air_decay = 0.06f, .side = 0.18f, .level = 0.69f},
        [SND_HIGH_PERC] = {.note = 71.0f, .drop = 0.2f, .drop_time = 0.03f, .snap = 0.5f, .decay = 0.3f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.15f, .ratio = 2.76f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = 0.35f, .level = 0.23f},
        [SND_SHAKER] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 112.0f, .air_width = 0.9f, .air_high = 0.35f, .air_decay = 0.09f, .side = -0.28f, .level = 0.528f},
        [SND_TOM] = {.note = 43.0f, .drop = 0.9f, .drop_time = 0.12f, .snap = 1.0f, .hold = 0.1f, .decay = 0.38f, .tone = 1.0f, .push = 1.2f, .ratio = 1.0f, .noise = 0.08f, .air = 80.0f, .air_width = 1.2f, .air_decay = 0.08f, .side = 0.18f, .level = 0.374f},
        [SND_OPEN_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.5f, .noise = 1.0f, .air = 109.0f, .air_width = 1.7f, .air_high = 0.6f, .air_decay = 0.5f, .side = 0.18f, .level = 0.332f},
        [SND_RIDE] = {.note = 67.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.95f, .noise = 1.0f, .air = 117.0f, .air_width = 0.8f, .air_high = 0.75f, .air_decay = 1.1f, .side = -0.15f, .level = 0.151f},
    },
    {
        [SND_KICK] = {.note = 32.0f, .drop = 4.0f, .drop_time = 0.05f, .snap = 6.0f, .hold = 0.6f, .decay = 0.32f, .tone = 1.0f, .push = 3.0f, .click = 0.35f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.559f},
        [SND_RIM] = {.note = 76.0f, .drop_time = 0.05f, .snap = 1.5f, .decay = 0.045f, .tone = 0.7f, .push = 1.6f, .click = 0.3f, .ring = 1.4f, .ratio = 2.2f, .noise = 0.5f, .air = 92.0f, .air_width = 0.8f, .air_decay = 0.03f, .side = 0.18f, .level = 0.659f},
        [SND_SNARE] = {.note = 57.0f, .drop = 0.5f, .drop_time = 0.05f, .snap = 1.0f, .decay = 0.16f, .tone = 0.55f, .push = 3.0f, .click = 0.2f, .ring = 0.4f, .ratio = 1.41f, .noise = 1.1f, .air = 92.0f, .air_width = 1.2f, .air_high = 0.4f, .air_decay = 0.14f, .level = 0.688f},
        [SND_CLAP] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 2.0f, .ratio = 1.0f, .noise = 1.6f, .air = 84.0f, .air_width = 0.7f, .air_high = 0.1f, .air_decay = 0.15f, .bursts = 2.0f, .side = 0.0f, .level = 1.412f},
        [SND_KICK_SHORT] = {.note = 36.0f, .drop = 4.0f, .drop_time = 0.07f, .snap = 6.0f, .hold = 0.3f, .decay = 0.2f, .tone = 1.0f, .push = 4.0f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.524f},
        [SND_LOW_PERC] = {.note = 50.0f, .drop = 0.4f, .drop_time = 0.08f, .snap = 1.0f, .decay = 0.24f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.25f, .ratio = 1.5f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = -0.28f, .level = 0.395f},
        [SND_CLOSED_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.3f, .noise = 1.0f, .air = 115.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.035f, .side = 0.18f, .level = 0.552f},
        [SND_HIGH_PERC] = {.note = 74.0f, .drop = 0.2f, .drop_time = 0.03f, .snap = 0.5f, .decay = 0.09f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 2.0f, .ratio = 4.1f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = 0.35f, .level = 0.31f},
        [SND_SHAKER] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 114.0f, .air_width = 0.9f, .air_high = 0.35f, .air_decay = 0.09f, .side = -0.28f, .level = 0.517f},
        [SND_TOM] = {.note = 43.0f, .drop = 0.9f, .drop_time = 0.12f, .snap = 1.0f, .hold = 0.1f, .decay = 0.38f, .tone = 1.0f, .push = 2.4f, .ring = 0.8f, .ratio = 0.71f, .noise = 0.08f, .air = 80.0f, .air_width = 1.2f, .air_decay = 0.08f, .side = 0.18f, .level = 0.326f},
        [SND_OPEN_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.4f, .noise = 1.0f, .air = 115.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.2f, .side = -0.15f, .level = 0.358f},
        [SND_RIDE] = {.note = 67.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.95f, .noise = 1.0f, .air = 117.0f, .air_width = 0.8f, .air_high = 0.75f, .air_decay = 1.1f, .side = -0.15f, .level = 0.151f},
    },
    {
        [SND_KICK] = {.note = 34.0f, .drop = 1.6f, .drop_time = 0.05f, .snap = 4.0f, .hold = 0.2f, .decay = 0.34f, .tone = 1.0f, .push = 1.0f, .click = 0.1f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.797f},
        [SND_RIM] = {.note = 84.0f, .drop_time = 0.05f, .snap = 1.5f, .decay = 0.07f, .tone = 0.7f, .push = 1.6f, .click = 0.3f, .ring = 0.2f, .ratio = 2.4f, .noise = 0.1f, .air = 92.0f, .air_width = 0.8f, .air_decay = 0.03f, .side = 0.18f, .level = 0.532f},
        [SND_SNARE] = {.note = 58.0f, .drop = 0.5f, .drop_time = 0.05f, .snap = 1.0f, .decay = 0.16f, .tone = 0.55f, .push = 1.2f, .click = 0.2f, .ring = 0.2f, .ratio = 1.59f, .noise = 0.5f, .air = 88.0f, .air_width = 1.2f, .air_high = 0.4f, .air_decay = 0.22f, .level = 0.936f},
        [SND_CLAP] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.6f, .air = 82.0f, .air_width = 0.7f, .air_high = 0.1f, .air_decay = 0.09f, .bursts = 1.0f, .side = 0.0f, .level = 1.992f},
        [SND_KICK_SHORT] = {.note = 36.0f, .drop = 4.0f, .drop_time = 0.07f, .snap = 6.0f, .hold = 0.3f, .decay = 0.2f, .tone = 1.0f, .push = 1.8f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.594f},
        [SND_LOW_PERC] = {.note = 48.0f, .drop = 0.25f, .drop_time = 0.08f, .snap = 1.0f, .decay = 0.4f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.12f, .ratio = 1.59f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = -0.28f, .level = 0.312f},
        [SND_CLOSED_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.8f, .noise = 1.0f, .air = 115.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.06f, .side = 0.18f, .level = 0.503f},
        [SND_HIGH_PERC] = {.note = 67.0f, .drop = 0.15f, .drop_time = 0.03f, .snap = 0.5f, .decay = 0.2f, .tone = 1.0f, .push = 1.1f, .click = 0.1f, .ring = 0.2f, .ratio = 1.59f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = 0.35f, .level = 0.284f},
        [SND_SHAKER] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 115.0f, .air_width = 0.9f, .air_high = 0.35f, .air_decay = 0.12f, .side = -0.28f, .level = 0.44f},
        [SND_TOM] = {.note = 41.0f, .drop = 0.3f, .drop_time = 0.12f, .snap = 1.0f, .hold = 0.1f, .decay = 0.55f, .tone = 1.0f, .push = 1.2f, .ring = 0.1f, .ratio = 1.59f, .noise = 0.08f, .air = 80.0f, .air_width = 1.2f, .air_decay = 0.08f, .side = 0.18f, .level = 0.332f},
        [SND_OPEN_HAT] = {.note = 62.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.8f, .noise = 1.0f, .air = 114.0f, .air_width = 1.1f, .air_high = 0.9f, .air_decay = 0.42f, .side = -0.15f, .level = 0.269f},
        [SND_RIDE] = {.note = 67.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.95f, .noise = 1.0f, .air = 117.0f, .air_width = 0.8f, .air_high = 0.75f, .air_decay = 1.1f, .side = -0.15f, .level = 0.151f},
    },
    {
        [SND_KICK] = {.note = 30.0f, .drop = 4.2f, .drop_time = 0.1f, .snap = 9.0f, .hold = 0.55f, .decay = 0.5f, .tone = 1.0f, .push = 1.5f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.533f},
        [SND_RIM] = {.note = 79.0f, .drop = 0.6f, .drop_time = 0.02f, .snap = 1.5f, .decay = 0.07f, .tone = 0.7f, .push = 1.4f, .click = 0.25f, .ring = 0.9f, .ratio = 1.41f, .noise = 0.2f, .air = 96.0f, .air_width = 0.8f, .air_decay = 0.03f, .side = 0.18f, .level = 0.565f},
        [SND_SNARE] = {.note = 54.0f, .drop = 0.8f, .drop_time = 0.06f, .snap = 1.5f, .decay = 0.2f, .tone = 0.55f, .push = 1.4f, .click = 0.2f, .ring = 0.25f, .ratio = 1.5f, .noise = 0.8f, .air = 84.0f, .air_width = 1.2f, .air_high = 0.35f, .air_decay = 0.24f, .level = 0.767f},
        [SND_CLAP] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.2f, .ratio = 1.0f, .noise = 1.6f, .air = 83.0f, .air_width = 0.6f, .air_high = 0.1f, .air_decay = 0.32f, .bursts = 3.0f, .side = 0.0f, .level = 1.083f},
        [SND_KICK_SHORT] = {.note = 34.0f, .drop = 5.0f, .drop_time = 0.06f, .snap = 10.0f, .hold = 0.25f, .decay = 0.2f, .tone = 1.0f, .push = 1.8f, .click = 0.2f, .ratio = 1.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .level = 0.618f},
        [SND_LOW_PERC] = {.note = 45.0f, .drop = 1.6f, .drop_time = 0.14f, .snap = 1.5f, .decay = 0.34f, .tone = 1.0f, .push = 1.2f, .click = 0.08f, .ring = 0.5f, .ratio = 1.5f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = -0.28f, .level = 0.323f},
        [SND_CLOSED_HAT] = {.note = 64.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.6f, .noise = 1.0f, .air = 115.0f, .air_width = 1.0f, .air_high = 0.8f, .air_decay = 0.05f, .side = 0.18f, .level = 0.569f},
        [SND_HIGH_PERC] = {.note = 70.0f, .drop = 2.2f, .drop_time = 0.07f, .snap = 1.0f, .decay = 0.22f, .tone = 1.0f, .push = 1.1f, .click = 0.05f, .ring = 1.3f, .ratio = 2.0f, .air = 80.0f, .air_width = 1.0f, .air_decay = 0.01f, .side = 0.35f, .level = 0.198f},
        [SND_SHAKER] = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 115.0f, .air_width = 0.8f, .air_high = 0.35f, .air_decay = 0.11f, .side = -0.28f, .level = 0.45f},
        [SND_TOM] = {.note = 41.0f, .drop = 2.6f, .drop_time = 0.26f, .snap = 1.0f, .hold = 0.1f, .decay = 0.5f, .tone = 1.0f, .push = 1.3f, .ring = 0.4f, .ratio = 1.5f, .noise = 0.05f, .air = 80.0f, .air_width = 1.2f, .air_decay = 0.08f, .side = 0.18f, .level = 0.307f},
        [SND_OPEN_HAT] = {.note = 64.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.6f, .noise = 1.0f, .air = 113.0f, .air_width = 1.0f, .air_high = 0.75f, .air_decay = 0.34f, .side = -0.15f, .level = 0.322f},
        [SND_RIDE] = {.note = 69.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .metal = 0.9f, .noise = 1.0f, .air = 115.0f, .air_width = 0.8f, .air_high = 0.7f, .air_decay = 0.9f, .side = -0.15f, .level = 0.164f},
    },
    SND_PASSED_KIT_DRUMS
};

static uint32_t snd_kit_numbered(uint32_t number)
{
    for (uint32_t i = 0; i < SND_KITS; i++) if (SND_KIT_NUMBER[i] == number) return i;
    return SND_KITS;
}
