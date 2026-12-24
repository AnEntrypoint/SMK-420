/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <string.h>
#include "../../sound/rig.h"
enum { LONGEST_ORDER = 7, ACTS = 7, SWITCH = 6, SHOWN = 6 };
static const uint32_t KEY[3] = {40, 47, 52}, FROM[2] = {SND_LIVE, SND_LOOPS + 3u};
static snd_rig_t rig;
static uint8_t tape[28672];
static int16_t room[SND_REVERB_WORDS];

static int does(snd_part_t *p, uint64_t code, uint32_t length, uint32_t first)
{
    uint32_t down = 0;
    memset(p->voices, 0, sizeof *p->voices * p->count);
    p->held = 0;
    p->patch.mono = first;
    p->patch.glide = 0;
    for (uint32_t i = 0; i < length; i++, code /= ACTS) {
        uint32_t act = code % ACTS;
        if (act == SWITCH) { p->patch.mono ^= 1; continue; }
        if (down >> act & 1u) snd_part_off_from(p, KEY[act % 3u], FROM[act / 3u]);
        else snd_part_on_from(p, KEY[act % 3u], 100, FROM[act / 3u]);
        down ^= 1u << act;
    }
    return !down;
}
static void tells(uint64_t code, uint32_t length, uint32_t first)
{
    printf("%s:", first ? "mono" : "poly");
    for (uint32_t i = 0; i < length; i++, code /= ACTS) {
        uint32_t act = code % ACTS;
        if (act == SWITCH) printf(" SWITCH");
        else printf(" %s%u", act > 2u ? "loop" : "live", KEY[act % 3u]);
    }
    puts(" leaves a voice open");
}

int main(void)
{
    snd_part_t *p = &rig.part[SND_BASS];
    uint32_t orders = 0, open = 0;
    snd_rig_start(&rig, tape, sizeof tape, room);
    for (uint32_t length = 2; length <= LONGEST_ORDER; length++) {
        uint64_t all = 1;
        for (uint32_t i = 0; i < length; i++) all *= ACTS;
        for (uint64_t code = 0; code < all; code++) for (uint32_t first = 0; first < 2u; first++) {
            uint32_t gates = 0;
            if (!does(p, code, length, first)) continue;
            orders++;
            for (uint32_t i = 0; i < p->count; i++) gates += p->voices[i].gate;
            if (gates && open++ < SHOWN) tells(code, length, first);
        }
    }
    printf("%s VOICE: %u orders with every key let go, %u leave a voice open\n", open ? "OPEN  " : "ok    ", orders, open);
    return open != 0;
}
