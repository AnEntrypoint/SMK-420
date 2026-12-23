/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CTL 32u
#define FS 44100u
#define MQ 64u
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static uint32_t stub_ticks, midi_in_q[MQ];
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t midi_in_overflow, midi_usb_lost, midi_ble_lost;
static volatile uint8_t midi_in_source[MQ];
static struct { volatile uint64_t keys; uint8_t key_vel[37]; } fm1_in;
static struct { int32_t master_q12; } song = {2048};
static uint32_t fm1_ticks(void) { return stub_ticks; }
static uint32_t fm1_icfg(void) { return 0; }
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
    midi_in_source[mi_w % MQ] = 1;
    midi_in_q[mi_w % MQ] = status >> 4 | status << 8 | a << 16 | b << 24;
    mi_w++;
}
static float stub_play(uint32_t blocks)
{
    int32_t out[2 * CTL];
    float most = 0;
    for (uint32_t i = 0; i < blocks; i++) {
        instrument_block(out, CTL);
        for (uint32_t k = 0; k < 2 * CTL; k++) { float a = fabsf((float)out[k] / 8388608.0f); if (a > most) most = a; }
    }
    return most;
}
