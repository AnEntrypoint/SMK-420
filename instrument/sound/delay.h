/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

enum { SND_TIMES = 13, SND_TIME_BASE = 9 };
static const float SND_TIME_BEATS[SND_TIMES] = {0.0625f, 0.125f, 1.0f / 6.0f, 0.1875f, 0.25f, 1.0f / 3.0f, 0.375f,
                                                0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 1.5f, 2.0f};
enum snd_delay_control { SND_DELAY_FEEDBACK, SND_DELAY_TONE, SND_DELAY_WARBLE, SND_DELAY_SPREAD, SND_DELAY_THIN, SND_DELAY_CONTROLS };

typedef struct {
    uint8_t *tape;
    uint32_t size, at, thin, count;
    float seconds, fixed, distance, speed, sway, sum, near_in[2];
    float target[SND_DELAY_CONTROLS], heard[SND_DELAY_CONTROLS];
    float low, dark[2], from[2], to[2];
    uint32_t wow, flutter, pan, still;
    float seconds_now, goal[SND_DELAY_CONTROLS];
    uint8_t held, held_now;
} snd_delay_t;

static inline uint8_t snd_press(float x)
{
    int32_t v = (int32_t)(snd_clamp(x, -1.0f, 1.0f) * 32000.0f);
    uint32_t sign = v < 0 ? 128u : 0u, size = (uint32_t)(v < 0 ? -v : v) + 132u, high = 24u - (uint32_t)__builtin_clz(size);
    return (uint8_t)(sign | high << 4 | (size >> (high + 3u) & 15u));
}

static float snd_tape_level[256];

static void snd_tape_levels(void)
{
    for (uint32_t code = 0; code < 256; code++) {
        int32_t size = (int32_t)((((code & 15u) << 3) + 132u) << (code >> 4 & 7u)) - 132;
        snd_tape_level[code] = (float)(code & 128u ? -size : size) * (1.0f / 32000.0f);
    }
}

static void snd_delay_time(snd_delay_t *d, uint32_t place, float beat_seconds)
{
    float longest = (float)(d->size - 200u) * (float)d->thin / SND_RATE;
    float seconds = d->fixed > 0.0f ? d->fixed : SND_TIME_BEATS[place < SND_TIMES ? place : SND_TIMES - 1u] * snd_clamp(beat_seconds, 0.1f, 4.0f);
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
    case SND_DELAY_SPREAD: case SND_DELAY_THIN: d->target[control] = part; break;
    default: break;
    }
}

static void snd_delay_hold(snd_delay_t *d, int held)
{
    d->held = (uint8_t)(held != 0);
    if (!held && d->target[SND_DELAY_FEEDBACK] > 0.95f) d->target[SND_DELAY_FEEDBACK] = 0.95f;
}

static void snd_delay_start(snd_delay_t *d, uint8_t *memory, uint32_t bytes, uint32_t thin)
{
    *d = (snd_delay_t){.tape = memory, .size = bytes, .thin = thin};
    for (uint32_t i = 0; i < bytes; i++) memory[i] = 0;
    snd_tape_levels();
    snd_delay_time(d, SND_TIME_BASE, 0.5f);
    d->seconds_now = d->seconds;
    d->distance = d->seconds * SND_RATE / (float)thin;
    snd_delay_set(d, SND_DELAY_FEEDBACK, 6703);
    snd_delay_set(d, SND_DELAY_TONE, 5734);
    snd_delay_set(d, SND_DELAY_WARBLE, 4096);
    snd_delay_set(d, SND_DELAY_SPREAD, SND_MIDDLE);
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) d->heard[c] = d->target[c];
    snd_delay_listen(d);
}

SND_RARE static void snd_delay_heal(snd_delay_t *d)
{
    static const float usual[SND_DELAY_CONTROLS] = {0.45f, -0.3f, 0.0625f, 0.5f, 0.0f};
    if (!(d->fixed > 0.0f && d->fixed < 60.0f)) d->fixed = 0.0f;
    if (!(d->seconds > 0.0f && d->seconds < 60.0f)) snd_delay_time(d, SND_TIME_BASE, 0.5f);
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) {
        if (!snd_sound_number(d->target[c])) d->target[c] = usual[c];
        d->heard[c] = d->target[c];
    }
    snd_delay_listen(d);
    d->distance = d->seconds * SND_RATE / (float)d->thin;
    d->speed = d->sway = d->sum = d->low = 0.0f;
    d->near_in[0] = d->near_in[1] = d->dark[0] = d->dark[1] = d->from[0] = d->from[1] = d->to[0] = d->to[1] = 0.0f;
}

static void snd_delay_steps(snd_delay_t *d, const float *in, float *mid, float *side, uint32_t n)
{
    float tape_rate = SND_RATE / (float)d->thin, over = 1.0f / (float)n, away[SND_BLOCK];
    float feedback = d->heard[SND_DELAY_FEEDBACK], ceiling = d->held_now ? 1.1f : 0.95f, spread = d->heard[SND_DELAY_SPREAD];
    if (feedback > ceiling) feedback = ceiling;
    float tone = 6000.0f * snd_pow2(2.5f * d->heard[SND_DELAY_TONE]) / tape_rate;
    float dark = 1.0f - snd_pow2(-9.0647f * snd_clamp(tone, 0.0f, 0.5f)), cut = 6.2831853f * 70.0f * snd_pow2(3.0f * d->heard[SND_DELAY_THIN]) / tape_rate;
    float goal = d->seconds_now * tape_rate, follow = 14.0f / tape_rate, smooth = d->thin > 2u ? 0.55f : 0.75f, warble = d->heard[SND_DELAY_WARBLE] * tape_rate;
    uint32_t wow = snd_step(0.7f / tape_rate), flutter = snd_step(6.3f / tape_rate), turn = snd_step(0.5f / (d->seconds_now * tape_rate));
    float bend = d->sway * (0.0022f + 0.0018f * snd_sine(d->wow) + 0.00025f * snd_sine(d->flutter));
    float lean = spread * snd_sat(2.5f * snd_sine(d->pan + 0x40000000u)) * 0.71f, middle = 1.0f - 0.29f * spread;
    d->sway += (1.0f - snd_power(0.998f, n)) * (warble - d->sway);
    d->wow += wow * n;
    d->flutter += flutter * n;
    d->pan += turn * n;
    float bend_up = (d->sway * (0.0022f + 0.0018f * snd_sine(d->wow) + 0.00025f * snd_sine(d->flutter)) - bend) * over;
    float lean_up = (spread * snd_sat(2.5f * snd_sine(d->pan + 0x40000000u)) * 0.71f - lean) * over;
    float distance = d->distance, speed = d->speed, most = (float)(d->size - 3u);
    float gap = goal - distance;
    int lands = snd_abs(gap) < 1.0f && snd_abs(speed) < 1e-3f;
    if (lands) speed = snd_clamp(gap * over, -1e-3f, 1e-3f);
    for (uint32_t i = 0; i < n; i++) {
        if (lands) distance += speed;
        else if (distance != goal || speed != 0.0f) {
            speed += 0.02f * (snd_clamp((goal - distance) * follow, -2.0f, 0.8f) - speed);
            distance += speed;
        }
        bend += bend_up;
        away[i] = snd_clamp(distance + bend, 2.0f, most);
    }
    if (lands && snd_abs(gap) <= 1e-3f * (float)n) { distance = goal; speed = 0.0f; }
    d->distance = distance;
    d->speed = speed;
    float near0 = d->near_in[0], near1 = d->near_in[1], low = d->low, dark0 = d->dark[0], dark1 = d->dark[1];
    uint32_t at = d->at, size = d->size, written = 0;
    uint8_t *tape = d->tape;
    for (uint32_t i = 0; i < n; i++) {
        near0 += smooth * (in[i] - near0);
        near1 += smooth * (near0 - near1);
        float back = away[i];
        uint32_t whole = (uint32_t)back, first = at >= whole ? at - whole : at + size - whole;
        float one = snd_tape_level[tape[first]], two = snd_tape_level[tape[first ? first - 1u : size - 1u]];
        float y = one + (two - one) * (back - (float)whole);
        low += cut * (y - low);
        dark0 += dark * (y - low - dark0);
        dark1 += dark * (dark0 - dark1);
        uint32_t code = snd_press(snd_sat(near1 + feedback * dark1));
        written |= code;
        tape[at] = (uint8_t)code;
        if (++at == size) at = 0;
        lean += lean_up;
        mid[i] = dark1 * middle;
        side[i] = dark1 * lean;
    }
    d->still = written & 127u ? 0u : d->still + n;
    d->at = at;
    d->near_in[0] = snd_quiet(near0);
    d->near_in[1] = snd_quiet(near1);
    d->low = snd_quiet(low);
    d->dark[0] = snd_quiet(dark0);
    d->dark[1] = snd_quiet(dark1);
}

static void snd_delay_listen(snd_delay_t *d)
{
    d->seconds_now = d->seconds;
    d->held_now = d->held;
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) d->goal[c] = d->target[c];
}

static void snd_delay_ready(snd_delay_t *d, uint32_t frames)
{
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) d->heard[c] = snd_near(d->heard[c], d->goal[c], 0.0045f * (float)frames);
    if (d->at >= d->size) d->at = 0;
}

static int snd_delay_rests(const snd_delay_t *d, float fed)
{
    return d->still > d->size + 64u && fed == 0.0f && d->near_in[0] == 0.0f && d->near_in[1] == 0.0f && d->dark[1] == 0.0f;
}

static void snd_delay_jump(snd_delay_t *d)
{
    d->distance = d->seconds_now * SND_RATE / (float)d->thin;
    d->speed = 0.0f;
}

static int snd_delay_run(snd_delay_t *d, const float *sum, float *mid, float *side, uint32_t steps)
{
    float in[SND_BLOCK], fed = 0.0f;
    snd_delay_ready(d, steps * d->thin);
    SND_TWO
    for (uint32_t i = 0; i < steps; i++) {
        float x = 0.5f * sum[i];
        fed += snd_abs(x);
        in[i] = x;
    }
    if (snd_delay_rests(d, fed)) {
        snd_delay_jump(d);
        for (uint32_t i = 0; i < steps; i++) mid[i] = side[i] = 0.0f;
        return 0;
    }
    snd_delay_steps(d, in, mid, side, steps);
    return 1;
}

static int snd_delay_low(snd_delay_t *d, const float *sum, float *mid, float *side, uint32_t steps) { snd_delay_listen(d); return snd_delay_run(d, sum, mid, side, steps); }

static void snd_delay_block(snd_delay_t *d, const float *sum, float *left, float *right, uint32_t n)
{
    snd_delay_listen(d);
    float in[SND_BLOCK + 1], mid[SND_BLOCK + 1], side[SND_BLOCK + 1], fed = 0.0f;
    snd_delay_ready(d, n);
    if (d->count >= d->thin) d->count = 0;
    float averaged = 0.5f / (float)d->thin, part = 1.0f / (float)d->thin, gathered = d->sum;
    uint32_t count = d->count, thin = d->thin, steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        gathered += sum[i];
        if (++count < thin) continue;
        count = 0;
        fed += snd_abs(gathered);
        in[steps++] = gathered * averaged;
        gathered = 0.0f;
    }
    d->sum = gathered;
    if (snd_delay_rests(d, fed) && d->from[0] == 0.0f && d->from[1] == 0.0f && d->to[0] == 0.0f && d->to[1] == 0.0f) {
        d->count = count;
        snd_delay_jump(d);
        for (uint32_t i = 0; i < n; i++) left[i] = right[i] = 0.0f;
        return;
    }
    if (steps) snd_delay_steps(d, in, mid, side, steps);
    count = d->count;
    float l = d->from[0], q = d->from[1], l_up = (d->to[0] - l) * part, q_up = (d->to[1] - q) * part;
    l += l_up * (float)count;
    q += q_up * (float)count;
    for (uint32_t i = 0, step = 0; i < n; i++) {
        left[i] = l;
        right[i] = q;
        l += l_up;
        q += q_up;
        if (++count < thin) continue;
        count = 0;
        d->from[0] = l = d->to[0];
        d->from[1] = q = d->to[1];
        d->to[0] = mid[step] + side[step];
        d->to[1] = mid[step] - side[step];
        step++;
        l_up = (d->to[0] - l) * part;
        q_up = (d->to[1] - q) * part;
    }
    d->count = count;
}
