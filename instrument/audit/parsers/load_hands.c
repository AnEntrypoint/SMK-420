/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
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
static void plays_phrase(uint32_t low, uint32_t notes)
{
    instrument_button(&in, PATCH, 1);
    wait(400);
    instrument_key(&in, LOW_B, 100);
    for (uint32_t n = 0; n < notes; n++) { instrument_key(&in, low + 2u * n, 100); wait(80); instrument_key(&in, low + 2u * n, 0); wait(80); }
}
static void ends_phrase(void) { instrument_key(&in, LOW_B, 0); instrument_button(&in, PATCH, 0); wait(20); }
static void stores(void)
{
    in.store.what = 0;
    in.store.place = 1;
    in.store.state = STORE_WRITES;
    for (uint32_t n = 0; n < 4000u && in.store.state == STORE_WRITES; n++) turn();
}
static int same(const phrase_t *a, const phrase_t *b) { return a->count == b->count && a->sound == b->sound && !memcmp(a->note, b->note, a->count * sizeof *a->note); }
static void told(const char *what, int right) { printf("%s HANDS: %s\n", right ? "ok    " : "OPEN  ", what); wrong += !right; }

int main(void)
{
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    plays_phrase(20, 3);
    ends_phrase();
    phrase_t kept = in.phrase;
    told("a phrase of three notes", kept.count == 3u);
    stores();
    power_on();
    told("a set is stored", in.places.place[1].holds == HOLDS_SET);
    bring_asks(&in, 1);
    for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
    told("it comes back with its phrase", same(&in.phrase, &kept));
    uint32_t lost = 0, blocks = 0;
    for (uint32_t after = 0; after < 40u; after++) {
        power_on();
        instrument_button(&in, PATCH, 1);
        wait(400);
        bring_asks(&in, 1);
        uint32_t n = 0;
        for (; n < after && in.bring.state != BRING_NONE; n++) turn();
        if (in.bring.state == BRING_NONE) break;
        uint32_t state = in.bring.state;
        instrument_key(&in, LOW_B, 100);
        for (uint32_t k = 0; k < 4000u && in.bring.state != BRING_NONE; k++) turn();
        int right = same(&in.phrase, &kept);
        if (!right) printf("LOW_B pressed %u blocks into the load, state %u: %u notes there, %u stored\n", after, state, in.phrase.count, kept.count);
        lost += !right && state != BRING_LINES;
        blocks++;
        ends_phrase();
    }
    printf("%u of %u blocks\n", lost, blocks);
    told("a phrase begun while a set loads does not cost the set its own", !lost);
    power_on();
    plays_phrase(24, 2);
    bring_asks(&in, 1);
    for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
    int there = same(&in.phrase, &kept);
    in.now.sound = SOUND_PAD;
    ends_phrase();
    printf("%u notes for sound %u, stored %u for sound %u\n", in.phrase.count, in.phrase.sound, kept.count, kept.sound);
    told("LOW B let go after the load leaves the phrase of the set alone", there && same(&in.phrase, &kept));
    power_on();
    plays_phrase(20, 3);
    ends_phrase();
    plays_phrase(24, 2);
    instrument_button(&in, PATCH, 0);
    undo(&in);
    phrase_t back = in.phrase;
    ends_phrase();
    printf("%u notes after one step back, %u after letting go\n", back.count, in.phrase.count);
    told("one step back while LOW B is held stays", same(&in.phrase, &back));
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    instrument_pad(&in, 0, 100); wait(20); instrument_pad(&in, 0, 0);
    for (uint32_t n = 0; n < 4u; n++) { instrument_key(&in, 20, 100); wait(200); instrument_key(&in, 20, 0); wait(250); }
    instrument_pad(&in, 0, 100); wait(20); instrument_pad(&in, 0, 0);
    wait(200);
    told("a loop plays at its own speed", loop_full(&in.loops.loop[0]) && !in.loops.loop[0].speed);
    stores();
    instrument_button(&in, GLOBE, 1);
    wait(400);
    instrument_key(&in, LOW_F, 100);
    told("GLOBE F plays it twice as fast", in.loops.loop[0].speed == 1);
    bring_asks(&in, 1);
    for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
    int8_t came = in.loops.loop[0].speed;
    instrument_key(&in, LOW_F, 0);
    instrument_button(&in, GLOBE, 0);
    wait(20);
    printf("speed %d stored, %d after the load, %d after letting go\n", 0, came, in.loops.loop[0].speed);
    told("F let go after a load leaves the speed that was stored", !in.loops.loop[0].speed);
    memset(stub_chip, 0xFF, sizeof stub_chip);
    in.loops.loop[0].speed = 2;
    instrument_button(&in, GLOBE, 1);
    wait(400);
    instrument_key(&in, LOW_F, 100);
    printf("stored at speed %d\n", in.loops.loop[0].speed);
    stores();
    instrument_key(&in, LOW_F, 0);
    instrument_button(&in, GLOBE, 0);
    power_on();
    bring_asks(&in, 1);
    for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
    told("a set stored while F is held can be loaded", in.notice == SAYS_LOADED);
    return wrong != 0;
}
