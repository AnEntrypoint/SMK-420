/* SPDX-License-Identifier: GPL-3.0-only OR MIT
 * Copyright (C) 2026 lanmower */
#pragma once
#include "kits.h"
#include "sounds.h"

typedef struct { uint8_t there, homed, kind, family, place; } snd_home_t;

static snd_home_t snd_home_of(uint32_t kind, uint32_t home)
{
    if (!home || home > SND_FAMILIES * SND_FAMILY_PLACES) return (snd_home_t){.there = 1, .kind = (uint8_t)kind};
    return (snd_home_t){1, 1, (uint8_t)kind, (uint8_t)((home - 1u) / SND_FAMILY_PLACES), (uint8_t)((home - 1u) % SND_FAMILY_PLACES)};
}

static const snd_sound_t *snd_sound_at(uint32_t kind, uint32_t family, uint32_t place)
{
    if (family >= SND_FAMILIES || place >= SND_FAMILY_PLACES) return 0;
    for (uint32_t i = 0; i < SND_BASE_SOUNDS; i++) if (SND_SOUND[i].patch.kind == kind && SND_SOUND[i].home == SND_HOME(family, place)) return &SND_SOUND[i];
    return 0;
}

static snd_home_t snd_sound_home(uint32_t number)
{
    const snd_sound_t *s = number ? snd_sound_numbered(number) : 0;
    return s ? snd_home_of(s->patch.kind, s->home) : (snd_home_t){0};
}

static uint32_t snd_kit_at(uint32_t family, uint32_t place)
{
    if (family >= SND_FAMILIES || place >= SND_FAMILY_PLACES) return SND_KITS;
    for (uint32_t i = 0; i < SND_KITS; i++) if (SND_KIT_HOME[i] == SND_HOME(family, place)) return i;
    return SND_KITS;
}

static snd_home_t snd_kit_home(uint32_t number)
{
    uint32_t kit = number ? snd_kit_numbered(number) : (uint32_t)SND_KITS;
    return kit < SND_KITS ? snd_home_of(SND_KINDS, SND_KIT_HOME[kit]) : (snd_home_t){0};
}
