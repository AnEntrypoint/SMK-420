/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower
 * The ladder is modelled on FMini-1's, by Guilherme Ruppert, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#pragma once
#include "fast.h"

enum { SND_OSCILLATORS = 7, SND_KEYS = 12 };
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

typedef struct { float sine, saw, pulse, duty, sub, noise, bite, open; } snd_tone_t;

typedef struct {
    snd_tone_t tone;
    float cutoff, resonance, contour, track;
    float attack, decay, sustain, release;
    float open_attack, open_decay, open_sustain;
    float detune, interval, spread;
    float motion, speed, motion_open, motion_duty, motion_pitch;
    float motion_shape, motion_level, motion_pan, motion_bite, motion_width;
    float ratio, glide, push, level;
    uint8_t kind, width, mono, sync, restart, sub_down, wave;
} snd_patch_t;

typedef struct {
    uint32_t phase[SND_OSCILLATORS], sub, wobble, age;
    float stage[4], lag, side[2];
    float loud, open, loud_heard, note, target, velocity, drift, moved, chance, pan, wide;
    float pole, lag_pole, input, loop, trim, voices;
    snd_tone_t tone;
    float last[2], rest[2];
    uint8_t key, gate, part_of_loud, part_of_open, fresh, source;
} snd_voice_t;

typedef struct {
    snd_patch_t patch;
    snd_voice_t *voices;
    float target[SND_CONTROLS], heard[SND_CONTROLS];
    float block_dc[2], before[2];
    float level[SND_SOURCES], level_heard[SND_SOURCES], fall;
    uint32_t seed, clock;
    uint8_t count, held, keys[SND_KEYS];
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

static void snd_part_set(snd_part_t *p, uint32_t control, int32_t value)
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
    case SND_INTERVAL: p->target[control] = patch->interval = (float)(int32_t)(24.0f * both + (both < 0.0f ? -0.5f : 0.5f)); break;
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

static void snd_part_sound(snd_part_t *p, const snd_patch_t *patch)
{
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
    *p = (snd_part_t){.voices = voices, .count = (uint8_t)count, .seed = seed * 2654435761u + 1u};
    for (uint32_t i = 0; i < count; i++) voices[i] = (snd_voice_t){.age = 0};
    snd_part_sound(p, patch);
    p->target[SND_LENGTH] = 1.0f;
    for (uint32_t s = 0; s < SND_SOURCES; s++) p->level[s] = p->level_heard[s] = 1.0f;
    for (uint32_t c = 0; c < SND_CONTROLS; c++) p->heard[c] = p->target[c];
}

static int snd_voice_sounds(const snd_voice_t *v)
{
    return v->part_of_loud || snd_abs(v->rest[0]) + snd_abs(v->rest[1]) > 1e-6f;
}

static void snd_voice_on(snd_part_t *p, snd_voice_t *v, uint32_t note, uint32_t velocity)
{
    int sounded = v->part_of_loud != 0;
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
    v->key = (uint8_t)note;
    v->gate = 1;
    v->part_of_loud = v->part_of_open = 1;
    v->age = ++p->clock;
}

static void snd_part_forget(snd_part_t *p, uint32_t note)
{
    uint32_t kept = 0;
    for (uint32_t i = 0; i < p->held; i++) if (p->keys[i] != note) p->keys[kept++] = p->keys[i];
    p->held = (uint8_t)kept;
}

static void snd_part_on_from(snd_part_t *p, uint32_t note, uint32_t velocity, uint32_t source)
{
    snd_part_forget(p, note);
    if (p->held == SND_KEYS) snd_part_forget(p, p->keys[0]);
    p->keys[p->held++] = (uint8_t)note;
    snd_voice_t *best = &p->voices[0];
    if (p->patch.mono) for (uint32_t i = 1; i < p->count; i++) p->voices[i].gate = 0;
    else {
        float least = 1e9f;
        for (uint32_t i = 0; i < p->count; i++) {
            snd_voice_t *v = &p->voices[i];
            float worth = !v->part_of_loud ? -2.0f : v->key == note && v->source == source ? -3.0f
                        : v->gate ? 2.0f - (float)(p->clock - v->age) * 0.001f : v->loud;
            if (worth < least) { least = worth; best = v; }
        }
    }
    snd_voice_on(p, best, note, velocity);
    best->source = (uint8_t)source;
}

static void snd_part_on(snd_part_t *p, uint32_t note, uint32_t velocity) { snd_part_on_from(p, note, velocity, SND_LIVE); }

static void snd_part_off_from(snd_part_t *p, uint32_t note, uint32_t source)
{
    snd_part_forget(p, note);
    if (p->patch.mono && p->held) {
        snd_voice_t *v = &p->voices[0];
        v->key = p->keys[p->held - 1u];
        v->target = (float)v->key;
        if (p->patch.glide <= 0.0f) v->note = v->target;
        return;
    }
    for (uint32_t i = 0; i < p->count; i++) if ((p->voices[i].key == note && p->voices[i].source == source) || p->patch.mono) p->voices[i].gate = 0;
}

static void snd_part_off(snd_part_t *p, uint32_t note) { snd_part_off_from(p, note, SND_LIVE); }

static void snd_part_all_off(snd_part_t *p)
{
    p->held = 0;
    for (uint32_t i = 0; i < p->count; i++) p->voices[i].gate = 0;
}

static float snd_contour(float level, uint8_t *stage, int gate, float attack, float decay, float sustain, float release, uint32_t n)
{
    if (!*stage) return 0.0f;
    if (!gate) *stage = 3;
    if (*stage == 1) {
        level += (1.25f - level) * (1.0f - snd_pow2(-2.321928f / SND_RATE * (float)n / (attack < 0.0005f ? 0.0005f : attack)));
        if (level >= 1.0f) { level = 1.0f; *stage = 2; }
        return level;
    }
    float floor = *stage == 2 ? sustain : 0.0f;
    level = floor + (level - floor) * snd_fall(*stage == 2 ? decay : release, n);
    if (floor <= 0.0f && level < 2e-5f) { *stage = 0; return 0.0f; }
    return level;
}

static inline float snd_corner(uint32_t phase, uint32_t step, float over)
{
    if (phase < step) { float t = (float)phase * over; return t + t - t * t - 1.0f; }
    if (phase > 0u - step) { float t = (float)(0u - phase) * over; return t * t - t - t + 1.0f; }
    return 0.0f;
}

static void snd_saw(float *mix, uint32_t n, uint32_t phase, uint32_t step, float gain, float climb)
{
    float over = 1.0f / (float)step;
    for (uint32_t i = 0; i < n; i++, phase += step, gain += climb)
        mix[i] += gain * ((float)(int32_t)(phase ^ 0x80000000u) * (1.0f / 2147483648.0f) - snd_corner(phase, step, over));
}

static void snd_saw_synced(float *mix, uint32_t n, uint32_t phase, uint32_t step, float ratio, float gain, float climb)
{
    uint32_t ratio16 = (uint32_t)(ratio * 65536.0f), part = ratio16 & 0xFFFFu;
    float drop = part ? (float)part * (1.0f / 65536.0f) : 1.0f, whole = (float)(ratio16 >> 16), over = 1.0f / (float)step;
    float mean = part ? (whole + drop * drop) / (whole + drop) - 1.0f : 0.0f;
    uint32_t fast = snd_step((float)step * (1.0f / 4294967296.0f) * ratio);
    float fast_over = 1.0f / (float)fast;
    for (uint32_t i = 0; i < n; i++, phase += step, gain += climb) {
        uint32_t slave = (uint32_t)((uint64_t)phase * ratio16 >> 16);
        float edge = phase < step || phase > 0u - step ? drop * snd_corner(phase, step, over) : snd_corner(slave, fast, fast_over);
        mix[i] += gain * ((float)(int32_t)(slave ^ 0x80000000u) * (1.0f / 2147483648.0f) - mean - edge);
    }
}

static void snd_sines(float *mix, uint32_t n, uint32_t phase, uint32_t step, float ratio, float index, float gain, float climb)
{
    if (index < 1e-4f) {
        for (uint32_t i = 0; i < n; i++, phase += step, gain += climb) mix[i] += gain * snd_sine(phase);
        return;
    }
    uint32_t ratio8 = (uint32_t)(ratio * 256.0f);
    float turn = index * 683565275.0f;
    for (uint32_t i = 0; i < n; i++, phase += step, gain += climb) {
        float other = snd_sine((uint32_t)((uint64_t)phase * ratio8 >> 8));
        mix[i] += gain * snd_sine(phase + (uint32_t)(int32_t)(turn * other));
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

static float snd_voice_wave(snd_part_t *p, snd_voice_t *v, uint32_t n)
{
    uint32_t was = v->wobble;
    v->wobble += snd_step(p->patch.speed * (1.0f / SND_RATE)) * n;
    float ramp = (float)(int32_t)(was ^ 0x80000000u) * (1.0f / 2147483648.0f), x;
    switch (p->patch.wave) {
    case SND_WAVE_DOWN: x = -ramp; break;
    case SND_WAVE_UP: x = ramp; break;
    case SND_WAVE_SQUARE: x = ramp < 0.0f ? 1.0f : -1.0f; break;
    case SND_WAVE_RANDOM: if (v->wobble < was || v->chance == 0.0f) v->chance = snd_noise(&p->seed); x = v->chance; break;
    default: return v->moved = snd_sine(was);
    }
    return v->moved += 0.006f * (float)n * (x - v->moved);
}

static inline float snd_share(float voices, uint32_t o)
{
    static const float share[SND_OSCILLATORS + 1] = {1.0f, 0.62f, 0.5f, 0.44f, 0.4f, 0.37f, 0.35f, 0.35f};
    uint32_t whole = (uint32_t)voices;
    return snd_mix(share[whole - 1u], share[whole], voices - (float)whole) * snd_clamp(voices - (float)o, 0.0f, 1.0f);
}

static void snd_voice_block(snd_part_t *p, snd_voice_t *v, const snd_tone_t *tone, float *left, float *right, uint32_t n)
{
    const snd_patch_t *patch = &p->patch;
    const float *heard = p->heard;
    float length = heard[SND_LENGTH], mix[SND_BLOCK] = {0}, odds[SND_BLOCK] = {0}, evens[SND_BLOCK] = {0}, deep[SND_BLOCK] = {0};
    float loud_was = v->loud_heard;
    v->loud = snd_contour(v->loud, &v->part_of_loud, v->gate, patch->attack, patch->decay * length, patch->sustain, patch->release * length, n);
    v->open = snd_contour(v->open, &v->part_of_open, v->gate, patch->open_attack, patch->open_decay * length, patch->open_sustain,
                          patch->open_decay * length, n);
    float depth = snd_clamp(heard[SND_MOTION] + heard[SND_WHEEL], 0.0f, 1.0f), wave = snd_voice_wave(p, v, n) * depth;
    snd_tone_t own_tone;
    if (patch->motion_shape != 0.0f || patch->motion_bite != 0.0f) { own_tone = snd_tone_now(patch, heard, wave); tone = &own_tone; }
    float loud = v->loud * (0.35f + 0.65f * v->velocity) * patch->level * p->level_heard[v->source] * (1.0f - 0.5f * patch->motion_level * (depth - wave));
    v->loud_heard = loud;
    if (patch->glide > 0.0f) v->note += (v->target - v->note) * (1.0f - snd_fall(2.0f * patch->glide, n));
    else v->note = v->target;

    float note = snd_clamp(v->note + v->drift + heard[SND_PITCH] + 2.0f * heard[SND_BEND] + wave * patch->motion_pitch + p->fall, 0.0f, 132.0f);
    float duty = snd_clamp(tone->duty + 0.3f * wave * patch->motion_duty, 0.04f, 0.96f);

    float voices = heard[SND_WIDTH], voices_was = v->fresh ? voices : v->voices, interval = heard[SND_INTERVAL];
    float together = snd_clamp(2.0f - voices, 0.0f, 1.0f), detune = patch->detune * 0.01f * (1.0f - together);
    v->voices = voices;
    static const float apart[SND_OSCILLATORS] = {-0.08f, 0.5f, -0.5f, 0.31f, -0.33f, 0.17f, -0.19f};
    uint32_t offset = (uint32_t)(duty * 4294967040.0f);
    float over = 1.0f / (float)n;
    snd_tone_t was = v->fresh ? *tone : v->tone;
    if (v->fresh) was.duty = duty;
    uint32_t offset_was = (uint32_t)(was.duty * 4294967040.0f), offset_step = (uint32_t)((int32_t)(offset - offset_was) / (int32_t)n);
    float fm = patch->sync ? 0.0f : 0.6f, saws_was = was.saw + was.pulse, saws = tone->saw + tone->pulse;
    float sines_was = was.sine + fm * was.bite, sines = tone->sine + fm * tone->bite, most = voices > voices_was ? voices : voices_was;
    for (uint32_t o = 0; (float)o < most; o++) {
        float own = note + apart[o] * detune, gain_was = snd_share(voices_was, o), gain = snd_share(voices, o), ratio = 1.0f;
        uint32_t odd = o & 1u;
        float *raw = !o ? mix : odd ? odds : evens;
        if (odd && !patch->sync) own += interval;
        if (patch->sync && (odd || together > 0.0f)) ratio += (snd_pow2(interval * (1.0f / 12.0f) + 2.0f * tone->bite) - 1.0f) * (odd ? 1.0f : together);
        float turns = snd_note_turns(own < 132.0f ? own : 132.0f);
        uint32_t step = snd_step(turns);
        ratio = snd_clamp(ratio, 1.0f, 0.4f / turns < 1.0f ? 1.0f : 0.4f / turns);
        float saw_was = saws_was * gain_was, saw_climb = (saws * gain - saw_was) * over;
        float sine_was = sines_was * gain_was, sine_climb = (sines * gain - sine_was) * over;
        float pulse_was = was.pulse * gain_was, pulse = tone->pulse * gain;
        if (saw_was > 1e-4f || saw_climb > 0.0f) {
            if (ratio > 1.0001f) snd_saw_synced(raw, n, v->phase[o], step, ratio, saw_was, saw_climb);
            else snd_saw(raw, n, v->phase[o], step, saw_was, saw_climb);
        }
        if (pulse_was > 1e-4f || pulse > 1e-4f)
            snd_saw(raw, n, v->phase[o] + offset_was, step + offset_step, -pulse_was, (pulse_was - pulse) * over);
        if (sine_was > 1e-4f || sine_climb > 0.0f)
            snd_sines(raw, n, v->phase[o] + 0x80000000u, step, patch->ratio, patch->sync ? 0.0f : tone->bite * (0.4f + 0.6f * v->open) * 5.0f, sine_was, sine_climb);
        v->phase[o] += step * n;
    }
    int moved = (patch->spread > 0.0f || (!v->fresh && v->wide > 0.0f)) && (most > 1.0f || snd_abs(v->side[0]) + snd_abs(v->side[1]) > 1e-6f);
    if (most > 1.0f) for (uint32_t i = 0; i < n; i++) {
        float odd = odds[i], even = evens[i];
        mix[i] += odd + even;
        odds[i] = odd - even;
    }
    if (was.noise > 1e-4f || tone->noise > 1e-4f) {
        float gain = was.noise, climb = (tone->noise - was.noise) * over;
        for (uint32_t i = 0; i < n; i++, gain += climb) mix[i] += gain * snd_noise(&p->seed);
    }
    uint32_t sub_step = snd_step(snd_note_turns(note - (patch->sub_down ? 12.0f : 0.0f)));
    if (was.sub > 1e-4f || tone->sub > 1e-4f) snd_sines(deep, n, v->sub, sub_step, 1.0f, 0.0f, was.sub, (tone->sub - was.sub) * over);
    v->sub += sub_step * n;
    v->tone = *tone;
    v->tone.duty = duty;

    float filter = heard[SND_FILTER] < 0.0f ? -heard[SND_FILTER] : 0.0f;
    float at = patch->cutoff + tone->open + (v->note + heard[SND_PITCH] - 48.0f) * patch->track;
    at = snd_mix(at, SND_FILTER_FLOOR[patch->kind], filter);
    at += v->open * (heard[SND_ENVELOPE] * (1.0f - 0.7f * filter)) * (0.6f + 0.4f * v->velocity) + wave * patch->motion_open;
    at = snd_clamp(at, 16.0f, 134.0f);
    float g = snd_tan(snd_note_turns(at)) * 1.4568765f, pole = g / (1.0f + g), lag_pole = g * 0.7587f / (1.0f + g * 0.7587f);
    float r = heard[SND_RESONANCE], x = r < 0.9f ? r * (1.0f / 0.9f) : 1.0f;
    float loop = 2.86f * x * (1.6f - 0.6f * x) + (r > 0.9f ? (r - 0.9f) * 6.0f : 0.0f);
    float p2 = pole * pole, solved = 1.0f / (1.0f + loop * lag_pole * p2 * p2);
    float kept = 1.0f + 0.55f * loop, quarter = 0.25f * patch->push * kept, trim = 4.0f / (patch->push * (1.0f + 0.18f * loop));
    float input = solved * quarter, back = loop * solved;
    int fresh = v->fresh;
    if (fresh) { v->pole = pole; v->lag_pole = lag_pole; v->input = input; v->loop = back; v->trim = trim; v->fresh = 0; }
    float d_pole = (pole - v->pole) * over, d_lag = (lag_pole - v->lag_pole) * over, d_input = (input - v->input) * over;
    float d_back = (back - v->loop) * over, d_loud = (loud - loud_was) * over, d_trim = (trim - v->trim) * over;
    float pan_goal = wave * patch->motion_pan * 0.9f, wide_goal = snd_clamp(patch->spread * 0.7f * (1.0f + wave * patch->motion_width), 0.0f, 1.2f);
    if (fresh) { v->pan = pan_goal; v->wide = wide_goal; }
    float pan = v->pan, d_pan = (pan_goal - pan) * over, wide = v->wide, d_wide = (wide_goal - wide) * over;
    v->pan = pan_goal;
    v->wide = wide_goal;
    float s0 = v->stage[0], s1 = v->stage[1], s2 = v->stage[2], s3 = v->stage[3], lag = v->lag;
    float a = v->pole, b = v->lag_pole, in = v->input, fb = v->loop, amp = loud_was, lift = v->trim;
    float m0 = v->side[0], m1 = v->side[1], rest0 = v->rest[0], rest1 = v->rest[1], out0 = 0.0f, out1 = 0.0f;
    const float bias = 0.0457764f, bias_out = 0.0457582f;
    for (uint32_t i = 0; i < n; i++) {
        a += d_pole; b += d_lag; in += d_input; fb += d_back; amp += d_loud; lift += d_trim; pan += d_pan; wide += d_wide;
        float ahead = (1.0f - a) * (s3 + a * (s2 + a * (s1 + a * s0)));
        float u = mix[i] * in - fb * (lag + b * (ahead - lag));
        float v1 = a * (snd_sat(u + bias) - bias_out - s0), y1 = v1 + s0;
        s0 = y1 + v1;
        float v2 = a * (snd_sat(y1 + bias) - bias_out - s1), y2 = v2 + s1;
        s1 = y2 + v2;
        float v3 = a * (snd_sat(y2 + bias) - bias_out - s2), y3 = v3 + s2;
        s2 = y3 + v3;
        float v4 = a * (snd_sat(y3 + bias) - bias_out - s3), y4 = v4 + s3;
        s3 = y4 + v4;
        float w = b * (y4 - lag);
        lag += w + w;
        float middle = (y4 * lift + deep[i]) * amp, side = 0.0f;
        if (moved) {
            m0 += a * (odds[i] - m0);
            m1 += a * (m0 - m1);
            side = m1 * amp * wide;
        }
        side += middle * pan;
        out0 = middle + side;
        out1 = middle - side;
        rest0 *= 0.978f;
        rest1 *= 0.978f;
        left[i] += out0 + rest0;
        right[i] += out1 + rest1;
    }
    v->stage[0] = snd_quiet(s0); v->stage[1] = snd_quiet(s1); v->stage[2] = snd_quiet(s2); v->stage[3] = snd_quiet(s3);
    v->lag = snd_quiet(lag); v->side[0] = snd_quiet(m0); v->side[1] = snd_quiet(m1);
    v->pole = pole; v->lag_pole = lag_pole; v->input = input; v->loop = back; v->trim = trim;
    v->last[0] = out0; v->last[1] = out1;
    v->rest[0] = snd_quiet(rest0); v->rest[1] = snd_quiet(rest1);
}

static void snd_part_block(snd_part_t *p, float *left, float *right, uint32_t n)
{
    float share = 0.0045f * (float)n;
    for (uint32_t c = 0; c < SND_CONTROLS; c++) p->heard[c] = snd_near(p->heard[c], p->target[c], share);
    for (uint32_t s = 0; s < SND_SOURCES; s++) p->level_heard[s] = snd_near(p->level_heard[s], p->level[s], share);
    snd_tone_t tone = snd_tone_now(&p->patch, p->heard, 0.0f);
    for (uint32_t i = 0; i < n; i++) left[i] = right[i] = 0.0f;
    for (uint32_t i = 0; i < p->count; i++)
        if (snd_voice_sounds(&p->voices[i])) snd_voice_block(p, &p->voices[i], &tone, left, right, n);
    for (uint32_t side = 0; side < 2; side++) {
        float *out = side ? right : left, was = p->before[side], kept = p->block_dc[side];
        for (uint32_t i = 0; i < n; i++) {
            float x = out[i];
            kept = x - was + 0.9985f * kept;
            was = x;
            out[i] = kept;
        }
        p->before[side] = snd_quiet(was);
        p->block_dc[side] = snd_quiet(kept);
    }
}
