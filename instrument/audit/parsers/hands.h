/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include "../../controls/instrument.h"
#include "store_stub.h"
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t frames, wrong;
static writer_t writer;
static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static void turn(void)
{
    frames += SND_BLOCK;
    instrument_run(&in, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK);
    if (in.store.state == STORE_WRITES) store_writes(&in, &STUB_FLASH, &writer);
    if (in.bring.state == BRING_ASKED) bring_reads(&in, &STUB_FLASH);
}
static void wait(uint32_t ms) { for (uint32_t n = ms * 44u / SND_BLOCK + 1u; n; n--) turn(); }
static void power_on(void)
{
    frames = 0;
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    places_find(&in.places, &STUB_FLASH);
    wait(50);
}
static void stores(void)
{
    in.store.what = 0;
    in.store.place = 1;
    in.store.state = STORE_WRITES;
    for (uint32_t n = 0; n < 4000u && in.store.state == STORE_WRITES; n++) turn();
}
static void loads(void) { bring_asks(&in, 1); for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn(); }
static void press(uint32_t button) { instrument_button(&in, button, 1); }
static void let(uint32_t button) { instrument_button(&in, button, 0); }
static void one_loop(void)
{
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    instrument_pad(&in, 0, 100); wait(20); instrument_pad(&in, 0, 0);
    for (uint32_t n = 0; n < 4u; n++) { instrument_key(&in, 20, 100); wait(200); instrument_key(&in, 20, 0); wait(250); }
    instrument_pad(&in, 0, 100); wait(20); instrument_pad(&in, 0, 0);
    wait(700);
    in.picked = 0;
}
static void told(const char *what, int right) { printf("%s HANDS: %s\n", right ? "ok    " : "OPEN  ", what); wrong += !right; }
