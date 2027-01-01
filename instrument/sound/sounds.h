/* SPDX-License-Identifier: GPL-3.0-only OR MIT
 * Copyright (C) 2026 lanmower */
#pragma once
#include "passed.h"
#include "patch.h"

#define SND_LOOKS 1
typedef struct { char name[13]; snd_patch_t patch; uint16_t number; uint8_t home, look[3]; } snd_sound_t;
enum { SND_STYLES = 6 };
enum snd_style { SND_TECHNO, SND_PSYTRANCE, SND_DUB, SND_BROKEN, SND_PERCUSSIVE, SND_PSYDUB };

static const snd_sound_t SND_SOUND[] = {
    {"ROUND", {.tone = {0.25f, 0.7f, 0.1f, 0.5f, 0.4f, 0.0f, 0.0f, 0.0f}, .kind = SND_BASS, .width = 1, .mono = 1, .restart = 1,
     .cutoff = 64.0f, .resonance = 0.25f, .contour = 24.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.6f, .sustain = 0.5f, .release = 0.05f,
     .open_attack = 0.001f, .open_decay = 0.3f, .speed = 0.3f, .ratio = 1.0f, .push = 1.6f, .level = 0.279f}, 1, 0, {0}},
    {"ROLL", {.tone = {0.35f, 0.7f, 0.0f, 0.5f, 0.3f, 0.0f, 0.3f, 0.0f}, .kind = SND_BASS, .width = 1, .mono = 1, .restart = 1,
     .cutoff = 58.0f, .resonance = 0.25f, .contour = 46.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.32f, .release = 0.012f, .open_attack = 0.001f,
     .open_decay = 0.11f, .speed = 0.3f, .ratio = 1.0f, .push = 1.8f, .level = 0.517f}, 2, 0, {0}},
    {"DUB SUB", {.tone = {0.75f, 0.22f, 0.0f, 0.5f, 0.6f, 0.0f, 0.0f, 0.0f}, .kind = SND_BASS, .width = 1, .mono = 1,
     .cutoff = 55.0f, .resonance = 0.25f, .contour = 15.0f, .track = 0.4f, .attack = 0.001f, .decay = 1.6f, .sustain = 0.8f, .release = 0.12f,
     .open_attack = 0.001f, .open_decay = 0.3f, .speed = 0.3f, .ratio = 1.0f, .glide = 0.04f, .push = 1.0f, .level = 0.207f}, 3, 0, {0}},
    {"REESE", {.tone = {0.0f, 0.9f, 0.0f, 0.5f, 0.45f, 0.0f, 0.0f, 0.0f}, .kind = SND_BASS, .width = 3, .mono = 1,
     .cutoff = 62.0f, .resonance = 0.25f, .contour = 6.0f, .track = 0.4f, .attack = 0.001f, .decay = 2.0f, .sustain = 0.9f, .release = 0.09f,
     .open_attack = 0.001f, .open_decay = 0.3f, .detune = 34.0f, .spread = 0.25f, .motion = 0.3f, .speed = 0.4f, .motion_open = 14.0f, .ratio = 1.0f,
     .push = 1.3f, .level = 0.265f}, 4, 0, {0}},
    {"PLUCK", {.tone = {0.3f, 0.0f, 0.7f, 0.32f, 0.3f, 0.0f, 0.12f, 0.0f}, .kind = SND_BASS, .width = 1, .mono = 1, .restart = 1,
     .cutoff = 54.0f, .resonance = 0.4f, .contour = 34.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.38f, .release = 0.06f, .open_attack = 0.001f,
     .open_decay = 0.16f, .speed = 0.3f, .ratio = 1.0f, .push = 1.3f, .level = 0.406f}, 5, 0, {0}},
    {"FLUID", {.tone = {0.6f, 0.3f, 0.0f, 0.5f, 0.45f, 0.0f, 0.4f, 0.0f}, .kind = SND_BASS, .width = 1, .mono = 1, .restart = 1,
     .cutoff = 60.0f, .resonance = 0.45f, .contour = 26.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.9f, .sustain = 0.6f, .release = 0.1f,
     .open_attack = 0.001f, .open_decay = 0.3f, .motion = 0.35f, .speed = 2.2f, .motion_open = 16.0f, .ratio = 2.0f, .glide = 0.07f, .push = 1.3f,
     .level = 0.213f}, 6, 0, {0}},
    {"ACID", {.tone = {0.0f, 1.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f}, .kind = SND_LEAD, .width = 1, .mono = 1,
     .cutoff = 68.0f, .resonance = 0.72f, .contour = 44.0f, .track = 0.6f, .attack = 0.002f, .decay = 0.8f, .sustain = 0.5f, .release = 0.2f,
     .open_attack = 0.001f, .open_decay = 0.28f, .open_sustain = 0.2f, .detune = 12.0f, .motion = 0.2f, .motion_open = 14.0f, .speed = 0.23f, .motion_pitch = 0.0f, .ratio = 2.0f, .glide = 0.05f,
     .push = 1.8f, .level = 0.394f}, 7, 0, {0}},
    {"SCREAM", {.tone = {0.0f, 1.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.35f, 0.0f}, .kind = SND_LEAD, .width = 2, .mono = 1, .sync = 1,
     .cutoff = 76.0f, .resonance = 0.5f, .contour = 28.0f, .track = 0.6f, .attack = 0.002f, .decay = 0.8f, .sustain = 0.6f, .release = 0.2f,
     .open_attack = 0.001f, .open_decay = 0.5f, .open_sustain = 0.2f, .detune = 12.0f, .interval = 7.0f, .spread = 0.5f, .speed = 4.5f, .motion_pitch = 0.4f,
     .ratio = 2.0f, .glide = 0.04f, .push = 1.5f, .level = 0.318f}, 8, 0, {0}},
    {"MELODICA", {.full = 104.0f, .tone = {0.25f, 0.15f, 0.6f, 0.42f, 0.0f, 0.03f, 0.0f, 0.0f}, .kind = SND_LEAD, .width = 2, .mono = 1,
     .cutoff = 84.0f, .resonance = 0.25f, .contour = 10.0f, .track = 0.6f, .attack = 0.03f, .decay = 0.8f, .sustain = 0.6f, .release = 0.25f,
     .open_attack = 0.001f, .open_decay = 0.4f, .open_sustain = 0.2f, .detune = 7.0f, .spread = 0.3f, .motion = 0.15f, .speed = 4.5f, .motion_pitch = 0.4f,
     .ratio = 2.0f, .push = 1.0f, .level = 0.217f}, 9, 0, {0}},
    {"GLASS", {.tone = {0.9f, 0.1f, 0.0f, 0.5f, 0.0f, 0.0f, 0.35f, 0.0f}, .kind = SND_LEAD, .width = 2, .mono = 1,
     .cutoff = 98.0f, .resonance = 0.25f, .contour = 12.0f, .track = 0.6f, .attack = 0.002f, .decay = 0.9f, .sustain = 0.15f, .release = 0.6f,
     .open_attack = 0.001f, .open_decay = 0.4f, .open_sustain = 0.2f, .detune = 12.0f, .spread = 0.5f, .speed = 4.5f, .motion_pitch = 0.4f, .ratio = 3.5f,
     .push = 1.0f, .level = 0.251f}, 10, 0, {0}},
    {"PING", {.tone = {0.9f, 0.0f, 0.12f, 0.4f, 0.0f, 0.0f, 0.22f, 0.0f}, .kind = SND_LEAD, .width = 2, .mono = 1,
     .cutoff = 88.0f, .resonance = 0.25f, .contour = 24.0f, .track = 0.6f, .attack = 0.002f, .decay = 0.35f, .release = 0.2f, .open_attack = 0.001f,
     .open_decay = 0.12f, .open_sustain = 0.2f, .detune = 12.0f, .spread = 0.3f, .speed = 4.5f, .motion_pitch = 0.4f, .ratio = 2.75f, .push = 1.0f,
     .level = 0.423f}, 11, 0, {0}},
    {"SERPENT", {.tone = {0.2f, 0.8f, 0.0f, 0.5f, 0.0f, 0.0f, 0.2f, 0.0f}, .kind = SND_LEAD, .width = 2, .mono = 1, .sync = 1,
     .cutoff = 72.0f, .resonance = 0.55f, .contour = 30.0f, .track = 0.6f, .attack = 0.012f, .decay = 0.8f, .sustain = 0.6f, .release = 0.2f,
     .open_attack = 0.06f, .open_decay = 0.4f, .open_sustain = 0.2f, .detune = 12.0f, .interval = 5.0f, .spread = 0.45f, .motion = 0.3f, .speed = 5.5f,
     .motion_open = 18.0f, .motion_pitch = 0.4f, .ratio = 2.0f, .glide = 0.09f, .push = 1.0f, .level = 0.349f}, 12, 0, {0}},
    {"WAREHOUSE", {.full = 107.0f, .tone = {0.0f, 0.9f, 0.2f, 0.4f, 0.0f, 0.02f, 0.0f, 0.0f}, .kind = SND_STAB, .width = 3,
     .cutoff = 70.0f, .resonance = 0.25f, .contour = 34.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.6f, .release = 0.3f, .open_attack = 0.001f,
     .open_decay = 0.25f, .detune = 16.0f, .interval = 7.0f, .spread = 0.5f, .speed = 0.3f, .motion_open = 12.0f, .ratio = 2.0f, .push = 1.0f,
     .level = 0.431f}, 13, 0, {0}},
    {"GOA", {.tone = {0.0f, 0.8f, 0.4f, 0.3f, 0.0f, 0.0f, 0.1f, 0.0f}, .kind = SND_STAB, .width = 3,
     .cutoff = 74.0f, .resonance = 0.55f, .contour = 40.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.4f, .release = 0.18f, .open_attack = 0.001f,
     .open_decay = 0.18f, .detune = 16.0f, .spread = 0.5f, .speed = 0.3f, .motion_open = 12.0f, .ratio = 2.0f, .push = 1.0f, .level = 0.472f}, 14, 0, {0}},
    {"DUB CHORD", {.tone = {0.1f, 0.7f, 0.3f, 0.45f, 0.0f, 0.03f, 0.0f, 0.0f}, .kind = SND_STAB, .width = 3,
     .cutoff = 67.0f, .resonance = 0.4f, .contour = 36.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.9f, .release = 0.5f, .open_attack = 0.001f,
     .open_decay = 0.4f, .detune = 16.0f, .spread = 0.5f, .motion = 0.2f, .speed = 0.3f, .motion_open = 12.0f, .ratio = 2.0f, .push = 1.3f,
     .level = 0.348f}, 15, 0, {0}},
    {"ORGAN", {.tone = {1.0f, 0.0f, 0.12f, 0.5f, 0.0f, 0.0f, 0.12f, 0.0f}, .kind = SND_STAB, .width = 2,
     .cutoff = 86.0f, .resonance = 0.25f, .contour = 10.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.5f, .release = 0.12f, .open_attack = 0.001f,
     .open_decay = 0.35f, .detune = 5.0f, .interval = 12.0f, .spread = 0.5f, .speed = 0.3f, .motion_open = 12.0f, .ratio = 2.0f, .push = 1.0f,
     .level = 0.317f}, 16, 0, {0}},
    {"KALIMBA", {.full = 107.0f, .tone = {1.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.01f, 0.28f, 0.0f}, .kind = SND_STAB, .width = 2,
     .cutoff = 88.0f, .resonance = 0.25f, .contour = 16.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.8f, .release = 0.6f, .open_attack = 0.001f,
     .open_decay = 0.35f, .detune = 4.0f, .spread = 0.5f, .speed = 0.3f, .motion_open = 12.0f, .ratio = 5.25f, .push = 1.0f, .level = 0.278f}, 17, 0, {0}},
    {"ECHO REED", {.full = 107.0f, .tone = {0.1f, 0.3f, 0.7f, 0.3f, 0.0f, 0.03f, 0.0f, 0.0f}, .kind = SND_STAB, .width = 3,
     .cutoff = 66.0f, .resonance = 0.5f, .contour = 34.0f, .track = 0.4f, .attack = 0.001f, .decay = 0.55f, .release = 0.35f, .open_attack = 0.001f,
     .open_decay = 0.3f, .detune = 16.0f, .spread = 0.5f, .motion = 0.3f, .speed = 0.6f, .motion_open = 12.0f, .motion_duty = 1.0f, .ratio = 2.0f,
     .push = 1.0f, .level = 0.37f}, 18, 0, {0}},
    {"FOG", {.tone = {0.2f, 0.7f, 0.2f, 0.5f, 0.0f, 0.04f, 0.0f, 0.0f}, .kind = SND_PAD, .width = 4,
     .cutoff = 74.0f, .resonance = 0.25f, .contour = 14.0f, .track = 0.3f, .attack = 0.35f, .decay = 4.0f, .sustain = 0.8f, .release = 2.5f,
     .open_attack = 1.2f, .open_decay = 5.0f, .open_sustain = 0.5f, .detune = 22.0f, .spread = 0.8f, .motion = 0.25f, .speed = 0.17f, .motion_open = 14.0f,
     .motion_duty = 1.0f, .motion_pitch = 0.12f, .ratio = 1.0f, .push = 0.8f, .level = 0.121f}, 19, 0, {0}},
    {"ASTRAL", {.tone = {0.0f, 0.9f, 0.2f, 0.4f, 0.0f, 0.02f, 0.0f, 0.0f}, .kind = SND_PAD, .width = 5,
     .cutoff = 74.0f, .resonance = 0.4f, .contour = 20.0f, .track = 0.3f, .attack = 0.35f, .decay = 4.0f, .sustain = 0.8f, .release = 2.5f,
     .open_attack = 1.2f, .open_decay = 5.0f, .open_sustain = 0.5f, .detune = 28.0f, .spread = 0.8f, .motion = 0.4f, .speed = 0.17f, .motion_open = 14.0f,
     .motion_duty = 1.0f, .motion_pitch = 0.12f, .ratio = 1.0f, .push = 0.8f, .level = 0.126f}, 20, 0, {0}},
    {"DEEP CHORD", {.tone = {0.4f, 0.5f, 0.2f, 0.5f, 0.0f, 0.05f, 0.0f, 0.0f}, .kind = SND_PAD, .width = 4,
     .cutoff = 66.0f, .resonance = 0.45f, .contour = 16.0f, .track = 0.3f, .attack = 0.12f, .decay = 3.0f, .sustain = 0.55f, .release = 2.5f,
     .open_attack = 1.2f, .open_decay = 5.0f, .open_sustain = 0.5f, .detune = 22.0f, .spread = 0.8f, .motion = 0.4f, .speed = 0.12f, .motion_open = 14.0f,
     .motion_duty = 1.0f, .motion_pitch = 0.12f, .ratio = 1.0f, .push = 0.8f, .level = 0.147f}, 21, 0, {0}},
    {"CHOIR", {.tone = {0.3f, 0.2f, 0.6f, 0.3f, 0.0f, 0.03f, 0.0f, 0.0f}, .kind = SND_PAD, .width = 4,
     .cutoff = 80.0f, .resonance = 0.5f, .contour = 8.0f, .track = 0.3f, .attack = 0.35f, .decay = 4.0f, .sustain = 0.8f, .release = 2.5f,
     .open_attack = 1.2f, .open_decay = 5.0f, .open_sustain = 0.5f, .detune = 22.0f, .spread = 0.8f, .motion = 0.3f, .speed = 0.3f, .motion_open = 14.0f,
     .motion_duty = 1.0f, .motion_pitch = 0.12f, .ratio = 1.0f, .push = 0.8f, .level = 0.12f}, 22, 0, {0}},
    {"BOWED", {.tone = {0.9f, 0.2f, 0.0f, 0.5f, 0.0f, 0.02f, 0.2f, 0.0f}, .kind = SND_PAD, .width = 3,
     .cutoff = 78.0f, .resonance = 0.25f, .contour = 12.0f, .track = 0.3f, .attack = 0.6f, .decay = 4.0f, .sustain = 0.8f, .release = 2.5f,
     .open_attack = 1.2f, .open_decay = 5.0f, .open_sustain = 0.5f, .detune = 22.0f, .spread = 0.8f, .motion = 0.25f, .speed = 0.17f, .motion_open = 14.0f,
     .motion_duty = 1.0f, .motion_pitch = 0.12f, .ratio = 3.0f, .push = 0.8f, .level = 0.113f}, 23, 0, {0}},
    {"OCEAN", {.tone = {0.3f, 0.6f, 0.1f, 0.5f, 0.0f, 0.1f, 0.1f, 0.0f}, .kind = SND_PAD, .width = 4,
     .cutoff = 66.0f, .resonance = 0.4f, .contour = 22.0f, .track = 0.3f, .attack = 0.9f, .decay = 4.0f, .sustain = 0.8f, .release = 4.0f,
     .open_attack = 1.2f, .open_decay = 5.0f, .open_sustain = 0.5f, .detune = 22.0f, .spread = 0.8f, .motion = 0.6f, .speed = 0.09f, .motion_open = 22.0f,
     .motion_duty = 1.0f, .motion_pitch = 0.12f, .ratio = 1.0f, .push = 0.8f, .level = 0.145f}, 24, 0, {0}},
    SND_PASSED_SOUNDS
    SND_PASSED_MORE
};
enum { SND_SOUNDS = sizeof SND_SOUND / sizeof *SND_SOUND };

static const snd_sound_t *snd_sound(uint32_t kind, uint32_t style) { return &SND_SOUND[kind % SND_KINDS * SND_STYLES + style % SND_STYLES]; }

enum { SND_VERSIONS = 4, SND_A_VERSION = 100, SND_OLD_SOUNDS = SND_KINDS * SND_STYLES, SND_BASE_SOUNDS = SND_OLD_SOUNDS + SND_PASSED_COUNT };
_Static_assert((int)SND_SOUNDS == (int)SND_BASE_SOUNDS + (SND_VERSIONS - 1) * SND_PASSED_COUNT && (int)SND_BASE_SOUNDS < (int)SND_A_VERSION, "every passed sound has every version");

static uint32_t snd_version_of(uint32_t number) { return number / SND_A_VERSION; }
static uint32_t snd_base_of(uint32_t number) { return number % SND_A_VERSION; }
enum { SND_SWEET_KNOBS = 12 };
static const uint8_t SND_SWEET[SND_VERSIONS * SND_PASSED_COUNT][SND_SWEET_KNOBS] = {
    SND_PASSED_SWEET
};
static const int8_t SND_ENERGY_TRIM[SND_VERSIONS * SND_PASSED_COUNT][2] = {
    SND_PASSED_ENERGY
};
static int32_t snd_energy_trim(uint32_t number, uint32_t wild)
{
    uint32_t base = snd_base_of(number) - SND_OLD_SOUNDS - 1u;
    return base < SND_PASSED_COUNT && snd_version_of(number) < SND_VERSIONS ? SND_ENERGY_TRIM[snd_version_of(number) * SND_PASSED_COUNT + base][wild & 1u] : 0;
}
static uint32_t snd_version_to(uint32_t number, uint32_t version) { return snd_base_of(number) + version % SND_VERSIONS * SND_A_VERSION; }

static const snd_sound_t *snd_sound_numbered(uint32_t number)
{
    uint32_t version = snd_version_of(number), base = snd_base_of(number), at = version ? SND_BASE_SOUNDS + (version - 1u) * SND_PASSED_COUNT + base - 1u - SND_OLD_SOUNDS : base - 1u;
    return base && at < SND_SOUNDS && SND_SOUND[at].number == number ? &SND_SOUND[at] : 0;
}
