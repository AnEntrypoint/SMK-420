/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower
 * The rumble is modelled on DUB-1's (github.com/sbegueria/fm1-dub), GPL-3.0-only */
#pragma once
#include "sine.h"

enum snd_drum_name {
    SND_KICK, SND_RIM, SND_SNARE, SND_CLAP, SND_KICK_SHORT, SND_LOW_PERC, SND_CLOSED_HAT, SND_HIGH_PERC,
    SND_SHAKER, SND_TOM, SND_OPEN_HAT, SND_RIDE, SND_DRUMS
};
enum snd_drum_control { SND_DRUM_TUNE, SND_DRUM_DECAY, SND_DRUM_RING, SND_DRUM_SHAPE, SND_DRUM_COLOUR, SND_DRUM_DRIVE, SND_DRUM_LEVEL,
                        SND_DRUM_REVERB, SND_DRUM_DELAY, SND_DRUM_CONTROLS };
enum { SND_KITS = 6, SND_DRUM_RAMPS = 10 };

typedef struct {
    float note, drop, drop_time, snap, hold, decay, tone, push, click, ring, ratio;
    float metal, noise, air, air_width, air_high, air_decay, bursts, side, level;
} snd_drum_t;

typedef struct {
    const snd_drum_t *kit;
    float tune, choke, drop, snap, fall, drop_fall, snap_fall, air_fall, noise, click, metal, white, a[3], out[2], falls[4][3], goal[SND_DRUM_RAMPS];
    uint32_t metal_step[6];
} snd_drum_plan_t;

typedef struct {
    snd_drum_plan_t plan;
    float target[SND_DRUM_CONTROLS], heard[SND_DRUM_CONTROLS];
    float loud, drop, snap, air, velocity, band[2], colour[2], choke, gain, last, rest, ramp[SND_DRUM_RAMPS];
    uint32_t phase, ring, metal[6], burst_left, burst_wait;
    uint8_t sounds, fresh;
} snd_drum_voice_t;

typedef struct {
    float follow, build, low[3], high[2], peak, down, from, to, sum, amount, heard;
    uint32_t count, seed;
} snd_rumble_t;

typedef struct {
    const snd_drum_t *kit;
    snd_drum_voice_t voice[SND_DRUMS];
    snd_rumble_t rumble;
    float fall;
    uint32_t seed;
    uint16_t thrown[2];
} snd_drums_t;

static void snd_drum_set(snd_drums_t *d, uint32_t drum, uint32_t control, int32_t value)
{
    float *target = d->voice[drum % SND_DRUMS].target, part = snd_part_of(value), both = snd_two_sided(value);
    switch (control) {
    case SND_DRUM_TUNE: target[control] = both * 24.0f; break;
    case SND_DRUM_DECAY: target[control] = 3.0f * both; break;
    case SND_DRUM_RING: case SND_DRUM_DRIVE: target[control] = part; break;
    case SND_DRUM_SHAPE: case SND_DRUM_COLOUR: target[control] = both; break;
    case SND_DRUM_REVERB: case SND_DRUM_DELAY: target[control] = part * part; break;
    case SND_DRUM_LEVEL: target[control] = part * part * 1.7777778f; break;
    default: break;
    }
}

static void snd_drums_rumble(snd_drums_t *d, int32_t value) { d->rumble.amount = snd_part_of(value) * snd_part_of(value); }

static void snd_drums_start(snd_drums_t *d, const snd_drum_t *kit, uint32_t seed)
{
    __builtin_memset(d, 0, sizeof *d);
    snd_sines_start();
    d->kit = kit;
    d->seed = seed * 2654435761u + 1u;
    d->rumble.seed = 0x2545F491u;
    for (uint32_t i = 0; i < SND_DRUMS; i++) {
        d->voice[i].target[SND_DRUM_LEVEL] = d->voice[i].heard[SND_DRUM_LEVEL] = 1.0f;
    }
}

static void snd_drums_heal(snd_drums_t *d)
{
    for (uint32_t i = 0; i < SND_DRUMS; i++) {
        snd_drum_voice_t *v = &d->voice[i];
        float target[SND_DRUM_CONTROLS];
        for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) target[c] = snd_sound_number(v->target[c]) ? v->target[c] : c == SND_DRUM_LEVEL ? 1.0f : 0.0f;
        __builtin_memset(v, 0, sizeof *v);
        for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) v->target[c] = v->heard[c] = target[c];
    }
    snd_rumble_t *r = &d->rumble;
    r->amount = r->heard = snd_sound_number(r->amount) ? r->amount : 0.0f;
    r->follow = r->build = r->peak = r->down = r->from = r->to = r->sum = r->low[0] = r->low[1] = r->low[2] = r->high[0] = r->high[1] = 0.0f;
    d->fall = 0.0f;
}

static float snd_drum_goal(const snd_drums_t *d, uint32_t drum, uint32_t control)
{
    return control >= SND_DRUM_REVERB && d->thrown[control - SND_DRUM_REVERB] >> drum & 1u ? 1.0f : d->voice[drum].target[control];
}

static void snd_drum_hit(snd_drums_t *d, uint32_t drum, uint32_t velocity)
{
    drum %= SND_DRUMS;
    snd_drum_voice_t *v = &d->voice[drum];
    const snd_drum_t *k = &d->kit[drum];
    if (!v->sounds) for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) v->heard[c] = snd_drum_goal(d, drum, c);
    v->rest += v->last;
    v->last = 0.0f;
    v->phase = v->ring = 0;
    for (uint32_t i = 0; i < 6; i++) v->metal[i] = 0x2AAAAAAAu * i;
    v->band[0] = v->band[1] = v->colour[0] = v->colour[1] = 0.0f;
    v->loud = 1.0f + k->hold;
    v->drop = v->snap = v->air = v->choke = 1.0f;
    v->burst_left = (uint32_t)k->bursts;
    v->burst_wait = 440;
    v->velocity = 0.2f + 0.8f * (float)velocity * (float)velocity * (1.0f / 16129.0f);
    v->gain = v->velocity * v->heard[SND_DRUM_LEVEL] * k->level;
    v->sounds = v->fresh = 1;
    if (drum == SND_CLOSED_HAT) d->voice[SND_OPEN_HAT].choke = 0.0f;
}

enum { SND_FALL_LOUD, SND_FALL_AIR, SND_FALL_DROP, SND_FALL_SNAP };

static inline float snd_drum_fall(const snd_drum_plan_t *p, uint32_t which, uint32_t n)
{
    const float each[4] = {p->fall, p->air_fall, p->drop_fall, p->snap_fall};
    return n == 32u ? p->falls[which][2] : n == 16u ? p->falls[which][1] : n == 8u ? p->falls[which][0] : snd_power(each[which], n);
}

enum { SND_RAMP_BASE, SND_RAMP_PUSH, SND_RAMP_HELD, SND_RAMP_INDEX, SND_RAMP_LOW, SND_RAMP_HIGH, SND_RAMP_WET, SND_RAMP_HOT, SND_RAMP_HOT_HELD, SND_RAMP_FOLD };

static void snd_drum_plan(snd_drum_voice_t *v, const snd_drum_t *k, float moved)
{
    static const float metal_note[6] = {0.0f, 6.82f, 10.18f, 16.18f, 16.75f, 23.55f};
    snd_drum_plan_t *s = &v->plan;
    float shape = v->heard[SND_DRUM_SHAPE], hard = shape > 0.0f ? shape : 0.0f, soft = shape < 0.0f ? -shape : 0.0f;
    float ring = v->heard[SND_DRUM_RING], tune = v->heard[SND_DRUM_TUNE] + moved, longer = snd_pow2(v->heard[SND_DRUM_DECAY]);
    float drive = v->heard[SND_DRUM_DRIVE], colour = v->heard[SND_DRUM_COLOUR], hot = snd_pow2(4.0f * drive), push = k->push * (1.0f + 5.0f * hard) * (1.0f - 0.5f * soft);
    int open = v->choke > 0.5f;
    s->kit = k;
    s->tune = moved;
    s->choke = v->choke;
    s->drop = k->drop * (1.0f - 0.6f * soft);
    s->snap = k->snap * (1.0f + hard) * (1.0f - soft);
    s->fall = snd_fall(open ? k->decay * longer : 0.02f, 1);
    s->air_fall = snd_fall(open ? k->air_decay * longer : 0.02f, 1);
    s->drop_fall = snd_fall(k->drop_time * (longer < 1.0f ? longer : 1.0f), 1);
    s->snap_fall = snd_fall(0.012f, 1);
    const float each[4] = {s->fall, s->air_fall, s->drop_fall, s->snap_fall};
    for (uint32_t i = 0; i < 4; i++) {
        float x = each[i] * each[i];
        x *= x;
        s->falls[i][0] = x * x;
        s->falls[i][1] = s->falls[i][0] * s->falls[i][0];
        s->falls[i][2] = s->falls[i][1] * s->falls[i][1];
    }
    s->noise = k->noise * (1.0f + 0.8f * hard) * (1.0f - 0.4f * soft);
    s->click = (k->click + 0.6f * hard) * (1.0f - soft) * 0.5f;
    s->metal = k->metal * (0.166667f + 0.1f * ring) * 3.0f;
    s->white = k->metal > 0.0f ? 1.0f - k->metal * (0.5f + 0.5f * ring) : 1.0f;
    float g = snd_tan(snd_note_turns(snd_clamp(k->air + 0.7f * tune + 12.0f * hard - 14.0f * soft, 20.0f, 134.0f))), damp = k->air_width * (1.0f - 0.75f * ring);
    s->a[0] = 1.0f / (1.0f + g * (g + damp));
    s->a[1] = g * s->a[0];
    s->a[2] = g;
    s->out[0] = k->air_high;
    s->out[1] = damp * (1.0f - 2.0f * k->air_high);
    s->goal[SND_RAMP_BASE] = snd_note_turns(k->note + tune);
    s->goal[SND_RAMP_PUSH] = push;
    s->goal[SND_RAMP_HELD] = k->tone / snd_sat(push < 1.6f ? push : 1.6f);
    s->goal[SND_RAMP_INDEX] = (k->ring + 1.6f * ring * ring) * 20861.4f;
    s->goal[SND_RAMP_LOW] = colour < 0.0f ? 1.0f - snd_pow2(-9.0647f * snd_clamp(0.45f * snd_pow2(9.0f * colour), 0.0f, 0.45f)) : 1.0f;
    s->goal[SND_RAMP_HIGH] = colour > 0.0f ? 1.0f - snd_pow2(-9.0647f * snd_clamp(0.0002f * snd_pow2(9.0f * colour), 0.0f, 0.2f)) : 0.0f;
    s->goal[SND_RAMP_WET] = snd_clamp(drive * 12.0f, 0.0f, 1.0f);
    s->goal[SND_RAMP_HOT] = hot;
    s->goal[SND_RAMP_HOT_HELD] = 1.0f / (snd_sat(0.6f * hot) * 1.4f);
    s->goal[SND_RAMP_FOLD] = snd_clamp((drive - 0.6f) * 2.5f, 0.0f, 1.0f);
    if (k->metal > 0.0f) for (uint32_t m = 0; m < 6; m++) s->metal_step[m] = snd_step(snd_note_turns(k->note + tune + metal_note[m]));
}

typedef struct { float push, push_up, amp, amp_up; uint32_t phase, step, bend, ring, ring_step, ring_bend, turn, turn_up; } snd_strike_t;

static inline __attribute__((always_inline)) float *snd_drum_wave(snd_strike_t *s, float *out, uint32_t n, int ringing, int hot, int bending)
{
    uint32_t phase = s->phase, step = s->step, bend = s->bend, ring = s->ring, ring_step = s->ring_step, ring_bend = s->ring_bend, turn = s->turn, turn_up = s->turn_up;
    float push = s->push * (1.0f / 32767.0f), push_up = s->push_up * (1.0f / 32767.0f), amp = s->amp, amp_up = s->amp_up;
    do {
        uint32_t at = phase;
        amp += amp_up;
        if (ringing) {
            turn += turn_up;
            at += turn * (uint32_t)snd_sine_near(ring);
            ring_step += ring_bend;
            ring += ring_step;
        }
        if (bending) push += push_up;
        float x = (float)snd_sine_of(at) * push;
        if (hot) x = snd_clamp(x, -1.875f, 1.875f);
        float z = x * x;
        *out++ = x * (1.0f - z * (0.18962963f - z * 0.01618173f)) * amp;
        step += bend;
        phase += step;
    } while (--n);
    s->phase = phase;
    s->ring = ring;
    return out;
}

static void snd_drum_body(snd_drum_voice_t *v, const snd_drum_t *k, float *out, uint32_t n)
{
    const snd_drum_plan_t *p = &v->plan;
    const uint32_t SPAN = v->snap > 0.02f ? 8u : v->drop > 0.05f ? 16u : 32u;
    const float *goal = p->goal;
    float over = 1.0f / (float)n, drop = v->drop, snap = v->snap, loud = v->loud, base = v->ramp[SND_RAMP_BASE], push = v->ramp[SND_RAMP_PUSH];
    float held = v->ramp[SND_RAMP_HELD], index = v->ramp[SND_RAMP_INDEX];
    float turns = snd_clamp(base * (1.0f + p->drop * drop + p->snap * snap), 0.0f, 0.4f) * 4294967296.0f, amp = (loud < 1.0f ? loud : 1.0f) * held;
    float bent = (loud < 1.0f ? loud : 1.0f) * index;
    float drop_fall = snd_drum_fall(p, SND_FALL_DROP, SPAN), snap_fall = snd_drum_fall(p, SND_FALL_SNAP, SPAN), fall = snd_drum_fall(p, SND_FALL_LOUD, SPAN);
    int ringing = index > 0.0f || goal[SND_RAMP_INDEX] > 0.0f, hot = push > 1.875f || goal[SND_RAMP_PUSH] > 1.875f;
    snd_strike_t s = {.phase = v->phase, .ring = v->ring};
    for (uint32_t done = 0; done < n;) {
        uint32_t span = n - done < SPAN ? n - done : SPAN;
        if (span < SPAN) { drop_fall = snd_power(p->drop_fall, span); snap_fall = snd_power(p->snap_fall, span); fall = snd_power(p->fall, span); }
        done += span;
        float x = (float)done * over, each = 1.0f / (float)span;
        drop *= drop_fall;
        snap *= snap_fall;
        loud *= fall;
        float full = loud < 1.0f ? loud : 1.0f;
        float turns_now = snd_clamp(snd_mix(base, goal[SND_RAMP_BASE], x) * (1.0f + p->drop * drop + p->snap * snap), 0.0f, 0.4f) * 4294967296.0f;
        float amp_now = full * snd_mix(held, goal[SND_RAMP_HELD], x), bent_now = full * snd_mix(index, goal[SND_RAMP_INDEX], x);
        float bend = (turns_now - turns) * each;
        s.push_up = (goal[SND_RAMP_PUSH] - push) * over;
        s.push = push + s.push_up * (float)(done - span);
        s.amp = amp;
        s.amp_up = (amp_now - amp) * each;
        s.step = (uint32_t)turns;
        s.bend = (uint32_t)(int32_t)bend;
        if (ringing) {
            s.ring_step = (uint32_t)(turns * k->ratio);
            s.ring_bend = (uint32_t)(int32_t)(bend * k->ratio);
            s.turn = (uint32_t)bent;
            s.turn_up = (uint32_t)(int32_t)((bent_now - bent) * each);
            if (push != goal[SND_RAMP_PUSH]) out = snd_drum_wave(&s, out, span, 1, 1, 1);
            else if (hot) out = snd_drum_wave(&s, out, span, 1, 1, 0);
            else out = snd_drum_wave(&s, out, span, 1, 0, 0);
        } else if (push != goal[SND_RAMP_PUSH]) out = snd_drum_wave(&s, out, span, 0, 1, 1);
        else if (hot) out = snd_drum_wave(&s, out, span, 0, 1, 0);
        else out = snd_drum_wave(&s, out, span, 0, 0, 0);
        turns = turns_now;
        amp = amp_now;
        bent = bent_now;
    }
    v->phase = s.phase;
    v->ring = s.ring;
    v->loud = loud;
}

static void snd_drum_metal(snd_drum_voice_t *v, float *flips, uint32_t n)
{
    float level = v->plan.metal, sum = 0.0f;
    for (uint32_t i = 0; i <= n; i++) flips[i] = 0.0f;
    for (uint32_t m = 0; m < 6; m++) {
        uint32_t step = v->plan.metal_step[m], phase = v->metal[m] + step, twice = phase << 1, pace = step << 1;
        float side = phase >> 31 ? -level : level;
        sum += side;
        for (uint32_t next = ~twice / pace + 1u, i = next; i < n; i += next) {
            twice += pace * next;
            side = -side;
            flips[i] += side + side;
            next = ~twice / pace + 1u;
        }
        v->metal[m] += step * n;
    }
    flips[0] = sum;
}

static inline __attribute__((always_inline)) void snd_drum_hiss(snd_drum_voice_t *v, uint32_t *seed_at, const float *flips, float *out, uint32_t n, int metal, int click)
{
    const snd_drum_plan_t *p = &v->plan;
    uint32_t seed = *seed_at;
    float b0 = v->band[0], b1 = v->band[1], a1 = p->a[0], a2 = p->a[1], g = p->a[2], c0 = p->out[0], c1 = p->out[1];
    float white = p->white * (1.0f / 2147483648.0f), tick = click ? v->snap * p->click * (1.0f / 2147483648.0f) : 0.0f, tick_fall = p->snap_fall, sum = 0.0f, burst_fall = snd_fall(0.03f, 1);
    for (uint32_t left = n; left;) {
        uint32_t span = v->burst_left && v->burst_wait < left ? v->burst_wait : left;
        float loud = v->air * p->noise, fall = v->burst_left ? burst_fall : p->air_fall;
        left -= span;
        for (uint32_t i = 0; i < span; i++) {
            seed = seed * 1664525u + 1013904223u;
            float raw = (float)(int32_t)seed, x = raw * white;
            if (metal) { sum += *flips++; x += sum; }
            float v3 = x - b1, v1 = a1 * b0 + a2 * v3, v2 = b1 + g * v1;
            b0 = v1 + v1 - b0;
            b1 = v2 + v2 - b1;
            float y = (c0 * (x - v2) + c1 * v1) * loud;
            loud *= fall;
            if (click) { tick *= tick_fall; y += raw * tick; }
            *out++ += y;
        }
        v->air *= v->burst_left ? snd_power(fall, span) : snd_drum_fall(p, SND_FALL_AIR, span);
        if (v->burst_left && !(v->burst_wait -= span)) { v->burst_wait = 440; v->burst_left--; v->air = 1.0f; }
    }
    v->band[0] = snd_quiet(b0);
    v->band[1] = snd_quiet(b1);
    *seed_at = seed;
}

static inline __attribute__((always_inline)) void snd_drum_drive(snd_drum_voice_t *v, float *out, uint32_t n, int moving, int folding)
{
    const float *goal = v->plan.goal;
    float over = 1.0f / (float)n, wet = v->ramp[SND_RAMP_WET], hot = v->ramp[SND_RAMP_HOT], held = v->ramp[SND_RAMP_HOT_HELD], fold = v->ramp[SND_RAMP_FOLD];
    float wet_up = (goal[SND_RAMP_WET] - wet) * over, hot_up = (goal[SND_RAMP_HOT] - hot) * over, held_up = (goal[SND_RAMP_HOT_HELD] - held) * over, fold_up = (goal[SND_RAMP_FOLD] - fold) * over;
    for (uint32_t i = 0; i < n; i++) {
        if (moving) { wet += wet_up; hot += hot_up; held += held_up; fold += fold_up; }
        float x = out[i], driven = x * hot, torn = snd_sat(driven) * held;
        if (folding) torn += ((0.7f / 32767.0f) * (float)snd_sine_of((uint32_t)(int32_t)snd_clamp(driven * 429496729.6f, -2.1e9f, 2.1e9f)) - torn) * fold;
        out[i] = x + (torn - x) * wet;
    }
}

typedef struct { float gain, gain_up; } snd_handed_t;

static void snd_drum_block(snd_drums_t *d, uint32_t drum, float *out, snd_handed_t *h, uint32_t n)
{
    snd_drum_voice_t *v = &d->voice[drum];
    const snd_drum_t *k = &d->kit[drum];
    if (!v->sounds) return;
    int planned = !v->fresh && v->plan.kit == k && v->plan.tune == d->fall && v->plan.choke == v->choke;
    for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) {
        float was = v->heard[c], goal = snd_drum_goal(d, drum, c);
        if (was == goal) continue;
        v->heard[c] = snd_near(was, goal, 0.0045f * (float)n);
        if (c < SND_DRUM_LEVEL) planned = 0;
    }
    if (!planned) snd_drum_plan(v, k, d->fall);
    const snd_drum_plan_t *p = &v->plan;
    const float *goal = p->goal;
    int moving = 0;
    for (uint32_t c = 0; c < SND_DRUM_RAMPS; c++) {
        if (v->fresh) v->ramp[c] = goal[c];
        moving |= v->ramp[c] != goal[c];
    }
    v->fresh = 0;
    if (k->tone > 0.0f) snd_drum_body(v, k, out, n);
    else for (uint32_t i = 0; i < n; i++) out[i] = 0.0f;
    if (p->noise > 0.0f) {
        float flips[SND_BLOCK + 1];
        int click = p->click > 0.0f && v->snap > 1e-6f;
        if (p->metal > 0.0f) {
            snd_drum_metal(v, flips, n);
            snd_drum_hiss(v, &d->seed, flips, out, n, 1, 1);
        } else if (click) snd_drum_hiss(v, &d->seed, flips, out, n, 0, 1);
        else snd_drum_hiss(v, &d->seed, flips, out, n, 0, 0);
    } else if (p->click > 0.0f && v->snap > 1e-6f) {
        uint32_t seed = d->seed;
        float tick = v->snap * p->click * (1.0f / 2147483648.0f), fall = p->snap_fall;
        for (uint32_t i = 0; i < n; i++) {
            seed = seed * 1664525u + 1013904223u;
            tick *= fall;
            out[i] += (float)(int32_t)seed * tick;
        }
        d->seed = seed;
    } else if (p->click > 0.0f && n == SND_BLOCK) d->seed = d->seed * 666245249u + 95141024u;
    v->drop = snd_quiet(v->drop * snd_drum_fall(p, SND_FALL_DROP, n));
    v->snap = snd_quiet(v->snap * snd_drum_fall(p, SND_FALL_SNAP, n));
    if (k->tone <= 0.0f) v->loud = 0.0f;
    if (v->ramp[SND_RAMP_WET] > 0.0f || goal[SND_RAMP_WET] > 0.0f) {
        if (v->ramp[SND_RAMP_FOLD] > 0.0f || goal[SND_RAMP_FOLD] > 0.0f) snd_drum_drive(v, out, n, 1, 1);
        else if (moving) snd_drum_drive(v, out, n, 1, 0);
        else snd_drum_drive(v, out, n, 0, 0);
    }
    float over = 1.0f / (float)n, low = v->ramp[SND_RAMP_LOW], high = v->ramp[SND_RAMP_HIGH];
    if (low < 1.0f || goal[SND_RAMP_LOW] < 1.0f || high > 0.0f || goal[SND_RAMP_HIGH] > 0.0f || v->colour[1] != 0.0f) {
        float dull = v->colour[0], deep = v->colour[1], low_up = (goal[SND_RAMP_LOW] - low) * over, high_up = (goal[SND_RAMP_HIGH] - high) * over;
        for (uint32_t i = 0; i < n; i++) {
            low += low_up;
            high += high_up;
            dull += low * (out[i] - dull);
            deep += high * (dull - deep);
            out[i] = dull - deep;
        }
        v->colour[0] = snd_quiet(dull);
        v->colour[1] = snd_quiet(deep);
    } else v->colour[0] = out[n - 1u];
    if (moving) for (uint32_t c = 0; c < SND_DRUM_RAMPS; c++) v->ramp[c] = goal[c];
    float gain = v->gain;
    v->gain = v->velocity * v->heard[SND_DRUM_LEVEL] * k->level;
    v->last = out[n - 1u] * v->gain;
    h->gain = gain;
    h->gain_up = (v->gain - gain) * over;
    if (v->rest != 0.0f) {
        float rest = v->rest;
        for (uint32_t i = 0; i < n; i++) { gain += h->gain_up; rest *= 0.978f; out[i] = out[i] * gain + rest; }
        v->rest = snd_abs(rest) < 1e-7f ? 0.0f : rest;
        h->gain = 1.0f;
        h->gain_up = 0.0f;
    }
    if (v->loud < 1e-5f) v->loud = 0.0f;
    if (v->air < 1e-5f && !v->burst_left) v->air = 0.0f;
    if ((v->loud <= 0.0f || k->tone <= 0.0f) && (v->air <= 0.0f || k->noise <= 0.0f) && v->snap < 1e-5f && snd_abs(v->rest) + snd_abs(v->last) < 1e-5f) {
        v->sounds = 0;
        v->last = v->rest = 0.0f;
    }
}

static void snd_rumble_block(snd_rumble_t *r, const float *kick, float *out, uint32_t n)
{
    r->heard = snd_near(r->heard, r->amount, 0.0045f * (float)n);
    if (r->heard <= 0.0f) return;
    float gain = r->heard * 60.0f;
    for (uint32_t i = 0; i < n;) {
        uint32_t span = 16u - r->count < n - i ? 16u - r->count : n - i;
        float up = (r->to - r->from) * 0.0625f * gain, at = r->from * gain + up * (float)r->count, sum = r->sum;
        r->count += span;
        for (; span; span--, i++) {
            float x = kick[i];
            sum += snd_abs(x);
            out[i] += at;
            at += up;
        }
        r->sum = sum;
        if (r->count < 16u) break;
        r->count = 0;
        float x = r->sum * 0.0625f;
        r->sum = 0.0f;
        r->follow = r->follow * 0.99928f + x * 0.00072f;
        r->build += (r->follow - r->build) * 0.01f;
        r->low[0] += 0.1667f * (snd_noise(&r->seed) - r->low[0]);
        r->low[1] += 0.1667f * (r->low[0] - r->low[1]);
        r->low[2] += 0.1667f * (r->low[1] - r->low[2]);
        r->high[0] += 0.0704f * (r->low[2] - r->high[0]);
        r->high[1] += 0.0704f * (r->low[2] - r->high[0] - r->high[1]);
        r->peak = x > r->peak * 0.99982f ? x : r->peak * 0.99982f;
        float strike = r->peak > 1e-6f ? x / r->peak : 0.0f;
        r->down = strike > r->down * 0.99855f ? strike : r->down * 0.99855f;
        r->from = r->to;
        r->to = (r->low[2] - r->high[0] - r->high[1]) * r->build * (1.0f - 0.9f * r->down);
    }
    r->follow = r->follow < 1e-7f ? 0.0f : r->follow;
    r->build = r->build < 1e-7f ? 0.0f : r->build;
    r->peak = r->peak < 1e-7f ? 0.0f : r->peak;
}

static void snd_drums_block(snd_drums_t *d, float *left, float *right, float *kick, float *to_reverb, float *to_delay, uint32_t n)
{
    float one[SND_BLOCK], side[SND_BLOCK], same[2][SND_BLOCK], over = 1.0f / (float)n, same_wet[2], same_echo[2];
    uint32_t groups = 0;
    int rumbles = d->rumble.amount > 0.0f || d->rumble.heard > 0.0f;
    for (uint32_t i = 0; i < n; i++) left[i] = side[i] = kick[i] = to_reverb[i] = to_delay[i] = 0.0f;
    for (uint32_t drum = 0; drum < SND_DRUMS; drum++) {
        snd_drum_voice_t *v = &d->voice[drum];
        if (!v->sounds) continue;
        snd_handed_t h;
        float wet = v->heard[SND_DRUM_REVERB], echo = v->heard[SND_DRUM_DELAY], apart = d->kit[drum].side;
        snd_drum_block(d, drum, one, &h, n);
        float gain = h.gain, gain_up = h.gain_up;
        float wet_up = (v->heard[SND_DRUM_REVERB] - wet) * over, echo_up = (v->heard[SND_DRUM_DELAY] - echo) * over;
        if (rumbles && (drum == SND_KICK || drum == SND_KICK_SHORT)) {
            float x = gain;
            SND_FOUR
            for (uint32_t i = 0; i < n; i++) { x += gain_up; kick[i] += one[i] * x; }
        }
        int sent = wet > 0.0f || wet_up > 0.0f || echo > 0.0f || echo_up > 0.0f, steady = wet_up == 0.0f && echo_up == 0.0f;
        uint32_t group = 0;
        while (group < groups && !(wet == same_wet[group] && echo == same_echo[group])) group++;
        int joins = sent && steady && group < 2u;
        if (joins && group == groups) {
            groups++;
            same_wet[group] = wet;
            same_echo[group] = echo;
            for (uint32_t i = 0; i < n; i++) same[group][i] = 0.0f;
        }
        if (sent && !joins) {
            SND_TWO
            for (uint32_t i = 0; i < n; i++) {
                gain += gain_up;
                float x = one[i] * gain;
                left[i] += x;
                side[i] += x * apart;
                to_reverb[i] += x * wet;
                to_delay[i] += x * echo;
                wet += wet_up;
                echo += echo_up;
            }
        } else {
            float *to = joins ? same[group] : left;
            if (apart != 0.0f) {
                SND_FOUR
                for (uint32_t i = 0; i < n; i++) {
                    gain += gain_up;
                    float x = one[i] * gain;
                    to[i] += x;
                    side[i] += x * apart;
                }
            } else {
                SND_FOUR
                for (uint32_t i = 0; i < n; i++) {
                    gain += gain_up;
                    to[i] += one[i] * gain;
                }
            }
        }
    }
    for (uint32_t group = 0; group < groups; group++) {
        float wet = same_wet[group], echo = same_echo[group];
        SND_TWO
        for (uint32_t i = 0; i < n; i++) {
            float x = same[group][i];
            left[i] += x;
            to_reverb[i] += x * wet;
            to_delay[i] += x * echo;
        }
    }
    snd_rumble_block(&d->rumble, kick, left, n);
    for (uint32_t i = 0; i < n; i++) { float x = left[i], y = side[i]; left[i] = x - y; right[i] = x + y; }
}
