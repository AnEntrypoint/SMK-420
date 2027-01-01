/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "map.h"
#include "play.h"
#include "../sound/rig.h"

enum { FAMILIES = SND_FAMILIES, KIT_DRUMS = SND_DRUMS, LEVELS = 16, SPEED_PLACES = 13 };
_Static_assert((int)SOUND_BASS == (int)SND_BASS && (int)SOUND_LEAD == (int)SND_LEAD && (int)SOUND_STAB == (int)SND_STAB && (int)SOUND_PAD == (int)SND_PAD && (int)SOUND_DRUMS == (int)SND_TRACK_DRUMS, "one order of sounds");

typedef struct {
    _Alignas(4) int16_t value[SOUND_COUNT][J_IN_SET];
    int16_t drum[KIT_DRUMS][CONTROL_COUNT];
    uint16_t playing;
    uint8_t level[LEVELS], chord[SOUND_COUNT], moves[SOUND_COUNT], wave[SOUND_COUNT];
    uint8_t arps, chords, repeats, scales, root, sound, used, sung[KIT_DRUMS], sung_note[KIT_DRUMS];
} set_t;
enum { SET_TELLS = __builtin_offsetof(set_t, sung_note) + KIT_DRUMS };

static const float SPEED_BEATS[SPEED_PLACES] = {32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.3333333f, 1.0f, 0.6666667f, 0.5f, 0.3333333f, 0.25f, 0.1666667f, 0.125f};
static const uint8_t WAVE_OF[5] = {SND_WAVE_SINE, SND_WAVE_DOWN, SND_WAVE_UP, SND_WAVE_SQUARE, SND_WAVE_RANDOM};
static const struct { uint8_t job, control; } RIG_OF[] = {
    {J_REVERB, SND_TRACK_REVERB}, {J_DELAY, SND_TRACK_DELAY}, {J_FILTER, SND_FILTER}, {J_RESONANCE, SND_RESONANCE}, {J_DRIVE, SND_TRACK_DRIVE},
    {J_SHAPE, SND_SHAPE}, {J_LENGTH, SND_LENGTH}, {J_WIDTH, SND_WIDTH}, {J_MOTION, SND_MOTION}, {J_ENVELOPE, SND_ENVELOPE}, {J_BITE, SND_BITE},
    {J_SUB_NOISE, SND_SUB_NOISE}, {J_INTERVAL, SND_INTERVAL}, {J_GLIDE, SND_GLIDE}, {J_ATTACK, SND_ATTACK}, {J_DECAY, SND_DECAY},
    {J_SUSTAIN, SND_SUSTAIN}, {J_RELEASE, SND_RELEASE}, {J_PHASER, SND_TRACK_COLOUR}, {J_CRUSH, SND_TRACK_CRUSH},
    {J_TRACK, SND_TRACK}, {J_OPEN_ATTACK, SND_OPEN_ATTACK}, {J_OPEN_DECAY, SND_OPEN_DECAY}, {J_OPEN_SUSTAIN, SND_OPEN_SUSTAIN},
    {J_PRESS, SND_PRESS}, {J_STRIKE, SND_STRIKE}, {J_PUFF, SND_PUFF}, {J_BEND_TIME, SND_BEND_TIME}, {J_BAND, SND_BAND},
    {J_SQUELCH, SND_SQUELCH}, {J_SQUELCH_TIME, SND_SQUELCH_TIME}, {J_VARY, SND_VARY}, {J_WANDER, SND_WANDER},
    {J_WANDER_SPEED, SND_WANDER_SPEED}, {J_GROW, SND_GROW}, {J_UNEVEN, SND_UNEVEN}, {J_VOWEL, SND_VOWEL},
    {J_MOUTH_LOW, SND_MOUTH_LOW}, {J_MOUTH_HIGH, SND_MOUTH_HIGH}, {J_MOUTH_TO_LOW, SND_MOUTH_TO_LOW},
    {J_MOUTH_TO_HIGH, SND_MOUTH_TO_HIGH}, {J_MOUTH_TIME, SND_MOUTH_TIME}, {J_MOTION_MOUTH, SND_MOTION_MOUTH},
    {J_DIRT, SND_DIRT}, {J_RESTART, SND_RESTART}, {J_SUB_DOWN, SND_SUB_DOWN},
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
typedef struct { int16_t duck, duck_length, rumble; } kit_start_t;
static const kit_start_t FAMILY_START[FAMILIES] = {[SND_FAMILY_PSY] = {7400, 0, 0}, [SND_FAMILY_PSYDUB] = {6500, 8192, 3500}, [SND_FAMILY_ROOTS] = {8500, 6083, 5000}, [SND_FAMILY_DEEP] = {11500, 8192, 8500}};
static const kit_start_t STYLE_START[SND_STYLES] = {
    [SND_TECHNO] = {11500, 8192, 8500}, [SND_PSYTRANCE] = {7400, 0, 0}, [SND_DUB] = {8500, 6083, 5000},
    [SND_BROKEN] = {9000, 6900, 0}, [SND_PERCUSSIVE] = {10000, 8192, 0}, [SND_PSYDUB] = {6500, 8192, 3500},
};
static const uint8_t INSIDE[] = {
    J_WIDTH, J_MOTION, J_SPEED, J_ENVELOPE, J_BITE, J_SUB_NOISE, J_INTERVAL, J_GLIDE, J_ATTACK, J_DECAY, J_SUSTAIN, J_RELEASE,
    J_TRACK, J_OPEN_ATTACK, J_OPEN_DECAY, J_OPEN_SUSTAIN, J_PRESS, J_STRIKE, J_PUFF, J_BEND_TIME, J_BAND,
    J_SQUELCH, J_SQUELCH_TIME, J_VARY, J_WANDER, J_WANDER_SPEED, J_GROW, J_UNEVEN, J_VOWEL, J_MOUTH_LOW, J_MOUTH_HIGH,
    J_MOUTH_TO_LOW, J_MOUTH_TO_HIGH, J_MOUTH_TIME, J_MOTION_MOUTH, J_BEATS, J_DIRT, J_RESTART, J_SUB_DOWN,
};
static const uint8_t OUTSIDE[] = {J_REVERB, J_DELAY, J_FILTER, J_DRIVE, J_PITCH, J_SHAPE, J_LENGTH, J_PHASER, J_CRUSH};
static const uint8_t BIG[] = {J_CLOUD, J_ROLL, J_RATE, J_ALL_FILTER, J_NOISE, J_SCATTER, J_SHIMMER, J_GATE_PUMP, J_BUILD};
static const uint8_t BUILT[] = {J_ALL_FILTER, J_NOISE, J_CLOUD};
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
    case J_DELAY: return p->delay;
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
    case J_TRACK: return value_two_sided(p->track * 0.5f);
    case J_OPEN_ATTACK: return value_of(log2_of(p->open_attack * 1000.0f) * (1.0f / 11.96578f));
    case J_OPEN_DECAY: return value_of(log2_of(p->open_decay * 200.0f) * (1.0f / 10.96578f));
    case J_OPEN_SUSTAIN: return value_of(p->open_sustain);
    case J_PRESS: return value_of(p->press);
    case J_STRIKE: return value_of(p->strike);
    case J_PUFF: return value_of(p->puff);
    case J_BEND_TIME: return value_of(log2_of(p->bend_time * 2000.0f) * (1.0f / 11.96578f));
    case J_BAND: return value_of(p->band);
    case J_SQUELCH: return value_of(p->squelch);
    case J_SQUELCH_TIME: return value_of(log2_of(p->squelch_time * 2000.0f) * (1.0f / 11.96578f));
    case J_VARY: return value_of(p->vary);
    case J_WANDER: return value_of(p->wander * (1.0f / 48.0f));
    case J_WANDER_SPEED: return value_of(log2_of(p->wander_speed * 20.0f) * (1.0f / 8.0f));
    case J_GROW: return value_of(p->grow * 0.125f);
    case J_UNEVEN: return value_of(p->uneven);
    case J_VOWEL: return value_of(p->vowel);
    case J_MOUTH_LOW: return value_of(snd_clamp(p->mouth[0], 0.0f, 132.0f) * (1.0f / 132.0f));
    case J_MOUTH_HIGH: return value_of(snd_clamp(p->mouth[1], 0.0f, 132.0f) * (1.0f / 132.0f));
    case J_MOUTH_TO_LOW: return value_of(snd_clamp(p->mouth_to[0], 0.0f, 132.0f) * (1.0f / 132.0f));
    case J_MOUTH_TO_HIGH: return value_of(snd_clamp(p->mouth_to[1], 0.0f, 132.0f) * (1.0f / 132.0f));
    case J_MOUTH_TIME: return value_of(log2_of(p->mouth_time * 2000.0f) * (1.0f / 15.28771f));
    case J_MOTION_MOUTH: return value_of(p->motion_mouth);
    case J_BEATS: return place_value(J_BEATS, snd_beat_place_of(p->beats));
    case J_DIRT: return value_of(p->dirt);
    case J_RESTART: return place_value(J_RESTART, p->restart ? 1u : 0u);
    case J_SUB_DOWN: return place_value(J_SUB_DOWN, p->sub_down ? 1u : 0u);
    default: return job_base(job);
    }
}

#ifndef SOUND_AT
#define SOUND_AT snd_sound_at
#define KIT_AT snd_kit_at
#endif
static uint32_t sound_first(uint32_t kind, uint32_t family)
{
    for (uint32_t n = 0; n < SND_FAMILIES * SND_FAMILY_PLACES; n++) {
        const snd_sound_t *at = SOUND_AT(kind, (family + n / SND_FAMILY_PLACES) % SND_FAMILIES, n % SND_FAMILY_PLACES);
        if (at) return at->number;
    }
    return snd_sound(kind, family)->number;
}
static uint32_t kit_first(uint32_t family)
{
    for (uint32_t n = 0; n < SND_FAMILIES * SND_FAMILY_PLACES; n++) {
        uint32_t kit = KIT_AT((family + n / SND_FAMILY_PLACES) % SND_FAMILIES, n % SND_FAMILY_PLACES);
        if (kit < SND_KITS) return SND_KIT_NUMBER[kit];
    }
    return SND_KIT_NUMBER[family % SND_KITS];
}
static int sound_there(uint32_t kind, uint32_t number) { const snd_sound_t *at = snd_sound_numbered(number); return at && at->patch.kind == kind; }

static const snd_sound_t *set_sound(const set_t *s, uint32_t sound)
{
    const snd_sound_t *at = snd_sound_numbered((uint32_t)s->value[sound][J_SOUND]);
    return at ? at : snd_sound_numbered(sound_first(sound, 0));
}

static uint32_t set_kit(const set_t *s) { uint32_t kit = snd_kit_numbered((uint32_t)s->value[0][J_KIT]); return kit < SND_KITS ? kit : snd_kit_numbered(kit_first(0)); }
static kit_start_t set_start(const set_t *s)
{
    uint32_t kit = set_kit(s), home = SND_KIT_HOME[kit];
    kit_start_t start = home ? FAMILY_START[(home - 1u) / SND_FAMILY_PLACES % FAMILIES] : STYLE_START[kit % SND_STYLES];
    if (home && (SND_KIT_START[kit][0] || SND_KIT_START[kit][1])) { start.rumble = (int16_t)SND_KIT_START[kit][0]; start.duck = (int16_t)SND_KIT_START[kit][1]; }
    return start;
}
#ifndef KIT_ECHO
#define KIT_ECHO SND_KIT_ECHO
#endif
enum { ECHO_PLACE, ECHO_MS, ECHO_THIN };
static int32_t set_echo(const set_t *s) { uint32_t place = KIT_ECHO[set_kit(s)][ECHO_PLACE]; return place ? place_value(J_TIME, place - 1u) : job_base(J_TIME); }
static int32_t set_base(const set_t *s, uint32_t sound, uint32_t job) { return job == J_TIME ? set_echo(s) : job == J_GATE_PUMP ? VALUE_MIDDLE + set_start(s).duck / 2 : sound < SOUND_DRUMS ? sound_base(&set_sound(s, sound)->patch, job) : job_base(job); }

static uint32_t sweet_of(const set_t *s, uint32_t sound, uint32_t job)
{
    static const uint8_t KNOB[SND_SWEET_KNOBS] = {J_REVERB, J_DELAY, J_FILTER, J_RESONANCE, J_DRIVE, J_SHAPE, J_LENGTH, J_WIDTH, J_MOTION, J_ENVELOPE, J_BITE, J_SUB_NOISE};
    if (sound >= SOUND_DRUMS) return 0;
    uint32_t number = set_sound(s, sound)->number, base = snd_base_of(number) - SND_OLD_SOUNDS - 1u;
    for (uint32_t k = 0; base < SND_PASSED_COUNT && k < sizeof KNOB; k++) {
        uint32_t zone = KNOB[k] == job ? SND_SWEET[snd_version_of(number) * SND_PASSED_COUNT + base][k] : 0u;
        if (zone) return (zone >> 4) << 8 | ((zone & 15u) + 1u);
    }
    return 0;
}

static int inside_chosen(const set_t *s, uint32_t sound) { return sound < SOUND_DRUMS && (s->moves[sound] != SND_MOVED || s->wave[sound] != SND_WAVES); }

static void set_inside(set_t *s, uint32_t sound)
{
    if (sound >= SOUND_DRUMS) return;
    for (uint32_t i = 0; i < sizeof INSIDE; i++) s->value[sound][INSIDE[i]] = (int16_t)set_base(s, sound, INSIDE[i]);
    s->value[sound][J_RESONANCE] = (int16_t)set_base(s, sound, J_RESONANCE);
    s->moves[sound] = SND_MOVED;
    s->wave[sound] = SND_WAVES;
}

static void set_fresh(set_t *s, uint32_t sound)
{
    set_inside(s, sound);
    for (uint32_t i = 0; i < sizeof OUTSIDE; i++) s->value[sound][OUTSIDE[i]] = (int16_t)set_base(s, sound, OUTSIDE[i]);
}

static int is_kick(const set_t *s, uint32_t drum) { return (snd_drum_role(SND_KIT[set_kit(s)], drum) & SND_ROLE_KICK) != 0; }
static int drum_turns(const set_t *s, uint32_t drum, uint32_t control) { return DRUM_CONTROL[control] < SND_DRUM_CONTROLS || (control == RUMBLE_KNOB && is_kick(s, drum)); }

static int32_t drum_base(const set_t *s, uint32_t drum, uint32_t control)
{
    uint32_t kit = set_kit(s);
    const snd_drum_t *own = &SND_KIT[kit][drum];
    if (control == RUMBLE_KNOB && is_kick(s, drum)) return set_start(s).rumble;
    if (control == K1) return SND_KIT_HOME[kit] ? own->reverb : drum == SND_SECOND ? 6345 : drum == SND_LOW_PERC || drum == SND_HIGH_PERC ? 7327 : 0;
    if (control == K2) return own->delay;
    if (control == K6) return drum == SND_KICK ? 2458 : 0;
    if (control == K5) return 0;
    return control == F3 ? 12288 : VALUE_MIDDLE;
}

typedef struct { uint16_t kit, sound[SOUND_DRUMS]; } choice_t37;

static choice_t37 set_choice(const set_t *s)
{
    choice_t37 c = {.kit = (uint16_t)s->value[0][J_KIT]};
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) c.sound[sound] = (uint16_t)s->value[sound][J_SOUND];
    return c;
}

static uint32_t sound_or_first(uint32_t kind, uint32_t number, uint32_t *lost)
{
    if (sound_there(kind, number)) return number;
    *lost = 1;
    return sound_first(kind, 0);
}
static uint32_t kit_or_first(uint32_t number, uint32_t *lost)
{
    if (snd_kit_numbered(number) < SND_KITS) return number;
    *lost = 1;
    return kit_first(0);
}

static void set_kit_to(set_t *s, uint32_t number)
{
    int rests = s->value[0][J_TIME] == set_echo(s);
    s->value[0][J_KIT] = (int16_t)number;
    if (rests) s->value[0][J_TIME] = (int16_t)set_echo(s);
}

static void set_drums(set_t *s)
{
    s->value[0][J_GATE_PUMP] = (int16_t)set_base(s, 0, J_GATE_PUMP);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) s->drum[d][c] = (int16_t)drum_base(s, d, c);
}

SND_RARE static void set_kit_beside(set_t *s, uint32_t number)
{
    uint16_t rests[KIT_DRUMS] = {0};
    int pumps = s->value[0][J_GATE_PUMP] == set_base(s, 0, J_GATE_PUMP);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) rests[d] |= (uint16_t)((uint32_t)(s->drum[d][c] == drum_base(s, d, c)) << c);
    set_kit_to(s, number);
    if (pumps) s->value[0][J_GATE_PUMP] = (int16_t)set_base(s, 0, J_GATE_PUMP);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) if (rests[d] >> c & 1u) s->drum[d][c] = (int16_t)drum_base(s, d, c);
}

static void set_chosen(set_t *s, const choice_t37 *c)
{
    memset(s, 0, sizeof *s);
    for (uint32_t sound = 0; sound < SOUND_COUNT; sound++) for (uint32_t job = 0; job < J_IN_SET; job++) s->value[sound][job] = (int16_t)job_base(job);
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) {
        s->value[sound][J_SOUND] = (int16_t)c->sound[sound];
        set_inside(s, sound);
    }
    s->value[SOUND_BASS][J_ARP_RATE] = 0;
    s->value[SOUND_BASS][J_ARP_OCTAVES] = 0;
    set_kit_to(s, c->kit);
    set_drums(s);
    memset(s->level, 96, sizeof s->level);
    s->playing = 0xFFFF;
    s->used = 1;
}

static void set_make(set_t *s, uint32_t family)
{
    choice_t37 c = {.kit = (uint16_t)kit_first(family)};
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) c.sound[sound] = (uint16_t)sound_first(sound, family);
    set_chosen(s, &c);
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) set_fresh(s, sound);
}

static int32_t pitch_steps(const set_t *s, uint32_t place)
{
    static const int8_t SAFE[25] = {-12, -12, -12, -7, -7, -7, -7, -5, -5, -5, -5, 0, 0, 0, 5, 5, 5, 5, 7, 7, 7, 7, 12, 12, 12};
    return s->scales ? (int32_t)scale_fit(job_place(J_SCALE_KIND, s->value[0][J_SCALE_KIND]), 0, place + 12u) - 24 : SAFE[place];
}

static int32_t kick_ducks(const set_t *s) { int32_t pump = s->value[0][J_GATE_PUMP] - VALUE_MIDDLE; return pump <= 0 ? 0 : pump * 2 > VALUE_TOP ? VALUE_TOP : pump * 2; }

static int32_t pulse_value(const set_t *s)
{
    int32_t start = set_start(s).duck, ducks = kick_ducks(s);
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
    snd_rig_shared(r, SND_SHARED_DUCK_LENGTH, set_start(s).duck_length);
}

static float gain_of(int32_t value) { float part = snd_part_of(value); return part * part * 1.7777778f; }

static float spread_of(const snd_patch_t *p, int32_t value)
{
    int32_t base = sound_base(p, J_WIDTH);
    if (value < base) return p->spread * (float)value / (float)base;
    return base < VALUE_TOP ? p->spread + (1.0f - p->spread) * (float)(value - base) / (float)(VALUE_TOP - base) : p->spread;
}

enum { BUILD_NOISE_FROM = VALUE_TOP / 4, BUILD_ROLLS = 3 };
SND_RARE static int32_t built(const set_t *s, uint32_t job, int32_t value)
{
    int32_t build = s->value[0][J_BUILD], opens = build * 9 / 32, more = job == J_ALL_FILTER ? VALUE_MIDDLE + opens : job == J_NOISE ? (build - BUILD_NOISE_FROM) * 3 / 4 : job == J_CLOUD ? build * 3 / 8 : 0;
    return build && more > value ? more : value;
}
SND_RARE static void rig_built(snd_rig_t *r, const set_t *s)
{
    for (uint32_t n = 0; n < sizeof BUILT; n++) for (uint32_t i = 0; i < sizeof SHARED_OF / sizeof SHARED_OF[0]; i++) if (SHARED_OF[i].job == BUILT[n]) snd_rig_shared(r, SHARED_OF[i].control, built(s, BUILT[n], s->value[0][BUILT[n]]));
}
static uint32_t built_roll(const set_t *s)
{
    static const int16_t FROM[BUILD_ROLLS] = {VALUE_TOP / 2, VALUE_TOP * 3 / 4, VALUE_TOP * 15 / 16};
    uint32_t own = job_place(J_ROLL, s->value[0][J_ROLL]), roll = 0;
    while (roll < BUILD_ROLLS && s->value[0][J_BUILD] >= FROM[roll]) roll++;
    return roll && roll + 1u > own ? roll + 1u : own;
}

static const struct { uint8_t job; int16_t calm, wild; } LEANS[SND_LEAN_LEVEL] = {
    [SND_LEAN_FILTER] = {J_FILTER, 3400, 3000}, [SND_LEAN_RESONANCE] = {J_RESONANCE, 1600, 3000}, [SND_LEAN_MOTION] = {J_MOTION, 3000, 3600},
    [SND_LEAN_ENVELOPE] = {J_ENVELOPE, 900, 1100}, [SND_LEAN_BITE] = {J_BITE, 3600, 4200},
};
static int32_t leans_to(const set_t *s, uint32_t sound, uint32_t lean, int32_t base)
{
    int32_t energy = s->value[0][J_ENERGY] - VALUE_MIDDLE, far = energy < 0 ? LEANS[lean].calm : LEANS[lean].wild;
    if (lean == SND_LEAN_ENVELOPE && base < VALUE_MIDDLE) far = -far;
    uint32_t zone = sweet_of(s, sound, LEANS[lean].job);
    int32_t low = zone ? (int32_t)(zone >> 8) * VALUE_TOP / 16 : 0, high = zone ? (int32_t)(zone & 255u) * VALUE_TOP / 16 : VALUE_TOP, to = base + far * energy / VALUE_MIDDLE;
    return to < base ? to < low ? low < base ? low : base : to : to > high ? high > base ? high : base : to;
}
static void rig_energy(snd_rig_t *r, const set_t *s, uint32_t sound)
{
    int32_t energy = s->value[0][J_ENERGY] - VALUE_MIDDLE;
    for (uint32_t l = 0; l < SND_LEAN_LEVEL; l++) {
        int32_t base = set_base(s, sound, LEANS[l].job);
        snd_part_leans(&r->part[sound], l, !energy ? 0.0f : snd_lean_at(l, leans_to(s, sound, l, base)) - snd_lean_at(l, base));
    }
    snd_part_leans(&r->part[sound], SND_LEAN_LEVEL, snd_pow2((float)(energy < 0 ? -energy : energy) * (1.0f / (float)VALUE_MIDDLE) * (float)snd_energy_trim(set_sound(s, sound)->number, energy > 0) * (1.0f / 6.0f)) - 1.0f);
}
static void rig_apply(snd_rig_t *r, const set_t *s, uint32_t sound, uint32_t job, float beat_seconds)
{
    int32_t value = s->value[slot_of(job, sound)][job];
    if (job == J_BUILD || job == J_ALL_FILTER || job == J_NOISE || job == J_CLOUD) { rig_built(r, s); return; }
    if (job == J_ENERGY) { for (uint32_t k = 0; k < SOUND_DRUMS; k++) rig_energy(r, s, k); snd_drums_energy(&r->drums, snd_two_sided(s->value[0][J_ENERGY])); return; }
    if (job == J_WIDTH && sound < SOUND_DRUMS) { snd_rig_set(r, sound, SND_WIDTH, value); snd_part_spread(&r->part[sound], spread_of(&set_sound(s, sound)->patch, value)); return; }
    for (uint32_t i = 0; i < sizeof RIG_OF / sizeof RIG_OF[0]; i++) if (RIG_OF[i].job == job) { snd_rig_set(r, sound, RIG_OF[i].control, value); return; }
    for (uint32_t i = 0; i < sizeof SHARED_OF / sizeof SHARED_OF[0]; i++) if (SHARED_OF[i].job == job) { snd_rig_shared(r, SHARED_OF[i].control, value); return; }
    switch (job) {
    case J_TIME:
        snd_rig_shared(r, SND_SHARED_ECHO_FIXED, value == set_echo(s) ? KIT_ECHO[set_kit(s)][ECHO_MS] : 0);
        snd_rig_shared(r, SND_SHARED_TIME, (int32_t)job_place(job, value));
        return;
    case J_MOD_RATE: snd_rig_shared(r, SND_SHARED_MOD_RATE, (int32_t)job_place(job, value)); return;
    case J_RATE: case J_GATE_PUMP: rig_pulse(r, s); rig_duck(r, s); return;
    case J_KEYS: for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_level(&r->part[k], SND_LIVE, gain_of(value)); return;
    case J_LOOPS: for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_level(&r->part[k], SND_LOOPS, gain_of(value)); return;
    case J_DRUMS: snd_rig_set(r, SND_TRACK_DRUMS, SND_TRACK_LEVEL, value); return;
    case J_KIT:
        snd_rig_kit(r, set_kit(s));
        rig_duck(r, s);
        snd_rig_shared(r, SND_SHARED_ECHO_THIN, KIT_ECHO[set_kit(s)][ECHO_THIN]);
        rig_apply(r, s, 0, J_TIME, beat_seconds);
        return;
    case J_SPEED: if (sound < SOUND_DRUMS) snd_part_speed(&r->part[sound], 1.0f / (SPEED_BEATS[job_place(job, value)] * beat_seconds)); return;
    case J_BEATS:
        if (sound < SOUND_DRUMS) {
            snd_rig_set(r, sound, SND_BEATS, value);
            snd_rig_tempo(r, r->beat);
            for (uint32_t k = 0; k < SOUND_DRUMS; k++) {
                int32_t moved = s->value[k][J_SPEED];
                if (moved != set_base(s, k, J_SPEED)) snd_part_speed(&r->part[k], 1.0f / (SPEED_BEATS[job_place(J_SPEED, moved)] * r->beat));
                else if (k == sound && r->part[k].patch.beats <= 0.0f) snd_part_speed(&r->part[k], set_sound(s, k)->patch.speed);
            }
        }
        return;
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
    rig_energy(r, s, sound);
    snd_part_tempo(&r->part[sound], r->beat);
    if (s->moves[sound] < SND_MOVED) snd_part_moves(&r->part[sound], s->moves[sound]);
    if (s->wave[sound] < SND_WAVES) snd_part_wave(&r->part[sound], s->wave[sound]);
    rig_apply(r, s, sound, J_DELAY, r->beat);
}
