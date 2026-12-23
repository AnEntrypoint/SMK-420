/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_TIMES = 13, SND_TIME_BASE = 9 };
static const float SND_TIME_BEATS[SND_TIMES] = {0.0625f, 0.125f, 1.0f / 6.0f, 0.1875f, 0.25f, 1.0f / 3.0f, 0.375f,
                                                0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 1.5f, 2.0f};
enum snd_delay_control { SND_DELAY_FEEDBACK, SND_DELAY_TONE, SND_DELAY_WARBLE, SND_DELAY_SPREAD, SND_DELAY_CONTROLS };

typedef struct {
    uint8_t *tape;
    uint32_t size, at, thin, count;
    float seconds, distance, speed, sway, sum, near_in[2];
    float target[SND_DELAY_CONTROLS], heard[SND_DELAY_CONTROLS];
    float low, dark[2], from[2], to[2];
    uint32_t wow, flutter, pan;
    uint8_t held;
} snd_delay_t;

static inline uint8_t snd_press(float x)
{
    int32_t v = (int32_t)(snd_clamp(x, -1.0f, 1.0f) * 32000.0f);
    uint32_t sign = v < 0 ? 128u : 0u, size = (uint32_t)(v < 0 ? -v : v) + 132u, high = 24u - (uint32_t)__builtin_clz(size);
    return (uint8_t)(sign | high << 4 | (size >> (high + 3u) & 15u));
}

static inline float snd_unpress(uint8_t code)
{
    int32_t size = (int32_t)((((code & 15u) << 3) + 132u) << (code >> 4 & 7u)) - 132;
    return (float)(code & 128u ? -size : size) * (1.0f / 32000.0f);
}

static void snd_delay_time(snd_delay_t *d, uint32_t place, float beat_seconds)
{
    float longest = (float)(d->size - 200u) * (float)d->thin / SND_RATE;
    float seconds = SND_TIME_BEATS[place < SND_TIMES ? place : SND_TIMES - 1u] * snd_clamp(beat_seconds, 0.1f, 4.0f);
    while (seconds > longest) seconds *= 0.5f;
    d->seconds = seconds;
}

static void snd_delay_set(snd_delay_t *d, uint32_t control, int32_t value)
{
    float part = snd_part_of(value);
    switch (control) {
    case SND_DELAY_FEEDBACK: d->target[control] = 1.1f * part; break;
    case SND_DELAY_TONE: d->target[control] = snd_two_sided(value); break;
    case SND_DELAY_WARBLE: d->target[control] = part * part; break;
    case SND_DELAY_SPREAD: d->target[control] = part; break;
    default: break;
    }
}

static void snd_delay_hold(snd_delay_t *d, int held)
{
    d->held = held != 0;
    if (!held && d->target[SND_DELAY_FEEDBACK] > 0.95f) d->target[SND_DELAY_FEEDBACK] = 0.95f;
}

static void snd_delay_start(snd_delay_t *d, uint8_t *memory, uint32_t bytes, uint32_t thin)
{
    *d = (snd_delay_t){.tape = memory, .size = bytes, .thin = thin};
    for (uint32_t i = 0; i < bytes; i++) memory[i] = 0;
    snd_delay_time(d, SND_TIME_BASE, 0.5f);
    d->distance = d->seconds * SND_RATE / (float)thin;
    snd_delay_set(d, SND_DELAY_FEEDBACK, 6703);
    snd_delay_set(d, SND_DELAY_TONE, 5734);
    snd_delay_set(d, SND_DELAY_WARBLE, 4096);
    snd_delay_set(d, SND_DELAY_SPREAD, SND_MIDDLE);
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) d->heard[c] = d->target[c];
}

static void snd_delay_block(snd_delay_t *d, const float *send_left, const float *send_right, float *left, float *right, uint32_t n)
{
    float share = 0.0045f * (float)n, tape_rate = SND_RATE / (float)d->thin;
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) d->heard[c] = snd_near(d->heard[c], d->target[c], share);
    float feedback = d->heard[SND_DELAY_FEEDBACK], ceiling = d->held ? 1.1f : 0.95f;
    if (feedback > ceiling) feedback = ceiling;
    float tone = 6000.0f * snd_pow2(2.5f * d->heard[SND_DELAY_TONE]) / tape_rate;
    float dark = 1.0f - snd_pow2(-9.0647f * snd_clamp(tone, 0.0f, 0.5f)), cut = 6.2831853f * 70.0f / tape_rate;
    float goal = d->seconds * tape_rate, follow = 14.0f / tape_rate, warble = d->heard[SND_DELAY_WARBLE] * tape_rate;
    float averaged = 0.5f / (float)d->thin, part = 1.0f / (float)d->thin;
    float smooth = d->thin > 2u ? 0.55f : 0.75f, spread = d->heard[SND_DELAY_SPREAD];
    uint32_t wow = snd_step(0.7f / tape_rate), flutter = snd_step(6.3f / tape_rate), turn = snd_step(0.5f / (d->seconds * tape_rate));
    float middle = 1.0f - 0.29f * spread;
    for (uint32_t i = 0; i < n; i++) {
        d->sum += send_left[i] + send_right[i];
        float x = (float)d->count * part;
        left[i] = snd_mix(d->from[0], d->to[0], x);
        right[i] = snd_mix(d->from[1], d->to[1], x);
        if (++d->count < d->thin) continue;
        d->count = 0;
        d->near_in[0] += smooth * (d->sum * averaged - d->near_in[0]);
        d->near_in[1] += smooth * (d->near_in[0] - d->near_in[1]);
        d->sum = 0.0f;
        d->speed += 0.02f * (snd_clamp((goal - d->distance) * follow, -2.0f, 0.8f) - d->speed);
        d->distance += d->speed;
        d->sway += 0.002f * (warble - d->sway);
        d->wow += wow;
        d->flutter += flutter;
        float away = d->distance + d->sway * (0.0022f + 0.0018f * snd_sine(d->wow) + 0.00025f * snd_sine(d->flutter));
        away = snd_clamp(away, 2.0f, (float)(d->size - 3u));
        uint32_t whole = (uint32_t)away, first = d->at >= whole ? d->at - whole : d->at + d->size - whole;
        uint32_t second = first ? first - 1u : d->size - 1u;
        float near_one = snd_unpress(d->tape[first]), y = near_one + (snd_unpress(d->tape[second]) - near_one) * (away - (float)whole);
        d->low = snd_quiet(d->low + cut * (y - d->low));
        d->dark[0] = snd_quiet(d->dark[0] + dark * (y - d->low - d->dark[0]));
        d->dark[1] = snd_quiet(d->dark[1] + dark * (d->dark[0] - d->dark[1]));
        y = d->dark[1];
        d->tape[d->at] = snd_press(snd_sat(d->near_in[1] + feedback * y));
        if (++d->at == d->size) d->at = 0;
        d->pan += turn;
        float side = spread * snd_sat(2.5f * snd_sine(d->pan + 0x40000000u));
        d->from[0] = d->to[0];
        d->from[1] = d->to[1];
        d->to[0] = y * (middle + side * 0.71f);
        d->to[1] = y * (middle - side * 0.71f);
    }
    d->near_in[0] = snd_quiet(d->near_in[0]);
    d->near_in[1] = snd_quiet(d->near_in[1]);
}
