/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define RES_OK() 1
#define MIDI_TICKS_PER_MS 24000u
#define MIDI_TIME_NOW() (fm1_ms * MIDI_TICKS_PER_MS)
#include "fm1_ble.h"
static volatile uint32_t fm1_ms;
static uint32_t radio_starts;
static uint32_t fm1_icfg(void) { return 0; }
static void fm1_irq_off(void) {}
static void fm1_icfg_set(uint32_t was) { (void)was; }
static int midi_enqueue(uint32_t packet, uint32_t source) { (void)packet; (void)source; return 1; }
static uint32_t midi_in_time[64], mi_w;
#define MQ 64u
static int mel_ble_flash_read(void *context, uint32_t from, uint8_t *to, uint32_t n) { (void)context; (void)from; memset(to, 0xFF, n); return 1; }
struct ble_rf_trims;
static void mel_ble_radio_start(const struct ble_rf_trims *trims) { (void)trims; radio_starts++; }
static void fm1_ble_crumb_boot(void) {}
static void str_cpy(char *to, const char *from, uint32_t room) { snprintf(to, room, "%s", from); }
#include "../firmware/src/midi_ble.h"
#include "../firmware/src/midi_ble.c"

static uint32_t note(uint32_t n) { return 9u | 0x90u << 8 | n << 16 | 100u << 24; }

static void fresh(void)
{
    memset(&mb, 0, sizeof mb);
    memset(&mb_saved, 0, sizeof mb_saved);
    mb.started = mb.on = 1;
    mb.ln[0].ready = 1;
}

static void once_and_in_order(void)
{
    uint32_t packet, ms, sent = 0, taken = 0, refused = 0;
    fresh();
    while (taken < 4u * MBQ) {
        uint32_t full = sent < 4u * MBQ && !mel_ble_room();
        if (full) refused++;
        else if (sent < 4u * MBQ) { assert(mel_ble_emit(note(sent & 127u))); sent++; }
        if (sent < 4u * MBQ && sent % 3u && !full) continue;
        assert(ble_app_midi_peek(&packet, &ms) && packet == note(taken & 127u));
        assert(ble_app_midi_peek(&packet, &ms) && packet == note(taken & 127u));
        ble_app_midi_pop();
        taken++;
    }
    assert(refused && sent == taken && !ble_app_midi_peek(&packet, &ms));
    puts("full, refused, tried again: every message once and in order");
}

static void clock_first(void)
{
    uint32_t packet, ms, pulse = 15u | 0xF8u << 8, start = 15u | 0xFAu << 8;
    fresh();
    assert(mel_ble_emit(note(60)) && mel_ble_emit(note(61)));
    mel_ble_sync(pulse, 1);
    assert(ble_app_midi_peek(&packet, &ms) && packet == pulse);
    mel_ble_sync(start, 0);
    ble_app_midi_pop();
    assert(ble_app_midi_peek(&packet, &ms) && packet == start); ble_app_midi_pop();
    assert(ble_app_midi_peek(&packet, &ms) && packet == note(60));
    mel_ble_sync(pulse, 1);
    ble_app_midi_pop();
    assert(ble_app_midi_peek(&packet, &ms) && packet == pulse); ble_app_midi_pop();
    assert(ble_app_midi_peek(&packet, &ms) && packet == note(61)); ble_app_midi_pop();
    assert(!ble_app_midi_peek(&packet, &ms));
    for (uint32_t n = 0; n < 3u * MBRT; n++) mel_ble_sync(pulse, 1);
    mel_ble_sync(start, 0);
    uint32_t starts = 0;
    while (ble_app_midi_peek(&packet, &ms)) { starts += packet == start; ble_app_midi_pop(); }
    assert(starts == 1);
    puts("clock and start go ahead of waiting notes, start also behind a jam of pulses");
}

static void no_calibration_no_radio(void)
{
    fresh();
    mb.started = mb.on = 0;
    radio_starts = 0;
    assert(!mel_ble_set(1) && !mb.started && !mb.on && !radio_starts);
    mb.cal = 1;
    (void)mel_ble_set(1);
    assert(mb.started && mb.on && radio_starts == 1);
    puts("no calibration, no radio");
}

int main(void)
{
    once_and_in_order();
    clock_first();
    no_calibration_no_radio();
    return 0;
}
