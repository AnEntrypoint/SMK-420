/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rig.h"

enum { TAPE = 66400, KICK_ALONE = SND_TRACKS };
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static snd_drum_t kit[SND_DRUMS];
static int kit_changed;

static void kit_settles(void)
{
    if (!kit_changed) return;
    snd_drums_kit(&rig.drums, kit);
    for (uint32_t d = 0; d < SND_DRUMS; d++) rig.drums.voice[d].planned = 0;
    kit_changed = 0;
}

typedef struct { const char *name; uint16_t at; uint8_t whole; } field_t;
#define TONE(x) {#x, offsetof(snd_patch_t, tone) + offsetof(snd_tone_t, x), 0}
#define REAL(x) {#x, offsetof(snd_patch_t, x), 0}
#define WHOLE(x) {#x, offsetof(snd_patch_t, x), 1}
#define SHORT(x) {#x, offsetof(snd_patch_t, x), 2}
#define PAIR(x, i, name) {name, offsetof(snd_patch_t, x) + (i) * sizeof(float), 0}
#define JOB(x) {#x, offsetof(snd_drum_t, x), 1}
#define BODY(x) {#x, offsetof(snd_drum_t, x), 0}
static const field_t PATCH[] = {
    TONE(sine), TONE(saw), TONE(pulse), TONE(duty), TONE(sub), TONE(noise), TONE(bite), TONE(open),
    REAL(cutoff), REAL(resonance), REAL(contour), REAL(track), REAL(attack), REAL(decay), REAL(sustain), REAL(release),
    REAL(open_attack), REAL(open_decay), REAL(open_sustain), REAL(detune), REAL(interval), REAL(spread),
    REAL(motion), REAL(speed), REAL(motion_open), REAL(motion_duty), REAL(motion_pitch), REAL(motion_shape), REAL(motion_level),
    REAL(motion_pan), REAL(motion_bite), REAL(motion_width), REAL(ratio), REAL(glide), REAL(push), REAL(level), REAL(full),
    REAL(press), REAL(strike), REAL(puff), REAL(bend), REAL(bend_time), REAL(band),
    REAL(squelch), REAL(squelch_time), REAL(vary), REAL(wander), REAL(wander_speed), REAL(grow), REAL(strum), REAL(uneven),
    REAL(vowel), PAIR(mouth, 0, "mouth_low"), PAIR(mouth, 1, "mouth_high"), PAIR(mouth_to, 0, "mouth_to_low"), PAIR(mouth_to, 1, "mouth_to_high"),
    REAL(mouth_time), REAL(motion_mouth), REAL(beats), REAL(dirt),
    WHOLE(kind), WHOLE(width), WHOLE(mono), WHOLE(sync), WHOLE(restart), WHOLE(sub_down), WHOLE(wave), SHORT(delay)};
static const field_t DRUM[] = {
    BODY(note), BODY(drop), BODY(drop_time), BODY(snap), BODY(hold), BODY(decay), BODY(tone), BODY(push), BODY(click), BODY(ring), BODY(ratio),
    BODY(metal), BODY(noise), BODY(air), BODY(air_width), BODY(air_high), BODY(air_decay), BODY(bursts), BODY(side), BODY(level),
    BODY(follow), BODY(vary), BODY(other_note), BODY(other_decay), BODY(air_attack), BODY(burst_gap), JOB(role)};

static void place(void *to, const field_t *all, size_t count, const char *name, float value)
{
    for (size_t i = 0; i < count; i++) if (!strcmp(all[i].name, name)) {
        if (all[i].whole == 1) *((uint8_t *)to + all[i].at) = (uint8_t)value;
        else if (all[i].whole == 2) { uint16_t short_value = (uint16_t)value; memcpy((char *)to + all[i].at, &short_value, sizeof short_value); }
        else memcpy((char *)to + all[i].at, &value, sizeof value);
        return;
    }
    fprintf(stderr, "no field %s\n", name);
    exit(1);
}

static void act(const char *verb, const char *first, const char *second, const char *third)
{
    int32_t a = atoi(first), b = atoi(second), c = atoi(third);
    if (strcmp(verb, "body") && strcmp(verb, "kit")) kit_settles();
    if (!strcmp(verb, "patch")) {
        snd_patch_t patch = rig.part[a].patch;
        place(&patch, PATCH, sizeof PATCH / sizeof *PATCH, second, (float)atof(third));
        snd_part_sound(&rig.part[a], &patch);
        snd_part_tempo(&rig.part[a], rig.beat);
    } else if (!strcmp(verb, "body")) { place(&kit[a], DRUM, sizeof DRUM / sizeof *DRUM, second, (float)atof(third)); kit_changed = 1; }
    else if (!strcmp(verb, "tempo")) snd_rig_tempo(&rig, (float)a * 1e-6f);
    else if (!strcmp(verb, "sound")) snd_rig_sound(&rig, (uint32_t)a, (uint32_t)b);
    else if (!strcmp(verb, "kit")) { memcpy(kit, SND_KIT[a], sizeof kit); kit_changed = 1; }
    else if (!strcmp(verb, "set")) snd_rig_set(&rig, (uint32_t)a, (uint32_t)b, c);
    else if (!strcmp(verb, "moves")) snd_part_moves(&rig.part[a], (uint32_t)b);
    else if (!strcmp(verb, "shared")) snd_rig_shared(&rig, (uint32_t)a, b);
    else if (!strcmp(verb, "drum")) snd_drum_set(&rig.drums, (uint32_t)a, (uint32_t)b, c);
    else if (!strcmp(verb, "on")) snd_part_on(&rig.part[a], (uint32_t)b, (uint32_t)c);
    else if (!strcmp(verb, "later")) snd_part_on_later(&rig.part[a % 10], (uint32_t)b, (uint32_t)c, SND_LIVE, (uint32_t)a / 10u);
    else if (!strcmp(verb, "off")) snd_part_off(&rig.part[a], (uint32_t)b);
    else if (!strcmp(verb, "spring")) snd_rig_spring(&rig, (uint32_t)a, (uint32_t)b);
    else if (!strcmp(verb, "hit")) snd_rig_hit(&rig, (uint32_t)a, (uint32_t)b);
    else { fprintf(stderr, "unknown %s\n", verb); exit(1); }
}

int main(int count, char **given)
{
    if (count < 3) return 2;
    int only = count > 3 ? atoi(given[3]) : -1;
    FILE *score = fopen(given[1], "r"), *out = fopen(given[2], "wb");
    if (!score || !out) return 2;
    char line[160], verb[16], a[32], b[32], c[32];
    long at, now = 0;
    float left[SND_BLOCK], right[SND_BLOCK], both[2 * SND_BLOCK];
    snd_rig_start(&rig, tape, TAPE, room);
    while (fgets(line, sizeof line, score) && sscanf(line, "%ld %15s %31s %31s %31s", &at, verb, a, b, c) == 5) {
        if (now + SND_BLOCK <= at) kit_settles();
        for (; now + SND_BLOCK <= at; now += SND_BLOCK) {
            snd_rig_block(&rig, left, right, SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) { both[2u * i] = left[i]; both[2u * i + 1u] = right[i]; }
            fwrite(both, sizeof both, 1, out);
        }
        if (!strcmp(verb, "end")) break;
        int hits = !strcmp(verb, "hit"), drum = atoi(a);
        if (only >= 0 && only < 100 && ((!strcmp(verb, "on") && drum != only) || (!strcmp(verb, "later") && drum % 10 != only) || (hits && only != SND_TRACK_DRUMS && drum != SND_KICK && drum != SND_KICK_SHORT))) continue;
        if (only >= 100 && (!strcmp(verb, "on") || !strcmp(verb, "later") || (hits && drum != only - 100))) continue;
        if (only == KICK_ALONE && !strcmp(verb, "shared") && drum == SND_SHARED_RUMBLE) continue;
        act(verb, a, b, c);
        if (only >= 0 && only < SND_TRACK_DRUMS) snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_LEVEL, 0);
    }
    return fclose(out) != 0;
}
