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
    float position, cloud, cloud_heard, shimmer, shimmer_heard, noise, noise_heard, sweep, stop, loud;
    uint32_t seed;
    uint8_t place, kick_ducks, mod, low_cut, sweeping, stopping, thrown[SND_TRACKS];
    snd_pair_t bus[SND_TRACKS], wet, echo, back;
    float kick[SND_BLOCK], drum_wet[SND_BLOCK], drum_echo[SND_BLOCK], shine[SND_BLOCK];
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
    case SND_SHARED_DUCK_LENGTH: snd_duck_length(&r->duck, r->beat * snd_pow2(-2.0f + 4.0f * snd_part_of(value))); break;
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
}

static void snd_rig_sound(snd_rig_t *r, uint32_t kind, uint32_t style) { snd_part_sound(&r->part[kind % SND_KINDS], &snd_sound(kind, style)->patch); }
static void snd_rig_kit(snd_rig_t *r, uint32_t kit) { r->drums.kit = SND_KIT[kit % SND_KITS]; }

static void snd_rig_start(snd_rig_t *r, uint8_t *tape, uint32_t tape_bytes, int16_t *room)
{
    __builtin_memset(r, 0, sizeof *r);
    r->beat = 0.5f;
    r->place = SND_TIME_BASE;
    r->kick_ducks = 1;
    r->mod = SND_MOD_BASE;
    r->loud = 1.0f;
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

static void snd_rig_track(snd_rig_t *r, uint32_t t, uint32_t n)
{
    float *left = r->bus[t].left, *right = r->bus[t].right;
    if (t == SND_TRACK_DRUMS) snd_drums_block(&r->drums, left, right, r->kick, r->drum_wet, r->drum_echo, n);
    else snd_part_block(&r->part[t], left, right, n);
    snd_crush_block(&r->colour[t], left, right, n);
    snd_drive_block(&r->drive[t], left, right, n);
    snd_filter_block(&r->filter[t], left, right, n);
    snd_colour_block(&r->colour[t], left, right, 1.0f / (SND_MOD_BEATS[r->mod] * r->beat), n);
    float gain = r->level_heard[t], now = snd_near(gain, r->level[t], 0.0045f * (float)n), up = (now - gain) / (float)n;
    r->level_heard[t] = now;
    for (uint32_t i = 0; i < n; i++) { gain += up; left[i] *= gain; right[i] *= gain; }
}

static void snd_rig_mix(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        r->wet.left[i] = r->wet.right[i] = r->drum_wet[i] + r->shine[i];
        r->echo.left[i] = r->echo.right[i] = r->drum_echo[i];
        left[i] = right[i] = 0.0f;
    }
    float ducked = r->duck.gain;
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        float *l = r->bus[t].left, *q = r->bus[t].right;
        snd_send_block(&r->to_reverb[t], l, q, r->wet.left, r->wet.right, n);
        snd_send_block(&r->to_delay[t], l, q, r->echo.left, r->echo.right, n);
    }
    float cloud = r->cloud_heard, thick = snd_near(cloud, r->cloud, 0.0045f * (float)n), thicker = (thick - cloud) / (float)n;
    r->cloud_heard = thick;
    r->reverb.longer = thick > 0.0f ? 2.0f + 18.0f * thick : 0.0f;
    if (cloud > 0.0f || thick > 0.0f) for (uint32_t i = 0; i < n; i++) {
        cloud += thicker;
        r->wet.left[i] += cloud * (r->bus[SND_LEAD].left[i] + r->bus[SND_STAB].left[i] + r->bus[SND_PAD].left[i]);
        r->wet.right[i] += cloud * (r->bus[SND_LEAD].right[i] + r->bus[SND_STAB].right[i] + r->bus[SND_PAD].right[i]);
    }
    snd_duck_step(&r->duck, n);
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        snd_duck_apply(&r->duck, ducked, SND_DUCK_SHARE[t], r->bus[t].left, r->bus[t].right, n);
        for (uint32_t i = 0; i < n; i++) { left[i] += r->bus[t].left[i]; right[i] += r->bus[t].right[i]; }
    }
    snd_delay_block(&r->delay, r->echo.left, r->echo.right, r->back.left, r->back.right, n);
    snd_duck_apply(&r->duck, ducked, 0.6f, r->back.left, r->back.right, n);
    for (uint32_t i = 0; i < n; i++) {
        left[i] += r->back.left[i];
        right[i] += r->back.right[i];
        r->wet.left[i] += 0.12f * r->back.left[i];
        r->wet.right[i] += 0.12f * r->back.right[i];
    }
    snd_reverb_block(&r->reverb, r->wet.left, r->wet.right, r->back.left, r->back.right, n);
    float shine = r->shimmer_heard, brighter = snd_near(shine, r->shimmer, 0.0045f * (float)n), climb = (brighter - shine) / (float)n;
    r->shimmer_heard = brighter;
    if (shine > 0.0f || brighter > 0.0f) {
        snd_octave_block(&r->octave, r->back.left, r->back.right, r->shine, n);
        for (uint32_t i = 0; i < n; i++) { shine += climb; r->shine[i] *= 0.5f * shine; }
    } else for (uint32_t i = 0; i < n; i++) r->shine[i] = 0.0f;
    snd_duck_apply(&r->duck, ducked, 0.6f, r->back.left, r->back.right, n);
    for (uint32_t i = 0; i < n; i++) {
        left[i] += r->back.left[i];
        right[i] += r->back.right[i];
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
        left[i] += r->bus[SND_TRACK_DRUMS].left[i];
        right[i] += r->bus[SND_TRACK_DRUMS].right[i];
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
}

static void snd_rig_block(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(r, t, n);
    snd_rig_mix(r, left, right, n);
}
