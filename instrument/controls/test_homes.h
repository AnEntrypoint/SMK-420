/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../sound/rig.h"
#include "../sound/families.h"

static const snd_sound_t *test_sound_at(uint32_t kind, uint32_t family, uint32_t place) { uint32_t style = family * SND_FAMILY_PLACES + place; return family < SND_FAMILIES && place < SND_FAMILY_PLACES && style < SND_STYLES ? snd_sound(kind, style) : 0; }
static uint32_t test_kit_at(uint32_t family, uint32_t place) { uint32_t style = family * SND_FAMILY_PLACES + place; return family < SND_FAMILIES && place < SND_FAMILY_PLACES && style < SND_STYLES ? style : (uint32_t)SND_KITS; }
#define SOUND_AT test_sound_at
#define KIT_AT test_kit_at
