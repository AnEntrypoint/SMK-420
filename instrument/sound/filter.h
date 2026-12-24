/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

typedef struct {
    float position, heard, target_resonance, resonance, wet, coefficient[5], state[2][4];
    float down, up, trim;
    int8_t side;
    uint8_t thin;
} snd_filter_t;

static float snd_octaves(float ratio)
{
    snd_bits_t b = {.f = ratio};
    float sum = (float)((int32_t)(b.u >> 23) - 127), bit = 0.5f;
    b.u = (b.u & 0x7FFFFFu) | 0x3F800000u;
    for (uint32_t i = 0; i < 16; i++, bit *= 0.5f) {
        b.f *= b.f;
        if (b.f >= 2.0f) { b.f *= 0.5f; sum += bit; }
    }
    return sum;
}

static void snd_filter_start(snd_filter_t *f, float floor_hertz, float ceiling_hertz)
{
    *f = (snd_filter_t){.down = snd_octaves(floor_hertz * (1.0f / 18000.0f)), .up = snd_octaves(ceiling_hertz * 0.05f), .trim = 1.0f};
}

static void snd_filter_heal(snd_filter_t *f)
{
    if (!snd_sound_number(f->position)) f->position = 0.0f;
    if (!snd_sound_number(f->target_resonance)) f->target_resonance = 0.0f;
    f->heard = f->wet = 0.0f;
    f->resonance = f->target_resonance;
    f->trim = 1.0f;
    f->side = 0;
    for (uint32_t i = 0; i < 4; i++) f->state[0][i] = f->state[1][i] = 0.0f;
}

static void snd_filter_set(snd_filter_t *f, int32_t value) { f->position = snd_two_sided(value); }
static void snd_filter_resonance(snd_filter_t *f, int32_t value) { f->target_resonance = snd_part_of(value); }

enum { SND_FILTER_SPAN = 8 };
typedef struct { float c[5], up[5], wet, wet_up, dry, dry_up; } snd_sweep_t;

static inline __attribute__((always_inline)) void snd_filter_side(const snd_sweep_t *w, float *io, float *s, uint32_t n, int low, int still)
{
    float g = w->c[0], r0 = w->c[1], d0 = w->c[2], r1 = w->c[3], d1 = w->c[4], wet = w->wet, wet_up = w->wet_up, dry = w->dry, dry_up = w->dry_up, s0 = s[0], s1 = s[1], s2 = s[2], s3 = s[3];
    uint32_t spans = (n == SND_BLOCK ? SND_BLOCK : SND_BLOCK / 2) / SND_FILTER_SPAN;
    for (;;) {
        spans = SND_SEEN(spans);
        if (spans > SND_BLOCK / SND_FILTER_SPAN) spans = SND_BLOCK / SND_FILTER_SPAN;
        if (!spans) break;
        SND_TWO
        for (uint32_t i = 0; i < SND_FILTER_SPAN; i++) {
            float x = io[i], high = (x - r0 * s0 - s1) * d0, step = g * high, band = step + s0;
            s0 = band + step;
            step = g * band;
            float deep = step + s1;
            s1 = deep + step;
            high = ((low ? deep : high) - r1 * s2 - s3) * d1;
            step = g * high;
            band = step + s2;
            s2 = snd_clamp(band + step, -5.0f, 5.0f);
            s2 -= s2 * s2 * s2 * 0.0113f;
            step = g * band;
            deep = step + s3;
            s3 = deep + step;
            float y = low ? deep : high;
            if (still) { io[i] = y * wet; continue; }
            wet += wet_up;
            dry += dry_up;
            io[i] = x * dry + y * wet;
        }
        io += SND_FILTER_SPAN;
        if (!still) { g += w->up[0]; r0 += w->up[1]; d0 += w->up[2]; r1 += w->up[3]; d1 += w->up[4]; }
        spans--;
    }
    s[0] = snd_quiet(s0);
    s[1] = snd_quiet(s1);
    s[2] = snd_quiet(s2);
    s[3] = snd_quiet(s3);
}

static __attribute__((noinline)) void snd_filter_channel(const snd_sweep_t *w, float *io, float *state, uint32_t n, int dark, int still)
{
    if (dark && still) snd_filter_side(w, io, state, n, 1, 1);
    else if (dark) snd_filter_side(w, io, state, n, 1, 0);
    else if (still) snd_filter_side(w, io, state, n, 0, 1);
    else snd_filter_side(w, io, state, n, 0, 0);
}

static void snd_filter_steps(snd_filter_t *f, float *left, float *right, uint32_t n, uint32_t thin)
{
    float share_now = 0.0045f * (float)(n * thin);
    int turned = f->thin != thin;
    f->thin = (uint8_t)thin;
    if (!snd_sound_number(f->heard)) f->heard = f->position;
    f->heard += snd_clamp(snd_near(f->heard, f->position, share_now) - f->heard, -0.02f, 0.02f);
    f->resonance = snd_near(f->resonance, f->target_resonance, share_now);
    float size = snd_abs(f->heard), wet = snd_clamp(size * 25.0f - 1.0f, 0.0f, 1.0f);
    if (wet <= 0.0f && f->wet <= 0.0f) {
        f->side = 0;
        for (uint32_t i = 0; i < 4; i++) f->state[0][i] = f->state[1][i] = 0.0f;
        return;
    }
    int8_t side = f->heard < 0.0f ? -1 : 1;
    int fresh = f->side != side;
    f->side = side;
    float hertz = side < 0 ? 18000.0f * snd_pow2(f->down * size)
                           : 20.0f * snd_pow2(f->up * size);
    float g = snd_tan(snd_clamp(hertz * (float)thin * (1.0f / SND_RATE), 1e-5f, 0.45f)), r = f->resonance, peaked = r < 0.9f ? r * 1.1111f : 1.0f;
    float k0 = 1.848f, k1 = 0.765f * (1.0f - peaked * (1.9f - 0.94f * peaked)) - (r > 0.9f ? (r - 0.9f) * 1.0f : 0.0f);
    float a = 1.0f / (1.0f + g * (g + k0)), b = 1.0f / (1.0f + g * (g + k1)), over = 1.0f / (float)n, trim = 1.0f / (1.0f + 0.45f * peaked);
    float goal[5] = {g, g + k0, a, g + k1, b}, share = 0.5f * (float)SND_FILTER_SPAN * over;
    snd_sweep_t w;
    for (uint32_t i = 0; i < 5; i++) {
        float was = fresh || turned ? goal[i] : f->coefficient[i], up = (goal[i] - was) * share;
        w.c[i] = was + up;
        w.up[i] = up + up;
        f->coefficient[i] = goal[i];
    }
    float gain = fresh ? trim : f->trim, mix = fresh ? 0.0f : f->wet;
    w.wet = gain * mix;
    w.wet_up = (trim * wet - w.wet) * over;
    w.dry = 1.0f - mix;
    w.dry_up = (mix - wet) * over;
    int still = w.wet_up == 0.0f && w.dry_up == 0.0f && w.dry == 0.0f;
    for (uint32_t i = 0; still && i < 5; i++) if (w.up[i] != 0.0f) still = 0;
    snd_filter_channel(&w, left, f->state[0], n, side < 0, still);
    if (right) snd_filter_channel(&w, right, f->state[1], n, side < 0, still);
    if (!right) for (uint32_t i = 0; i < 4; i++) f->state[1][i] = f->state[0][i];
    f->trim = trim;
    f->wet = wet;
}

static void snd_filter_block(snd_filter_t *f, float *left, float *right, uint32_t n) { snd_filter_steps(f, left, right, n, 1); }

typedef struct { float target, goal, heard, own, low[2][2], cut; uint8_t thrown, full; } snd_send_t;

static void snd_send_start(snd_send_t *s, float cut_hertz)
{
    *s = (snd_send_t){.cut = cut_hertz > 0.0f ? 1.0f - snd_pow2(-9.0647f * cut_hertz / SND_RATE) : 0.0f};
}
static void snd_send_set(snd_send_t *s, int32_t value) { s->target = snd_part_of(value) * snd_part_of(value); }

static void snd_send_listen(snd_send_t *s) { s->goal = s->target; s->full = s->thrown; }

static inline float snd_send_now(snd_send_t *s, float *gain, float extra, float extra_up, uint32_t n, uint32_t thin)
{
    float now = snd_near(s->heard, s->full ? 1.0f : s->own > 0.0f ? snd_clamp(s->goal + s->own, 0.0f, 1.0f) : s->goal, 0.0045f * (float)(n * thin)), up = (now - s->heard) / (float)n + extra_up;
    *gain = s->heard + extra;
    s->heard = now;
    return up;
}

static inline float snd_send_cut(float *low, float share, float x)
{
    low[0] += share * (x - low[0]);
    x -= low[0];
    low[1] += share * (x - low[1]);
    return x - low[1];
}

static void snd_send_steps(snd_send_t *room, snd_send_t *tape, float more, float more_up, const float *left, const float *right, float *sum, float *difference, float *echo, uint32_t n, uint32_t thin)
{
    float to_room, to_tape, room_up = snd_send_now(room, &to_room, more, more_up, n, thin), tape_up = snd_send_now(tape, &to_tape, 0.0f, 0.0f, n, thin);
    float room_cut = thin == 2u ? room->cut * (2.0f - room->cut) : room->cut, tape_cut = thin == 2u ? tape->cut * (2.0f - tape->cut) : tape->cut;
    int roomy = to_room > 0.0f || room_up > 0.0f, taped = to_tape > 0.0f || tape_up > 0.0f;
    if (!roomy) room->low[0][0] = room->low[0][1] = room->low[1][0] = room->low[1][1] = 0.0f;
    if (!taped) tape->low[0][0] = tape->low[0][1] = 0.0f;
    if (room->cut > 0.0f) {
        if (roomy) for (uint32_t i = 0; i < n; i++) {
            to_room += room_up;
            sum[i] += to_room * snd_send_cut(room->low[0], room_cut, left[i] + right[i]);
            difference[i] += to_room * snd_send_cut(room->low[1], room_cut, left[i] - right[i]);
        }
        if (taped) for (uint32_t i = 0; i < n; i++) {
            to_tape += tape_up;
            echo[i] += to_tape * snd_send_cut(tape->low[0], tape_cut, left[i] + right[i]);
        }
        for (uint32_t i = 0; i < 2; i++) {
            room->low[0][i] = snd_quiet(room->low[0][i]);
            room->low[1][i] = snd_quiet(room->low[1][i]);
            tape->low[0][i] = snd_quiet(tape->low[0][i]);
        }
        return;
    }
    if (roomy && taped && left == right) {
        to_room += to_room;
        room_up += room_up;
        to_tape += to_tape;
        tape_up += tape_up;
        for (uint32_t i = 0; i < n; i++) {
            float x = left[i];
            to_room += room_up;
            to_tape += tape_up;
            sum[i] += to_room * x;
            echo[i] += to_tape * x;
        }
    } else if (roomy && taped) for (uint32_t i = 0; i < n; i++) {
        float l = left[i], r = right[i], both = l + r;
        to_room += room_up;
        to_tape += tape_up;
        sum[i] += to_room * both;
        difference[i] += to_room * (l - r);
        echo[i] += to_tape * both;
    } else if (roomy) for (uint32_t i = 0; i < n; i++) {
        float l = left[i], r = right[i];
        to_room += room_up;
        sum[i] += to_room * (l + r);
        difference[i] += to_room * (l - r);
    } else if (taped) for (uint32_t i = 0; i < n; i++) {
        to_tape += tape_up;
        echo[i] += to_tape * (left[i] + right[i]);
    }
}

static void snd_send_block(snd_send_t *room, snd_send_t *tape, float more, float more_up, const float *left, const float *right, float *sum, float *difference, float *echo, uint32_t n)
{
    snd_send_listen(room);
    snd_send_listen(tape);
    snd_send_steps(room, tape, more, more_up, left, right, sum, difference, echo, n, 1);
}
