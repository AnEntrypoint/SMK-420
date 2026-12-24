/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define SND_FENCE() __asm__ volatile("csync" ::: "memory")
#define SND_LOAD(at) (*(at))
#define SND_STORE(at, value) (*(at) = (value))
#include "../jobs.h"

enum { TAPE = 66400 };
static snd_rig_t rig;
static snd_jobs_t jobs;
static snd_own_t own[2];
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static float left[SND_BLOCK], right[SND_BLOCK];
static const uint8_t CHORD[SND_KINDS][5] = {[SND_BASS] = {36}, [SND_LEAD] = {67}, [SND_STAB] = {60, 63, 67, 70}, [SND_PAD] = {48, 55, 60, 63, 67}};

void *memset(void *to, int value, unsigned long bytes)
{
    uint8_t *at = to;
    if (!((uintptr_t)to & 3u)) for (uint32_t *word = to, all = (uint8_t)value * 0x01010101u; bytes >= 4u; bytes -= 4u, at += 4) *word++ = all;
    while (bytes--) *at++ = (uint8_t)value;
    return to;
}

void *memcpy(void *to, const void *from, unsigned long bytes)
{
    uint8_t *at = to;
    const uint8_t *take = from;
    if (!(((uintptr_t)to | (uintptr_t)from) & 3u)) {
        uint32_t *word = to;
        const uint32_t *other = from;
        for (; bytes >= 4u; bytes -= 4u, at += 4, take += 4) *word++ = *other++;
    }
    while (bytes--) *at++ = *take++;
    return to;
}

void bench_busy(uint32_t busy)
{
    if (busy) for (uint32_t t = 0; t < SND_TRACKS; t++) {
        snd_rig_set(&rig, t, SND_TRACK_REVERB, 11520);
        snd_rig_set(&rig, t, SND_TRACK_DELAY, 11520);
        snd_rig_set(&rig, t, SND_TRACK_DRIVE, 11520);
        if (busy > 1) { snd_rig_set(&rig, t, SND_FILTER, SND_TOP); snd_rig_set(&rig, t, SND_TRACK_COLOUR, 5000); }
    }
}

void bench_brighter(void) { for (uint32_t k = 0; k < SND_KINDS; k++) { rig.part[k].patch.cutoff += 36.0f; rig.part[k].anew = 1; } }
void bench_strike(uint32_t k) { for (uint32_t i = 0; i < 5; i++) if (CHORD[k][i]) { snd_part_off_from(&rig.part[k], CHORD[k][i], SND_LOOPS + 1u); snd_part_on_from(&rig.part[k], CHORD[k][i], 110, SND_LOOPS + 1u); } }

void bench_setup(uint32_t style, uint32_t busy)
{
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style);
    snd_rig_kit(&rig, style);
    bench_busy(busy);
    snd_rig_shared(&rig, SND_SHARED_RUMBLE, 9000);
    snd_rig_shared(&rig, SND_SHARED_DUCK, 9000);
}

void bench_fields(uint32_t which)
{
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        snd_patch_t *p = &rig.part[k].patch;
        if (which & 1u) { p->press = 0.6f; p->strike = 1.0f; p->puff = 0.8f; p->bend = -3.0f; p->bend_time = 0.05f; }
        if (which & 2u) p->band = 0.6f;
        if (which & 4u) { p->squelch = 0.5f; p->squelch_time = 0.2f; }
        if (which & 8u) { p->vary = 0.5f; p->wander = 5.0f; p->wander_speed = 2.0f; p->grow = 0.5f; }
        if (which & 32u) for (uint32_t w = 0; w < SND_OWN_COUNT; w++) snd_rig_own(&rig, 1, w, 11000);
        if (which & 16u) { p->vowel = 1.0f; p->mouth[0] = 76.5f; p->mouth[1] = 90.2f; p->mouth_to[0] = 72.9f; p->mouth_to[1] = 86.1f; p->mouth_time = 0.3f; }
    }
}

void bench_drums(uint32_t drums) { for (uint32_t d = 0; d < drums; d++) snd_rig_hit(&rig, d, 110); }

void bench_notes(uint32_t drums)
{
    for (uint32_t k = 0; k < SND_KINDS; k++) bench_strike(k);
    bench_drums(drums);
}

void bench_kit(uint32_t style) { snd_rig_kit(&rig, style); }
void bench_sounds(uint32_t style) { for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style); }

void bench_track(uint32_t track) { snd_rig_track(&rig, track, SND_BLOCK); }
void bench_effects(void) { snd_rig_effects(&rig, SND_BLOCK); }
void bench_mix(void) { snd_rig_mix_apart(&rig, left, right, SND_BLOCK); }
void bench_begin(void) { snd_rig_crowd(&rig); snd_jobs_start(&jobs); own[0] = own[1] = (snd_own_t){0}; }
uint32_t bench_take(uint32_t core) { return snd_jobs_take(&jobs, &own[core], core); }
void bench_job(uint32_t job, uint32_t core) { snd_job_run(&rig, job, core); }
void bench_did(uint32_t core, uint32_t job) { snd_jobs_did(&jobs, &own[core], core, job); }
void bench_shape(uint32_t slots, uint32_t each) { for (uint32_t s = 0; s < slots; s++) for (uint32_t k = 0; k < SND_SHAPES; k++) snd_rig_shape(&rig, s, k, (each > 255u ? s % SND_SHAPES == k : each >> k & 1u) ? 9000 : 0); }
void bench_shapes(uint32_t slots, uint32_t at) { for (uint32_t s = 0; s < slots; s++) snd_rig_shape_step(&rig, s, (float)(at * 7u % 15360u), 15360.0f, 1.3932f); }
uint32_t bench_size(void) { return sizeof rig; }
