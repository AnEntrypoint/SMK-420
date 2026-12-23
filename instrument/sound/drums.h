/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower
 * The rumble is modelled on DUB-1's (github.com/sbegueria/fm1-dub), GPL-3.0-only */
#pragma once
#include "fast.h"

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
    d->kit = kit;
    d->seed = seed * 2654435761u + 1u;
    d->rumble.seed = 0x2545F491u;
    for (uint32_t i = 0; i < SND_DRUMS; i++) {
        d->voice[i].target[SND_DRUM_LEVEL] = d->voice[i].heard[SND_DRUM_LEVEL] = 1.0f;
    }
}

static void snd_drum_hit(snd_drums_t *d, uint32_t drum, uint32_t velocity)
{
    drum %= SND_DRUMS;
    snd_drum_voice_t *v = &d->voice[drum];
    const snd_drum_t *k = &d->kit[drum];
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
    v->gain = v->velocity * v->heard[SND_DRUM_LEVEL];
    v->sounds = v->fresh = 1;
    if (drum == SND_CLOSED_HAT) d->voice[SND_OPEN_HAT].choke = 0.0f;
}

static void snd_drum_block(snd_drums_t *d, uint32_t drum, float *out, uint32_t n)
{
    static const float metal_note[6] = {0.0f, 6.82f, 10.18f, 16.18f, 16.75f, 23.55f};
    snd_drum_voice_t *v = &d->voice[drum];
    const snd_drum_t *k = &d->kit[drum];
    for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) {
        float goal = c >= SND_DRUM_REVERB && d->thrown[c - SND_DRUM_REVERB] >> drum & 1u ? 1.0f : v->target[c];
        v->heard[c] = snd_near(v->heard[c], goal, 0.0045f * (float)n);
    }
    for (uint32_t i = 0; i < n; i++) out[i] = 0.0f;
    if (!v->sounds) return;
    float shape = v->heard[SND_DRUM_SHAPE], hard = shape > 0.0f ? shape : 0.0f, soft = shape < 0.0f ? -shape : 0.0f;
    float ring = v->heard[SND_DRUM_RING], tune = v->heard[SND_DRUM_TUNE] + d->fall, longer = snd_pow2(v->heard[SND_DRUM_DECAY]);
    float base = snd_note_turns(k->note + tune), drop = k->drop * (1.0f - 0.6f * soft), snap = k->snap * (1.0f + hard) * (1.0f - soft);
    float decay = v->choke > 0.5f ? k->decay * longer : 0.02f, air_decay = v->choke > 0.5f ? k->air_decay * longer : 0.02f;
    float fall = snd_fall(decay, 1), air_fall = snd_fall(air_decay, 1), burst_fall = snd_fall(0.03f, 1);
    float drop_fall = snd_fall(k->drop_time * (longer < 1.0f ? longer : 1.0f), 1), snap_fall = snd_fall(0.012f, 1);
    float index = (k->ring + 1.6f * ring * ring) * 683565275.0f, ratio = k->ratio;
    float push = k->push * (1.0f + 5.0f * hard) * (1.0f - 0.5f * soft), level_held = 1.0f / snd_sat(push < 1.6f ? push : 1.6f);
    float noise = k->noise * (1.0f + 0.8f * hard) * (1.0f - 0.4f * soft), click = (k->click + 0.6f * hard) * (1.0f - soft);
    float metal = k->metal * (0.166667f + 0.1f * ring), white = 1.0f - k->metal * (0.5f + 0.5f * ring);
    float place = snd_note_turns(snd_clamp(k->air + 0.7f * tune + 12.0f * hard - 14.0f * soft, 20.0f, 134.0f));
    float g = snd_tan(place), damp = k->air_width * (1.0f - 0.75f * ring), a1 = 1.0f / (1.0f + g * (g + damp)), a2 = g * a1, a3 = g * a2;
    float drive = v->heard[SND_DRUM_DRIVE], wet = snd_clamp(drive * 12.0f, 0.0f, 1.0f), hot = snd_pow2(4.0f * drive), fold = snd_clamp((drive - 0.6f) * 2.5f, 0.0f, 1.0f);
    float held = 1.0f / (snd_sat(0.6f * hot) * 1.4f);
    float colour = v->heard[SND_DRUM_COLOUR], low_share = 1.0f, high_share = 0.0f;
    if (colour < 0.0f) low_share = 1.0f - snd_pow2(-9.0647f * snd_clamp(0.45f * snd_pow2(9.0f * colour), 0.0f, 0.45f));
    if (colour > 0.0f) high_share = 1.0f - snd_pow2(-9.0647f * snd_clamp(0.0002f * snd_pow2(9.0f * colour), 0.0f, 0.2f));
    float target = v->velocity * v->heard[SND_DRUM_LEVEL] * k->level, gain = v->gain * k->level, climb = (target - gain) / (float)n;
    enum { BASE, PUSH, PUSH_HELD, INDEX, LOW, HIGH, WET, HOT, HOT_HELD, FOLD };
    float now[SND_DRUM_RAMPS] = {base, push, level_held, index, low_share, high_share, wet, hot, held, fold}, r[SND_DRUM_RAMPS], up[SND_DRUM_RAMPS];
    for (uint32_t c = 0; c < SND_DRUM_RAMPS; c++) {
        r[c] = v->fresh ? now[c] : v->ramp[c];
        up[c] = (now[c] - r[c]) / (float)n;
        v->ramp[c] = now[c];
    }
    v->fresh = 0;
    int driven = r[WET] > 0.0f || wet > 0.0f, folded = r[FOLD] > 0.0f || fold > 0.0f, ringing = r[INDEX] > 0.0f || index > 0.0f;
    uint32_t metal_step[6] = {0};
    if (k->metal > 0.0f) for (uint32_t m = 0; m < 6; m++) metal_step[m] = snd_step(snd_note_turns(k->note + tune + metal_note[m]));
    int moving = 0, coloured = r[LOW] < 1.0f || low_share < 1.0f || r[HIGH] > 0.0f || high_share > 0.0f || v->colour[1] != 0.0f;
    for (uint32_t c = 0; c < SND_DRUM_RAMPS; c++) moving |= up[c] != 0.0f;
    float fall_of_pitch = v->drop, strike = v->snap, body_loud = v->loud, hiss_loud = v->air, band0 = v->band[0], band1 = v->band[1];
    float dull = v->colour[0], deep = v->colour[1], last = v->last, rest = v->rest;
    uint32_t phase = v->phase, ring_phase = v->ring, seed = d->seed;
    for (uint32_t i = 0; i < n; i++) {
        if (moving) for (uint32_t c = 0; c < SND_DRUM_RAMPS; c++) r[c] += up[c];
        fall_of_pitch *= drop_fall;
        strike *= snap_fall;
        body_loud *= fall;
        float turns = r[BASE] * (1.0f + drop * fall_of_pitch + snap * strike);
        uint32_t step = (uint32_t)((turns < 0.4f ? turns : 0.4f) * 4294967296.0f);
        float loud = body_loud < 1.0f ? body_loud : 1.0f, body = 0.0f, hiss = 0.0f;
        if (k->tone > 0.0f) {
            float other = ringing ? snd_sine(ring_phase) * loud * r[INDEX] : 0.0f;
            body = snd_sat(r[PUSH] * snd_sine(phase + (uint32_t)(int32_t)snd_clamp(other, -2.1e9f, 2.1e9f))) * r[PUSH_HELD] * loud * k->tone;
            phase += step;
            ring_phase += (uint32_t)((float)step * ratio);
        }
        if (noise > 0.0f || click > 0.0f) {
            float raw = snd_noise(&seed);
            if (metal > 0.0f) {
                int32_t sum = 0;
                for (uint32_t m = 0; m < 6; m++) { v->metal[m] += metal_step[m]; sum += v->metal[m] >> 31 ? -1 : 1; }
                hiss = raw * white + (float)sum * metal * 3.0f;
            } else hiss = raw;
            float v3 = hiss - band1, v1 = a1 * band0 + a2 * v3, v2 = band1 + a2 * band0 + a3 * v3;
            band0 = 2.0f * v1 - band0;
            band1 = 2.0f * v2 - band1;
            float high = hiss - damp * v1 - v2;
            hiss = snd_mix(v1 * damp, high, k->air_high) * noise * hiss_loud + raw * click * strike * 0.5f;
            if (v->burst_left) {
                hiss_loud *= burst_fall;
                if (!--v->burst_wait) { v->burst_wait = 440; v->burst_left--; hiss_loud = 1.0f; }
            } else hiss_loud *= air_fall;
        }
        float x = body + hiss;
        if (driven) {
            float torn = snd_sat(x * r[HOT]) * r[HOT_HELD];
            if (folded) torn = snd_mix(torn, 0.7f * snd_sine((uint32_t)(int32_t)snd_clamp(x * r[HOT] * 429496729.6f, -2.1e9f, 2.1e9f)), r[FOLD]);
            x = snd_mix(x, torn, r[WET]);
        }
        if (coloured) {
            dull += r[LOW] * (x - dull);
            x = dull;
            deep += r[HIGH] * (x - deep);
            x -= deep;
        } else dull = x;
        gain += climb;
        last = x * gain;
        rest *= 0.978f;
        out[i] = last + rest;
    }
    v->drop = fall_of_pitch;
    v->snap = strike;
    v->loud = body_loud;
    v->air = hiss_loud;
    v->band[0] = band0;
    v->band[1] = band1;
    v->colour[0] = snd_quiet(dull);
    v->colour[1] = snd_quiet(deep);
    v->last = last;
    v->rest = rest;
    v->phase = phase;
    v->ring = ring_phase;
    d->seed = seed;
    v->gain = v->velocity * v->heard[SND_DRUM_LEVEL];
    v->band[0] = snd_quiet(v->band[0]);
    v->band[1] = snd_quiet(v->band[1]);
    v->drop = snd_quiet(v->drop);
    v->snap = snd_quiet(v->snap);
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
    for (uint32_t i = 0; i < n; i++) {
        r->sum += snd_abs(kick[i]);
        out[i] += snd_mix(r->from, r->to, (float)r->count * 0.0625f) * gain;
        if (++r->count < 16u) continue;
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
    float one[SND_BLOCK];
    for (uint32_t i = 0; i < n; i++) left[i] = right[i] = kick[i] = to_reverb[i] = to_delay[i] = 0.0f;
    for (uint32_t drum = 0; drum < SND_DRUMS; drum++) {
        snd_drum_voice_t *v = &d->voice[drum];
        int sounded = v->sounds;
        float over = 1.0f / (float)n, wet = v->heard[SND_DRUM_REVERB], echo = v->heard[SND_DRUM_DELAY];
        snd_drum_block(d, drum, one, n);
        if (!sounded) continue;
        float wet_up = (v->heard[SND_DRUM_REVERB] - wet) * over, echo_up = (v->heard[SND_DRUM_DELAY] - echo) * over;
        if (wet > 0.0f || wet_up > 0.0f) for (uint32_t i = 0; i < n; i++, wet += wet_up) to_reverb[i] += one[i] * wet;
        if (echo > 0.0f || echo_up > 0.0f) for (uint32_t i = 0; i < n; i++, echo += echo_up) to_delay[i] += one[i] * echo;
        float to_left = 1.0f - d->kit[drum].side, to_right = 1.0f + d->kit[drum].side;
        for (uint32_t i = 0; i < n; i++) { left[i] += one[i] * to_left; right[i] += one[i] * to_right; }
        if (drum == SND_KICK || drum == SND_KICK_SHORT) for (uint32_t i = 0; i < n; i++) kick[i] += one[i];
    }
    for (uint32_t i = 0; i < n; i++) one[i] = 0.0f;
    snd_rumble_block(&d->rumble, kick, one, n);
    for (uint32_t i = 0; i < n; i++) { left[i] += one[i]; right[i] += one[i]; }
}
