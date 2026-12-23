/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_LINES = 8, SND_SPREADERS = 4, SND_REVERB_WORDS = 8269 };
static const uint16_t SND_LINE[SND_LINES] = {601, 691, 773, 863, 967, 1049, 1151, 1259};
static const uint16_t SND_SPREADER[SND_SPREADERS] = {113, 162, 241, 399};
enum snd_room { SND_ROOM, SND_HALL, SND_ENDLESS };

typedef struct {
    int16_t *memory;
    uint16_t at[SND_LINES], spread_at[SND_SPREADERS];
    float tail, tone_target, tone, feed[SND_LINES], damp[SND_LINES], low[SND_LINES], input, input_heard;
    float size, size_was, across, thinned[2], from[2], to[2], open, sway, spread, longer, filled, feed_up[SND_LINES];
    uint32_t drift;
    uint8_t half, frozen, room;
} snd_reverb_t;

static void snd_reverb_tail(snd_reverb_t *r, int32_t value)
{
    r->tail = 0.3f * snd_pow2(6.6438562f * snd_part_of(value));
}

static void snd_reverb_choose_room(snd_reverb_t *r)
{
    static const float sizes[3] = {0.42f, 0.8f, 1.0f};
    uint8_t room = r->tail < 1.2f ? SND_ROOM : r->tail < 12.0f ? SND_HALL : SND_ENDLESS;
    if (room == r->room || r->across < 1.0f) return;
    r->room = room;
    r->size_was = r->size;
    r->size = sizes[room];
    r->across = 0.0f;
}
static void snd_reverb_tone(snd_reverb_t *r, int32_t value) { r->tone_target = snd_two_sided(value); }
static void snd_reverb_freeze(snd_reverb_t *r, int on) { r->frozen = on != 0; }

static void snd_reverb_start(snd_reverb_t *r, int16_t *memory)
{
    *r = (snd_reverb_t){.memory = memory, .size = 0.8f, .size_was = 0.8f, .across = 1.0f, .room = SND_HALL, .open = 1.0f, .spread = 0.62f, .tone_target = -0.3f, .tone = -0.3f};
    for (uint32_t i = 0; i < SND_REVERB_WORDS; i++) memory[i] = 0;
    r->tail = 3.0f;
}

static inline int16_t snd_word(float x)
{
    x = snd_clamp(x * 16384.0f, -32767.0f, 32767.0f);
    return (int16_t)(int32_t)(x < 0.0f ? x - 0.5f : x + 0.5f);
}

static inline float snd_line_at(const int16_t *line, uint32_t length, uint32_t at, float back, float sway)
{
    uint32_t bend = (uint32_t)sway, whole = (uint32_t)back + bend;
    uint32_t first = at >= whole ? at - whole : at + length - whole, second = first ? first - 1u : length - 1u;
    return (float)line[first] + ((float)line[second] - (float)line[first]) * (sway - (float)bend);
}

static void snd_reverb_step(snd_reverb_t *r, float in, float wide)
{
    int16_t *spreader = r->memory;
    for (uint32_t i = 0; i < SND_SPREADERS; i++) {
        uint32_t at = r->spread_at[i];
        float old = (float)spreader[at] * (1.0f / 16384.0f), fed = in - r->spread * old;
        spreader[at] = snd_word(fed);
        in = old + r->spread * fed;
        r->spread_at[i] = (uint16_t)(at + 1u == SND_SPREADER[i] ? 0u : at + 1u);
        spreader += SND_SPREADER[i];
    }
    float moving = r->frozen ? 0.0f : 1.0f;
    r->open += 0.003f * (moving - r->open);
    r->sway += 0.003f * (3.0f * moving - r->sway);
    if (r->frozen && r->sway < 0.001f) r->open = r->sway = 0.0f;
    float y[SND_LINES];
    int16_t *line = spreader;
    for (uint32_t i = 0; i < SND_LINES; i++) {
        uint32_t length = SND_LINE[i], at = r->at[i];
        float sway = i < 4u && r->sway > 0.0f ? r->sway * (1.0f + snd_sine(r->drift + i * 0x40000000u)) : 0.0f;
        float room = (float)(length - 8u), heard = snd_line_at(line, length, at, room * r->size, sway);
        if (r->across < 1.0f) heard = snd_mix(snd_line_at(line, length, at, room * r->size_was, sway), heard, r->across);
        heard *= 1.0f / 16384.0f;
        r->low[i] += r->damp[i] * (heard - r->low[i]);
        r->feed[i] += r->feed_up[i];
        y[i] = snd_mix(heard, r->low[i], r->open) * r->feed[i];
        line += length;
    }
    r->to[0] = 1.25f * (y[0] - y[2] + y[4] - y[6]);
    r->to[1] = 1.25f * (y[1] - y[3] + y[5] - y[7]);
    for (uint32_t half = 4; half; half >>= 1)
        for (uint32_t i = 0; i < SND_LINES; i++) if (!(i & half)) { float a = y[i], b = y[i + half]; y[i] = a + b; y[i + half] = a - b; }
    line = spreader;
    for (uint32_t i = 0; i < SND_LINES; i++) {
        line[r->at[i]] = snd_word(y[i] * 0.35355339f + (i & 1u ? in + wide : in - wide));
        r->at[i] = (uint16_t)(r->at[i] + 1u == SND_LINE[i] ? 0u : r->at[i] + 1u);
        line += SND_LINE[i];
    }
}

static void snd_reverb_block(snd_reverb_t *r, const float *send_left, const float *send_right, float *left, float *right, uint32_t n)
{
    float share = 0.0045f * (float)n;
    if (!r->frozen) snd_reverb_choose_room(r);
    float tail = r->tail > r->longer ? r->tail : r->longer;
    r->tone = snd_near(r->tone, r->tone_target, share);
    float open_hertz = snd_clamp(5500.0f * snd_pow2(2.2f * r->tone), 500.0f, 20000.0f), least = 1.0f;
    float damp = 1.0f - snd_pow2(-9.0647f * snd_clamp(open_hertz / 22050.0f, 0.0f, 1.0f));
    for (uint32_t i = 0; i < SND_LINES; i++) {
        float gain = snd_pow2(-9.96578f * (float)SND_LINE[i] * r->size / (tail * 22050.0f));
        if (gain < least) least = gain;
        float goal = r->frozen ? 1.0f : gain;
        if (snd_abs(goal - r->feed[i]) < 1e-4f) { r->feed[i] = goal; r->feed_up[i] = 0.0f; }
        else r->feed_up[i] = (goal - r->feed[i]) * share * 2.0f / (float)n;
        r->damp[i] = damp;
    }
    float power = 0.0f;
    for (uint32_t i = 0; i < SND_LINES; i++) power += r->low[i] * r->low[i];
    r->filled += 0.02f * (power - r->filled);
    float room = snd_clamp(1.0f - 12.0f * r->filled, 0.0f, 1.0f);
    r->input = snd_near(r->input, r->frozen ? 0.16f * room : 0.55f * snd_root(1.0f - least * least), share);
    r->spread = snd_near(r->spread, tail < 1.35f ? 0.35f + 0.2f * tail : 0.62f, share);
    float up = (r->input - r->input_heard) / (float)n;
    for (uint32_t i = 0; i < n; i++) {
        r->input_heard += up;
        r->thinned[0] += 0.7f * (0.5f * (send_left[i] + send_right[i]) * r->input_heard - r->thinned[0]);
        r->thinned[1] += 0.7f * (0.25f * (send_left[i] - send_right[i]) * r->input_heard - r->thinned[1]);
        r->half ^= 1u;
        if (r->half) {
            left[i] = r->to[0];
            right[i] = r->to[1];
            r->from[0] = r->to[0];
            r->from[1] = r->to[1];
            r->drift += 107374u;
            if (r->across < 1.0f) r->across = snd_clamp(r->across + 0.0005f, 0.0f, 1.0f);
            snd_reverb_step(r, r->thinned[0], r->thinned[1]);
        } else {
            left[i] = 0.5f * (r->from[0] + r->to[0]);
            right[i] = 0.5f * (r->from[1] + r->to[1]);
        }
    }
    r->input_heard = r->input;
    for (uint32_t i = 0; i < SND_LINES; i++) r->low[i] = snd_quiet(r->low[i]);
    r->thinned[0] = snd_quiet(r->thinned[0]);
    r->thinned[1] = snd_quiet(r->thinned[1]);
}
