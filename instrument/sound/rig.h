/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "rumble.h"
#include "colour.h"
#include "delay.h"
#include "drive.h"
#include "duck.h"
#include "filter.h"
#include "families.h"
#include "punch.h"
#include "reverb.h"
#include "sounds.h"
#include "voice.h"

enum { SND_TRACK_DRUMS = SND_KINDS, SND_TRACKS, SND_NOTES = 13 };
enum snd_track_control {
    SND_TRACK_REVERB = SND_CONTROLS, SND_TRACK_DELAY, SND_TRACK_DRIVE, SND_TRACK_LEVEL, SND_TRACK_COLOUR, SND_TRACK_CRUSH, SND_TRACK_CONTROLS
};
enum snd_shared_control {
    SND_SHARED_TAIL, SND_SHARED_FREEZE, SND_SHARED_TONE, SND_SHARED_TIME, SND_SHARED_FEEDBACK, SND_SHARED_FEEDBACK_HELD,
    SND_SHARED_WARBLE, SND_SHARED_SPREAD, SND_SHARED_DUCK, SND_SHARED_DUCK_LENGTH, SND_SHARED_FILTER, SND_SHARED_RUMBLE,
    SND_SHARED_KICK_DUCKS, SND_SHARED_MOD_RATE, SND_SHARED_CLOUD, SND_SHARED_SHIMMER, SND_SHARED_NOISE, SND_SHARED_GATE_PUMP,
    SND_SHARED_PULSE, SND_SHARED_LOW_CUT, SND_SHARED_SWEEP, SND_SHARED_CHOP, SND_SHARED_TAPE_STOP,
    SND_SHARED_ECHO_FIXED, SND_SHARED_ECHO_THIN, SND_SHARED_SPRING, SND_SHARED_SPRING_STRIKE, SND_SHARED_CONTROLS
};
enum snd_throw { SND_THROW_REVERB, SND_THROW_DELAY, SND_THROW_FREEZE, SND_THROWS };

static const uint8_t SND_NOTES_OF[SND_KINDS] = {2, 2, 4, 5};
static const float SND_THIN_TO[SND_TRACKS] = {160.0f, 6000.0f, 6000.0f, 2500.0f, 6000.0f};
static const float SND_DUCK_SHARE[SND_KINDS] = {1.0f, 0.55f, 0.7f, 0.85f};

typedef struct { float left[SND_BLOCK], right[SND_BLOCK]; } snd_pair_t;
typedef struct { snd_pair_t bus[SND_TRACKS]; float drum_wet[SND_BLOCK], drum_echo[SND_BLOCK], sent[SND_KINDS][2]; uint8_t thin[SND_TRACKS], wide[SND_TRACKS]; } snd_page_t;
enum { SND_LOW = SND_BLOCK / 2, SND_SPLIT = 2 };
enum { SND_CROWD_ROOM = 640, SND_CROWD_SHARED = 128, SND_CROWD_STAYS = 6000, SND_CROWD_YOUNG = 70, SND_CROWD_BESIDE = 116, SND_CROWD_LONGEST = 616, SND_CROWD_EARLY = 40, SND_CROWD_EFFECTS = 84, SND_CROWD_STRUCK = 30, SND_CROWD_DULL = 1400, SND_CROWD_TAIL = 20, SND_CROWD_SLOW = 128, SND_CROWD_NARROWS = 40 };
static const float SND_FAR_BELOW = 0.063f;
typedef struct { snd_desk_t desk; float heap[SND_SPLIT][2][SND_BLOCK]; uint8_t used[SND_SPLIT], sided[SND_SPLIT]; } snd_bench_t;

typedef struct {
    snd_part_t part[SND_KINDS], past[SND_KINDS];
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
    snd_shapes_t shapes;
    snd_dials_t own[SND_SHAPED_LOOPS];
    uint8_t dialled, early, shines;
    float usual;
    uint32_t dulled;
    uint16_t strikes, seen, claimed, beside, forced[SND_KINDS];
    uint32_t shed, lost, now;
    snd_colour_t colour[SND_TRACKS];
    snd_bench_t bench[2];
    uint32_t steps[SND_SPLIT];
    snd_pulse_t pulse;
    snd_octave_t octave;
    snd_filter_t cut;
    float position, cloud, cloud_goal, cloud_heard, shimmer, shimmer_goal, shimmer_heard, noise, noise_heard, sweep, stop, loud, behind, behind_up;
    uint32_t seed, healed;
    uint16_t crowded[SND_KINDS];
    uint8_t place, kick_ducks, mod, low_cut, sweeping, stopping, thrown[SND_TRACKS];
    const int32_t *taken;
    float taken_scale[2];
    snd_page_t page[2];
    snd_pair_t returned;
    float wet[SND_LOW], wet_side[SND_LOW], echo[SND_LOW], kick[SND_BLOCK], shine[SND_LOW], ducked, duck_beats, duck_up;
    float low_was[2][SND_LATE], full_was[2][SND_LATE], soft_was[2][2];
    uint8_t front;
} snd_rig_t;

static void snd_rig_listen(snd_rig_t *r)
{
    for (uint32_t t = 0; t < SND_KINDS; t++) { snd_send_listen(&r->to_reverb[t]); snd_send_listen(&r->to_delay[t]); }
    snd_reverb_listen(&r->reverb);
    snd_delay_listen(&r->delay);
    r->cloud_goal = r->cloud;
    r->shimmer_goal = r->shimmer;
    r->shines = r->shimmer > 0.0f || r->shimmer_heard > 0.0f;
}

SND_RARE static void snd_rig_set(snd_rig_t *r, uint32_t track, uint32_t control, int32_t value)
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
                snd_drum_set(&r->drums, d, control == SND_TRACK_REVERB ? SND_DRUM_REVERB : SND_DRUM_DELAY, r->drums.kicks >> d & 1u ? value / 2 : value);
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

SND_RARE static void snd_rig_shared(snd_rig_t *r, uint32_t control, int32_t value)
{
    switch (control) {
    case SND_SHARED_TAIL: snd_reverb_tail(&r->reverb, value); break;
    case SND_SHARED_FREEZE: snd_reverb_freeze(&r->reverb, value != 0); break;
    case SND_SHARED_TONE: snd_reverb_tone(&r->reverb, value); snd_delay_set(&r->delay, SND_DELAY_TONE, value); break;
    case SND_SHARED_ECHO_FIXED: r->delay.fixed = snd_clamp((float)value * 0.001f, 0.0f, 2.0f); snd_delay_time(&r->delay, r->place, r->beat); break;
    case SND_SHARED_SPRING: snd_reverb_tank(&r->reverb, value != 0); break;
    case SND_SHARED_SPRING_STRIKE: snd_reverb_strike(&r->reverb, value); break;
    case SND_SHARED_ECHO_THIN: snd_delay_set(&r->delay, SND_DELAY_THIN, value); break;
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

static void snd_rig_own(snd_rig_t *r, uint32_t loop, uint32_t what, int32_t value)
{
    if (loop >= SND_SHAPED_LOOPS || what >= SND_OWN_COUNT) return;
    float now = snd_own_value(what, value), was = r->own[loop].of[what];
    r->own[loop].of[what] = now;
    if ((now != 0.0f) != (was != 0.0f)) {
        r->dialled = (uint8_t)(now != 0.0f ? r->dialled + 1u : r->dialled - 1u);
        for (uint32_t k = 0; k < SND_KINDS; k++) r->part[k].own = r->dialled ? r->own : 0;
    }
    for (uint32_t d = 0; d < SND_DRUMS; d++) if (r->drums.voice[d].shaped == loop) r->drums.voice[d].turned = 1;
}

static void snd_rig_clock(snd_rig_t *r, float beats) { r->position = snd_clamp(beats, 0.0f, 4096.0f); }

SND_RARE static void snd_rig_throw(snd_rig_t *r, uint32_t what, uint32_t in_hand, int on)
{
    uint16_t some = r->drums.throws, all = (uint16_t)(4095u & ~(uint32_t)r->drums.kicks);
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
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_tempo(&r->part[k], r->beat);
}

static void snd_rig_sound(snd_rig_t *r, uint32_t kind, uint32_t style) 
{
    snd_part_t *p = &r->part[kind % SND_KINDS];
    snd_part_sound(p, &snd_sound(kind, style)->patch);
    snd_part_tempo(p, r->beat);
}
static void snd_rig_spring(snd_rig_t *r, uint32_t on, uint32_t strikes) { snd_reverb_tank(&r->reverb, on); r->strikes = (uint16_t)strikes; }
static void snd_rig_kit(snd_rig_t *r, uint32_t kit)
{
    kit %= SND_KITS;
    snd_drums_kit(&r->drums, SND_KIT[kit]);
    snd_rig_spring(r, SND_KIT_SPRING[kit][0], SND_KIT_SPRING[kit][1]);
}

static void snd_rig_start(snd_rig_t *r, uint8_t *tape, uint32_t tape_bytes, int16_t *room)
{
    __builtin_memset(r, 0, sizeof *r);
    r->beat = 0.5f;
    r->duck_beats = 0.6f;
    r->place = SND_TIME_BASE;
    r->kick_ducks = 1;
    r->mod = SND_MOD_BASE;
    r->loud = r->behind = 1.0f;
    r->beside = SND_CROWD_BESIDE;
    r->usual = (float)SND_CROWD_BESIDE;
    r->seed = 77;
    uint32_t first = 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        snd_part_start(&r->part[k], &r->voices[first], SND_NOTES_OF[k], &snd_sound(k, SND_TECHNO)->patch, k + 1u);
        r->part[k].past = &r->past[k];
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
    snd_shapes_start(&r->shapes);
    for (uint32_t k = 0; k < SND_KINDS; k++) { r->part[k].shapes = r->shapes.loud; r->part[k].live = (uint8_t)(SND_SHAPED_LOOPS + k); }
    snd_filter_start(&r->all, 150.0f, 2500.0f);
    snd_filter_start(&r->cut, 60.0f, 6000.0f);
    snd_filter_resonance(&r->all, 4096);
    snd_pulse_start(&r->pulse);
    snd_drums_start(&r->drums, SND_KIT[SND_TECHNO], 9);
    r->drums.shapes = r->shapes.loud;
    r->drums.own = r->own;
    snd_drum_set(&r->drums, SND_SECOND, SND_DRUM_REVERB, 6345);
    snd_drum_set(&r->drums, SND_LOW_PERC, SND_DRUM_REVERB, 7327);
    snd_drum_set(&r->drums, SND_HIGH_PERC, SND_DRUM_REVERB, 7327);
    snd_drum_set(&r->drums, SND_KICK, SND_DRUM_DRIVE, 2458);
    snd_duck_start(&r->duck);
    snd_delay_start(&r->delay, tape, tape_bytes, 2);
    snd_reverb_start(&r->reverb, room);
    snd_limiter_start(&r->limiter);
    snd_rig_tempo(r, 0.5f);
    snd_rig_listen(r);
}

static void snd_rig_shape(snd_rig_t *r, uint32_t loop, uint32_t shape, int32_t value) { snd_shape_set(&r->shapes, loop, shape, value); }
static void snd_rig_level(snd_rig_t *r, uint32_t loop, int32_t value) { snd_shape_level(&r->shapes, loop, value); }
static void snd_rig_shape_hand(snd_rig_t *r, uint32_t from, uint32_t to, uint32_t place) { snd_shape_hand(&r->shapes, from, to, place); }
static void snd_rig_shape_goes(snd_rig_t *r, uint32_t loop, float place, float length, float ticks, uint32_t blocks) { snd_shape_goes(&r->shapes, loop, place, length, ticks, blocks); }
static void snd_rig_shapes_glide(snd_rig_t *r) { snd_shapes_glide(&r->shapes); }
static void snd_rig_shape_step(snd_rig_t *r, uint32_t loop, float place, float length, float ticks) { snd_shape_step(&r->shapes, loop, place, length, ticks); }

static void snd_rig_hit_from(snd_rig_t *r, uint32_t drum, uint32_t velocity, uint32_t from)
{
    snd_drum_hit_from(&r->drums, drum, velocity, from < SND_LOOPS ? SND_SHAPED_LOOPS + SND_TRACK_DRUMS : (from - SND_LOOPS) % SND_SHAPED_LOOPS);
    if (r->kick_ducks && r->drums.kicks >> drum % SND_DRUMS & 1u) snd_duck_hit(&r->duck);
    if (r->strikes && r->drums.throws >> drum % SND_DRUMS & 1u) snd_reverb_strike(&r->reverb, (int32_t)((uint32_t)r->strikes * velocity / 127u));
}

static void snd_rig_hit(snd_rig_t *r, uint32_t drum, uint32_t velocity) { snd_rig_hit_from(r, drum, velocity, SND_LIVE); }

static void snd_rig_early(snd_rig_t *r, int early) { r->early = early != 0; }
static void snd_rig_beside(snd_rig_t *r, uint32_t microseconds) { r->beside = (uint16_t)(microseconds < 500u ? microseconds : 500u); }

static inline snd_page_t *snd_rig_front(snd_rig_t *r) { return &r->page[r->front & 1u]; }

static inline float snd_rig_sane(float x, uint32_t *broken)
{
    union { float number; uint32_t bits; } u = {x};
    if ((u.bits & 0x7FFFFFFFu) <= 0x3F800000u) return x;
    *broken = 1;
    return 0.0f;
}

static uint32_t snd_rig_put(const float *left, const float *right, int32_t *out, float *said, float gain, float step, uint32_t n)
{
    uint32_t broken = 0;
    float x = 0.0f, y = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        gain += step;
        x = snd_rig_sane(left[i], &broken) * gain;
        y = snd_rig_sane(right[i], &broken) * gain;
        out[2u * i] = (int32_t)x;
        out[2u * i + 1u] = (int32_t)y;
    }
    said[0] = x;
    said[1] = y;
    return broken;
}

SND_RARE static void snd_rig_heal_track(snd_rig_t *r, uint32_t t, uint32_t n)
{
    snd_page_t *page = snd_rig_front(r);
    if (t == SND_TRACK_DRUMS) snd_drums_heal(&r->drums);
    else snd_part_heal(&r->part[t]);
    snd_drive_heal(&r->drive[t]);
    snd_filter_heal(&r->filter[t]);
    snd_colour_heal(&r->colour[t]);
    for (uint32_t l = 0; l < SND_SHAPED_LOOPS; l++) for (uint32_t w = 0; w < SND_OWN_COUNT; w++) if (!(r->own[l].of[w] >= -1.0f && r->own[l].of[w] <= 1.0f)) r->own[l].of[w] = 0.0f;
    if (!snd_sound_number(r->level[t])) r->level[t] = 1.0f;
    r->level_heard[t] = r->level[t];
    for (uint32_t i = 0; i < n; i++) {
        page->bus[t].left[i] = page->bus[t].right[i] = 0.0f;
        if (t == SND_TRACK_DRUMS) page->drum_wet[i] = page->drum_echo[i] = r->kick[i] = 0.0f;
    }
    r->healed++;
}

SND_RARE static void snd_rig_heal_shared(snd_rig_t *r)
{
    float *const kept[] = {&r->cloud, &r->shimmer, &r->noise, &r->sweep};
    for (uint32_t i = 0; i < 4; i++) if (!snd_sound_number(*kept[i])) *kept[i] = 0.0f;
    r->cloud_heard = r->shimmer_heard = r->noise_heard = r->stop = 0.0f;
    snd_shapes_heal(&r->shapes);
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
    float depth = snd_sound_number(r->duck.depth) ? r->duck.depth : 0.0f, length = snd_sound_number(r->duck.length) ? snd_clamp(r->duck.length, 0.05f, 4.0f) : 0.3f;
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
    for (uint32_t i = 0; i < SND_LOW; i++) r->shine[i] = r->wet[i] = r->wet_side[i] = r->echo[i] = r->returned.left[i] = r->returned.right[i] = 0.0f;
    for (uint32_t s = 0; s < 2; s++) {
        r->soft_was[s][0] = r->soft_was[s][1] = 0.0f;
        for (uint32_t i = 0; i < SND_LATE; i++) r->low_was[s][i] = r->full_was[s][i] = 0.0f;
    }
    snd_rig_listen(r);
    r->healed++;
}

static void snd_rig_chain(snd_rig_t *r, uint32_t t, int wide, uint32_t thin, uint32_t n)
{
    snd_page_t *page = snd_rig_front(r);
    snd_colour_t *colour = &r->colour[t];
    float *left = page->bus[t].left, *right = page->bus[t].right;
    uint32_t steps = n / thin;
    if (t < SND_KINDS) for (uint32_t i = 0; i < 2; i++) page->sent[t][i] = r->part[t].sent[i];
    if (!snd_sound_number(left[steps - 1u]) || (wide && !snd_sound_number(right[steps - 1u]))) { snd_rig_heal_track(r, t, n); return; }
    if (colour->crush != 0.0f || colour->crush_heard != 0.0f) {
        if (!wide) SND_EACH(i, steps, ) right[i] = left[i];
        wide = 1;
        snd_crush_block(colour, left, right, steps);
    } else colour->count = 1.0f;
    snd_drive_steps(&r->drive[t], left, wide ? right : 0, steps, thin);
    snd_filter_steps(&r->filter[t], left, wide ? right : 0, steps, thin);
    if (!snd_colour_rests(colour)) {
        if (!wide) SND_EACH(i, steps, ) right[i] = left[i];
        wide = 1;
    }
    if (wide) snd_colour_steps(colour, left, right, 1.0f / (SND_MOD_BEATS[r->mod] * r->beat), steps, thin);
    float gain = r->level_heard[t], now = snd_near(gain, r->level[t], 0.0045f * (float)n), up = (now - gain) / (float)steps;
    r->level_heard[t] = now;
    page->thin[t] = (uint8_t)thin;
    page->wide[t] = (uint8_t)wide;
    if (!snd_sound_number(left[steps - 1u]) || (wide && !snd_sound_number(right[steps - 1u])) || !snd_sound_number(now)) { snd_rig_heal_track(r, t, n); return; }
    if (gain == 1.0f && now == 1.0f) return;
    for (uint32_t s = 0; s < (wide ? 2u : 1u); s++) {
        float *io = s ? right : left, g = gain;
        SND_EACH(i, steps, SND_FOUR) { g += up; io[i] *= g; }
    }
}

static uint32_t snd_rig_chain_costs(const snd_rig_t *r, uint32_t t, int wide)
{
    uint32_t sides = wide ? 2u : 1u, cost = wide ? 9u : 4u;
    if (r->drive[t].target > 0.0f || r->drive[t].heard > 0.0f) cost += sides * (snd_drive_works(&r->drive[t]) ? 18u : 8u);
    if (r->filter[t].position != 0.0f) cost += sides * 9u;
    return snd_colour_rests(&r->colour[t]) ? cost : cost + 13u;
}

static uint32_t snd_rig_part_costs(snd_rig_t *r, uint32_t k, uint32_t *half)
{
    snd_part_t *p = &r->part[k];
    const snd_tone_t *tone = p->anew || p->blocks <= 1u ? &p->patch.tone : &p->now;
    uint32_t voices = 0, thinned = 0, sources = 5u;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) {
        const snd_dials_t *own = snd_voice_own(p, &p->voices[i]);
        voices += p->voices[i].part_of_loud != 0;
        thinned += p->voices[i].part_of_loud && own && own->of[SND_OWN_FILTER] > 0.0f;
    }
    float stacks = p->heard[SND_WIDTH] > p->target[SND_WIDTH] ? p->heard[SND_WIDTH] : p->target[SND_WIDTH];
    uint32_t stack = p->slim || p->stacked > (uint32_t)(stacks + 0.999f) ? p->stacked : (uint32_t)(stacks + 0.999f), bent = tone->bite > 0.0f && !p->patch.sync && tone->sine > 0.0f, wide = stack > 1u || snd_rig_front(r)->wide[k];
    if (!voices) { *half = p->halved ? 5u + snd_rig_chain_costs(r, k, (int)wide) / 2u : 5u + snd_rig_chain_costs(r, k, (int)wide); return *half; }
    if (tone->sine > 0.0f) sources += 9u;
    if (tone->pulse > 0.0f) sources += 5u;
    if (tone->saw > 0.0f) sources += 6u;
    if (tone->sub > 0.0f) sources += 6u;
    if (tone->noise > 0.0f) sources += 5u;
    if (p->patch.sync) sources += 6u;
    if (p->patch.vowel > 0.0f) sources += 8u;
    if (p->own) sources += 5u;
    uint32_t chain = 16u + snd_rig_chain_costs(r, k, (int)wide), turns = snd_part_turns(p) ? 5u * voices : 0u;
    *half = chain / 2u + turns + thinned * 3u + voices * (12u + sources / 2u + (stack * (bent ? 4u : 5u) + 1u) / 2u + (bent ? stack * 3u / 2u : 0u));
    return chain + turns + turns / 2u + thinned * 6u + voices * (12u + sources + stack * (bent ? 6u : 3u));
}

static uint32_t snd_rig_drums_cost(snd_rig_t *r, uint32_t *dull)
{
    uint32_t cost = 5u, sounding = 0, less = 0;
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        const snd_drum_voice_t *v = &r->drums.voice[d];
        if (!v->sounds) continue;
        const snd_drum_t *k = snd_drum_of(&r->drums, d);
        sounding++;
        uint32_t live = v->looped ? 0u : k->metal > 0.0f ? 12u : k->noise > 0.0f ? 9u : 5u, driven = v->plan.goal[SND_RAMP_WET] > 0.0f ? 7u : 0u, coloured = v->plan.goal[SND_RAMP_LOW] < 1.0f || v->plan.goal[SND_RAMP_HIGH] > 0.0f ? 6u : 0u;
        cost += 9u + live + (k->tone > 0.0f ? 7u : 0u) + (v->loud > 0.0f && v->ramp[SND_RAMP_INDEX] > 0.0f ? 4u : 0u) + (v->moving || v->turned ? 6u : 0u) + driven + coloured;
        if (!snd_drum_above(&v->plan)) less += driven / 2u + coloured / 2u + (k->tone > 0.0f && driven + coloured ? 1u : 0u);
    }
    if (snd_drum_lacks(&r->drums, snd_drums_next(&r->drums))) cost += snd_drums_made_at_once(&r->drums, sounding) / 5u;
    *dull = less;
    return cost + snd_rig_chain_costs(r, SND_TRACK_DRUMS, 1);
}

static float snd_rig_voice_level(const snd_rig_t *r, uint32_t k, const snd_voice_t *v) { return snd_abs(v->loud_heard) * r->level_heard[k]; }

static float snd_rig_drum_level(const snd_rig_t *r, uint32_t d)
{
    const snd_drum_voice_t *v = &r->drums.voice[d];
    const snd_drum_t *k = snd_drum_of(&r->drums, d);
    float body = k->tone * (v->loud < 1.0f ? v->loud : 1.0f), air = k->noise * v->air;
    return snd_abs(v->gain) * (body > air ? body : air) * r->level_heard[SND_TRACK_DRUMS];
}

static uint32_t snd_rig_going(const snd_rig_t *r)
{
    uint32_t going = 0;
    for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) for (uint32_t i = 0; i < r->part[k].count; i++) going += r->part[k].voices[i].part_of_loud && r->part[k].voices[i].leaves;
    for (uint32_t d = 0; d < SND_DRUMS; d++) going += r->drums.voice[d].leaves != 0;
    return going;
}

static int snd_rig_thin(const snd_part_t *p) { return p->halved || p->forced || (p->crowded && !snd_part_holds(p)); }

SND_RARE static void snd_rig_shed(snd_rig_t *r, uint32_t much, int loud)
{
    float power = 0.0f;
    for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < r->part[k].count; i++) { float x = snd_rig_voice_level(r, k, &r->part[k].voices[i]); power += x * x; }
    for (uint32_t d = 0; d < SND_DRUMS; d++) if (r->drums.voice[d].sounds) { float x = snd_rig_drum_level(r, d); power += x * x; }
    float below = loud ? 4.0f : SND_FAR_BELOW * snd_root(power);
    uint32_t young = loud ? SND_CROWD_STRUCK : SND_CROWD_YOUNG, going = snd_rig_going(r) * SND_CROWD_TAIL;
    much = much > going ? much - going : 0u;
    while (much) {
        snd_voice_t *voice = 0;
        snd_drum_voice_t *drum = 0;
        float least = below;
        for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) for (uint32_t i = 0; i < r->part[k].count; i++) {
            snd_voice_t *v = &r->part[k].voices[i];
            if (!v->part_of_loud || v->gate || v->wait || v->leaves || r->now - v->when < young) continue;
            float x = snd_rig_voice_level(r, k, v);
            if (x < least) { least = x; voice = v; }
        }
        for (uint32_t d = 0; d < SND_DRUMS; d++) {
            snd_drum_voice_t *v = &r->drums.voice[d];
            if (!v->sounds || v->leaves || r->drums.kicks >> d & 1u || v->burst_left || r->now - v->when < young) continue;
            float x = snd_rig_drum_level(r, d);
            if (x < least) { least = x; drum = v; voice = 0; }
        }
        if (!voice && !drum) return;
        if (drum) drum->leaves = 1;
        else voice->leaves = 1;
        r->shed++;
        r->lost += loud != 0;
        much = much > SND_CROWD_TAIL ? much - SND_CROWD_TAIL : 0u;
    }
}

static void snd_rig_leave(snd_rig_t *r)
{
    for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) for (uint32_t i = 0; i < r->part[k].count; i++) {
        snd_voice_t *v = &r->part[k].voices[i];
        if (v->leaves) v->loud *= ++v->leaves > 7u ? 0.0f : 0.45f;
    }
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        snd_drum_voice_t *v = &r->drums.voice[d];
        if (!v->leaves) continue;
        if (v->velocity == 0.0f) { v->sounds = v->leaves = 0; v->last = 0.0f; continue; }
        v->velocity *= ++v->leaves > 7u ? 0.0f : 0.45f;
    }
}

static uint32_t snd_rig_shared_cost(const snd_rig_t *r)
{
    uint32_t cost = SND_CROWD_SHARED;
    if (r->shines) cost += 16u;
    if (r->noise > 0.0f || r->noise_heard > 0.0f) cost += 12u;
    if (r->all.position != 0.0f || r->all.wet > 0.0f) cost += 36u;
    if (r->sweeping || r->low_cut || r->cut.wet > 0.0f) cost += 36u;
    if (r->pulse.pump > 0.0f || r->pulse.pump_heard < 1.0f) cost += 6u;
    if (r->pulse.gate > 0.0f || r->pulse.chop > 0.0f || r->pulse.gate_heard < 1.0f) cost += 6u;
    return cost;
}

static void snd_rig_crowd(snd_rig_t *r)
{
    snd_rig_leave(r);
    static const uint8_t FIRST[SND_KINDS] = {SND_PAD, SND_STAB, SND_LEAD, SND_BASS};
    uint32_t whole[SND_KINDS], half[SND_KINDS], less, drums = snd_rig_drums_cost(r, &less), shared = snd_rig_shared_cost(r), all = shared + drums, work;
    r->now++;
    r->drums.now = r->now;
    for (uint32_t k = 0; k < SND_KINDS; k++) { r->part[k].blocks = r->now; whole[k] = snd_rig_part_costs(r, k, &half[k]); all += whole[k]; }
    for (uint32_t i = 0; i < 6; i++) {
        uint32_t t = FIRST[i % 3u];
        if ((i < 3u) != (r->part[t].halved != 0)) continue;
        if (!r->part[t].halved && (r->part[t].bright || r->part[t].excess > SND_BRIGHTEST)) r->crowded[t] = 0;
        else if (all > SND_CROWD_ROOM) r->crowded[t] = SND_CROWD_STAYS;
        else if (r->crowded[t]) r->crowded[t]--;
        if (r->crowded[t]) all -= whole[t] - half[t];
        r->part[t].crowded = r->crowded[t] != 0;
    }
    work = shared + drums;
    for (uint32_t k = 0; k < SND_KINDS; k++) work += snd_rig_thin(&r->part[k]) ? half[k] : whole[k];
    uint32_t beside = r->beside < 500u ? r->beside : 500u, effects = r->early ? SND_CROWD_EFFECTS + (r->shines ? 16u : 0u) : 0u, early = effects < beside ? effects : beside;
    r->seen = (uint16_t)(22u + (work > early ? work - early : 0u) / 2u);
    r->usual += ((float)beside - r->usual) * (1.0f / (float)SND_CROWD_SLOW);
    uint32_t most = 2u * (SND_CROWD_LONGEST - 22u - beside) + early, rest = (uint32_t)r->usual < beside ? (uint32_t)r->usual : beside, long_run = 2u * (SND_CROWD_LONGEST - 22u - rest) + (effects < rest ? effects : rest);
    if (work + 2u * SND_CROWD_EARLY > long_run) snd_rig_shed(r, work + 2u * SND_CROWD_EARLY - long_run, 0);
    for (uint32_t i = 0; i < SND_KINDS; i++) {
        snd_part_t *p = &r->part[FIRST[i]];
        uint32_t k = FIRST[i];
        if (work > most && whole[k] != half[k]) {
            if (!snd_rig_thin(p)) work -= whole[k] - half[k];
            p->forced = 1;
            r->forced[k] = SND_CROWD_STAYS;
        } else if (r->forced[k]) r->forced[k]--;
        else if (p->forced && !snd_part_holds(p)) {
            uint32_t more = whole[k] - half[k];
            if (work + more <= most) { p->forced = p->slim = 0; work += more; }
        }
    }
    uint16_t stays = SND_CROWD_DULL;
    for (uint32_t i = 0; i < SND_KINDS && work > most; i++) {
        snd_part_t *p = &r->part[FIRST[i]];
        if (!p->forced || p->stacked <= 3u) continue;
        p->slim = 1;
        stays = SND_CROWD_NARROWS;
    }
    if (work > most) {
        if (!r->drums.dull && r->dulled && r->now - r->dulled < SND_CROWD_STAYS) stays = SND_CROWD_STAYS;
        if (r->drums.dull < stays) r->drums.dull = stays;
    } else if (r->drums.dull && !--r->drums.dull) r->dulled = r->now;
    if (r->drums.dull) work -= less;
    if (work > long_run) snd_rig_shed(r, work - long_run, 1);
    r->claimed = (uint16_t)work;
    r->drums.hurried = work + 2u * SND_CROWD_EARLY > most;
}

static void snd_rig_bright(snd_rig_t *r, uint32_t t)
{
    const snd_colour_t *colour = &r->colour[t];
    r->part[t].bright = colour->crush > 0.0f || colour->crush_heard > 0.0f || ((t == SND_LEAD || t == SND_STAB) && (r->drive[t].heard > 0.76f || r->drive[t].target > 0.76f));
}

static void snd_rig_drums_close(snd_rig_t *r, uint32_t n)
{
    snd_page_t *page = snd_rig_front(r);
    snd_pair_t *bus = &page->bus[SND_TRACK_DRUMS];
    snd_drums_close(&r->drums, bus->left, bus->right, r->kick, page->drum_wet, page->drum_echo, n);
    snd_rig_chain(r, SND_TRACK_DRUMS, 1, 1u, n);
}

static void snd_rig_track_on(snd_rig_t *r, uint32_t t, uint32_t core, uint32_t n)
{
    if (t == SND_TRACK_DRUMS) {
        snd_drums_open(&r->drums, n);
        for (uint32_t piece = 0; piece < SND_DRUM_PIECES; piece++) snd_drums_piece(&r->drums, piece, core, n);
        snd_rig_drums_close(r, n);
        return;
    }
    snd_pair_t *bus = &snd_rig_front(r)->bus[t];
    snd_rig_bright(r, t);
    int wide = snd_part_steps(&r->part[t], &r->bench[core].desk, bus->left, bus->right, n);
    snd_rig_chain(r, t, wide, r->part[t].halved ? 2u : 1u, n);
}

static void snd_rig_track(snd_rig_t *r, uint32_t t, uint32_t n) { snd_rig_track_on(r, t, 0, n); }

static inline uint32_t snd_rig_steps(const snd_rig_t *r, uint32_t split)
{
    uint32_t steps = r->steps[split];
    return steps == SND_BLOCK || steps == SND_LOW ? steps : 0u;
}

static void snd_rig_open(snd_rig_t *r, uint32_t t)
{
    uint32_t split = t - SND_STAB;
    r->bench[0].used[split] = r->bench[1].used[split] = r->bench[0].sided[split] = r->bench[1].sided[split] = 0;
    snd_rig_bright(r, t);
    r->steps[split] = snd_part_open(&r->part[t], SND_BLOCK);
}

static void snd_rig_voices(snd_rig_t *r, uint32_t t, uint32_t first, uint32_t pieces, uint32_t core)
{
    snd_part_t *p = &r->part[t];
    snd_bench_t *b = &r->bench[core];
    uint32_t split = t - SND_STAB, steps = snd_rig_steps(r, split);
    if (!steps) return;
    uint32_t i = first;
    while (i < p->count && i < SND_VOICES && !snd_voice_sounds(&p->voices[i])) i += pieces;
    if (i >= p->count || i >= SND_VOICES) return;
    float *mid = b->heap[split][0], *side = b->heap[split][1];
    if (!b->used[split]) {
        b->used[split] = 1;
        SND_EACH(k, steps, SND_FOUR) mid[k] = side[k] = 0.0f;
    }
    b->desk.sided = 0;
    for (; i < p->count && i < SND_VOICES; i += pieces) snd_part_voice(p, i, &b->desk, mid, side, SND_BLOCK, steps);
    b->sided[split] |= (uint8_t)b->desk.sided;
}

static void snd_rig_close(snd_rig_t *r, uint32_t t)
{
    uint32_t split = t - SND_STAB, steps = snd_rig_steps(r, split);
    snd_pair_t *bus = &snd_rig_front(r)->bus[t];
    const snd_bench_t *a = &r->bench[0], *b = &r->bench[1];
    float *left = bus->left, side[SND_BLOCK];
    if (a->used[split] && b->used[split]) {
        const float *m = a->heap[split][0], *o = b->heap[split][0], *s = a->heap[split][1], *e = b->heap[split][1];
        SND_EACH(i, steps, SND_FOUR) { left[i] = m[i] + o[i]; side[i] = s[i] + e[i]; }
    } else if (a->used[split] || b->used[split]) {
        const snd_bench_t *one = a->used[split] ? a : b;
        const float *m = one->heap[split][0], *s = one->heap[split][1];
        SND_EACH(i, steps, SND_FOUR) { left[i] = m[i]; side[i] = s[i]; }
    } else {
        SND_FOUR
        for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = side[i] = 0.0f;
    }
    int wide = steps ? snd_part_close(&r->part[t], left, bus->right, side, a->sided[split] | b->sided[split], steps) : 0;
    snd_rig_chain(r, t, wide, r->part[t].halved ? 2u : 1u, SND_BLOCK);
}

static void snd_rig_heard(const snd_rig_t *r, uint32_t t, float *left, float *right)
{
    const snd_page_t *page = &r->page[r->front & 1u];
    uint32_t thin = page->thin[t] == 2u;
    for (uint32_t i = 0; i < SND_BLOCK; i++) {
        left[i] = page->bus[t].left[i >> thin];
        right[i] = page->wide[t] ? page->bus[t].right[i >> thin] : left[i];
    }
}

static void snd_rig_ducks(snd_rig_t *r, uint32_t n)
{
    r->ducked = r->duck.gain;
    snd_duck_step(&r->duck, n);
    r->behind = 1.0f + (r->ducked - 1.0f) * 0.6f;
    r->behind_up = (r->duck.gain - r->ducked) * 0.6f / (float)SND_LOW;
}

static void snd_rig_send(snd_rig_t *r, const snd_page_t *page)
{
    float *wet = r->wet, *wet_side = r->wet_side, *echo = r->echo;
    SND_TWO
    for (uint32_t i = 0; i < SND_LOW; i++) {
        wet[i] = page->drum_wet[2u * i] + page->drum_wet[2u * i + 1u] + 2.0f * r->shine[i];
        echo[i] = page->drum_echo[2u * i] + page->drum_echo[2u * i + 1u];
        wet_side[i] = 0.0f;
    }
    float cloud = r->cloud_heard, thick = snd_near(cloud, r->cloud_goal, 0.0045f * (float)SND_BLOCK), thicker = (thick - cloud) / (float)SND_LOW;
    r->cloud_heard = thick;
    r->reverb.longer = thick > 0.0f ? 2.0f + 18.0f * thick : 0.0f;
    uint32_t tracks = SND_KINDS;
    for (;;) {
        tracks = SND_SEEN(tracks);
        if (tracks > SND_KINDS) tracks = SND_KINDS;
        if (!tracks) break;
        uint32_t t = SND_KINDS - tracks;
        const float *left = page->bus[t].left, *right = page->wide[t] ? page->bus[t].right : left;
        float even[2][SND_LOW];
        if (page->thin[t] != 2u) {
            uint32_t sides = page->wide[t] ? 2u : 1u;
            for (uint32_t s = 0; s < sides; s++) {
                const float *from = s ? right : left;
                SND_TWO
                for (uint32_t i = 0; i < SND_LOW; i++) even[s][i] = 0.5f * (from[2u * i] + from[2u * i + 1u]);
            }
            left = even[0];
            right = even[sides - 1u];
        }
        r->to_reverb[t].own = page->sent[t][0];
        r->to_delay[t].own = page->sent[t][1];
        snd_send_steps(&r->to_reverb[t], &r->to_delay[t], t == SND_BASS ? 0.0f : cloud, t == SND_BASS ? 0.0f : thicker, left, right, wet, wet_side, echo, SND_LOW, 2);
        tracks--;
    }
}

static void snd_rig_effects_of(snd_rig_t *r, const snd_page_t *page)
{
    snd_rig_send(r, page);
    float gain = r->behind, up = r->behind_up, *wet = r->wet, *wet_side = r->wet_side, mid[SND_LOW], side[SND_LOW], room[2][SND_LOW], again[2][SND_LOW];
    int repeats = snd_delay_run(&r->delay, r->echo, mid, side, SND_LOW);
    SND_TWO
    for (uint32_t i = 0; repeats && i < SND_LOW; i++) {
        gain += up;
        float x = mid[i] * gain, y = side[i] * gain;
        again[0][i] = x + y;
        again[1][i] = x - y;
        wet[i] += 0.24f * x;
        wet_side[i] += 0.24f * y;
    }
    snd_reverb_run(&r->reverb, wet, wet_side, room[0], room[1], SND_LOW);
    float shine = r->shimmer_heard, brighter = snd_near(shine, r->shimmer_goal, 0.0045f * (float)SND_BLOCK), climb = (brighter - shine) / (float)SND_LOW;
    r->shimmer_heard = brighter;
    if (shine > 0.0f || brighter > 0.0f) {
        float full[2][SND_BLOCK], octave[SND_BLOCK];
        for (uint32_t i = 0; i < SND_BLOCK; i++) { full[0][i] = room[0][i / 2u]; full[1][i] = room[1][i / 2u]; }
        snd_octave_block(&r->octave, full[0], full[1], octave, SND_BLOCK);
        for (uint32_t i = 0; i < SND_LOW; i++) { shine += climb; r->shine[i] = 0.25f * shine * (octave[2u * i] + octave[2u * i + 1u]); }
    } else for (uint32_t i = 0; i < SND_LOW; i++) r->shine[i] = 0.0f;
    for (uint32_t s = 0; s < 2; s++) {
        float *to = s ? r->returned.right : r->returned.left, g = r->behind, was = r->soft_was[s][0], here = r->soft_was[s][1];
        const float *back = room[s], *repeat = again[s];
        if (!repeats) for (uint32_t i = 0; i < SND_LOW; i++) again[s][i] = 0.0f;
        SND_TWO
        for (uint32_t i = 0; i < SND_LOW; i++) {
            g += up;
            float next = repeat[i] + back[i] * g;
            to[i] = here + 0.09f * (was + next - here - here);
            was = here;
            here = next;
        }
        r->soft_was[s][0] = snd_quiet(was);
        r->soft_was[s][1] = snd_quiet(here);
    }
}

static void snd_rig_effects(snd_rig_t *r, uint32_t n) { (void)n; snd_rig_effects_of(r, &r->page[~r->front & 1u]); }

static void snd_rig_turn(snd_rig_t *r, uint32_t t, uint32_t before)
{
    const snd_page_t *page = &r->page[~r->front & 1u];
    float up = r->duck_up * SND_DUCK_SHARE[t] * (float)before, end = 1.0f + (r->ducked - 1.0f) * SND_DUCK_SHARE[t];
    uint32_t steps = SND_BLOCK / before;
    for (uint32_t s = 0; s < 2; s++) {
        const float *from = s && page->wide[t] ? page->bus[t].right : page->bus[t].left;
        float last[2u * SND_LATE], other[SND_LATE];
        for (uint32_t i = 0; i < 2u * SND_LATE; i++) last[i] = from[steps - 2u * SND_LATE + i] * (end - up * (float)(2u * SND_LATE - 1u - i));
        const float *own = last + SND_LATE;
        float *leaves = before == 2u ? r->low_was[s] : r->full_was[s], *joins = before == 2u ? r->full_was[s] : r->low_was[s];
        if (before == 2u) snd_part_fill(other, own);
        else for (uint32_t i = 0; i < SND_LATE; i++) other[i] = last[2u * i];
        for (uint32_t i = 0; i < SND_LATE; i++) { leaves[i] -= own[i]; joins[i] += other[i]; }
    }
}

static void snd_rig_dry(snd_rig_t *r, snd_pair_t *low, snd_pair_t *full, int *bright)
{
    const snd_page_t *page = snd_rig_front(r), *before = &r->page[~r->front & 1u];
    *bright = 0;
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        uint32_t thin = page->thin[t] == 2u ? 2u : 1u, was = before->thin[t] == 2u ? 2u : 1u, steps = SND_BLOCK / thin;
        if (thin != was) snd_rig_turn(r, t, was);
        float gain = 1.0f + (r->ducked - 1.0f) * SND_DUCK_SHARE[t], up = (r->duck.gain - r->ducked) * SND_DUCK_SHARE[t] / (float)steps;
        const float *left = page->bus[t].left, *right = page->wide[t] ? page->bus[t].right : left;
        float *l = thin == 2u ? low->left : full->left, *q = thin == 2u ? low->right : full->right;
        if (thin == 1u && !*bright) {
            *bright = 1;
            SND_TWO
            for (uint32_t i = 0; i < steps; i++) { gain += up; l[i] = left[i] * gain; q[i] = right[i] * gain; }
            continue;
        }
        SND_TWO
        for (uint32_t i = 0; i < steps; i++) { gain += up; l[i] += left[i] * gain; q[i] += right[i] * gain; }
    }
    r->duck_up = (r->duck.gain - r->ducked) * (1.0f / (float)SND_BLOCK);
}

static void snd_rig_raise(snd_rig_t *r, const float *low, const float *full, float *to, uint32_t s)
{
    float *was = r->full_was[s], late = 0.0f;
    for (uint32_t i = 0; i < SND_LATE; i++) late += snd_abs(was[i]);
    snd_part_raise(r->low_was[s], low, to);
    if (late > 0.0f) for (uint32_t i = 0; i < SND_LATE; i++) to[i] += was[i];
    if (full) {
        SND_FOUR
        for (uint32_t i = SND_LATE; i < SND_BLOCK; i++) to[i] += full[i - SND_LATE];
        for (uint32_t i = 0; i < SND_LATE; i++) was[i] = full[SND_BLOCK - SND_LATE + i];
    } else if (late > 0.0f) for (uint32_t i = 0; i < SND_LATE; i++) was[i] = 0.0f;
}

static void snd_rig_take(snd_rig_t *r, const int32_t *frames, float left, float right) { r->taken = frames; r->taken_scale[0] = left; r->taken_scale[1] = right; }

SND_RARE static void snd_rig_takes_in(const snd_rig_t *r, float *left, float *right, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        left[i] += r->taken_scale[0] * (float)r->taken[2u * i];
        right[i] += r->taken_scale[1] * (float)r->taken[2u * i + 1u];
    }
}

static void snd_rig_finish(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    const snd_page_t *page = snd_rig_front(r);
    snd_pair_t full;
    int bright;
    snd_rig_dry(r, &r->returned, &full, &bright);
    snd_rig_raise(r, r->returned.left, bright ? full.left : 0, left, 0);
    snd_rig_raise(r, r->returned.right, bright ? full.right : 0, right, 1);
    float hiss = r->noise_heard, hissing = snd_near(hiss, r->noise, 0.0045f * (float)n), louder = (hissing - hiss) / (float)n;
    r->noise_heard = hissing;
    if (hiss > 0.0f || hissing > 0.0f) for (uint32_t i = 0; i < n; i++) {
        hiss += louder;
        left[i] += 0.16f * hiss * snd_noise(&r->seed);
        right[i] += 0.16f * hiss * snd_noise(&r->seed);
    }
    if (r->taken_scale[0] + r->taken_scale[1] > 0.0f) snd_rig_takes_in(r, left, right, n);
    snd_pulse_pump(&r->pulse, r->position, left, right, n);
    SND_TWO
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
    float all = 0.0f;
    SND_FOUR
    for (uint32_t i = 0; i < n; i++) all += left[i] + right[i];
    snd_limiter_block(&r->limiter, left, right, n);
    r->front ^= 1u;
    snd_rig_listen(r);
    if (snd_sound_number(all) && snd_sound_number(r->soft_was[0][1]) && snd_sound_number(r->duck.gain) && snd_sound_number(r->duck.depth)) return;
    snd_rig_heal_shared(r);
    for (uint32_t i = 0; i < n; i++) left[i] = right[i] = 0.0f;
}

static void snd_rig_mix(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    snd_rig_ducks(r, n);
    snd_rig_effects_of(r, snd_rig_front(r));
    snd_rig_finish(r, left, right, n);
}

static void snd_rig_mix_apart(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    snd_rig_ducks(r, n);
    snd_rig_finish(r, left, right, n);
}

static void snd_rig_block(snd_rig_t *r, float *left, float *right, uint32_t n)
{
    snd_rig_crowd(r);
    for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(r, t, n);
    snd_rig_mix(r, left, right, n);
}
