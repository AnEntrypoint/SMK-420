/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CTL 32u
#define FS 44100u
#define MQ 64u
#define MIQ 128u
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static uint32_t stub_ticks, midi_in_q[MIQ];
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t midi_in_overflow, midi_usb_lost, midi_ble_lost;
static volatile uint8_t midi_in_source[MIQ];
static struct { volatile uint64_t keys; volatile uint32_t buttons; uint8_t key_vel[37]; uint32_t adc_ok; uint16_t fad_raw[8], wheel[2]; uint8_t fader[8]; uint16_t pedal; } fm1_in;
static volatile uint32_t fm1_ms;
static int32_t smk_turned[8];
static const int8_t SMK_PK_NONE[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static const int8_t *volatile smk_pad_key;
static int32_t smk_pad_take(void) { return -1; }
static struct { uint8_t asks; } question;
#define RTQ 16u
static uint32_t midi_rt_q[RTQ];
static volatile uint32_t rt_w, rt_r;
static uint32_t midi_out_q[MQ];
static volatile uint32_t mo_w, mo_r;
#define BLE_LINKS 2
#define MBQ 64u
struct mb_link { volatile uint8_t ready; volatile uint32_t tw, tr; };
static struct { volatile uint8_t on; struct mb_link ln[BLE_LINKS]; } mb;
static int mel_ble_emit_to(uint32_t packet, uint32_t links) { (void)packet; (void)links; return 1; }
static uint8_t stub_cable;
static int usb_midi_out_ready(void) { return stub_cable; }
static volatile uint8_t midi_usb_deaf;
static void mel_ble_sync(uint32_t packet, uint32_t pulse) { (void)packet; (void)pulse; }
static int uart_free = 1, uart_sent;
static uint8_t uart_last;
#define SMO_TX_DONE() uart_free
#define SMO_TX_PUT(b) (uart_last = (b), uart_sent = 1)
#include "../../../firmware/src/smk_midi_out.h"
static uint32_t fm1_ticks(void) { return stub_ticks; }
static uint32_t fm1_icfg(void) { return 0; }
#define FM1_TICKS_PER_US 24u
static struct { volatile uint32_t count; } fm1_core1_fault;
static void fm1_aw_fence(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
static void fm1_aw_relax(void) { sched_yield(); }
static void fm1_irq_off(void) {}
static void fm1_icfg_set(uint32_t was) { (void)was; }
#define AW_WORD uint32_t
#define AW_LOAD(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define AW_STORE(p, v) __atomic_store_n(p, v, __ATOMIC_RELEASE)
#define AW_TICKS() 0u
#define AW_TIMEOUT_TICKS 1u
#define AW_RAM_LOOP static
#define AW_IDLE() ((void)0)
#include "../../../firmware/src/audio_worker.h"
#include "../../../firmware/src/instrument.c"
static void *stub_core(void *unused) { (void)unused; audio_worker_loop(); return 0; }
static void stub_two_cores(void)
{
    pthread_t core;
    pthread_create(&core, 0, stub_core, 0);
    while (!AW_LOAD(&audio_worker.ready)) ;
    audio_worker_online = 1;
}
static void stub_send(uint32_t status, uint32_t a, uint32_t b)
{
    stub_cable = 1;
    midi_in_source[mi_w % MIQ] = 1;
    midi_in_q[mi_w % MIQ] = status >> 4 | status << 8 | a << 16 | b << 24;
    mi_w++;
}
static float stub_play(uint32_t blocks)
{
    int32_t out[2 * CTL];
    float most = 0;
    for (uint32_t i = 0; i < blocks; i++) {
        static uint32_t frames;
        fm1_ms += (frames += CTL * 1000u) / FS;
        frames %= FS;
        instrument_block(out, CTL);
        mo_r = mo_w;
        rt_r = rt_w;
        for (uint32_t k = 0; k < 2 * CTL; k++) { float a = fabsf((float)out[k] / 8388608.0f); if (a > most) most = a; }
    }
    return most;
}
