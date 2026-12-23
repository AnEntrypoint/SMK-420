/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "colour.h"
#include "delay.h"
#include "drive.h"
#include "duck.h"
#include "filter.h"
#include "kits.h"
#include "punch.h"
#include "reverb.h"
#include "sounds.h"

enum { SND_TRACK_DRUMS = SND_KINDS, SND_TRACKS, SND_NOTES = 13 };
enum snd_track_control {
    SND_TRACK_REVERB = SND_CONTROLS, SND_TRACK_DELAY, SND_TRACK_DRIVE, SND_TRACK_LEVEL, SND_TRACK_COLOUR, SND_TRACK_CRUSH, SND_TRACK_CONTROLS
};
enum snd_shared_control {
    SND_SHARED_TAIL, SND_SHARED_FREEZE, SND_SHARED_TONE, SND_SHARED_TIME, SND_SHARED_FEEDBACK, SND_SHARED_FEEDBACK_HELD,
    SND_SHARED_WARBLE, SND_SHARED_SPREAD, SND_SHARED_DUCK, SND_SHARED_DUCK_LENGTH, SND_SHARED_FILTER, SND_SHARED_RUMBLE,
    SND_SHARED_KICK_DUCKS, SND_SHARED_MOD_RATE, SND_SHARED_CLOUD, SND_SHARED_SHIMMER, SND_SHARED_NOISE, SND_SHARED_GATE_PUMP,
    SND_SHARED_PULSE, SND_SHARED_LOW_CUT, SND_SHARED_SWEEP, SND_SHARED_CHOP, SND_SHARED_TAPE_STOP, SND_SHARED_CONTROLS
};
enum snd_throw { SND_THROW_REVERB, SND_THROW_DELAY, SND_THROW_FREEZE, SND_THROWS };

static const uint8_t SND_NOTES_OF[SND_KINDS] = {2, 2, 4, 5};
static const float SND_THIN_TO[SND_TRACKS] = {400.0f, 6000.0f, 6000.0f, 2500.0f, 6000.0f};
static const float SND_DUCK_SHARE[SND_KINDS] = {1.0f, 0.55f, 0.7f, 0.85f};

typedef struct { float left[SND_BLOCK], right[SND_BLOCK]; } snd_pair_t;
typedef struct { snd_pair_t bus[SND_TRACKS]; float drum_wet[SND_BLOCK], drum_echo[SND_BLOCK]; } snd_page_t;

typedef struct {
    snd_part_t part[SND_KINDS];
    snd_voice_t voices[SND_NOTES];
    snd_drums_t drums;
    snd_drive_t drive[SND_TRACKS];
    snd_filter_t filter[SND_TRACKS], all;
    snd_send_t to_reverb[SND_KINDS], to_delay[SND_KINDS];
    float level[SND_TRACKS], level_heard[SND_TRACKS], beat;
    snd_duck_t duck;
    snd_delay_t delay;
    snd_reverb_t reverb;
    snd_limiter_t limiter;
    snd_colour_t colour[SND_TRACKS];
    snd_pulse_t pulse;
    snd_octave_t octave;
    snd_filter_t cut;
    float position, cloud, cloud_heard, shimmer, shimmer_heard, noise, noise_heard, sweep, stop, loud, behind, behind_up;
    uint32_t seed, healed;
    uint8_t place, kick_ducks, mod, low_cut, sweeping, stopping, thrown[SND_TRACKS];
    snd_page_t page[2];
    snd_pair_t back, repeats;
    float wet[SND_BLOCK], wet_side[SND_BLOCK], echo[SND_BLOCK], kick[SND_BLOCK], shine[SND_BLOCK], ducked, duck_beats;
    uint8_t front;
} snd_rig_t;

static void snd_rig_set(snd_rig_t *r, uint32_t track, uint32_t control, int32_t value)
{
    if (track >= SND_TRACKS) return;
    int drums = track == SND_TRACK_DRUMS;
    switch (control) {
    case SND_TRACK_LEVEL: r->level[track] = snd_part_of(value) * snd_part_of(value) * 1.7777778f; return;
    case SND_TRACK_COLOUR: snd_colour_set(&r->colour[track], value); return;
    case SND_TRACK_CRUSH: snd_colour_crush(&r->colour[track], value); return;
    case SND_TRACK_DRIVE: snd_drive_set(&r->drive[track], value); return;
    case SND_TRACK_REVERB: case SND_TRACK_DELAY:
        if (drums) {
            for (uint32_t d = 0; d < SND_DRUMS; d++)
                snd_drum_set(&r->drums, d, control == SND_TRACK_REVERB ? SND_DRUM_REVERB : SND_DRUM_DELAY, d == SND_KICK || d == SND_KICK_SHORT ? value / 2 : value);
        } else snd_send_set(control == SND_TRACK_REVERB ? &r->to_reverb[track] : &r->to_delay[track], value);
        return;
    case SND_FILTER:
        snd_filter_set(&r->filter[track], drums || value > SND_MIDDLE ? value : SND_MIDDLE);
        if (!drums) snd_part_set(&r->part[track], control, value);
        return;
    default: break;
    }
    if (!drums) { snd_part_set(&r->part[track], control, value); return; }
    static const uint8_t same[4][2] = {{SND_RESONANCE, SND_DRUM_RING}, {SND_PITCH, SND_DRUM_TUNE}, {SND_SHAPE, SND_DRUM_SHAPE}, {SND_LENGTH, SND_DRUM_DECAY}};
    for (uint32_t i = 0; i < 4; i++) if (same[i][0] == control) for (uint32_t d = 0; d < SND_DRUMS; d++) snd_drum_set(&r->drums, d, same[i][1], value);
    if (control == SND_RESONANCE) snd_filter_resonance(&r->filter[track], value);
}

static void snd_rig_shared(snd_rig_t *r, uint32_t control, int32_t value)
{
    switch (control) {
    case SND_SHARED_TAIL: snd_reverb_tail(&r->reverb, value); break;
    case SND_SHARED_FREEZE: snd_reverb_freeze(&r->reverb, value != 0); break;
    case SND_SHARED_TONE: snd_reverb_tone(&r->reverb, value); snd_delay_set(&r->delay, SND_DELAY_TONE, value); break;
    case SND_SHARED_TIME: r->place = (uint8_t)snd_clamp((float)value, 0.0f, SND_TIMES - 1); snd_delay_time(&r->delay, r->place, r->beat); break;
    case SND_SHARED_FEEDBACK: snd_delay_set(&r->delay, SND_DELAY_FEEDBACK, value); break;
    case SND_SHARED_FEEDBACK_HELD: snd_delay_hold(&r->delay, value != 0); break;
    case SND_SHARED_WARBLE: snd_delay_set(&r->delay, SND_DELAY_WARBLE, value); break;
    case SND_SHARED_SPREAD: snd_delay_set(&r->delay, SND_DELAY_SPREAD, value); break;
    case SND_SHARED_DUCK: snd_duck_set(&r->duck, value); break;
    case SND_SHARED_DUCK_LENGTH: r->duck_beats = snd_pow2(-2.0f + 4.0f * snd_part_of(value)); snd_duck_length(&r->duck, r->beat * r->duck_beats); break;
    case SND_SHARED_FILTER: snd_filter_set(&r->all, value); break;
    case SND_SHARED_RUMBLE: snd_drums_rumble(&r->drums, value); break;
    case SND_SHARED_KICK_DUCKS: r->kick_ducks = value != 0; break;
    case SND_SHARED_MOD_RATE: r->mod = (uint8_t)snd_clamp((float)value, 0.0f, SND_MODS - 1); break;
    case SND_SHARED_CLOUD: r->cloud = snd_part_of(value) * snd_part_of(value); break;
    case SND_SHARED_SHIMMER: r->shimmer = snd_part_of(value) * snd_part_of(value); break;
    case SND_SHARED_NOISE: r->noise = snd_part_of(value) * snd_part_of(value); break;
    case SND_SHARED_GATE_PUMP: snd_pulse_set(&r->pulse, value); break;
    case SND_SHARED_PULSE: r->pulse.pulse = (uint8_t)snd_clamp((float)value, 0.0f, SND_PULSES - 1); break;
    case SND_SHARED_LOW_CUT: r->low_cut = value != 0; break;
    case SND_SHARED_SWEEP: r->sweeping = value != 0; r->sweep = 0.0f; break;
    case SND_SHARED_CHOP: r->pulse.chop = value ? 1.0f : 0.0f; break;
    case SND_SHARED_TAPE_STOP: r->stopping = value != 0; break;
    default: break;
    }
}

static void snd_rig_clock(snd_rig_t *r, float beats) { r->position = snd_clamp(beats, 0.0f, 4096.0f); }

static void snd_rig_throw(snd_rig_t *r, uint32_t what, uint32_t in_hand, int on)
{
    uint16_t some = 1u << SND_RIM | 1u << SND_SNARE | 1u << SND_CLAP, all = (uint16_t)(4095u & ~(1u << SND_KICK | 1u << SND_KICK_SHORT));
    uint32_t bit = 1u << what % SND_THROWS;
    for (uint32_t t = 0; t < SND_TRACKS; t++) {
        if (!on) r->thrown[t] &= (uint8_t)~bit;
        else if (t == SND_TRACK_DRUMS || (t == in_hand && (t != SND_BASS || what == SND_THROW_FREEZE))) r->thrown[t] |= (uint8_t)bit;
    }
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        r->to_reverb[t].thrown = (r->thrown[t] & (1u << SND_THROW_REVERB | 1u << SND_THROW_FREEZE)) != 0;
        r->to_delay[t].thrown = (r->thrown[t] & 1u << SND_THROW_DELAY) != 0;
    }
    uint8_t drums = r->thrown[SND_TRACK_DRUMS];
    r->drums.thrown[0] = (uint16_t)((drums & 1u << SND_THROW_REVERB ? some : 0u) | (drums & 1u << SND_THROW_FREEZE ? all : 0u));
    r->drums.thrown[1] = drums & 1u << SND_THROW_DELAY ? some : 0u;
    if (what == SND_THROW_FREEZE) snd_reverb_freeze(&r->reverb, on);
}

static void snd_rig_tempo(snd_rig_t *r, float beat_seconds)
{
    r->beat = snd_clamp(beat_seconds, 0.1f, 4.0f);
    snd_delay_time(&r->delay, r->place, r->beat);
    snd_duck_length(&r->duck, r->beat * r->duck_beats);
}

static void snd_rig_sound(snd_rig_t *r, uint32_t kind, uint32_t style) { snd_part_sound(&r->part[kind % SND_KINDS], &snd_sound(kind, style)->patch); }
static void snd_rig_kit(snd_rig_t *r, uint32_t kit) { r->drums.kit = SND_KIT[kit % SND_KITS]; }

static void snd_rig_start(snd_rig_t *r, uint8_t *tape, uint32_t tape_bytes, int16_t *room)
{
    __builtin_memset(r, 0, sizeof *r);
    r->beat = 0.5f;
    r->duck_beats = 0.6f;
    r->place = SND_TIME_BASE;
    r->kick_ducks = 1;
    r->mod = SND_MOD_BASE;
    r->loud = r->behind = 1.0f;
    r->seed = 77;
    uint32_t first = 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        snd_part_start(&r->part[k], &r->voices[first], SND_NOTES_OF[k], &snd_sound(k, SND_TECHNO)->patch, k + 1u);
        first += SND_NOTES_OF[k];
        snd_send_start(&r->to_reverb[k], k == SND_BASS ? 180.0f : 0.0f);
        snd_send_start(&r->to_delay[k], k == SND_BASS ? 150.0f : 0.0f);
    }
    for (uint32_t t = 0; t < SND_TRACKS; t++) {
        snd_drive_start(&r->drive[t], t == SND_BASS ? 120.0f : 0.0f, t == SND_TRACK_DRUMS);
        snd_filter_start(&r->filter[t], 60.0f, SND_THIN_TO[t]);
        snd_colour_start(&r->colour[t]);
        r->level[t] = r->level_heard[t] = 1.0f;
    }
    snd_filter_start(&r->all, 150.0f, 2500.0f);
    snd_filter_start(&r->cut, 60.0f, 6000.0f);
    snd_filter_resonance(&r->all, 4096);
    snd_pulse_start(&r->pulse);
    snd_drums_start(&r->drums, SND_KIT[SND_TECHNO], 9);
    snd_drum_set(&r->drums, SND_CLAP, SND_DRUM_REVERB, 6345);
    snd_drum_set(&r->drums, SND_LOW_PERC, SND_DRUM_REVERB, 7327);
    snd_drum_set(&r->drums, SND_HIGH_PERC, SND_DRUM_REVERB, 7327);
    snd_drum_set(&r->drums, SND_KICK, SND_DRUM_DRIVE, 2458);
    snd_duck_start(&r->duck);
    snd_delay_start(&r->delay, tape, tape_bytes, 2);
    snd_reverb_start(&r->reverb, room);
    snd_limiter_start(&r->limiter);
    snd_rig_tempo(r, 0.5f);
}

static void snd_rig_hit(snd_rig_t *r, uint32_t drum, uint32_t velocity)
{
    snd_drum_hit(&r->drums, drum, velocity);
    if (r->kick_ducks && (drum == SND_KICK || drum == SND_KICK_SHORT)) snd_duck_hit(&r->duck);
}

static inline snd_page_t *snd_rig_front(snd_rig_t *r) { return &r->page[r->front & 1u]; }

static void snd_rig_heal_track(snd_rig_t *r, uint32_t t, uint32_t n)
{
    snd_page_t *page = snd_rig_front(r);
    if (t == SND_TRACK_DRUMS) snd_drums_heal(&r->drums);
    else snd_part_heal(&r->part[t]);
    snd_drive_heal(&r->drive[t]);
    snd_filter_heal(&r->filter[t]);
    snd_colour_heal(&r->colour[t]);
    if (!snd_sound_number(r->level[t])) r->level[t] = 1.0f;
    r->level_heard[t] = r->level[t];
    for (uint32_t i = 0; i < n; i++) {
        page->bus[t].left[i] = page->bus[t].right[i] = 0.0f;
        if (t == SND_TRACK_DRUMS) page->drum_wet[i] = page->drum_echo[i] = r->kick[i] = 0.0f;
    }
    r->healed++;
}

static void snd_rig_heal_shared(snd_rig_t *r)
{
    float *const kept[] = {&r->cloud, &r->shimmer, &r->noise, &r->sweep};
    for (uint32_t i = 0; i < 4; i++) if (!snd_sound_number(*kept[i])) *kept[i] = 0.0f;
    r->cloud_heard = r->shimmer_heard = r->noise_heard = r->stop = 0.0f;
    r->loud = r->behind = 1.0f;
    r->behind_up = 0.0f;
    if (!(r->beat >= 0.1f && r->beat <= 4.0f)) r->beat = 0.5f;
    if (!(r->position >= 0.0f && r->position <= 4096.0f)) r->position = 0.0f;
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        snd_send_t *const sends[2] = {&r->to_reverb[t], &r->to_delay[t]};
        for (uint32_t i = 0; i < 2; i++) {
            if (!snd_sound_number(sends[i]->target)) sends[i]->target = 0.0f;
            sends[i]->heard = sends[i]->low[0][0] = sends[i]->low[0][1] = sends[i]->low[1][0] = sends[i]->low[1][1] = 0.0f;
        }
    }
    float depth = snd_clamp(r->duck.depth, 0.0f, 1.0f), length = snd_clamp(r->duck.length, 0.05f, 4.0f);
    snd_duck_start(&r->duck);
    r->duck.depth = depth;
    r->duck.length = length;
    uint8_t pulse = r->pulse.pulse;
    snd_pulse_start(&r->pulse);
    r->pulse.pulse = pulse;
    r->octave.low = r->octave.deep[0] = r->octave.deep[1] = 0.0f;
    snd_filter_heal(&r->cut);
    snd_filter_heal(&r->all);
    snd_limiter_start(&r->limiter);
    snd_delay_heal(&r->delay);
    snd_reverb_heal(&r->reverb);
    __builtin_memset(r->page, 0, sizeof r->page);
    for (uint32_t i = 0; i < SND_BLOCK; i++) {
        r->shine[i] = r->wet[i] = r->wet_side[i] = r->echo[i] = 0.0f;
        r->back.left[i] = r->back.right[i] = r->repeats.left[i] = r->repeats.right[i] = 0.0f;
    }
    r->healed++;
}

static void snd_rig_track(snd_rig_t *r, uint32_t t, uint32_t n)
{
    snd_page_t *page = snd_rig_front(r);
    float *left = page->bus[t].left, *right = page->bus[t].right;
    int wide = 1;
    if (t == SND_TRACK_DRUMS) snd_drums_block(&r->drums, left, right, r->kick, page->drum_wet, page->drum_echo, n);
    else wide = snd_part_block(&r->part[t], left, right, n);
    snd_crush_block(&r->colour[t], left, right, n);
    snd_drive_block(&r->drive[t], left, wide ? right : 0, n);
    snd_filter_block(&r->filter[t], left, wide ? right : 0, n);
    if (!wide) for (uint32_t i = 0; i < n; i++) right[i] = left[i];
    snd_colour_block(&r->colour[t], left, right, 1.0f / (SND_MOD_BEATS[r->mod] * r->beat), n);
    float gain = r->level_heard[t], now = snd_near(gain, r->level[t], 0.0045f * (float)n), up = (now - gain) / (float)n;
    r->level_heard[t] = now;
    if (!snd_sound_number(left[n - 1u]) || !snd_sound_number(right[n - 1u]) || !snd_sound_number(now)) { snd_rig_heal_track(r, t, n); return; }
    if (gain != 1.0f || now != 1.0f) for (uint32_t i = 0; i < n; i++) { gain += up; left[i] *= gain; right[i] *= gain; }
}

static void snd_rig_ducks(snd_rig_t *r, uint32_t n)
{
    r->ducked = r->duck.gain;
    snd_duck_step(&r->duck, n);
    r->behind = 1.0f + (r->ducked - 1.0f) * 0.6f;
    r->behind_up = (r->duck.gain - r->ducked) * 0.6f / (float)n;
}

static void snd_rig_send(snd_rig_t *r, const snd_page_t *page, uint32_t n)
{
    float *wet = r->wet, *wet_side = r->wet_side, *echo = r->echo;
    for (uint32_t i = 0; i < n; i++) {
        float x = page->drum_wet[i] + r->shine[i], y = page->drum_echo[i];
        wet[i] = x + x;
        echo[i] = y + y;
        wet_side[i] = 0.0f;
    }
    float cloud = r->cloud_heard, thick = snd_near(cloud, r->cloud, 0.0045f * (float)n), thicker = (thick - cloud) / (float)n;
    r->cloud_heard = thick;
    r->reverb.longer = thick > 0.0f ? 2.0f + 18.0f * thick : 0.0f;
    for (uint32_t t = 0; t < SND_KINDS; t++)
        snd_send_block(&r->to_reverb[t], &r->to_delay[t], t == SND_BASS ? 0.0f : cloud, t == SND_BASS ? 0.0f : thicker, page->bus[t].left, page->bus[t].right, wet, wet_side, echo, n);
}

static void snd_rig_effects_of(snd_rig_t *r, const snd_page_t *page, uint32_t n)
{
    snd_rig_send(r, page, n);
    float gain = r->behind, up = r->behind_up, *wet = r->wet, *wet_side = r->wet_side, *l = r->repeats.left, *q = r->repeats.right;
    snd_delay_block(&r->delay, r->echo, l, q, n);
    SND_TWO
    for (uint32_t i = 0; i < n; i++) {
        gain += up;
        float x = l[i] * gain, y = q[i] * gain;
        l[i] = x;
        q[i] = y;
        wet[i] += 0.12f * (x + y);
        wet_side[i] += 0.12f * (x - y);
    }
    snd_reverb_block(&r->reverb, wet, wet_side, r->back.left, r->back.right, n);
    float shine = r->shimmer_heard, brighter = snd_near(shine, r->shimmer, 0.0045f * (float)n), climb = (brighter - shine) / (float)n;
    r->shimmer_heard = brighter;
    if (shine > 0.0f || brighter > 0.0f) {
        snd_octave_block(&r->octave, r->back.left, r->back.right, r->shine, n);
        for (uint32_t i = 0; i < n; i++) { shine += climb; r->shine[i] *= 0.5f * shine; }
    } else for (uint32_t i = 0; i < n; i++) r->shine[i] = 0.0f;
}

static void snd_rig_effects(snd_rig_t *r, uint32_t n) { snd_rig_effects_of(r, &r->page[~r->front & 1u], n); }

static void snd_rig_dry(const snd_pair_t *bus, float ducked, float duck, float *left, float *right, uint32_t n)
{
    float over = 1.0f / (float)n, g[SND_KINDS], up[SND_KINDS];
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        g[t] = 1.0f + (ducked - 1.0f) * SND_DUCK_SHARE[t];
        up[t] = (duck - ducked) * SND_DUCK_SHARE[t] * over;
    }
    float g0 = g[0], g1 = g[1], g2 = g[2], g3 = g[3], up0 = up[0], up1 = up[1], up2 = up[2], up3 = up[3];
    SND_TWO
    for (uint32_t i = 0; i < n; i++) {
        g0 += up0;
        g1 += up1;
        g2 += up2;
        g3 += up3;
        left[i] = bus[0].left[i] * g0 + bus[1].left[i] * g1 + bus[2].left[i] * g2 + bus[3].left[i] * g3;
        right[i] = bus[0].right[i] * g0 + bus[1].right[i] * g1 + bus[2].right[i] * g2 + bus[3].right[i] * g3;
    }
}

static void snd_rig_finish(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    const snd_page_t *page = snd_rig_front(r);
    float gain = r->behind, up = r->behind_up;
    _Static_assert(SND_KINDS == 4, "four parts are mixed at once");
    snd_rig_dry(page->bus, r->ducked, r->duck.gain, left, right, n);
    SND_TWO
    for (uint32_t i = 0; i < n; i++) {
        gain += up;
        left[i] += r->repeats.left[i] + r->back.left[i] * gain;
        right[i] += r->repeats.right[i] + r->back.right[i] * gain;
    }
    float hiss = r->noise_heard, hissing = snd_near(hiss, r->noise, 0.0045f * (float)n), louder = (hissing - hiss) / (float)n;
    r->noise_heard = hissing;
    if (hiss > 0.0f || hissing > 0.0f) for (uint32_t i = 0; i < n; i++) {
        hiss += louder;
        left[i] += 0.16f * hiss * snd_noise(&r->seed);
        right[i] += 0.16f * hiss * snd_noise(&r->seed);
    }
    snd_pulse_pump(&r->pulse, r->position, left, right, n);
    for (uint32_t i = 0; i < n; i++) {
        left[i] += page->bus[SND_TRACK_DRUMS].left[i];
        right[i] += page->bus[SND_TRACK_DRUMS].right[i];
    }
    float beats = (float)n / (SND_RATE * r->beat);
    r->sweep = snd_clamp(r->sweep + 0.25f * beats, 0.0f, 1.0f);
    r->cut.position = r->sweeping ? 0.4f + 0.6f * r->sweep : r->low_cut ? 0.4037f : 0.0f;
    snd_filter_block(&r->cut, left, right, n);
    snd_pulse_gate(&r->pulse, r->position, left, right, n);
    r->position += beats;
    if (r->position >= 4096.0f) r->position -= 4096.0f;
    r->stop = r->stopping ? snd_clamp(r->stop + beats, 0.0f, 1.0f) : snd_near(r->stop, 0.0f, 0.0045f * (float)n);
    float slowed = r->stop * r->stop, loud = r->loud, still = 1.0f - slowed * slowed, softer = (still - loud) / (float)n;
    r->loud = still;
    for (uint32_t t = 0; t < SND_KINDS; t++) r->part[t].fall = -48.0f * slowed;
    r->drums.fall = -48.0f * slowed;
    if (loud < 1.0f || still < 1.0f) for (uint32_t i = 0; i < n; i++) { loud += softer; left[i] *= loud; right[i] *= loud; }
    snd_filter_block(&r->all, left, right, n);
    snd_limiter_block(&r->limiter, left, right, n);
    r->front ^= 1u;
    if (snd_sound_number(left[n - 1u]) && snd_sound_number(right[n - 1u]) && snd_sound_number(r->back.left[n - 1u])) return;
    snd_rig_heal_shared(r);
    for (uint32_t i = 0; i < n; i++) left[i] = right[i] = 0.0f;
}

static void snd_rig_mix(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    snd_rig_ducks(r, n);
    snd_rig_effects_of(r, snd_rig_front(r), n);
    snd_rig_finish(r, left, right, n);
}

static void snd_rig_mix_apart(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    snd_rig_ducks(r, n);
    snd_rig_finish(r, left, right, n);
}

static void snd_rig_block(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(r, t, n);
    snd_rig_mix(r, left, right, n);
}
