/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "voice.h"
#include "rig.h"

enum { TAPE = 66400, HEARD = 2 * (SND_TRACKS + 1) };
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
float heard[HEARD][SND_BLOCK];
static uint32_t block, chance, apart;

#ifndef HOST
void *memset(void *to, int value, unsigned long bytes) { uint8_t *at = to; while (bytes--) *at++ = (uint8_t)value; return to; }
void *memcpy(void *to, const void *from, unsigned long bytes) { uint8_t *at = to; const uint8_t *take = from; while (bytes--) *at++ = *take++; return to; }
#endif

static uint32_t dice(void) { chance ^= chance << 13; chance ^= chance >> 17; chance ^= chance << 5; return chance; }

#if defined ONE_PAGE
static void hear(uint32_t t, float *left, float *right) { for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = rig.bus[t].left[i]; right[i] = rig.bus[t].right[i]; } }
#elif defined FULL_RATE
static void hear(uint32_t t, float *left, float *right) { const snd_pair_t *bus = &snd_rig_front(&rig)->bus[t]; for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = bus->left[i]; right[i] = bus->right[i]; } }
#else
static void hear(uint32_t t, float *left, float *right) { snd_rig_heard(&rig, t, left, right); }
#endif

void scene_start(uint32_t given)
{
    uint32_t style = given & 7u;
    apart = given >> 3;
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style);
    snd_rig_kit(&rig, style);
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 8000); snd_rig_set(&rig, t, SND_TRACK_DELAY, 8000); }
    snd_rig_shared(&rig, SND_SHARED_RUMBLE, 6000);
    snd_rig_shared(&rig, SND_SHARED_DUCK, 9000);
    block = 0;
    chance = 99u + style;
}

void scene_block(void)
{
    if (!(block % 60u)) {
        uint32_t kind = dice() % SND_KINDS;
        uint32_t ends = dice() % SND_KINDS, note = dice() % 36u, velocity = 40u + dice() % 88u, drum = dice() % SND_DRUMS, hard = 40u + dice() % 88u;
        uint32_t track = dice() % SND_TRACKS, control = dice() % SND_TRACK_CONTROLS, value = dice() & 16383u;
        snd_part_all_off(&rig.part[ends]);
        snd_part_on(&rig.part[kind], (kind == SND_BASS ? 28u : 48u) + note, velocity);
        snd_rig_hit(&rig, drum, hard);
        snd_rig_set(&rig, track, control, (int32_t)value);
    }
    block++;
    if (apart) snd_rig_effects(&rig, SND_BLOCK);
    for (uint32_t t = 0; t < SND_TRACKS; t++) {
        snd_rig_track(&rig, t, SND_BLOCK);
        hear(t, heard[2 * t], heard[2 * t + 1]);
    }
    if (apart) snd_rig_mix_apart(&rig, heard[2 * SND_TRACKS], heard[2 * SND_TRACKS + 1], SND_BLOCK);
    else snd_rig_mix(&rig, heard[2 * SND_TRACKS], heard[2 * SND_TRACKS + 1], SND_BLOCK);
}

#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
int main(int count, char **given)
{
    if (count < 4) return 2;
    FILE *out = fopen(given[3], "wb");
    if (!out) return 2;
    scene_start((uint32_t)atoi(given[1]));
    for (int i = 0; i < atoi(given[2]); i++) { scene_block(); fwrite(heard, sizeof heard, 1, out); }
    return fclose(out) != 0;
}
#endif
