/* SPDX-License-Identifier: GPL-3.0-only OR MIT
 * Copyright (C) 2026 lanmower */
#pragma once
#include "sine.h"

enum { SND_OSCILLATORS = 7 };

typedef struct { float at[2], slope[2], (*jump)[SND_BLOCK + 4]; } snd_stack_t;

static inline float snd_signed(uint32_t phase) { return (float)(int32_t)(phase ^ 0x80000000u) * (1.0f / 2147483648.0f); }

static void snd_stack_heard(snd_stack_t *k, uint32_t side, float *to, uint32_t n)
{
    float *jump = k->jump[side], slope = k->slope[side], at = k->at[side] - slope;
    SND_EACH(i, n, SND_FOUR) {
        at += slope;
        at += jump[i];
        jump[i] = 0.0f;
        to[i] = at;
    }
    jump += n == SND_BLOCK ? SND_BLOCK : SND_BLOCK / 2;
    jump[0] = jump[1] = jump[2] = jump[3] = 0.0f;
    if (!side && !snd_sound_number(at)) for (uint32_t i = 0; i < SND_BLOCK + 4u; i++) k->jump[1][i] = 0.0f;
}

static inline __attribute__((always_inline)) void snd_saw(snd_stack_t *k, uint32_t n, uint32_t phase, uint32_t step, float gain, float turned)
{
    float over = 1.0f / (float)step, start = snd_signed(phase), climb = (float)step * (1.0f / 2147483648.0f);
    float *mid = k->jump[0], *side = k->jump[1];
    k->at[0] += gain * start;
    k->slope[0] += gain * climb;
    k->at[1] += turned * start;
    k->slope[1] += turned * climb;
    if (phase < step) {
        float t = 1.0f - (float)phase * over, after = t * t;
        mid[0] += gain * after;
        mid[1] -= gain * after;
        side[0] += turned * after;
        side[1] -= turned * after;
    }
    uint32_t next = ~phase / step + 1u, i = next;
    while (i <= n && i <= SND_BLOCK) {
        phase += step * next;
        float t = (float)phase * over, before = t * t, after = 1.0f - t - t + before, drop = before + after - 2.0f;
        mid[i - 1u] -= gain * before;
        mid[i] += gain * drop;
        mid[i + 1u] -= gain * after;
        side[i - 1u] -= turned * before;
        side[i] += turned * drop;
        side[i + 1u] -= turned * after;
        next = ~phase / step + 1u;
        i += next;
    }
}

static inline __attribute__((always_inline)) void snd_fine_jumps(float t, float *j)
{
    float r = 1.0f - t;
    j[0] = t * t * (0.05735262f - t * (0.06533193f + t * 0.06382966f));
    j[4] = r * r * (0.05735262f - r * (0.06533193f + r * 0.06382966f));
    j[1] = -0.07180898f - t * (0.3366092f + t * (0.6141157f + t * (0.1898932f - t * 0.2842361f)));
    j[3] = -0.07180898f - r * (0.3366092f + r * (0.6141157f + r * (0.1898932f - r * 0.2842361f)));
    j[2] = -2.0f - j[0] - j[1] - j[3] - j[4];
}

static void snd_saw_fine(snd_stack_t *k, uint32_t n, uint32_t phase, uint32_t step, float gain, float turned)
{
    float over = 1.0f / (float)step, start = snd_signed(phase), climb = (float)step * (1.0f / 2147483648.0f), j[5];
    float *mid = k->jump[0], *side = k->jump[1];
    k->at[0] += gain * start;
    k->slope[0] += gain * climb;
    k->at[1] += turned * start;
    k->slope[1] += turned * climb;
    if (phase < step + step) {
        int just = phase < step;
        snd_fine_jumps((float)(just ? phase : phase - step) * over, j);
        float next = just ? j[3] : j[4], last = just ? j[4] : 0.0f;
        mid[0] -= gain * (next + last);
        mid[1] += gain * next;
        mid[2] += gain * last;
        side[0] -= turned * (next + last);
        side[1] += turned * next;
        side[2] += turned * last;
    }
    uint32_t next = ~phase / step + 1u, i = next;
    for (; i <= n + 1u && i <= SND_BLOCK + 1u; i += next) {
        phase += step * next;
        snd_fine_jumps((float)phase * over, j);
        next = ~phase / step + 1u;
        if (i < 2u) { mid[0] += gain * j[0]; side[0] += turned * j[0]; j[0] = 0.0f; }
        float *m = mid + i - 1u, *s = side + i - 1u;
        if (j[0] != 0.0f) { m[-1] += gain * j[0]; s[-1] += turned * j[0]; }
        m[0] += gain * j[1];
        m[1] += gain * j[2];
        m[2] += gain * j[3];
        m[3] += gain * j[4];
        s[0] += turned * j[1];
        s[1] += turned * j[2];
        s[2] += turned * j[3];
        s[3] += turned * j[4];
    }
}

static inline float snd_corner(uint32_t phase, uint32_t step, float over)
{
    if (phase < step) { float t = (float)phase * over; return t + t - t * t - 1.0f; }
    if (phase > 0u - step) { float t = (float)(0u - phase) * over; return t * t - t - t + 1.0f; }
    return 0.0f;
}

static void snd_saw_synced(snd_stack_t *k, uint32_t n, uint32_t phase, uint32_t step, float ratio, float gain, float turned)
{
    uint32_t ratio16 = (uint32_t)(ratio * 65536.0f), part = ratio16 & 0xFFFFu, fast = (uint32_t)((uint64_t)step * ratio16 >> 16);
    float drop = part ? (float)part * (1.0f / 65536.0f) : 1.0f, whole = (float)(ratio16 >> 16), over = 1.0f / (float)step;
    float mean = part ? (whole + drop * drop) / (whole + drop) - 1.0f : 0.0f, fast_over = 1.0f / (float)fast;
    float climb = (float)fast * (1.0f / 2147483648.0f), was = 0.0f;
    uint32_t last = 0, first = 0, end = 1;
    k->slope[0] += gain * climb;
    k->slope[1] += turned * climb;
    for (;;) {
        uint32_t slave = 0, here = 0;
        for (uint32_t i = first; i <= end && i <= SND_BLOCK + 1u; i++) {
            here = phase + step * i;
            slave = (uint32_t)((uint64_t)here * ratio16 >> 16);
            if (i >= n) continue;
            float edge = here < step || here > 0u - step ? drop * snd_corner(here, step, over) : snd_corner(slave, fast, fast_over);
            float now = snd_signed(slave) - mean - edge;
            if (!i) { k->at[0] += gain * now; k->at[1] += turned * now; }
            else {
                float jump = now - was - climb * (float)(i - last);
                k->jump[0][i] += gain * jump;
                k->jump[1][i] += turned * jump;
            }
            was = now;
            last = i;
        }
        if (end + 1u >= n || end >= SND_BLOCK) return;
        if (here < step || slave < fast) { first = ++end; continue; }
        uint32_t master = ~here / step + 1u, own = ~slave / fast + 1u, event = end + (master < own ? master : own);
        if (event > n) return;
        first = event - 1u > end ? event - 1u : end + 1u;
        end = event + 1u;
    }
}

typedef struct { float now, move, turn; } snd_spin_t;

static inline snd_spin_t snd_spin(uint32_t phase, uint32_t step, float gain)
{
    float x = (float)(int32_t)(step >> 1) * (1.0f / 2147483648.0f), z = x * x, half = 2.0f * x * (SND_PI + z * (-5.16771278f + z * 2.55016404f));
    gain *= 1.0f / 32767.0f;
    return (snd_spin_t){gain * (float)snd_sine_of(phase), gain * half * (float)snd_sine_of(phase - (step >> 1) + 0x40000000u), half * half};
}

static void snd_sine_one(float *to, uint32_t n, uint32_t phase, uint32_t step, float gain)
{
    snd_spin_t a = snd_spin(phase, step, gain);
    SND_EACH(i, n, SND_FOUR) {
        to[i] += a.now;
        a.move -= a.turn * a.now;
        a.now += a.move;
    }
}

static void snd_sine_bent(float *mid, float *side, uint32_t n, uint32_t phase, uint32_t step, float ratio, float index_was, float index, float gain, float turned)
{
    uint32_t other = (uint32_t)(ratio * 256.0f);
    int32_t turn = (int32_t)(index_was * 20861.0f), up = ((int32_t)(index * 20861.0f) - turn) / (int32_t)n;
    gain *= 1.0f / 32767.0f;
    turned *= 1.0f / 32767.0f;
    if (side) {
        SND_EACH(i, n, ) {
            float x = (float)snd_sine_near(phase + (uint32_t)turn * (uint32_t)snd_sine_near((phase >> 8) * other));
            mid[i] += gain * x;
            side[i] += turned * x;
            turn += up;
            phase += step;
        }
    } else {
        SND_EACH(i, n, ) {
            mid[i] += gain * (float)snd_sine_near(phase + (uint32_t)turn * (uint32_t)snd_sine_near((phase >> 8) * other));
            turn += up;
            phase += step;
        }
    }
}

static void snd_sine_two(float *mid, float *side, uint32_t n, const uint32_t *phase, const uint32_t *step, const float *gain)
{
    snd_spin_t a = snd_spin(phase[0], step[0], gain[0]), b = snd_spin(phase[1], step[1], gain[1]);
    SND_EACH(i, n, SND_FOUR) {
        mid[i] += a.now + b.now;
        side[i] += a.now - b.now;
        a.move -= a.turn * a.now;
        b.move -= b.turn * b.now;
        a.now += a.move;
        b.now += b.move;
    }
}

static inline float snd_fan(float voices, uint32_t o) { return snd_clamp(voices - (float)o, 0.0f, 1.0f); }

static inline float snd_common(float voices)
{
    static const float share[SND_OSCILLATORS + 1] = {1.0f, 0.62f, 0.5f, 0.44f, 0.4f, 0.37f, 0.35f, 0.35f};
    uint32_t whole = (uint32_t)voices;
    return snd_mix(share[whole - 1u], share[whole], voices - (float)whole);
}

typedef struct { float saw, pulse, sine; const float *share; } snd_gains_t;
typedef struct { uint32_t phase[SND_OSCILLATORS + 1], step[SND_OSCILLATORS + 1], offset, bend, count, fine; float ratio[SND_OSCILLATORS], other, index, index_was, (*jump)[SND_BLOCK + 4]; } snd_pitches_t;

static void snd_voice_waves(const snd_pitches_t *w, const snd_gains_t *g, float *mid, float *side, uint32_t n)
{
    uint32_t sides = w->count > 1u ? 2u : 1u;
    if (g->saw > 1e-4f || g->pulse > 1e-4f) {
        static const float SIGN[SND_OSCILLATORS] = {0.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f};
        snd_stack_t k = {.jump = w->jump};
        for (uint32_t o = 0; o < w->count && o < SND_OSCILLATORS; o++) {
            if (g->share[o] == 0.0f) continue;
            float sign = SIGN[o], saw = g->saw * g->share[o], pulse = -g->pulse * g->share[o];
            uint32_t phase = w->phase[o], step = w->step[o];
            float gain = saw;
            int synced = w->ratio[o] > 1.0001f;
            if (synced && saw > 1e-4f) snd_saw_synced(&k, n, phase, step, w->ratio[o], saw, saw * sign);
            for (uint32_t second = 0; SND_SEEN(second) < 2; second++, phase += w->offset, step += w->bend, gain = pulse)
                if (!(second ? pulse < -1e-4f : saw > 1e-4f && !synced)) continue;
                else if (w->fine) snd_saw_fine(&k, n, phase, step, gain, gain * sign);
                else snd_saw(&k, n, phase, step, gain, gain * sign);
        }
        uint32_t left = sides;
        for (uint32_t s = 0;; s++) {
            left = SND_SEEN(left);
            if (left > 2u) left = 2u;
            if (!left) break;
            snd_stack_heard(&k, s, s ? side : mid, n);
            left--;
        }
    } else {
        SND_EACH(i, n, SND_FOUR) mid[i] = 0.0f;
        if (sides > 1u) SND_EACH(i, n, SND_FOUR) side[i] = 0.0f;
    }
    if (g->sine <= 1e-4f) return;
    if (w->index >= 1e-4f || w->index_was >= 1e-4f) {
        for (uint32_t o = 0; o < w->count && o < SND_OSCILLATORS; o++) {
            float gain = g->sine * g->share[o];
            if (gain == 0.0f) continue;
            snd_sine_bent(mid, o ? side : 0, n, w->phase[o] + 0x80000000u, w->step[o], w->other, w->index_was, w->index, gain, o & 1u ? gain : -gain);
        }
        return;
    }
    if (g->share[0] != 0.0f) snd_sine_one(mid, n, w->phase[0], w->step[0], -g->sine * g->share[0]);
    for (uint32_t o = 1; o < w->count && o < SND_OSCILLATORS; o += 2u) {
        float gain[2] = {-g->sine * g->share[o], o + 1u < w->count ? -g->sine * g->share[o + 1u] : 0.0f};
        if (gain[0] == 0.0f && gain[1] == 0.0f) continue;
        snd_sine_two(mid, side, n, &w->phase[o], &w->step[o], gain);
    }
}
