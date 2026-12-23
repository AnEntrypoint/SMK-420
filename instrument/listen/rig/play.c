/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../sound/rig.h"

enum { TAPE = 66400, KICK_ALONE = SND_TRACKS };
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];

static void sample(FILE *out, float value) { fwrite(&value, 4, 1, out); }

static void act(const char *verb, int32_t a, int32_t b, int32_t c)
{
    if (!strcmp(verb, "tempo")) snd_rig_tempo(&rig, (float)a * 1e-6f);
    else if (!strcmp(verb, "sound")) snd_rig_sound(&rig, (uint32_t)a, (uint32_t)b);
    else if (!strcmp(verb, "kit")) snd_rig_kit(&rig, (uint32_t)a);
    else if (!strcmp(verb, "set")) snd_rig_set(&rig, (uint32_t)a, (uint32_t)b, c);
    else if (!strcmp(verb, "shared")) snd_rig_shared(&rig, (uint32_t)a, b);
    else if (!strcmp(verb, "drum")) snd_drum_set(&rig.drums, (uint32_t)a, (uint32_t)b, c);
    else if (!strcmp(verb, "on")) snd_part_on(&rig.part[a], (uint32_t)b, (uint32_t)c);
    else if (!strcmp(verb, "off")) snd_part_off(&rig.part[a], (uint32_t)b);
    else if (!strcmp(verb, "hit")) snd_rig_hit(&rig, (uint32_t)a, (uint32_t)b);
    else { fprintf(stderr, "unknown %s\n", verb); exit(1); }
}

int main(int count, char **given)
{
    if (count < 3) return 2;
    int only = count > 3 ? atoi(given[3]) : -1;
    FILE *score = fopen(given[1], "r"), *out = fopen(given[2], "wb");
    if (!score || !out) return 2;
    char verb[16];
    long at, now = 0;
    int a, b, c;
    static float left[SND_BLOCK], right[SND_BLOCK];
    snd_rig_start(&rig, tape, TAPE, room);
    while (fscanf(score, "%ld %15s %d %d %d", &at, verb, &a, &b, &c) == 5) {
        while (now + SND_BLOCK <= at) {
            snd_rig_block(&rig, left, right, SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) { sample(out, left[i]); sample(out, right[i]); }
            now += SND_BLOCK;
        }
        if (!strcmp(verb, "end")) break;
        if (only >= 0 && ((!strcmp(verb, "on") && a != only) || (!strcmp(verb, "hit") && only != SND_TRACK_DRUMS && a != SND_KICK))) continue;
        if (only == KICK_ALONE && !strcmp(verb, "shared") && a == SND_SHARED_RUMBLE) continue;
        act(verb, a, b, c);
        if (only >= 0 && only < SND_TRACK_DRUMS) snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_LEVEL, 0);
    }
    return fclose(out) != 0;
}
