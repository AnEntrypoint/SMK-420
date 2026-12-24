/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "map.h"
#include "play.h"
#include "../sound/rig.h"

enum { STYLES = SND_STYLES, KIT_DRUMS = SND_DRUMS, LEVELS = 16, SPEED_PLACES = 13 };
_Static_assert((int)SOUND_BASS == (int)SND_BASS && (int)SOUND_LEAD == (int)SND_LEAD && (int)SOUND_STAB == (int)SND_STAB && (int)SOUND_PAD == (int)SND_PAD && (int)SOUND_DRUMS == (int)SND_TRACK_DRUMS, "one order of sounds");

typedef struct {
    int16_t value[SOUND_COUNT][J_COUNT], drum[KIT_DRUMS][CONTROL_COUNT];
    uint16_t playing;
    uint8_t level[LEVELS], chord[SOUND_COUNT], moves[SOUND_COUNT], wave[SOUND_COUNT];
    uint8_t arps, chords, repeats, scales, root, sound, used, sung[KIT_DRUMS], sung_note[KIT_DRUMS];
} set_t;

static const float SPEED_BEATS[SPEED_PLACES] = {32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.3333333f, 1.0f, 0.6666667f, 0.5f, 0.3333333f, 0.25f, 0.1666667f, 0.125f};
static const uint8_t WAVE_OF[5] = {SND_WAVE_SINE, SND_WAVE_DOWN, SND_WAVE_UP, SND_WAVE_SQUARE, SND_WAVE_RANDOM};
static const struct { uint8_t job, control; } RIG_OF[] = {
    {J_REVERB, SND_TRACK_REVERB}, {J_DELAY, SND_TRACK_DELAY}, {J_FILTER, SND_FILTER}, {J_RESONANCE, SND_RESONANCE}, {J_DRIVE, SND_TRACK_DRIVE},
    {J_SHAPE, SND_SHAPE}, {J_LENGTH, SND_LENGTH}, {J_WIDTH, SND_WIDTH}, {J_MOTION, SND_MOTION}, {J_ENVELOPE, SND_ENVELOPE}, {J_BITE, SND_BITE},
    {J_SUB_NOISE, SND_SUB_NOISE}, {J_INTERVAL, SND_INTERVAL}, {J_GLIDE, SND_GLIDE}, {J_ATTACK, SND_ATTACK}, {J_DECAY, SND_DECAY},
    {J_SUSTAIN, SND_SUSTAIN}, {J_RELEASE, SND_RELEASE}, {J_PHASER, SND_TRACK_COLOUR}, {J_CRUSH, SND_TRACK_CRUSH},
};
static const struct { uint8_t job, control; } SHARED_OF[] = {
    {J_TAIL, SND_SHARED_TAIL}, {J_FEEDBACK, SND_SHARED_FEEDBACK}, {J_TONE, SND_SHARED_TONE}, {J_WARBLE, SND_SHARED_WARBLE}, {J_SPREAD, SND_SHARED_SPREAD},
    {J_CLOUD, SND_SHARED_CLOUD}, {J_SHIMMER, SND_SHARED_SHIMMER}, {J_NOISE, SND_SHARED_NOISE}, {J_ALL_FILTER, SND_SHARED_FILTER},
};
static const uint8_t DRUM_CONTROL[CONTROL_COUNT] = {
    [K1] = SND_DRUM_REVERB, [K2] = SND_DRUM_DELAY, [K3] = SND_DRUM_CONTROLS, [K4] = SND_DRUM_COLOUR, [K5] = SND_DRUM_RING, [K6] = SND_DRUM_DRIVE,
    [K7] = SND_DRUM_TUNE, [K8] = SND_DRUM_SHAPE, [F1] = SND_DRUM_CONTROLS, [F2] = SND_DRUM_CONTROLS, [F3] = SND_DRUM_LEVEL, [F4] = SND_DRUM_DECAY,
};
enum { RUMBLE_KNOB = K3 };
static const struct { int16_t duck, duck_length, rumble; } STYLE_START[STYLES] = {
    [SND_TECHNO] = {11500, 8192, 8500}, [SND_PSYTRANCE] = {7400, 0, 0}, [SND_DUB] = {8500, 6083, 5000},
    [SND_BROKEN] = {9000, 6900, 0}, [SND_PERCUSSIVE] = {10000, 8192, 0}, [SND_PSYDUB] = {6500, 8192, 3500},
};
static const uint8_t INSIDE[] = {J_WIDTH, J_MOTION, J_SPEED, J_ENVELOPE, J_BITE, J_SUB_NOISE, J_INTERVAL, J_GLIDE, J_ATTACK, J_DECAY, J_SUSTAIN, J_RELEASE};
static const uint8_t BIG[] = {J_CLOUD, J_ROLL, J_RATE, J_ALL_FILTER, J_NOISE, J_SCATTER, J_SHIMMER, J_GATE_PUMP};
static const uint8_t EFFECTS[] = {J_REVERB, J_DELAY, J_PHASER, J_CRUSH};

static float log2_of(float x)
{
    union { float f; uint32_t u; } a = {.f = x > 1e-9f ? x : 1e-9f};
    int32_t power = (int32_t)(a.u >> 23) - 127;
    a.u = (a.u & 0x7FFFFFu) | 0x3F800000u;
    return (float)power + ((-0.33333333f * a.f + 2.0f) * a.f - 1.66666667f);
}
static float root_of(float x)
{
    float guess = snd_pow2(0.5f * log2_of(x));
    if (x <= 1e-9f) return 0.0f;
    guess = 0.5f * (guess + x / guess);
    return 0.5f * (guess + x / guess);
}
static int32_t value_of(float part) { return part <= 0.0f ? 0 : part >= 1.0f ? VALUE_TOP : (int32_t)(part * (float)VALUE_TOP + 0.5f); }
static int32_t value_two_sided(float both)
{
    if (both > -0.001f && both < 0.001f) return VALUE_MIDDLE;
    int32_t low = both > 0.0f ? VALUE_MIDDLE : 0, high = both > 0.0f ? VALUE_TOP : VALUE_MIDDLE;
    while (high - low > 1) {
        int32_t middle = (low + high) / 2;
        if (snd_two_sided(middle) < both) low = middle; else high = middle;
    }
    return both > 0.0f ? high : low;
}
static int32_t place_value(uint32_t job, uint32_t place) { return (int32_t)place * VALUE_TOP / (JOB[job].places - 1); }
static uint32_t slot_of(uint32_t job, uint32_t sound) { return JOB[job].scope == PER_SOUND ? sound : 0u; }

static int32_t sound_base(const snd_patch_t *p, uint32_t job)
{
    switch (job) {
    case J_RESONANCE: return value_of(p->resonance);
    case J_WIDTH: return value_of(((float)p->width - 1.0f) * (1.0f / 6.0f));
    case J_MOTION: return value_of(root_of(p->motion));
    case J_SPEED: {
        uint32_t best = 0;
        float want = 2.0f / (p->speed > 0.005f ? p->speed : 0.005f), least = 99.0f;
        for (uint32_t i = 0; i < SPEED_PLACES; i++) { float away = snd_abs(log2_of(SPEED_BEATS[i]) - log2_of(want)); if (away < least) { least = away; best = i; } }
        return place_value(J_SPEED, best);
    }
    case J_ENVELOPE: return value_two_sided(p->contour * (1.0f / 72.0f));
    case J_BITE: return value_of(root_of(p->tone.bite));
    case J_INTERVAL: return place_value(J_INTERVAL, (uint32_t)(24.5f + snd_clamp(p->interval, -24.0f, 24.0f)));
    case J_GLIDE: return !p->mono ? VALUE_MIDDLE : p->glide <= 0.0f ? VALUE_MIDDLE + 1 : value_two_sided(root_of(2.0f * p->glide));
    case J_ATTACK: return value_of(log2_of(p->attack * 1000.0f) * (1.0f / 11.96578f));
    case J_DECAY: return value_of(log2_of(p->decay * 200.0f) * (1.0f / 10.96578f));
    case J_SUSTAIN: return value_of(p->sustain);
    case J_RELEASE: return value_of(log2_of(p->release * 200.0f) * (1.0f / 10.96578f));
    default: return job_base(job);
    }
}

static const snd_sound_t *set_sound(const set_t *s, uint32_t sound)
{
    return snd_sound(job_place(J_FAMILY, s->value[sound][J_FAMILY]), job_place(J_SOUND, s->value[sound][J_SOUND]));
}

static uint32_t set_style(const set_t *s) { return job_place(J_KIT, s->value[0][J_KIT]); }
static int32_t set_base(const set_t *s, uint32_t sound, uint32_t job) { return job == J_GATE_PUMP ? VALUE_MIDDLE + STYLE_START[set_style(s)].duck / 2 : sound < SOUND_DRUMS ? sound_base(&set_sound(s, sound)->patch, job) : job_base(job); }

static void set_inside(set_t *s, uint32_t sound)
{
    if (sound >= SOUND_DRUMS) return;
    for (uint32_t i = 0; i < sizeof INSIDE; i++) s->value[sound][INSIDE[i]] = (int16_t)set_base(s, sound, INSIDE[i]);
    s->value[sound][J_RESONANCE] = (int16_t)set_base(s, sound, J_RESONANCE);
    s->moves[sound] = SND_MOVED;
    s->wave[sound] = SND_WAVES;
}

static int is_kick(uint32_t drum) { return drum == SND_KICK || drum == SND_KICK_SHORT; }
static int drum_turns(uint32_t drum, uint32_t control) { return DRUM_CONTROL[control] < SND_DRUM_CONTROLS || (control == RUMBLE_KNOB && is_kick(drum)); }

static int32_t drum_base(const set_t *s, uint32_t drum, uint32_t control)
{
    if (control == RUMBLE_KNOB && is_kick(drum)) return STYLE_START[set_style(s)].rumble;
    if (control == K1) return drum == SND_CLAP ? 6345 : drum == SND_LOW_PERC || drum == SND_HIGH_PERC ? 7327 : 0;
    if (control == K6) return drum == SND_KICK ? 2458 : 0;
    if (control == K2 || control == K5) return 0;
    return control == F3 ? 12288 : VALUE_MIDDLE;
}

typedef struct { uint8_t kit, family[SOUND_DRUMS], place[SOUND_DRUMS]; } choice_t37;

static uint32_t sound_number(const set_t *s, uint32_t sound) { return set_sound(s, sound)->number; }
static uint32_t kit_number(const set_t *s) { return SND_KIT_NUMBER[set_style(s)]; }

static int sound_where(uint32_t number, uint32_t kind, uint8_t *family, uint8_t *place)
{
    uint32_t found = (uint32_t)(snd_sound_numbered(number) - SND_SOUND);
    int there = SND_SOUND[found % SND_SOUNDS].number == number;
    *family = (uint8_t)(there ? found / SND_STYLES : kind);
    *place = (uint8_t)(there ? found % SND_STYLES : 0u);
    return there;
}

static int kit_where(uint32_t number, uint8_t *kit)
{
    uint32_t found = snd_kit_numbered(number);
    int there = found < SND_KITS && SND_KIT_NUMBER[found] == number;
    *kit = (uint8_t)(there ? found : 0u);
    return there;
}

static void set_chosen(set_t *s, const choice_t37 *c)
{
    memset(s, 0, sizeof *s);
    for (uint32_t sound = 0; sound < SOUND_COUNT; sound++) for (uint32_t job = 0; job < J_COUNT; job++) s->value[sound][job] = (int16_t)job_base(job);
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) {
        s->value[sound][J_FAMILY] = (int16_t)place_value(J_FAMILY, c->family[sound]);
        s->value[sound][J_SOUND] = (int16_t)place_value(J_SOUND, c->place[sound]);
        set_inside(s, sound);
    }
    s->value[SOUND_BASS][J_ARP_RATE] = 0;
    s->value[SOUND_BASS][J_ARP_OCTAVES] = 0;
    s->value[0][J_KIT] = (int16_t)place_value(J_KIT, c->kit);
    s->value[0][J_GATE_PUMP] = (int16_t)set_base(s, 0, J_GATE_PUMP);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) s->drum[d][c] = (int16_t)drum_base(s, d, c);
    memset(s->level, 96, sizeof s->level);
    s->playing = 0xFFFF;
    s->used = 1;
}

static void set_make(set_t *s, uint32_t style)
{
    choice_t37 c = {.kit = (uint8_t)style};
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) { c.family[sound] = (uint8_t)sound; c.place[sound] = (uint8_t)style; }
    set_chosen(s, &c);
}

static int32_t pitch_steps(const set_t *s, uint32_t place)
{
    static const int8_t SAFE[25] = {-12, -12, -12, -7, -7, -7, -7, -5, -5, -5, -5, 0, 0, 0, 5, 5, 5, 5, 7, 7, 7, 7, 12, 12, 12};
    return s->scales ? (int32_t)scale_fit(job_place(J_SCALE_KIND, s->value[0][J_SCALE_KIND]), 0, place + 12u) - 24 : SAFE[place];
}

static int32_t kick_ducks(const set_t *s) { int32_t pump = s->value[0][J_GATE_PUMP] - VALUE_MIDDLE; return pump <= 0 ? 0 : pump * 2 > VALUE_TOP ? VALUE_TOP : pump * 2; }

static int32_t pulse_value(const set_t *s)
{
    int32_t start = STYLE_START[set_style(s)].duck, ducks = kick_ducks(s);
    return !ducks ? s->value[0][J_GATE_PUMP] : ducks <= start ? VALUE_MIDDLE : VALUE_MIDDLE + (ducks - start) * (VALUE_TOP - VALUE_MIDDLE) / (VALUE_TOP - start);
}

static void rig_pulse(snd_rig_t *r, const set_t *s)
{
    snd_rig_shared(r, SND_SHARED_PULSE, (int32_t)job_place(J_RATE, s->value[0][J_RATE]));
    snd_rig_shared(r, SND_SHARED_GATE_PUMP, pulse_value(s));
}

static void rig_duck(snd_rig_t *r, const set_t *s)
{
    snd_rig_shared(r, SND_SHARED_DUCK, kick_ducks(s));
    snd_rig_shared(r, SND_SHARED_DUCK_LENGTH, STYLE_START[set_style(s)].duck_length);
}

static float gain_of(int32_t value) { float part = snd_part_of(value); return part * part * 1.7777778f; }

static void rig_apply(snd_rig_t *r, const set_t *s, uint32_t sound, uint32_t job, float beat_seconds)
{
    int32_t value = s->value[slot_of(job, sound)][job];
    for (uint32_t i = 0; i < sizeof RIG_OF / sizeof RIG_OF[0]; i++) if (RIG_OF[i].job == job) { snd_rig_set(r, sound, RIG_OF[i].control, value); return; }
    for (uint32_t i = 0; i < sizeof SHARED_OF / sizeof SHARED_OF[0]; i++) if (SHARED_OF[i].job == job) { snd_rig_shared(r, SHARED_OF[i].control, value); return; }
    switch (job) {
    case J_TIME: snd_rig_shared(r, SND_SHARED_TIME, (int32_t)job_place(job, value)); return;
    case J_MOD_RATE: snd_rig_shared(r, SND_SHARED_MOD_RATE, (int32_t)job_place(job, value)); return;
    case J_RATE: case J_GATE_PUMP: rig_pulse(r, s); rig_duck(r, s); return;
    case J_KEYS: for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_level(&r->part[k], SND_LIVE, gain_of(value)); return;
    case J_LOOPS: for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_level(&r->part[k], SND_LOOPS, gain_of(value)); return;
    case J_DRUMS: snd_rig_set(r, SND_TRACK_DRUMS, SND_TRACK_LEVEL, value); return;
    case J_KIT: snd_rig_kit(r, job_place(job, value)); rig_duck(r, s); return;
    case J_SPEED: if (sound < SOUND_DRUMS) snd_part_speed(&r->part[sound], 1.0f / (SPEED_BEATS[job_place(job, value)] * beat_seconds)); return;
    case J_PITCH:
        if (sound < SOUND_DRUMS) snd_part_pitch(&r->part[sound], (float)pitch_steps(s, job_place(job, value)));
        else snd_rig_set(r, sound, SND_PITCH, value);
        return;
    default: return;
    }
}

static void rig_drum(snd_rig_t *r, const set_t *s, uint32_t drum, uint32_t control)
{
    if (control == RUMBLE_KNOB) { if (drum == SND_KICK) snd_rig_shared(r, SND_SHARED_RUMBLE, s->drum[SND_KICK][RUMBLE_KNOB]); return; }
    if (DRUM_CONTROL[control] < SND_DRUM_CONTROLS) snd_drum_set(&r->drums, drum, DRUM_CONTROL[control], s->drum[drum][control]);
}

static void rig_sound(snd_rig_t *r, const set_t *s, uint32_t sound)
{
    if (sound >= SOUND_DRUMS) return;
    snd_part_sound(&r->part[sound], &set_sound(s, sound)->patch);
    if (s->moves[sound] < SND_MOVED) snd_part_moves(&r->part[sound], s->moves[sound]);
    if (s->wave[sound] < SND_WAVES) snd_part_wave(&r->part[sound], s->wave[sound]);
}
