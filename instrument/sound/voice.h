/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower
 * The ladder is modelled on FMini-1's, by Guilherme Ruppert, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#pragma once
#include "own.h"
#include "shapes.h"
#include "sine.h"

enum { SND_OSCILLATORS = 7, SND_KEYS = 12, SND_VOICES = 8 };
enum snd_wave { SND_WAVE_SINE, SND_WAVE_DOWN, SND_WAVE_UP, SND_WAVE_SQUARE, SND_WAVE_RANDOM, SND_WAVES };
enum snd_moved { SND_MOVES_OPEN, SND_MOVES_SHAPE, SND_MOVES_PITCH, SND_MOVES_LEVEL, SND_MOVES_PAN, SND_MOVES_BITE, SND_MOVES_WIDTH, SND_MOVED };
enum snd_source { SND_LIVE, SND_LOOPS, SND_SOURCES };
enum snd_kind { SND_BASS, SND_LEAD, SND_STAB, SND_PAD, SND_KINDS };
enum snd_control {
    SND_FILTER, SND_RESONANCE, SND_PITCH, SND_SHAPE, SND_LENGTH,
    SND_WIDTH, SND_MOTION, SND_RATE_OF_MOTION, SND_ENVELOPE, SND_BITE, SND_SUB_NOISE, SND_INTERVAL, SND_GLIDE,
    SND_ATTACK, SND_DECAY, SND_SUSTAIN, SND_RELEASE, SND_WHEEL, SND_BEND,
    SND_CONTROLS
};

enum { SND_RATE_ATTACK, SND_RATE_DECAY, SND_RATE_RELEASE, SND_RATE_OPEN, SND_RATE_CLOSE, SND_RATE_GLIDE, SND_RATE_BEND, SND_RATE_SQUELCH, SND_RATE_MOUTH, SND_RATE_INTERVAL, SND_RATES };

enum snd_family { SND_FAMILY_PSY, SND_FAMILY_PSYDUB, SND_FAMILY_ROOTS, SND_FAMILY_DEEP, SND_FAMILIES, SND_FAMILY_PLACES = 4 };
#define SND_HOME(family, place) (1u + (uint32_t)(family) * SND_FAMILY_PLACES + (uint32_t)(place))

typedef struct { float sine, saw, pulse, duty, sub, noise, bite, open; } snd_tone_t;

typedef struct {
    snd_tone_t tone;
    float cutoff, resonance, contour, track;
    float attack, decay, sustain, release;
    float open_attack, open_decay, open_sustain;
    float detune, interval, spread;
    float motion, speed, motion_open, motion_duty, motion_pitch;
    float motion_shape, motion_level, motion_pan, motion_bite, motion_width;
    float ratio, glide, push, level, full;
    float press, strike, puff, bend, bend_time, band;
    float squelch, squelch_time, vary, wander, wander_speed, grow, strum, uneven;
    float vowel, mouth[2], mouth_to[2], mouth_time, motion_mouth, beats, dirt;
    uint8_t kind, width, mono, sync, restart, sub_down, wave;
} snd_patch_t;

enum { SND_LATE = 7 };
static const float SND_BRIGHTEST = 9.0f, SND_SLIM = 3.0f;

typedef struct {
    uint32_t phase[SND_OSCILLATORS], sub, wobble, age;
    float stage[4], lag, moving[5], side[2];
    float loud, open, loud_heard, note, target, velocity, drift, moved, chance, pan, wide, sunk, squelched, held_for, roam, roam_was, roam_goal, own_open, own_bite, own_level, hot, said, turned, mouth[2][2], lips[2][3];
    float pole, lag_pole, input, loop, trim;
    snd_tone_t tone;
    float last[2], rest[2], mixed[3], stack, bent;
    uint32_t seed, roam_seed;
    uint8_t key, gate, part_of_loud, part_of_open, fresh, source, shaped, wait, old, leaves;
    uint32_t when;
} snd_voice_t;

typedef struct snd_part {
    snd_patch_t patch;
    snd_voice_t *voices;
    float target[SND_CONTROLS], heard[SND_CONTROLS];
    float block_dc[2], before[2], share[SND_OSCILLATORS], stack, apart;
    float key[SND_RATES], rate[SND_RATES], loop, push, trim;
    uint32_t paced;
    float low_was[2][SND_LATE], full_was[2][SND_LATE];
    uint8_t stacked, halved, turned, whole, bright, crowded, low, forced, slim, anew, sounded, round;
    float level[SND_SOURCES], level_heard[SND_SOURCES], sent[2], fall, excess;
    snd_tone_t now;
    uint32_t seed, clock, blocks;
    const float *shapes;
    const snd_dials_t *own;
    uint8_t count, old, held, live, keys[SND_KEYS], holds[SND_KEYS];
    struct snd_part *past;
    float soiled;
} snd_part_t;

static const snd_tone_t SND_SHAPE_ENDS[SND_KINDS][2] = {
    [SND_BASS] = {{0.9f, 0.06f, 0.0f, 0.5f, 0.5f, 0.0f, 0.0f, -14.0f}, {0.25f, 0.3f, 0.7f, 0.36f, 0.35f, 0.0f, 0.55f, 14.0f}},
    [SND_LEAD] = {{0.8f, 0.2f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, -8.0f}, {0.0f, 1.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.75f, 12.0f}},
    [SND_STAB] = {{0.7f, 0.3f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, -8.0f}, {0.0f, 0.15f, 1.0f, 0.3f, 0.0f, 0.03f, 0.1f, 12.0f}},
    [SND_PAD] = {{0.9f, 0.1f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, -10.0f}, {0.0f, 0.8f, 0.5f, 0.35f, 0.0f, 0.02f, 0.2f, 18.0f}},
};
static const float SND_FILTER_FLOOR[SND_KINDS] = {35.0f, 50.0f, 50.0f, 50.0f};

static inline float snd_exponential(int32_t value, float low, float octaves) { return low * snd_pow2(octaves * snd_part_of(value)); }

static inline float snd_voices_of(const snd_patch_t *patch) { return snd_clamp((float)patch->width, 1.0f, (float)SND_OSCILLATORS); }

SND_RARE static void snd_part_set(snd_part_t *p, uint32_t control, int32_t value)
{
    snd_patch_t *patch = &p->patch;
    float part = snd_part_of(value), both = snd_two_sided(value);
    switch (control) {
    case SND_FILTER: case SND_SHAPE: case SND_BEND: p->target[control] = both; break;
    case SND_PITCH: p->target[control] = both * 24.0f; break;
    case SND_RESONANCE: p->target[control] = part; break;
    case SND_LENGTH: p->target[control] = snd_pow2(3.0f * both); break;
    case SND_WIDTH: patch->width = (uint8_t)(1.5f + 6.0f * part); patch->spread = part; p->target[control] = snd_voices_of(patch); break;
    case SND_MOTION: p->target[control] = part * part; break;
    case SND_WHEEL: p->target[control] = part; break;
    case SND_RATE_OF_MOTION: patch->speed = snd_exponential(value, 0.05f, 8.0f); break;
    case SND_ENVELOPE: p->target[control] = both * 72.0f; break;
    case SND_BITE: p->target[control] = part * part; break;
    case SND_SUB_NOISE: p->target[control] = both; break;
    case SND_INTERVAL: p->target[control] = patch->interval = (float)((value * 48 + SND_TOP / 2) / SND_TOP - 24); break;
    case SND_GLIDE: patch->mono = value > SND_MIDDLE; patch->glide = both > 0.0f ? 0.5f * both * both : 0.0f; break;
    case SND_ATTACK: patch->attack = snd_exponential(value, 0.001f, 11.96578f); break;
    case SND_DECAY: patch->decay = snd_exponential(value, 0.005f, 10.96578f); break;
    case SND_SUSTAIN: patch->sustain = part; break;
    case SND_RELEASE: patch->release = snd_exponential(value, 0.005f, 10.96578f); break;
    default: break;
    }
}

static void snd_part_pitch(snd_part_t *p, float semitones) { p->target[SND_PITCH] = snd_clamp(semitones, -24.0f, 24.0f); }
static void snd_part_level(snd_part_t *p, uint32_t source, float level) { p->level[source % SND_SOURCES] = snd_clamp(level, 0.0f, 4.0f); }
static void snd_part_tempo(snd_part_t *p, float beat_seconds) { if (p->patch.beats > 0.0f) p->patch.speed = snd_clamp(1.0f / (p->patch.beats * beat_seconds), 0.005f, 40.0f); }

static void snd_part_speed(snd_part_t *p, float hertz) { p->patch.speed = snd_clamp(hertz, 0.005f, 40.0f); }
static void snd_part_wave(snd_part_t *p, uint32_t wave) { p->patch.wave = (uint8_t)(wave % SND_WAVES); }

static void snd_part_moves(snd_part_t *p, uint32_t what)
{
    snd_patch_t *patch = &p->patch;
    patch->motion_open = what == SND_MOVES_OPEN ? 30.0f : 0.0f;
    patch->motion_shape = what == SND_MOVES_SHAPE ? 1.0f : 0.0f;
    patch->motion_pitch = what == SND_MOVES_PITCH ? 12.0f : 0.0f;
    patch->motion_level = what == SND_MOVES_LEVEL ? 1.0f : 0.0f;
    patch->motion_pan = what == SND_MOVES_PAN ? 1.0f : 0.0f;
    patch->motion_bite = what == SND_MOVES_BITE ? 0.8f : 0.0f;
    patch->motion_width = what == SND_MOVES_WIDTH ? 1.0f : 0.0f;
    patch->motion_duty = 0.0f;
}

static inline const snd_dials_t *snd_voice_own(const snd_part_t *p, const snd_voice_t *v) { return p->own && v->shaped < SND_SHAPED_LOOPS ? &p->own[v->shaped] : 0; }

static const snd_part_t *snd_voice_of(const snd_part_t *p, const snd_voice_t *v) { return v->old ? p->past : p; }

static void snd_part_keep(snd_part_t *p)
{
    uint32_t young = 0;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) young |= p->voices[i].part_of_loud && !p->voices[i].old;
    if (!young) return;
    *p->past = *p;
    p->past->old = 1;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) p->voices[i].old = p->voices[i].part_of_loud != 0;
}

static void snd_part_sound(snd_part_t *p, const snd_patch_t *patch)
{
    if (p->past) snd_part_keep(p);
    p->anew = 1;
    p->patch = *patch;
    p->target[SND_RESONANCE] = patch->resonance;
    p->target[SND_MOTION] = patch->motion;
    p->target[SND_ENVELOPE] = patch->contour;
    p->target[SND_BITE] = patch->tone.bite;
    p->target[SND_SUB_NOISE] = 0.0f;
    p->target[SND_WIDTH] = snd_voices_of(patch);
    p->target[SND_INTERVAL] = patch->interval;
}

static void snd_part_start(snd_part_t *p, snd_voice_t *voices, uint32_t count, const snd_patch_t *patch, uint32_t seed)
{
    *p = (snd_part_t){.voices = voices, .count = (uint8_t)count, .shapes = SND_UNSHAPED, .seed = seed * 2654435761u + 1u, .whole = 1};
    for (uint32_t i = 0; i < count; i++) voices[i] = (snd_voice_t){.age = 0};
    snd_part_sound(p, patch);
    p->target[SND_LENGTH] = 1.0f;
    for (uint32_t s = 0; s < SND_SOURCES; s++) p->level[s] = p->level_heard[s] = 1.0f;
    for (uint32_t c = 0; c < SND_CONTROLS; c++) p->heard[c] = p->target[c];
    p->stack = p->target[SND_WIDTH];
    snd_sines_start();
}

static void snd_part_heal(snd_part_t *p)
{
    __builtin_memset(p->voices, 0, p->count * sizeof *p->voices);
    p->held = 0;
    for (uint32_t c = 0; c < SND_CONTROLS; c++) {
        if (!snd_sound_number(p->target[c])) p->target[c] = c == SND_LENGTH ? 1.0f : c == SND_WIDTH ? snd_voices_of(&p->patch) : 0.0f;
        p->heard[c] = p->target[c];
    }
    for (uint32_t s = 0; s < SND_SOURCES; s++) {
        if (!snd_sound_number(p->level[s])) p->level[s] = 1.0f;
        p->level_heard[s] = p->level[s];
    }
    p->before[0] = p->before[1] = p->block_dc[0] = p->block_dc[1] = p->fall = p->soiled = 0.0f;
    for (uint32_t o = 0; o < SND_OSCILLATORS; o++) p->share[o] = 0.0f;
    for (uint32_t i = 0; i < SND_LATE; i++) p->low_was[0][i] = p->low_was[1][i] = p->full_was[0][i] = p->full_was[1][i] = 0.0f;
    p->stack = p->target[SND_WIDTH];
    p->paced = 0;
}

static int snd_voice_sounds(const snd_voice_t *v)
{
    return v->part_of_loud || snd_abs(v->rest[0]) + snd_abs(v->rest[1]) > 1e-6f;
}

static void snd_voice_on(snd_part_t *p, snd_voice_t *v, uint32_t note, uint32_t velocity)
{
    int sounded = v->part_of_loud && !v->old;
    v->old = 0;
    if (p->patch.restart || !sounded) {
        v->rest[0] += v->last[0];
        v->rest[1] += v->last[1];
        v->last[0] = v->last[1] = 0.0f;
        for (uint32_t i = 0; i < 4; i++) v->stage[i] = 0.0f;
        v->lag = v->side[0] = v->side[1] = v->loud = v->loud_heard = v->open = 0.0f;
        for (uint32_t i = 0; i < SND_OSCILLATORS; i++) {
            snd_noise(&p->seed);
            v->phase[i] = p->patch.restart ? (i ? 0x9E3779B9u * i : 0x80000000u) : p->seed;
        }
        v->sub = 0;
        v->wobble = p->patch.restart ? 0 : p->seed;
        v->moved = v->chance = 0.0f;
        v->fresh = 1;
    }
    v->drift = p->patch.restart ? 0.0f : 0.03f * snd_noise(&p->seed);
    v->target = (float)note;
    if (!sounded || p->patch.glide <= 0.0f || !p->patch.mono) v->note = v->target;
    v->velocity = (float)velocity * (1.0f / 127.0f);
    v->sunk = v->squelched = v->said = 1.0f;
    v->held_for = 0.0f;
    v->own_open = v->own_bite = 0.0f;
    v->own_level = v->hot = 1.0f;
    v->wait = v->leaves = 0;
    v->when = p->blocks;
    if (p->patch.vary > 0.0f) {
        v->own_open = 4.0f * p->patch.vary * (snd_noise(&p->seed) - 1.0f);
        v->own_bite = 0.25f * p->patch.vary * (snd_noise(&p->seed) - 1.0f);
        v->own_level = 1.0f - 0.2f * p->patch.vary * (0.5f + 0.5f * snd_noise(&p->seed));
    }
    if (p->patch.wander > 0.0f && !sounded) {
        v->roam_seed = p->seed ^ note * 2654435761u;
        v->roam = 1.0f;
        v->roam_was = v->roam_goal = 0.0f;
    }
    v->key = (uint8_t)note;
    v->gate = 1;
    v->part_of_loud = v->part_of_open = 1;
    v->age = ++p->clock;
}

static inline uint32_t snd_source_of(uint32_t from) { return from < SND_LOOPS ? SND_LIVE : SND_LOOPS; }

static void snd_voice_held_by(const snd_part_t *p, snd_voice_t *v, uint32_t from)
{
    v->source = (uint8_t)snd_source_of(from);
    v->shaped = v->source == SND_LIVE ? p->live : (uint8_t)((from - SND_LOOPS) % SND_SHAPED_LOOPS);
}

static void snd_part_forget(snd_part_t *p, uint32_t note, uint32_t source)
{
    uint32_t kept = 0;
    for (uint32_t i = 0; i < p->held; i++) if (p->keys[i] != note || snd_source_of(p->holds[i]) != source) { p->keys[kept] = p->keys[i]; p->holds[kept++] = p->holds[i]; }
    p->held = (uint8_t)kept;
}

static void snd_part_on_later(snd_part_t *p, uint32_t note, uint32_t velocity, uint32_t from, uint32_t nth)
{
    uint32_t source = snd_source_of(from);
    snd_part_forget(p, note, source);
    if (p->held == SND_KEYS) snd_part_forget(p, p->keys[0], snd_source_of(p->holds[0]));
    p->holds[p->held] = (uint8_t)from;
    p->keys[p->held++] = (uint8_t)note;
    snd_voice_t *best = &p->voices[0];
    if (p->patch.mono) for (uint32_t i = 1; i < p->count && i < SND_VOICES; i++) p->voices[i].gate = 0;
    else {
        float least = 1e9f;
        for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) {
            snd_voice_t *v = &p->voices[i];
            float worth = !v->part_of_loud ? -2.0f : v->key == note && v->source == source ? -3.0f
                        : v->gate ? 2.0f - (float)(p->clock - v->age) * 0.001f : v->loud;
            if (worth < least) { least = worth; best = v; }
        }
    }
    snd_voice_on(p, best, note, velocity);
    snd_voice_held_by(p, best, from);
    if (!nth || p->patch.mono) return;
    static const float softer[4] = {0.3f, 0.6f, 0.15f, 0.45f};
    best->velocity *= 1.0f - snd_clamp(p->patch.uneven, 0.0f, 1.0f) * softer[(nth - 1u) & 3u];
    if (best->fresh && p->patch.strum > 0.0f) best->wait = (uint8_t)snd_clamp(p->patch.strum * (SND_RATE / SND_BLOCK) * ((float)nth + 0.4f * snd_noise(&p->seed)), 0.0f, 60.0f);
}

static void snd_part_on_from(snd_part_t *p, uint32_t note, uint32_t velocity, uint32_t from) { snd_part_on_later(p, note, velocity, from, 0); }

static void snd_part_on(snd_part_t *p, uint32_t note, uint32_t velocity) { snd_part_on_from(p, note, velocity, SND_LIVE); }

static void snd_part_off_from(snd_part_t *p, uint32_t note, uint32_t from)
{
    uint32_t source = snd_source_of(from);
    snd_part_forget(p, note, source);
    if (snd_voice_of(p, &p->voices[0])->patch.mono && p->held) {
        for (uint32_t i = 1; i < p->count && i < SND_VOICES; i++) if (p->voices[i].key == note && p->voices[i].source == source) p->voices[i].gate = 0;
        snd_voice_t *v = &p->voices[0];
        v->key = p->keys[p->held - 1u];
        v->target = (float)v->key;
        snd_voice_held_by(p, v, p->holds[p->held - 1u]);
        if (snd_voice_of(p, v)->patch.glide <= 0.0f) v->note = v->target;
        return;
    }
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) if ((p->voices[i].key == note && p->voices[i].source == source) || snd_voice_of(p, &p->voices[i])->patch.mono) p->voices[i].gate = 0;
}

static void snd_part_off(snd_part_t *p, uint32_t note) { snd_part_off_from(p, note, SND_LIVE); }

static void snd_part_all_off(snd_part_t *p)
{
    p->held = 0;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) p->voices[i].gate = 0;
}

static float snd_contour(float level, uint8_t *stage, int gate, float attack, float decay, float sustain, float release)
{
    if (!*stage) return 0.0f;
    if (!gate) *stage = 3;
    if (*stage == 1) {
        level += (1.25f - level) * attack;
        if (level >= 1.0f) { level = 1.0f; *stage = 2; }
        return level;
    }
    float floor = *stage == 2 ? sustain : 0.0f;
    level = floor + (level - floor) * (*stage == 2 ? decay : release);
    if (floor <= 0.0f && level < 2e-5f) { *stage = 0; return 0.0f; }
    return level;
}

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

static void snd_sine_two(float *mid, float *side, uint32_t n, const uint32_t *phase, const uint32_t *step, const float *gain)
{
    snd_spin_t a = snd_spin(phase[0], step[0], gain[0]), b = snd_spin(phase[1], step[1], gain[1]);
    SND_EACH(i, n, SND_TWO) {
        mid[i] += a.now + b.now;
        side[i] += a.now - b.now;
        a.move -= a.turn * a.now;
        b.move -= b.turn * b.now;
        a.now += a.move;
        b.now += b.move;
    }
}

static void snd_sine_bent(float *mid, float *side, uint32_t n, uint32_t phase, uint32_t step, float ratio, float index_was, float index, float gain, float turned)
{
    uint32_t other = (uint32_t)(ratio * 256.0f);
    int32_t turn = (int32_t)(index_was * 20861.0f), up = ((int32_t)(index * 20861.0f) - turn) / (int32_t)n;
    gain *= 1.0f / 32767.0f;
    turned *= 1.0f / 32767.0f;
    if (side) {
        SND_EACH(i, n, SND_TWO) {
            float x = (float)snd_sine_near(phase + (uint32_t)turn * (uint32_t)snd_sine_near((phase >> 8) * other));
            mid[i] += gain * x;
            side[i] += turned * x;
            turn += up;
            phase += step;
        }
    } else {
        SND_EACH(i, n, SND_TWO) {
            mid[i] += gain * (float)snd_sine_near(phase + (uint32_t)turn * (uint32_t)snd_sine_near((phase >> 8) * other));
            turn += up;
            phase += step;
        }
    }
}

static snd_tone_t snd_tone_now(const snd_patch_t *patch, const float *heard, float moved)
{
    float shape = snd_clamp(heard[SND_SHAPE] + moved * patch->motion_shape, -1.0f, 1.0f), x = shape < 0.0f ? -shape : shape;
    const snd_tone_t *own = &patch->tone, *end = &SND_SHAPE_ENDS[patch->kind][shape > 0.0f];
    float extra = heard[SND_SUB_NOISE];
    snd_tone_t t = {
        snd_mix(own->sine, end->sine, x), snd_mix(own->saw, end->saw, x), snd_mix(own->pulse, end->pulse, x),
        snd_mix(own->duty, end->duty, x), snd_mix(own->sub, end->sub, x), snd_mix(own->noise, end->noise, x),
        snd_mix(heard[SND_BITE], end->bite > heard[SND_BITE] ? end->bite : heard[SND_BITE], shape > 0.0f ? x : 0.0f),
        snd_mix(own->open, end->open, x)};
    if (extra < 0.0f) t.sub += (0.7f - (t.sub < 0.7f ? t.sub : 0.7f)) * -extra;
    else t.noise += 0.5f * extra * extra;
    t.bite = snd_clamp(t.bite + moved * patch->motion_bite, 0.0f, 1.0f);
    return t;
}

static float snd_voice_wave(const snd_part_t *p, snd_voice_t *v, uint32_t n)
{
    uint32_t was = v->wobble;
    v->wobble += snd_step(p->patch.speed * (1.0f / SND_RATE)) * n;
    float ramp = (float)(int32_t)(was ^ 0x80000000u) * (1.0f / 2147483648.0f), x;
    switch (p->patch.wave) {
    case SND_WAVE_DOWN: x = -ramp; break;
    case SND_WAVE_UP: x = ramp; break;
    case SND_WAVE_SQUARE: x = ramp < 0.0f ? 1.0f : -1.0f; break;
    case SND_WAVE_RANDOM: if (v->wobble < was || v->chance == 0.0f) v->chance = snd_noise(&v->seed); x = v->chance; break;
    default: return v->moved = (float)snd_sine_of(was) * (1.0f / 32767.0f);
    }
    return v->moved += 0.006f * (float)n * (x - v->moved);
}

static inline float snd_fan(float voices, uint32_t o) { return snd_clamp(voices - (float)o, 0.0f, 1.0f); }

static inline float snd_common(float voices)
{
    static const float share[SND_OSCILLATORS + 1] = {1.0f, 0.62f, 0.5f, 0.44f, 0.4f, 0.37f, 0.35f, 0.35f};
    uint32_t whole = (uint32_t)voices;
    return snd_mix(share[whole - 1u], share[whole], voices - (float)whole);
}

static float snd_voice_roams(const snd_patch_t *patch, snd_voice_t *v, uint32_t n)
{
    v->roam += patch->wander_speed * (1.0f / SND_RATE) * (float)n;
    if (v->roam >= 1.0f) {
        v->roam = 0.0f;
        v->roam_was = v->roam_goal;
        v->roam_goal = snd_noise(&v->roam_seed);
    }
    float x = v->roam;
    return v->roam_was + (v->roam_goal - v->roam_was) * x * x * (3.0f - 2.0f * x);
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
            for (uint32_t second = 0; second < 2; second++, phase += w->offset, step += w->bend, gain = pulse)
                if (!(second ? pulse < -1e-4f : saw > 1e-4f && !synced)) continue;
                else if (w->fine) snd_saw_fine(&k, n, phase, step, gain, gain * sign);
                else snd_saw(&k, n, phase, step, gain, gain * sign);
        }
        for (uint32_t s = 0; s < sides; s++) snd_stack_heard(&k, s, s ? side : mid, n);
    } else {
        SND_EACH(i, n, ) mid[i] = 0.0f;
        if (sides > 1u) SND_EACH(i, n, ) side[i] = 0.0f;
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

#define SND_LADDER_UNIT 0.42190046f

static inline float snd_sat_low(float x) { return x - x * x * x; }

static inline float snd_sat_in(float x)
{
    x = snd_clamp(x, -1.875f * SND_LADDER_UNIT, 1.875f * SND_LADDER_UNIT);
    float z = x * x;
    return x - x * z * (1.0653350f - z * 0.5107221f);
}

static inline __attribute__((always_inline)) float snd_ladder_steps(snd_voice_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up, float band, int banded)
{
    enum { POLE, LAG, INPUT, LOOP, SPAN = 8 };
    const float bias = 0.0457764f * SND_LADDER_UNIT, bias_out = 0.0457582f * SND_LADDER_UNIT;
    float now[4] = {v->pole, v->lag_pole, v->input, v->loop}, share = 0.5f * (float)SPAN / (float)n, y4 = 0.0f, v1 = 0.0f, v2 = 0.0f, v3 = 0.0f, v4 = 0.0f, v5 = 0.0f;
    float s0 = v->stage[0] + bias_out, s1 = v->stage[1] + bias_out, s2 = v->stage[2] + bias_out, s3 = v->stage[3] + bias_out, lag = v->lag + bias_out;
    float up[4];
    amp *= 1.0f / SND_LADDER_UNIT;
    amp_up *= 1.0f / SND_LADDER_UNIT;
    for (uint32_t c = 0; c < 4; c++) {
        up[c] = (goal[c] - now[c]) * share;
        now[c] += up[c];
        up[c] += up[c];
    }
    SND_PARTS(done, n, SPAN) {
        float a = now[POLE], b = now[LAG], gain = now[INPUT] * SND_LADDER_UNIT, loop = now[LOOP], a2 = a * a, twice = b + b;
        float back = loop * b * (1.0f - a), kept = loop * (1.0f - b), still = bias + bias_out * (kept + loop * b * (1.0f - a2 * a2));
        SND_TWO
        for (uint32_t i = 0; i < SPAN; i++) {
            float x = in[i] * gain - back * (s3 + a * (s2 + a * (s1 + a * s0))) - kept * lag + still;
            v1 = a * (snd_sat_in(x) - s0);
            float y1 = v1 + s0;
            s0 = y1 + v1;
            v2 = a * (snd_sat_low(y1) - s1);
            float y2 = v2 + s1;
            s1 = y2 + v2;
            v3 = a * (snd_sat_low(y2) - s2);
            float y3 = v3 + s2;
            s2 = y3 + v3;
            v4 = a * (snd_sat_low(y3) - s3);
            y4 = v4 + s3;
            s3 = y4 + v4;
            v5 = twice * (y4 - lag);
            lag += v5;
            amp += amp_up;
            if (banded) y4 = (y4 - bias_out + band * (3.0f * (y2 - y3 - y3 + y4) - y4 + bias_out)) * amp;
            else y4 = (y4 - bias_out) * amp;
            to[i] += y4;
        }
        in += SPAN;
        to += SPAN;
        for (uint32_t c = 0; c < 4; c++) now[c] += up[c];
    }
    v->stage[0] = snd_quiet(s0 - bias_out);
    v->stage[1] = snd_quiet(s1 - bias_out);
    v->stage[2] = snd_quiet(s2 - bias_out);
    v->stage[3] = snd_quiet(s3 - bias_out);
    v->lag = snd_quiet(lag - bias_out);
    v->moving[0] = v1;
    v->moving[1] = v2;
    v->moving[2] = v3;
    v->moving[3] = v4;
    v->moving[4] = 0.5f * v5;
    v->pole = goal[POLE];
    v->lag_pole = goal[LAG];
    v->input = goal[INPUT];
    v->loop = goal[LOOP];
    return y4;
}

static float snd_ladder_band(snd_voice_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up, float band) { return snd_ladder_steps(v, in, to, n, goal, amp, amp_up, band, 1); }
static float snd_ladder(snd_voice_t *v, const float *in, float *to, uint32_t n, const float *goal, float amp, float amp_up) { return snd_ladder_steps(v, in, to, n, goal, amp, amp_up, 0.0f, 0); }

typedef struct { float jump[2][SND_BLOCK + 4]; uint32_t sided; } snd_desk_t;

static void snd_resonant(float pushed, float r, float *loop, float *push, float *trim)
{
    float x = r < 0.9f ? r * (1.0f / 0.9f) : 1.0f, turns = 2.86f * x * (1.6f - 0.6f * x) + (r > 0.9f ? (r - 0.9f) * 6.0f : 0.0f);
    *loop = turns;
    *push = 0.25f * pushed * (1.0f + 0.55f * turns);
    *trim = 4.0f / (pushed * (1.0f + 0.18f * turns));
}

static __attribute__((noinline)) void snd_voice_speaks(const snd_part_t *p, snd_voice_t *v, float *mid, float *side, float wave, int fresh, uint32_t n)
{
    const snd_patch_t *patch = &p->patch;
    const float damp = 0.12f;
    v->said *= p->rate[SND_RATE_MOUTH];
    float turned = snd_clamp(1.0f - v->said + wave * patch->motion_mouth, 0.0f, 1.0f), dry = 1.0f - patch->vowel;
    if (fresh) for (uint32_t m = 0; m < 2; m++) v->mouth[m][0] = v->mouth[m][1] = 0.0f;
    if (fresh || p->turned || snd_abs(turned - v->turned) > 0.002f) {
        v->turned = turned;
        for (uint32_t m = 0; m < 2; m++) {
            float g = snd_tan(snd_clamp(snd_note_turns(snd_clamp(snd_mix(patch->mouth[m], patch->mouth_to[m], turned), 20.0f, 132.0f)) * (p->halved ? 2.0f : 1.0f), 0.0f, 0.45f)), all = 1.0f / (1.0f + g * (g + damp));
            v->lips[m][0] = g * damp * all;
            v->lips[m][1] = 2.0f * (1.0f - g * g) * all;
            v->lips[m][2] = (g * damp - 1.0f - g * g) * all;
        }
    }
    float first[SND_BLOCK], wet = patch->vowel * 4.0f;
    for (uint32_t m = 0; m < 2; m++) {
        float in = v->lips[m][0], near = v->lips[m][1], far = v->lips[m][2], s0 = v->mouth[m][0], s1 = v->mouth[m][1];
        if (!m) {
            SND_EACH(i, n, SND_TWO) {
                float into = in * mid[i], y = into + s0;
                s0 = s1 + near * y;
                s1 = far * y - into;
                first[i] = y;
            }
        } else {
            SND_EACH(i, n, SND_TWO) {
                float x = mid[i], into = in * x, y = into + s0;
                s0 = s1 + near * y;
                s1 = far * y - into;
                mid[i] = x * dry + wet * (first[i] - y);
            }
        }
        v->mouth[m][0] = snd_quiet(s0);
        v->mouth[m][1] = snd_quiet(s1);
    }
    if (p->stacked > 1u) SND_EACH(i, n, ) side[i] *= dry;
}

static void snd_voice_rests(const snd_part_t *p, snd_voice_t *v, snd_desk_t *k, float *mid, float *side, uint32_t n)
{
    if (snd_abs(v->rest[0]) + snd_abs(v->rest[1]) <= 1e-6f) { v->rest[0] = v->rest[1] = 0.0f; return; }
    float rest = v->rest[0], rest_side = v->rest[1], fade = p->halved ? 0.956484f : 0.978f;
    k->sided = 1;
    SND_EACH(i, n, ) {
        rest *= fade;
        rest_side *= fade;
        mid[i] += rest;
        side[i] += rest_side;
    }
    v->rest[0] = rest;
    v->rest[1] = rest_side;
}

static void snd_voice_block(const snd_part_t *p, snd_voice_t *v, snd_desk_t *k, const snd_tone_t *tone, float *mid, float *side, uint32_t frames, uint32_t n)
{
    const float pace = p->halved ? 2.0f : 1.0f;
    const snd_patch_t *patch = &p->patch;
    const float *heard = p->heard;
    const float *rate = p->rate;
    float mix[SND_BLOCK], sides[SND_BLOCK];
    float loud_was = v->loud_heard, over = 1.0f / (float)n;
    v->loud = snd_contour(v->loud, &v->part_of_loud, v->gate, rate[SND_RATE_ATTACK], rate[SND_RATE_DECAY], patch->sustain, rate[SND_RATE_RELEASE]);
    v->open = snd_contour(v->open, &v->part_of_open, v->gate, rate[SND_RATE_OPEN], rate[SND_RATE_CLOSE], patch->open_sustain, rate[SND_RATE_CLOSE]);
    float depth = snd_clamp(heard[SND_MOTION] + heard[SND_WHEEL], 0.0f, 1.0f);
    if (patch->grow > 0.0f) {
        v->held_for += (float)frames * (1.0f / SND_RATE);
        depth *= snd_clamp(v->held_for / patch->grow, 0.0f, 1.0f);
    }
    float wave = snd_voice_wave(p, v, frames) * depth, roams = patch->wander > 0.0f ? 0.5f * patch->wander * (snd_voice_roams(patch, v, frames) - 1.0f) : 0.0f;
    snd_tone_t own_tone;
    if (patch->motion_shape != 0.0f || patch->motion_bite != 0.0f) { own_tone = snd_tone_now(patch, heard, wave); tone = &own_tone; }
    if (patch->puff > 0.0f) { own_tone = *tone; own_tone.noise *= snd_mix(1.0f, v->open * v->open, patch->puff); tone = &own_tone; }
    float force = snd_mix(1.0f, 1.45f * v->velocity * v->velocity, patch->press);
    if (patch->bend != 0.0f) v->sunk *= rate[SND_RATE_BEND];
    if (patch->squelch != 0.0f) v->squelched *= rate[SND_RATE_SQUELCH];
    float loud = v->loud * v->own_level * (0.35f + 0.65f * v->velocity) * patch->level * p->level_heard[v->source] * p->shapes[v->shaped] * (1.0f - 0.5f * patch->motion_level * (depth - wave));
    v->loud_heard = loud;
    if (patch->glide > 0.0f && snd_sound_number(v->note)) v->note += (v->target - v->note) * (1.0f - rate[SND_RATE_GLIDE]);
    else v->note = v->target;

    int fresh = v->fresh;
    v->fresh = 0;
    float note = snd_clamp(v->note + v->drift + heard[SND_PITCH] + 2.0f * heard[SND_BEND] + wave * patch->motion_pitch + v->sunk * patch->bend * force + p->fall, 0.0f, 132.0f);
    float duty = snd_clamp(tone->duty + 0.3f * wave * patch->motion_duty, 0.04f, 0.96f), turns = snd_turns_at(note) * pace;
    snd_tone_t was = fresh ? *tone : v->tone;
    if (fresh) was.duty = duty;
    v->tone = *tone;
    v->tone.duty = duty;

    float voices = snd_clamp(heard[SND_WIDTH], 1.0f, (float)SND_OSCILLATORS), together = snd_clamp(2.0f - voices, 0.0f, 1.0f), detune = patch->detune * 0.01f * (1.0f - together) * 0.05776227f;
    static const float apart[SND_OSCILLATORS] = {-0.08f, 0.5f, -0.5f, 0.31f, -0.33f, 0.17f, -0.19f};
    uint32_t offset = (uint32_t)(duty * 4294967040.0f), offset_was = (uint32_t)(was.duty * 4294967040.0f);
    snd_pitches_t w;
    w.jump = k->jump;
    w.fine = p->halved;
    w.offset = offset_was;
    w.count = p->stacked < SND_OSCILLATORS ? p->stacked : SND_OSCILLATORS;
    w.other = patch->ratio;
    w.index = patch->sync ? 0.0f : tone->bite * snd_mix(0.4f + 0.6f * v->open, v->open, patch->strike) * force * snd_clamp(1.0f + v->own_bite + 0.03f * roams, 0.0f, 2.0f) * 5.0f;
    if (p->halved && w.index > 0.0f) {
        float room = (0.42f / turns - 1.0f) / (patch->ratio > 0.1f ? patch->ratio : 0.1f) - 1.0f;
        if (w.index > room) w.index = room > 0.0f ? room : 0.0f;
    }
    w.index_was = fresh ? w.index : v->bent;
    v->bent = w.index;
    float synced = patch->sync ? p->apart * snd_pow2(2.0f * tone->bite) - 1.0f : 0.0f;
    for (uint32_t o = 0; o < w.count && o < SND_OSCILLATORS; o++) {
        float x = apart[o] * detune, own = turns * (1.0f + x * (1.0f + 0.5f * x)), ratio = 1.0f + synced * (o & 1u ? 1.0f : together);
        if ((o & 1u) && !patch->sync) own *= p->apart;
        own = own < 0.3796f ? own : 0.3796f;
        w.phase[o] = v->phase[o];
        w.step[o] = snd_step(own);
        w.ratio[o] = ratio > 1.0f ? snd_clamp(ratio, 1.0f, 0.4f / own) : 1.0f;
        v->phase[o] += w.step[o] * n;
    }
    w.phase[w.count] = w.step[w.count] = 0;
    int32_t bend = (int32_t)(offset - offset_was) / (int32_t)n, most = (int32_t)(w.step[0] >> 2);
    for (uint32_t o = 1; o < w.count && o < SND_OSCILLATORS; o++) if ((int32_t)(w.step[o] >> 2) < most) most = (int32_t)(w.step[o] >> 2);
    if (bend > most || bend < -most) {
        bend = bend > 0 ? most : -most;
        v->tone.duty = was.duty + (float)bend * (float)(int32_t)n * (1.0f / 4294967040.0f);
    }
    w.bend = (uint32_t)bend;
    float fm = patch->sync ? 0.0f : 0.6f * (1.0f - patch->strike);
    float goal_of[3] = {tone->saw + tone->pulse, tone->pulse, tone->sine + fm * tone->bite};
    if (fresh) { for (uint32_t s = 0; s < 3; s++) v->mixed[s] = goal_of[s]; v->stack = voices; }
    const float level[3] = {v->mixed[0], v->mixed[1], v->mixed[2]}, stack_was = v->stack;
    if ((p->round + (uint32_t)(v - p->voices)) & 3u) for (uint32_t s = 0; s < 3; s++) goal_of[s] = level[s];
    else { for (uint32_t s = 0; s < 3; s++) v->mixed[s] = goal_of[s]; v->stack = voices; }
    int turning = stack_was != v->stack;
    float common = snd_common(v->stack), common_was = turning ? snd_common(stack_was) : common, own_share[SND_OSCILLATORS], fan[SND_OSCILLATORS], fan_was[SND_OSCILLATORS];
    int moves = turning || level[0] != goal_of[0] || level[1] != goal_of[1] || level[2] != goal_of[2];
    const float *even = p->share;
    if (moves || v->stack != p->stack) {
        for (uint32_t o = 0; o < SND_OSCILLATORS; o++) { fan[o] = snd_fan(v->stack, o); fan_was[o] = snd_fan(stack_was, o); own_share[o] = common * fan[o]; }
        even = own_share;
    }
    if (!moves) {
        snd_gains_t steady = {level[0], level[1], level[2], even};
        snd_voice_waves(&w, &steady, mix, sides, n);
    } else {
        float share[SND_OSCILLATORS], next[2][SND_BLOCK];
        for (uint32_t o = 0; o < SND_OSCILLATORS; o++) share[o] = common_was * fan_was[o];
        snd_gains_t from = {level[0], level[1], level[2], share}, to = {goal_of[0], goal_of[1], goal_of[2], own_share};
        snd_voice_waves(&w, &from, mix, sides, n);
        snd_voice_waves(&w, &to, next[0], next[1], n);
        for (uint32_t s = 0; s < (w.count > 1u ? 2u : 1u); s++) {
            float *out = s ? sides : mix, x = 0.0f;
            const float *in = next[s];
            SND_EACH(i, n, SND_TWO) { out[i] += (in[i] - out[i]) * x; x += over; }
        }
    }
    if (was.noise > 1e-4f || tone->noise > 1e-4f) {
        float unit = (p->halved ? 0.70710678f : 1.0f) * (1.0f / 2147483648.0f), gain = was.noise * unit, climb = (tone->noise - was.noise) * over * unit;
        uint32_t seed = v->seed, times = p->halved ? 389569705u : 1664525u, plus = p->halved ? 1196435762u : 1013904223u;
        SND_EACH(i, n, SND_FOUR) {
            seed = seed * times + plus;
            mix[i] += gain * (float)(int32_t)seed;
            gain += climb;
        }
        v->seed = seed;
    }
    if (patch->vowel > 0.0f) snd_voice_speaks(p, v, mix, sides, wave, fresh, n);

    float filter = heard[SND_FILTER] < 0.0f ? -heard[SND_FILTER] : 0.0f;
    float at = patch->cutoff + tone->open + (v->note + heard[SND_PITCH] - 48.0f) * patch->track;
    at = snd_mix(at, SND_FILTER_FLOOR[patch->kind], filter);
    at += v->open * (heard[SND_ENVELOPE] * (1.0f - 0.7f * filter)) * snd_mix(0.6f + 0.4f * v->velocity, 1.2f * v->velocity, patch->press) + wave * patch->motion_open + v->own_open + roams;
    at = snd_clamp(p->halved ? at + 12.0f : at, 16.0f, 134.0f);
    uint32_t semitone = (uint32_t)at;
    const float *near = snd_pole[semitone - SND_POLE_FIRST];
    float part = at - (float)semitone, pole = near[0] + (near[2] - near[0]) * part, lag_pole = near[1] + (near[3] - near[1]) * part;
    float loop = p->loop, push = p->push, trim = p->trim;
    if (patch->squelch != 0.0f) snd_resonant(patch->push, snd_clamp(heard[SND_RESONANCE] + patch->squelch * v->squelched * force, 0.0f, 1.0f), &loop, &push, &trim);
    push *= v->hot;
    float p2 = pole * pole, solved = 1.0f / (1.0f + loop * lag_pole * p2 * p2);
    float goal[4] = {pole, lag_pole, solved * push, loop * solved};
    float pan_goal = wave * patch->motion_pan * 0.9f, wide_goal = snd_clamp(patch->spread * 0.7f * (1.0f + wave * patch->motion_width), 0.0f, 1.2f);
    if (p->turned && !fresh) {
        float further = p->halved ? -1.0f : 0.5f;
        for (uint32_t i = 0; i < 4; i++) v->stage[i] += further * v->moving[i];
        v->lag += further * v->moving[4];
    }
    if (fresh || p->turned) { v->pole = goal[0]; v->lag_pole = goal[1]; v->input = goal[2]; v->loop = goal[3]; }
    if (fresh) { v->trim = trim; v->pan = pan_goal; v->wide = wide_goal; }

    float amp = loud_was * v->trim, wide = v->wide * loud_was, wide_up = (wide_goal * loud - wide) * over, pan = v->pan, half = 0.5f * (v->pole + pole);
    int panned = pan != 0.0f || pan_goal != 0.0f;
    float own[SND_BLOCK], *to = panned ? own : mid;
    if (panned) SND_EACH(i, n, ) own[i] = 0.0f;
    float last = patch->band > 0.0f ? snd_ladder_band(v, mix, to, n, goal, amp, (loud * trim - amp) * over, patch->band) : snd_ladder(v, mix, to, n, goal, amp, (loud * trim - amp) * over), last_side = 0.0f;
    v->trim = trim;
    v->pan = pan_goal;
    v->wide = wide_goal;
    uint32_t sub_step = snd_step(turns * (patch->sub_down ? 0.5f : 1.0f));
    if (was.sub > 1e-4f || tone->sub > 1e-4f) {
        float gain = was.sub * loud_was, climb = (tone->sub * loud - gain) * over, deep = 0.0f;
        snd_spin_t s = snd_spin(v->sub, sub_step, 1.0f);
        SND_EACH(i, n, SND_FOUR) {
            gain += climb;
            deep = s.now * gain;
            to[i] += deep;
            s.move -= s.turn * s.now;
            s.now += s.move;
        }
        last += deep;
    }
    v->sub += sub_step * n;
    if ((w.count > 1u && (wide > 0.0f || wide_up > 0.0f)) || snd_abs(v->side[0]) + snd_abs(v->side[1]) > 1e-6f) {
        float m0 = v->side[0], m1 = v->side[1];
        if (w.count < 2u) SND_EACH(i, n, ) sides[i] = 0.0f;
        k->sided = 1;
        SND_EACH(i, n, SND_FOUR) {
            wide += wide_up;
            m0 += half * (sides[i] - m0);
            m1 += half * (m0 - m1);
            last_side = m1 * wide;
            side[i] += last_side;
        }
        v->side[0] = snd_quiet(m0);
        v->side[1] = snd_quiet(m1);
    }
    if (panned) {
        float up = (pan_goal - pan) * over;
        k->sided = 1;
        SND_EACH(i, n, ) {
            pan += up;
            mid[i] += own[i];
            side[i] += own[i] * pan;
        }
        last_side += last * pan;
    }
    v->last[0] = last;
    v->last[1] = last_side;
    snd_voice_rests(p, v, k, mid, side, n);
}

static void snd_part_rates(snd_part_t *p, uint32_t n)
{
    const snd_patch_t *patch = &p->patch;
    float length = p->heard[SND_LENGTH];
    float key[SND_RATES] = {patch->attack, patch->decay * length, patch->release * length, patch->open_attack, patch->open_decay * length, 2.0f * patch->glide, patch->bend_time, patch->squelch_time, patch->mouth_time, p->heard[SND_INTERVAL]};
    for (uint32_t i = 0; i < SND_RATES; i++) {
        if (p->paced == n && p->key[i] == key[i]) continue;
        p->key[i] = key[i];
        if (i == SND_RATE_INTERVAL) p->apart = snd_pow2(key[i] * (1.0f / 12.0f));
        else if (i == SND_RATE_ATTACK || i == SND_RATE_OPEN) p->rate[i] = 1.0f - snd_pow2(-2.321928f / SND_RATE * (float)n / (key[i] < 0.0005f ? 0.0005f : key[i]));
        else p->rate[i] = snd_fall(key[i], n);
    }
    p->paced = n;
    snd_resonant(patch->push, p->heard[SND_RESONANCE], &p->loop, &p->push, &p->trim);
}

static const float SND_DARK_BELOW[SND_KINDS] = {112.0f, 112.0f, 115.0f, 111.0f};

static const float SND_FOLDS_ABOVE = 75.0f, SND_FOLDS_BY = 0.7f, SND_SIDES_BELOW = 0.05f;

static inline __attribute__((always_inline)) float snd_part_excess(const snd_part_t *p, const snd_tone_t *tone)
{
    const snd_patch_t *patch = &p->patch;
    const float *heard = p->heard;
    float limit = (patch->full > 0.0f ? patch->full : SND_DARK_BELOW[patch->kind]) + (p->halved || p->anew ? 3.0f : 0.0f) - 10.0f * snd_clamp(heard[SND_RESONANCE] + (patch->squelch > 0.0f ? 1.45f * patch->squelch : 0.0f), 0.0f, 1.0f), depth = snd_clamp(heard[SND_MOTION] + heard[SND_WHEEL], 0.0f, 1.0f);
    float filter = heard[SND_FILTER] < 0.0f ? -heard[SND_FILTER] : 0.0f, contour = heard[SND_ENVELOPE] * (1.0f - 0.7f * filter);
    float bite = snd_clamp(tone->bite + depth * patch->motion_bite, 0.0f, 1.0f) * (1.0f + 0.45f * patch->press), moves = heard[SND_PITCH] + 2.0f * snd_abs(heard[SND_BEND]) + depth * patch->motion_pitch;
    float above = heard[SND_INTERVAL] > 0.0f ? heard[SND_INTERVAL] : 0.0f, sides = patch->sync ? 0.0f : patch->ratio * (1.0f + 5.0f * bite) * (bite > 1e-4f ? 1.0f : 0.0f);
    float base = patch->cutoff + tone->open + snd_abs(patch->motion_open) * depth + (patch->motion_shape != 0.0f ? 18.0f * depth : 0.0f);
    float excess = -100.0f;
    if (contour < 0.0f) contour = 0.0f;
    if (patch->sync) above += 24.0f * bite;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) {
        const snd_voice_t *v = &p->voices[i];
        if (!snd_voice_sounds(v) || v->old != p->old) continue;
        float note = (v->note > v->target ? v->note : v->target) + (patch->bend > 0.0f ? 1.45f * patch->bend * v->sunk : 0.0f), open = v->part_of_open == 1u ? v->open + (1.25f - v->open) * p->rate[SND_RATE_OPEN] : v->open;
        float at = snd_mix(base + (note + heard[SND_PITCH] - 48.0f) * patch->track, SND_FILTER_FLOOR[patch->kind], filter) + (open < 1.0f ? open : 1.0f) * contour * snd_mix(0.6f + 0.4f * v->velocity, 1.2f * v->velocity, patch->press);
        const snd_dials_t *own = snd_voice_own(p, v);
        if (own) at += 48.0f * own->of[SND_OWN_FILTER] + 12.0f * own->of[SND_OWN_DRIVE];
        float highest = note + moves + above;
        float over = at - limit + (highest > SND_FOLDS_ABOVE ? SND_FOLDS_BY * (highest - SND_FOLDS_ABOVE) : 0.0f);
        if (!(over <= excess)) excess = over;
        if (highest - 90.0f > excess) excess = highest - 90.0f;
        if (sides > 0.0f) {
            float wide = snd_turns_at(snd_clamp(highest, 0.0f, 132.0f)) * (1.0f + sides) - SND_SIDES_BELOW * (p->halved || p->anew ? 1.4f : 1.0f);
            if (wide > 0.0f && excess < 100.0f * wide) excess = 100.0f * wide;
        }
    }
    return excess;
}

static void snd_part_raise(float *was, const float *low, float *to)
{
    float x[SND_LATE + SND_BLOCK / 2];
    for (uint32_t i = 0; i < SND_LATE; i++) x[i] = was[i];
    SND_FOUR
    for (uint32_t i = 0; i < SND_BLOCK / 2; i++) x[SND_LATE + i] = low[i];
    SND_TWO
    for (uint32_t i = 0; i < SND_BLOCK / 2; i++) {
        const float *a = &x[i];
        to[2u * i] = 0.80447664f * (a[3] + a[4]) + -0.39900936f * (a[2] + a[5]) + 0.13029315f * (a[1] + a[6]) + -0.035760428f * (a[0] + a[7]);
        to[2u * i + 1u] = 1.4699736f * a[4] - 0.23498681f * (a[3] + a[5]);
    }
    for (uint32_t i = 0; i < SND_LATE; i++) was[i] = x[SND_BLOCK / 2 + i];
}

static void snd_part_late(float *was, float *low_was, const float *in, float *to, uint32_t n)
{
    float x[SND_LATE];
    for (uint32_t i = 0; i < SND_LATE; i++) {
        x[i] = was[i];
        was[i] = i + n < SND_LATE ? was[i + n] : in[i + n - SND_LATE];
    }
    uint32_t first = n < SND_LATE ? n : SND_LATE;
    for (uint32_t i = 0; i < first; i++) to[i] = x[i];
    SND_FOUR
    for (uint32_t i = first; i < n; i++) to[i] = in[i - SND_LATE];
    if (n == SND_BLOCK) for (uint32_t i = 0; i < SND_LATE; i++) low_was[i] = in[SND_BLOCK - 14u + 2u * i];
}

static void snd_part_fill(float *full, const float *low)
{
    full[0] = 0.0625f * (9.0f * (low[3] + low[4]) - low[2] - low[5]);
    full[1] = low[4];
    full[2] = 0.0625f * (9.0f * (low[4] + low[5]) - low[3] - low[6]);
    full[3] = low[5];
    full[4] = 0.125f * (6.0f * low[5] + 3.0f * low[6] - low[4]);
    full[5] = low[6];
    full[6] = 0.125f * (15.0f * low[6] - 10.0f * low[5] + 3.0f * low[4]);
}

static void snd_part_level_out(snd_part_t *p, uint32_t side, float *io, uint32_t n)
{
    float was = p->before[side], kept = p->block_dc[side], keep = p->halved ? 0.99700225f : 0.9985f;
    SND_EACH(i, n, SND_FOUR) {
        float x = io[i];
        kept = x - was + keep * kept;
        was = x;
        io[i] = kept;
    }
    p->before[side] = snd_quiet(was);
    p->block_dc[side] = snd_quiet(kept);
}

static inline __attribute__((always_inline)) void snd_part_shares(snd_part_t *p)
{
    float voices = snd_clamp(p->heard[SND_WIDTH], 1.0f, (float)SND_OSCILLATORS);
    if (voices == p->stack && p->share[0] != 0.0f && snd_sound_number(p->share[0])) return;
    float common = snd_common(voices);
    for (uint32_t o = 0; o < SND_OSCILLATORS; o++) p->share[o] = common * snd_fan(voices, o);
    p->stack = voices;
}

static __attribute__((noinline)) snd_part_t *snd_part_past(snd_part_t *p, uint32_t n)
{
    uint32_t rings = 0;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) rings |= p->voices[i].old && p->voices[i].part_of_loud;
    if (!rings) return 0;
    snd_part_t *q = p->past;
    static const uint8_t moves_on[] = {SND_PITCH, SND_BEND, SND_WHEEL, SND_FILTER, SND_SHAPE, SND_LENGTH};
    for (uint32_t c = 0; c < sizeof moves_on; c++) q->heard[moves_on[c]] = p->heard[moves_on[c]];
    for (uint32_t s = 0; s < SND_SOURCES; s++) q->level_heard[s] = p->level_heard[s];
    q->fall = p->fall;
    q->halved = p->halved;
    snd_part_rates(q, n);
    snd_part_shares(q);
    q->now = snd_tone_now(&q->patch, q->heard, 0.0f);
    return q;
}

static inline int snd_part_turns(const snd_part_t *p) { return (p->heard[SND_WIDTH] != p->target[SND_WIDTH] && !(p->slim && p->heard[SND_WIDTH] == SND_SLIM)) || p->heard[SND_SHAPE] != p->target[SND_SHAPE]; }

static int snd_part_struck(const snd_part_t *p)
{
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) if (p->voices[i].part_of_loud && (p->voices[i].fresh || p->voices[i].part_of_open == 1u)) return 1;
    return 0;
}

static int snd_part_holds(const snd_part_t *p)
{
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) if (p->voices[i].part_of_loud && !p->voices[i].fresh && p->voices[i].loud > 0.02f) return 1;
    return 0;
}

static __attribute__((noinline)) int snd_past_dark(const snd_part_t *past) { return snd_part_excess(past, &past->now) <= 0.0f; }

static void snd_part_sends(snd_part_t *p)
{
    float all = 0.0f, sent[2] = {0.0f, 0.0f};
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) {
        const snd_voice_t *v = &p->voices[i];
        const snd_dials_t *own = snd_voice_own(p, v);
        float loud = v->part_of_loud ? snd_abs(v->loud_heard) + 1e-6f : 0.0f;
        all += loud;
        if (own) { sent[0] += loud * own->of[SND_OWN_REVERB]; sent[1] += loud * own->of[SND_OWN_DELAY]; }
    }
    if (all > 0.0f) { float over = 1.0f / all; p->sent[0] = sent[0] * over; p->sent[1] = sent[1] * over; }
}

static __attribute__((noinline)) void snd_part_begins_anew(snd_part_t *p)
{
    uint32_t young = 0;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) young |= p->voices[i].part_of_loud && !p->voices[i].old && !p->voices[i].fresh;
    if (young) return;
    static const uint8_t OF_THE_SOUND[] = {SND_RESONANCE, SND_WIDTH, SND_MOTION, SND_ENVELOPE, SND_BITE, SND_SUB_NOISE, SND_INTERVAL};
    for (uint32_t c = 0; c < sizeof OF_THE_SOUND; c++) p->heard[OF_THE_SOUND[c]] = p->target[OF_THE_SOUND[c]];
}

static uint32_t snd_part_open(snd_part_t *p, uint32_t n)
{
    if (p->own) snd_part_sends(p);
    else p->sent[0] = p->sent[1] = 0.0f;
    float share = 0.0045f * (float)n;
    if (p->anew) snd_part_begins_anew(p);
    float width = p->target[SND_WIDTH];
    if (p->slim && width > SND_SLIM) p->target[SND_WIDTH] = SND_SLIM;
    for (uint32_t c = 0; c < SND_CONTROLS; c++) if (p->heard[c] != p->target[c]) p->heard[c] = snd_near(p->heard[c], p->target[c], share);
    p->target[SND_WIDTH] = width;
    for (uint32_t s = 0; s < SND_SOURCES; s++) p->level_heard[s] = snd_near(p->level_heard[s], p->level[s], share);
    uint32_t sounding = 0;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) if (snd_voice_sounds(&p->voices[i])) sounding++;
    if (!sounding && n == SND_BLOCK && p->before[0] == 0.0f && p->block_dc[0] == 0.0f && p->before[1] == 0.0f && p->block_dc[1] == 0.0f) {
        p->turned = 0;
        return 0;
    }
    snd_part_t *past = snd_part_past(p, n);
    snd_tone_t tone = snd_tone_now(&p->patch, p->heard, 0.0f);
    float voices = snd_clamp(p->heard[SND_WIDTH], 1.0f, (float)SND_OSCILLATORS), most = voices;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) if (snd_voice_sounds(&p->voices[i]) && !p->voices[i].fresh && p->voices[i].stack > most) most = p->voices[i].stack;
    if (past && past->heard[SND_WIDTH] > most) most = past->heard[SND_WIDTH];
    p->round++;
    p->stacked = (uint8_t)(snd_clamp(most, 1.0f, (float)SND_OSCILLATORS) + 0.999f);
    snd_part_rates(p, n);
    snd_part_shares(p);
    if (p->anew || p->turned || sounding != p->sounded || !(p->round & 3u) || snd_abs(p->excess) < 4.0f || snd_part_struck(p)) p->excess = snd_part_excess(p, &tone);
    p->sounded = (uint8_t)sounding;
    float excess = p->excess;
    if (p->crowded != p->low && !snd_part_holds(p)) p->low = p->crowded;
    if (p->bright || excess > (p->halved ? SND_BRIGHTEST + 3.0f : SND_BRIGHTEST)) p->low = 0;
    uint8_t halved = n == SND_BLOCK && (p->halved || p->whole) && (p->low || p->forced || (!p->bright && excess <= 0.0f && (!past || snd_past_dark(past))));
    p->anew = 0;
    p->turned = halved != p->halved;
    p->halved = halved;
    p->whole = n == SND_BLOCK;
    uint32_t steps = halved ? n / 2u : n;
    p->now = tone;
    if (past) {
        past->turned = p->turned;
        past->halved = p->halved;
        past->stacked = p->stacked;
        past->round = p->round;
    }
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) {
        snd_voice_t *v = &p->voices[i];
        if (!snd_voice_sounds(v) || (snd_voice_of(p, v)->now.noise <= 1e-4f && (v->fresh || v->tone.noise <= 1e-4f))) continue;
        v->seed = p->seed;
        p->seed = snd_noise_after(p->seed, n);
    }
    return steps;
}

static __attribute__((noinline)) void snd_part_plays(snd_part_t *p, uint32_t i, snd_desk_t *k, float *mid, float *side, uint32_t n, uint32_t steps)
{
    snd_voice_t *v = &p->voices[i];
    if (!snd_voice_sounds(v)) return;
    if (v->wait) {
        v->wait--;
        snd_voice_rests(p, v, k, mid, side, steps);
    } else snd_voice_block(p, v, k, &p->now, mid, side, n, steps);
}

static float snd_own_longer(const snd_part_t *p, float level, uint32_t stage, int gate, float sustain, uint32_t decay, uint32_t release, float longer, uint32_t n)
{
    if (!stage || (gate && stage == 1u)) return level;
    uint32_t which = gate ? decay : release;
    float floor = gate ? sustain : 0.0f;
    return floor + (level - floor) * snd_fall(p->key[which] * longer, n) / (p->rate[which] + 1e-9f);
}

static __attribute__((noinline)) void snd_part_plays_own(snd_part_t *p, const snd_dials_t *own, uint32_t i, snd_desk_t *k, float *mid, float *side, uint32_t n, uint32_t steps)
{
    snd_voice_t *v = &p->voices[i];
    float drive = own->of[SND_OWN_DRIVE], open = v->own_open, level = v->own_level;
    v->own_open += 48.0f * own->of[SND_OWN_FILTER] + 12.0f * drive;
    v->own_level *= 1.0f / (1.0f + 2.2f * drive);
    v->hot = 1.0f + 7.0f * drive;
    if (own->of[SND_OWN_DECAY] != 0.0f && !v->wait) {
        float longer = snd_pow2(3.0f * own->of[SND_OWN_DECAY]);
        v->loud = snd_own_longer(p, v->loud, v->part_of_loud, v->gate, p->patch.sustain, SND_RATE_DECAY, SND_RATE_RELEASE, longer, n);
        v->open = snd_own_longer(p, v->open, v->part_of_open, v->gate, p->patch.open_sustain, SND_RATE_CLOSE, SND_RATE_CLOSE, longer, n);
    }
    snd_part_plays(p, i, k, mid, side, n, steps);
    v->own_open = open;
    v->own_level = level;
    v->hot = 1.0f;
}

static void snd_part_voice(snd_part_t *p, uint32_t i, snd_desk_t *k, float *mid, float *side, uint32_t n, uint32_t steps)
{
    const snd_dials_t *own = snd_voice_own(p, &p->voices[i]);
    if (p->voices[i].old) p = p->past;
    if (own && (own->of[SND_OWN_FILTER] != 0.0f || own->of[SND_OWN_DECAY] != 0.0f || own->of[SND_OWN_DRIVE] != 0.0f)) snd_part_plays_own(p, own, i, k, mid, side, n, steps);
    else snd_part_plays(p, i, k, mid, side, n, steps);
}

static void snd_part_soils(snd_part_t *p, float *x, uint32_t steps)
{
    float dirt = p->patch.dirt, hot = 1.0f + 7.0f * dirt * dirt, lean = 0.4f * dirt, size = p->patch.level > 0.01f ? p->patch.level : 0.01f, into = hot / size, wet = snd_clamp(6.0f * dirt, 0.0f, 1.0f);
    float still = snd_sat(lean), out = size / (snd_sat(hot + lean) - still), centre = p->soiled, slow = 0.004f * (float)(SND_BLOCK / steps);
    SND_EACH(i, steps, ) {
        float y = (snd_sat(x[i] * into + lean) - still) * out;
        centre += slow * (y - centre);
        x[i] += (y - centre - x[i]) * wet;
    }
    p->soiled = snd_quiet(centre);
}

static int snd_part_close(snd_part_t *p, float *left, float *right, float *side, uint32_t sided, uint32_t steps)
{
    snd_part_level_out(p, 0, left, steps);
    if (p->patch.dirt > 0.0f) snd_part_soils(p, left, steps);
    else p->soiled = 0.0f;
    if (!sided && p->before[1] == 0.0f && p->block_dc[1] == 0.0f) return 0;
    snd_part_level_out(p, 1, side, steps);
    SND_EACH(i, steps, SND_FOUR) {
        float x = left[i], y = side[i];
        left[i] = x + y;
        right[i] = x - y;
    }
    return 1;
}

static int snd_part_steps(snd_part_t *p, snd_desk_t *k, float *left, float *right, uint32_t n)
{
    float side[SND_BLOCK];
    uint32_t steps = snd_part_open(p, n);
    uint32_t cleared = steps ? steps : n;
    SND_EACH(i, cleared, SND_FOUR) left[i] = side[i] = 0.0f;
    if (!steps) return 0;
    k->sided = 0;
    for (uint32_t i = 0; i < p->count && i < SND_VOICES; i++) snd_part_voice(p, i, k, left, side, n, steps);
    return snd_part_close(p, left, right, side, k->sided, steps);
}

static int snd_part_block(snd_part_t *p, float *left, float *right, uint32_t n)
{
    if (n != SND_BLOCK && n != SND_BLOCK / 2) return 0;
    float own[2][SND_BLOCK];
    snd_desk_t desk = {.sided = 0};
    int wide = snd_part_steps(p, &desk, own[0], own[1], n);
    for (uint32_t s = 0; s < 2; s++) {
        const float *from = own[wide ? s : 0u];
        float *to = s ? right : left;
        if (p->turned && !p->halved) snd_part_fill(p->full_was[s], p->low_was[s]);
        if (p->halved) snd_part_raise(p->low_was[s], from, to);
        else snd_part_late(p->full_was[s], p->low_was[s], from, to, n);
    }
    return 1;
}
