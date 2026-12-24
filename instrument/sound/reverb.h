/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "root.h"
#include "spring.h"

enum { SND_LINES = 8, SND_SPREADERS = 4, SND_REVERB_WORDS = 8269 };
static const uint16_t SND_LINE[SND_LINES] = {601, 691, 773, 863, 967, 1049, 1151, 1259};
static const uint16_t SND_SPREADER[SND_SPREADERS] = {113, 162, 241, 399};
enum snd_room { SND_ROOM, SND_HALL, SND_ENDLESS };

typedef struct {
    int16_t *memory;
    uint16_t at[SND_LINES], spread_at[SND_SPREADERS];
    float tail, tone_target, tone, feed[SND_LINES], damp[SND_LINES], low[SND_LINES], input, input_heard;
    float size, size_was, across, thinned[2], from[2], to[2], open, sway, spread, longer, filled, feed_up[SND_LINES];
    uint32_t drift, still;
    uint8_t half, frozen, room, tank, tank_goal, turn;
    uint32_t struck;
    struct { float tail, tone; uint32_t strike; uint8_t frozen, tank; } asked;
    snd_spring_t spring;
} snd_reverb_t;

enum { SND_TANK_LEAVES = 16 };

static void snd_reverb_tail(snd_reverb_t *r, int32_t value)
{
    r->asked.tail = 0.3f * snd_pow2(6.6438562f * snd_part_of(value));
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
static void snd_reverb_tone(snd_reverb_t *r, int32_t value) { r->asked.tone = snd_two_sided(value); }
static void snd_reverb_tank(snd_reverb_t *r, uint32_t tank) { r->asked.tank = (uint8_t)(tank != 0); }
static void snd_reverb_strike(snd_reverb_t *r, int32_t value) { if (value > 0) r->asked.strike = ((r->asked.strike >> 16) + 1u) << 16 | ((uint32_t)value & 0xFFFFu); }
static void snd_reverb_listen(snd_reverb_t *r)
{
    uint32_t strike = r->asked.strike;
    r->tail = r->asked.tail;
    r->tone_target = r->asked.tone;
    r->frozen = r->asked.frozen;
    r->tank_goal = r->asked.tank;
    if (strike == r->struck) return;
    r->struck = strike;
    if (!r->tank) return;
    snd_spring_strike(&r->spring, (int32_t)(strike & 0xFFFFu));
    r->still = 0;
}
static void snd_reverb_freeze(snd_reverb_t *r, int on) { r->asked.frozen = (uint8_t)(on != 0); }

SND_RARE static void snd_reverb_start(snd_reverb_t *r, int16_t *memory)
{
    *r = (snd_reverb_t){.memory = memory, .size = 0.8f, .size_was = 0.8f, .across = 1.0f, .room = SND_HALL, .open = 1.0f, .spread = 0.62f, .tone_target = -0.3f, .tone = -0.3f, .asked = {.tail = 3.0f, .tone = -0.3f}};
    for (uint32_t i = 0; i < SND_REVERB_WORDS; i++) memory[i] = 0;
    r->tail = 3.0f;
    snd_spring_start(&r->spring);
}

SND_RARE static void snd_reverb_heal(snd_reverb_t *r)
{
    static const float sizes[3] = {0.42f, 0.8f, 1.0f};
    for (uint32_t i = 0; i < SND_LINES; i++) r->low[i] = r->feed[i] = 0.0f;
    r->size = r->size_was = sizes[r->room < 3u ? r->room : SND_HALL];
    if (!snd_sound_number(r->asked.tone)) r->asked.tone = -0.3f;
    r->tone_target = r->asked.tone;
    r->tone = r->tone_target;
    if (!snd_sound_number(r->asked.tail)) r->asked.tail = 3.0f;
    r->tail = r->asked.tail;
    r->input = r->input_heard = r->filled = r->sway = r->longer = 0.0f;
    r->thinned[0] = r->thinned[1] = r->from[0] = r->from[1] = r->to[0] = r->to[1] = 0.0f;
    r->across = r->open = 1.0f;
    r->spread = 0.62f;
    snd_spring_start(&r->spring);
    if (!r->tank) return;
    snd_coil_t *coils = snd_spring_memory(r->memory);
    for (uint32_t i = 0; i < SND_SPRING_FLOATS; i++) if (!snd_sound_number(coils[i])) coils[i] = 0.0f;
}

static inline int16_t snd_word(float x)
{
    int32_t v = (int32_t)(x * 16384.0f + 32768.5f);
    if ((uint32_t)v > 65535u) v = v < 0 ? 1 : 65535;
    return (int16_t)(v - 32768);
}

enum { SND_HALF = SND_BLOCK / 2 + 1 };

static void snd_spread(int16_t *line, uint32_t length, uint32_t at, float *x, float amount, uint32_t n)
{
    for (uint32_t turns = 0; n && turns < 2u; turns++) {
        uint32_t span = length - at < n ? length - at : n;
        SND_UNTOLD(span);
        int16_t *to = line + at;
        n -= span;
        at = 0;
        SND_TWO
        for (uint32_t i = 0; i < span && i < SND_BLOCK; i++) {
            float old = (float)to[i] * (1.0f / 16384.0f), fed = x[i] - amount * old;
            to[i] = snd_word(fed);
            x[i] = old + amount * fed;
        }
        x += span;
    }
}

static void snd_line_write(int16_t *line, uint32_t length, uint32_t at, const float *y, const float *in, const float *wide, float side, uint32_t n)
{
    for (uint32_t turns = 0; n && turns < 2u; turns++) {
        uint32_t span = length - at < n ? length - at : n;
        SND_UNTOLD(span);
        int16_t *to = line + at;
        n -= span;
        at = 0;
        SND_TWO
        for (uint32_t i = 0; i < span && i < SND_BLOCK; i++) to[i] = snd_word(y[i] * 0.35355339f + in[i] + wide[i] * side);
        y += span;
        in += span;
        wide += span;
    }
}

static void snd_line_heard(const int16_t *line, uint32_t length, uint32_t at, float back, float sway, float sway_up, float *y, uint32_t n)
{
    if (!(back >= 64.0f && back <= (float)(length - 8u))) back = (float)(length - 8u);
    if (!(sway >= 0.0f && sway <= 7.0f && sway + sway_up * (float)n >= 0.0f && sway + sway_up * (float)n <= 7.0f)) sway = sway_up = 0.0f;
    if (sway <= 0.0f && sway_up <= 0.0f) {
        uint32_t whole = (uint32_t)back, first = at >= whole ? at - whole : at + length - whole;
        for (uint32_t turns = 0; n && turns < 2u; turns++) {
            uint32_t span = length - first < n ? length - first : n;
            SND_UNTOLD(span);
            const int16_t *from = line + first;
            n -= span;
            first = 0;
            SND_FOUR
            for (uint32_t i = 0; i < span && i < SND_BLOCK; i++) y[i] = (float)from[i] * (1.0f / 16384.0f);
            y += span;
        }
        return;
    }
    int32_t bend = (int32_t)(sway * 32768.0f), bend_up = (int32_t)(sway_up * 32768.0f);
    uint32_t start = at + length - (uint32_t)back;
    for (uint32_t i = 0; i < n; i++, bend += bend_up) {
        uint32_t first = start + i - (uint32_t)(bend >> 15);
        if (first >= length) first -= length;
        int32_t one = line[first], two = line[first ? first - 1u : length - 1u];
        y[i] = (float)(one * 32768 + (two - one) * (bend & 32767)) * (1.0f / 536870912.0f);
    }
}

static void snd_reverb_steps(snd_reverb_t *r, float *in, const float *wide, float *left, float *right, uint32_t n)
{
    float y[SND_LINES][SND_HALF], share = 1.0f - snd_power(0.997f, n), over = 1.0f / (float)n;
    int16_t *line = r->memory;
    for (uint32_t i = 0; SND_SEEN(i) < SND_SPREADERS; i++) {
        snd_spread(line, SND_SPREADER[i], r->spread_at[i], in, r->spread, n);
        r->spread_at[i] = (uint16_t)(r->spread_at[i] + n < SND_SPREADER[i] ? r->spread_at[i] + n : r->spread_at[i] + n - SND_SPREADER[i]);
        line += SND_SPREADER[i];
    }
    float moving = r->frozen ? 0.0f : 1.0f, open = r->open, sway = r->sway, across = r->across;
    r->open += share * (moving - open);
    r->sway += share * (3.0f * moving - sway);
    if (r->frozen && r->sway < 0.001f) r->open = r->sway = 0.0f;
    if (!r->frozen && r->open > 0.9999f) r->open = 1.0f;
    if (across < 1.0f) r->across = snd_clamp(across + 0.0005f * (float)n, 0.0f, 1.0f);
    uint32_t drift = r->drift + 107374u;
    r->drift += 107374u * n;
    int16_t *lines = line;
    for (uint32_t i = 0; SND_SEEN(i) < SND_LINES; i++) {
        uint32_t length = SND_LINE[i], at = r->at[i];
        float bend = 0.0f, bend_up = 0.0f, room = (float)(length - 8u), *to = y[i];
        if (i < 4u && (sway > 0.0f || r->sway > 0.0f)) {
            bend = sway * (1.0f + snd_sine(drift + i * 0x40000000u));
            bend_up = (r->sway * (1.0f + snd_sine(drift + 107374u * n + i * 0x40000000u)) - bend) * over;
        }
        snd_line_heard(line, length, at, room * r->size, bend, bend_up, to, n);
        if (across < 1.0f) {
            float before[SND_HALF], x = across;
            snd_line_heard(line, length, at, room * r->size_was, bend, bend_up, before, n);
            for (uint32_t j = 0; j < n; j++, x += 0.0005f) to[j] = snd_mix(before[j], to[j], x < 1.0f ? x : 1.0f);
        }
        float low = r->low[i], damp = r->damp[i], feed = r->feed[i], feed_up = r->feed_up[i];
        if (open >= 1.0f && r->open >= 1.0f && feed_up == 0.0f) for (uint32_t j = 0; j < n; j++) {
            low += damp * (to[j] - low);
            to[j] = low * feed;
        } else {
            float x = open, up = (r->open - open) * over;
            for (uint32_t j = 0; j < n; j++, x += up) {
                float heard = to[j];
                low += damp * (heard - low);
                feed += feed_up;
                to[j] = snd_mix(heard, low, x) * feed;
            }
            r->feed[i] = feed;
        }
        r->low[i] = low;
        line += length;
    }
    for (uint32_t j = 0; j < n; j++) {
        float a0 = y[0][j], a1 = y[1][j], a2 = y[2][j], a3 = y[3][j], a4 = y[4][j], a5 = y[5][j], a6 = y[6][j], a7 = y[7][j];
        left[j] = 1.25f * (a0 - a2 + a4 - a6);
        right[j] = 1.25f * (a1 - a3 + a5 - a7);
        float b0 = a0 + a4, b4 = a0 - a4, b1 = a1 + a5, b5 = a1 - a5, b2 = a2 + a6, b6 = a2 - a6, b3 = a3 + a7, b7 = a3 - a7;
        a0 = b0 + b2; a2 = b0 - b2; a1 = b1 + b3; a3 = b1 - b3; a4 = b4 + b6; a6 = b4 - b6; a5 = b5 + b7; a7 = b5 - b7;
        y[0][j] = a0 + a1; y[1][j] = a0 - a1; y[2][j] = a2 + a3; y[3][j] = a2 - a3;
        y[4][j] = a4 + a5; y[5][j] = a4 - a5; y[6][j] = a6 + a7; y[7][j] = a6 - a7;
    }
    line = lines;
    for (uint32_t i = 0; SND_SEEN(i) < SND_LINES; i++) {
        uint32_t at = r->at[i], length = SND_LINE[i];
        snd_line_write(line, length, at, y[i], in, wide, i & 1u ? 1.0f : -1.0f, n);
        r->at[i] = (uint16_t)(at + n < length ? at + n : at + n - length);
        line += length;
    }
}

static int snd_reverb_ready(snd_reverb_t *r, float fed, uint32_t n)
{
    float share = 0.0045f * (float)n;
    r->still = r->frozen || fed > 1e-9f || r->filled > 1e-12f ? 0u : r->still + n;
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
    if (r->still <= 8192u) return 1;
    r->still = 8193u;
    r->input_heard = r->input;
    r->from[0] = r->from[1] = r->to[0] = r->to[1] = 0.0f;
    return 0;
}

SND_RARE static float snd_reverb_turns(snd_reverb_t *r)
{
    uint32_t turn = r->turn++;
    if (turn < SND_TANK_LEAVES) return 1.0f - (float)(turn + 1u) * (1.0f / (float)SND_TANK_LEAVES);
    uint32_t piece = turn - SND_TANK_LEAVES, each = SND_REVERB_WORDS / SND_TANK_LEAVES + 1u, from = piece * each, to = from + each < SND_REVERB_WORDS ? from + each : SND_REVERB_WORDS;
    for (uint32_t i = from; i < to; i++) r->memory[i] = 0;
    if (piece < SND_TANK_LEAVES - 1u) return 0.0f;
    for (uint32_t i = 0; i < SND_LINES; i++) r->low[i] = 0.0f;
    snd_spring_start(&r->spring);
    r->tank = r->tank_goal;
    r->filled = 0.0f;
    r->turn = 0;
    return 0.0f;
}

static void snd_reverb_run(snd_reverb_t *r, const float *sum, const float *difference, float *left, float *right, uint32_t steps)
{
    float fed = 0.0f, in[SND_HALF], wide[SND_HALF], open_was = r->turn && r->turn <= SND_TANK_LEAVES ? 1.0f - (float)r->turn * (1.0f / (float)SND_TANK_LEAVES) : r->turn ? 0.0f : 1.0f, open = r->tank == r->tank_goal && !r->turn ? 1.0f : snd_reverb_turns(r);
    if (open <= 0.0f && open_was <= 0.0f) { for (uint32_t i = 0; i < steps; i++) left[i] = right[i] = 0.0f; return; }
    SND_TWO
    for (uint32_t i = 0; i < steps; i++) fed += snd_abs(sum[i]) + snd_abs(difference[i]);
    if (!snd_reverb_ready(r, fed, 2u * steps)) {
        for (uint32_t i = 0; i < steps; i++) left[i] = right[i] = 0.0f;
        return;
    }
    float gain = r->input_heard, up = (r->input - gain) / (float)steps, middle = r->thinned[0], side = r->thinned[1];
    SND_TWO
    for (uint32_t i = 0; i < steps; i++) {
        gain += up;
        middle += 0.91f * (0.5f * sum[i] * gain - middle);
        side += 0.91f * (0.25f * difference[i] * gain - side);
        in[i] = middle;
        wide[i] = side;
    }
    r->thinned[0] = snd_quiet(middle);
    r->thinned[1] = snd_quiet(side);
    r->input_heard = r->input;
    if (r->tank) snd_spring_steps(&r->spring, r->memory, in, wide, left, right, r->tail > r->longer ? r->tail : r->longer, snd_clamp(1.6f * r->damp[0], 0.05f, 0.9f), r->frozen, steps);
    else snd_reverb_steps(r, in, wide, left, right, steps);
    for (uint32_t i = 0; i < SND_LINES; i++) r->low[i] = snd_quiet(r->low[i]);
    if (r->tank) r->filled = r->spring.last[0] * r->spring.last[0] + r->spring.last[1] * r->spring.last[1] > 1e-10f ? 1e-6f : 0.0f;
    if (open == 1.0f && open_was == 1.0f) return;
    float loud = open_was, loud_up = (open - open_was) / (float)steps;
    for (uint32_t i = 0; i < steps; i++) { loud += loud_up; left[i] *= loud; right[i] *= loud; }
}

static void snd_reverb_low(snd_reverb_t *r, const float *sum, const float *difference, float *left, float *right, uint32_t steps) { snd_reverb_listen(r); snd_reverb_run(r, sum, difference, left, right, steps); }

static void snd_reverb_block(snd_reverb_t *r, const float *sum, const float *difference, float *left, float *right, uint32_t n)
{
    snd_reverb_listen(r);
    float fed = 0.0f;
    for (uint32_t i = 0; i < n; i++) fed += snd_abs(sum[i]) + snd_abs(difference[i]);
    if (!snd_reverb_ready(r, fed, n)) {
        for (uint32_t i = 0; i < n; i++) left[i] = right[i] = 0.0f;
        return;
    }
    float up = (r->input - r->input_heard) / (float)n;
    float in[SND_HALF], wide[SND_HALF], one[SND_HALF], two[SND_HALF], gain = r->input_heard, middle = r->thinned[0], side = r->thinned[1];
    uint32_t steps = 0, first = r->half;
    for (uint32_t i = 0; i < n; i++) {
        gain += up;
        middle += 0.7f * (0.5f * sum[i] * gain - middle);
        side += 0.7f * (0.25f * difference[i] * gain - side);
        if (!((i + first) & 1u)) { in[steps] = middle; wide[steps++] = side; }
    }
    r->thinned[0] = middle;
    r->thinned[1] = side;
    if (steps) snd_reverb_steps(r, in, wide, one, two, steps);
    uint32_t step = 0;
    for (uint32_t i = 0; i < n; i++) {
        r->half ^= 1u;
        if (r->half) {
            left[i] = r->from[0] = r->to[0];
            right[i] = r->from[1] = r->to[1];
            r->to[0] = one[step];
            r->to[1] = two[step++];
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
