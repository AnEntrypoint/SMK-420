/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "../../controls/instrument.h"
#include <stdio.h>
#include <stdlib.h>

static snd_rig_t rig;
static set_t set;
static uint8_t tape[28672];
static int16_t room[SND_REVERB_WORDS];

static void play(uint32_t frames)
{
    float left[SND_BLOCK], right[SND_BLOCK], both[2 * SND_BLOCK];
    for (uint32_t at = 0; at < frames; at += SND_BLOCK) {
        snd_rig_block(&rig, left, right, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) { both[2 * i] = left[i]; both[2 * i + 1] = right[i]; }
        fwrite(both, sizeof both, 1, stdout);
    }
}

int main(int count, char **given)
{
    if (count != 5) return 1;
    uint32_t number = (uint32_t)atoi(given[1]), note = (uint32_t)atoi(given[2]), hold = (uint32_t)atoi(given[3]) * 44u;
    const snd_sound_t *at = snd_sound_numbered(number);
    snd_rig_start(&rig, tape, sizeof tape, room);
    set_make(&set, 0);
    set.value[0][J_ENERGY] = (int16_t)atoi(given[4]);
    if (at) {
        uint32_t k = at->patch.kind;
        set.value[k][J_SOUND] = (int16_t)number;
        set_fresh(&set, k);
        rig_sound(&rig, &set, k);
        play(4096);
        for (uint32_t t = 0; t < 2u; t++) {
            snd_part_on(&rig.part[k], note, t ? 75 : 110);
            play(hold);
            snd_part_off(&rig.part[k], note);
            play(22050);
        }
    }
    return !at;
}
