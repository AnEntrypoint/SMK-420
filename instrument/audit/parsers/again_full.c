/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "../../controls/instrument.h"
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400], sounds[128], status, data[2], have;
static int16_t room[SND_REVERB_WORDS];
static uint32_t frames, struck;

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)ports; (void)tick;
    if (byte >= 0xF8u) return;
    if (byte & 0x80u) { status = byte; have = 0; return; }
    data[have++] = byte;
    if (have < 2u) return;
    have = 0;
    if ((status & 0xF0u) == 0x90u && data[1]) { sounds[data[0]] = 1; struck++; }
    else if ((status & 0xE0u) == 0x80u) sounds[data[0]] = 0;
}
static void turns(uint32_t n) { for (; n; n--) { frames += SND_BLOCK; instrument_run(&in, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK); } }

int main(void)
{
    uint32_t wrong = 0;
    for (uint32_t part = 0; part < SND_KINDS + 1u; part++) for (uint32_t many = 1; many <= AGAIN_COUNT; many++) {
        uint32_t goes = part == SND_KINDS ? (uint32_t)KO_PART : part, held = 0;
        frames = have = struck = 0;
        memset(sounds, 0, sizeof sounds);
        snd_rig_start(&rig, tape, sizeof tape, room);
        instrument_begin(&in, &rig, sent, 0);
        turns(8);
        for (uint32_t n = 0; n < many; n++) played(&in, instrument_tick(&in), goes, 40u + n, 100);
        turns(8);
        for (uint32_t n = 0; n < many; n++) played(&in, instrument_tick(&in), goes, 40u + n, 0);
        in.now.value[0][J_ROLL] = (int16_t)place_value(J_ROLL, 1);
        turns(3000);
        in.now.value[0][J_ROLL] = (int16_t)place_value(J_ROLL, 0);
        turns(3000);
        for (uint32_t n = 0; n < 128u; n++) held += sounds[n];
        for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) held += rig.part[s].voices[v].gate;
        if (goes == KO_PART && struck <= many) { wrong++; printf("OPEN   AGAIN: %u notes come again\n", many); }
        if (held && !wrong++) printf("OPEN   AGAIN: %u notes at once in part %u, repeated, %u sound on for ever\n", many, goes, held);
    }
    printf("%u wrong\n", wrong);
    return wrong != 0;
}
