/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "rig.h"
#include <stdio.h>

enum { TAPE = 66400, CLAP_PLACE = 3 };
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static FILE *file;

static void begin(uint32_t style, const char *folder, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.f32", folder, name);
    file = fopen(path, "wb");
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style);
    snd_rig_kit(&rig, style);
}

static void step_on(float *left, float *right)
{
    for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig, t, SND_BLOCK);
    snd_rig_mix(&rig, left, right, SND_BLOCK);
}

static void rest(uint32_t blocks)
{
    float left[SND_BLOCK], right[SND_BLOCK];
    while (blocks--) step_on(left, right);
}

static void play(uint32_t blocks)
{
    float left[SND_BLOCK], right[SND_BLOCK], both[2 * SND_BLOCK];
    while (blocks--) {
        step_on(left, right);
        for (uint32_t i = 0; i < SND_BLOCK; i++) { both[2 * i] = left[i]; both[2 * i + 1] = right[i]; }
        fwrite(both, sizeof both, 1, file);
    }
}

int main(int count, char **given)
{
    static const uint8_t root[SND_KINDS] = {33, 57, 48, 48}, step[4] = {0, 7, 3, 12};
    const char *folder = count > 1 ? given[1] : ".";
    char name[64];
    for (uint32_t s = 0; s < SND_STYLES; s++) {
        for (uint32_t k = 0; k < SND_KINDS; k++) {
            snprintf(name, sizeof name, "sound-%s", snd_sound(k, s)->name);
            begin(s, folder, name);
            rest(2000);
            for (uint32_t i = 0; i < 4; i++) {
                snd_part_on(&rig.part[k], root[k] + step[i], 70 + 15 * i);
                if (k >= SND_STAB) snd_part_on(&rig.part[k], root[k] + step[i] + 7, 100);
                play(k == SND_PAD ? 700 : 300);
                snd_part_off(&rig.part[k], root[k] + step[i]);
                snd_part_off(&rig.part[k], root[k] + step[i] + 7);
                play(100);
            }
            fclose(file);
        }
        for (uint32_t d = 0; d < SND_DRUMS; d++) {
            if (d == CLAP_PLACE) continue;
            int chance = SND_KIT[s][d].noise > 0.0f || SND_KIT[s][d].click > 0.0f;
            snprintf(name, sizeof name, "%s-%s-%02u", chance ? "hits" : "drum", SND_KIT_NAME[s], (unsigned)d);
            begin(s, folder, name);
            if (chance) rest(2000);
            for (uint32_t i = 0; i < (chance ? 256u : 3u); i++) { snd_rig_hit(&rig, d, chance ? 110 : 60 + 30 * i); play(chance ? 350 : 700); }
            fclose(file);
        }
        for (uint32_t busy = 0; busy < 2; busy++) {
            snprintf(name, sizeof name, "all-%u-%s", (unsigned)busy, SND_KIT_NAME[s]);
            begin(s, folder, name);
            rest(2000);
            for (uint32_t t = 0; busy && t < SND_TRACKS; t++) {
                snd_rig_set(&rig, t, SND_TRACK_REVERB, 11520);
                snd_rig_set(&rig, t, SND_TRACK_DELAY, 11520);
                snd_rig_set(&rig, t, SND_TRACK_DRIVE, 11520);
                snd_rig_set(&rig, t, SND_FILTER, t == SND_BASS ? 5400 : 11000);
                snd_rig_set(&rig, t, SND_TRACK_COLOUR, 11400);
            }
            snd_rig_shared(&rig, SND_SHARED_RUMBLE, busy ? 9000 : 0);
            snd_rig_shared(&rig, SND_SHARED_DUCK, 9000);
            for (uint32_t i = 0; i < 64; i++) {
                for (uint32_t k = 0; k < SND_KINDS; k++) {
                    snd_part_off(&rig.part[k], root[k] + step[(i + 3) % 4]);
                    snd_part_on(&rig.part[k], root[k] + step[i % 4], 100);
                }
                if (busy) for (uint32_t t = 0; t < SND_KINDS; t++) snd_rig_set(&rig, t, SND_SHAPE, (int32_t)(i % 16 * 1000));
                if (i % SND_DRUMS != CLAP_PLACE) snd_rig_hit(&rig, i % SND_DRUMS, 110);
                if (i % 4 == 0) snd_rig_hit(&rig, SND_KICK, 110);
                play(172);
            }
            for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_all_off(&rig.part[k]);
            play(700);
            fclose(file);
        }
    }
    return 0;
}
