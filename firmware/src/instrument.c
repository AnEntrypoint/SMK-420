/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "../../instrument/sound/rig.h"

enum { TAPE_BYTES = 66400 };
enum { COST_LEAD, COST_STAB, COST_PAD, COST_BASS, COST_DRUMS, COST_WAIT, COST_MIX, COST_WHOLE, COSTS };
_Static_assert(CTL == SND_BLOCK, "one block size");

static snd_rig_t rig __attribute__((section(".pool"), aligned(32)));
static uint8_t rig_tape[TAPE_BYTES] __attribute__((section(".pool"), aligned(4)));
static int16_t rig_room[SND_REVERB_WORDS] __attribute__((section(".pool"), aligned(4)));
static float rig_left[SND_BLOCK], rig_right[SND_BLOCK], rig_master;
static float rig_beats;
static uint8_t rig_ready;
#define RIG_TEMPO 124.0f
#define CHIP_RATE (24000000.0f / 544.0f)
volatile struct { uint32_t blocks, most[COSTS], sum[COSTS]; } instrument_cost __attribute__((used));

static void cost_add(uint32_t which, uint32_t since)
{
    uint32_t took = fm1_ticks() - since;
    instrument_cost.sum[which] += took;
    if (took > instrument_cost.most[which]) instrument_cost.most[which] = took;
}

static void instrument_start(void)
{
    snd_rig_start(&rig, rig_tape, TAPE_BYTES, rig_room);
    rig_ready = 1;
}

static void instrument_note(uint32_t channel, uint32_t note, uint32_t velocity)
{
    if (channel < SND_KINDS) {
        if (velocity) snd_part_on(&rig.part[channel], note, velocity);
        else snd_part_off(&rig.part[channel], note);
    } else if (channel == SND_TRACK_DRUMS && velocity && note >= 36u && note < 36u + SND_DRUMS) snd_rig_hit(&rig, note - 36u, velocity);
}

static void instrument_events(void)
{
    static uint64_t keys_were;
    for (uint32_t left = 64; left && mi_r != mi_w; left--) {
        uint32_t packet = midi_in_q[mi_r % MQ], status = packet >> 8 & 255u, note = packet >> 16 & 127u, value = packet >> 24 & 127u;
        RING_PUBLISH();
        mi_r++;
        if ((status & 0xE0u) == 0x80u) instrument_note(status & 15u, note, (status & 0x10u) ? value : 0u);
        else if ((status & 0xF0u) == 0xB0u && (status & 15u) < SND_TRACKS) {
            if (note == 91u) snd_rig_set(&rig, status & 15u, SND_TRACK_REVERB, (int32_t)value << 7);
            if (note == 93u) snd_rig_set(&rig, status & 15u, SND_TRACK_DELAY, (int32_t)value << 7);
            if (note == 74u) snd_rig_set(&rig, status & 15u, SND_FILTER, (int32_t)value << 7);
            if (note == 71u) snd_rig_set(&rig, status & 15u, SND_RESONANCE, (int32_t)value << 7);
            if (note == 75u) snd_rig_set(&rig, status & 15u, SND_TRACK_DRIVE, (int32_t)value << 7);
        }
    }
    if (midi_in_overflow) {
        for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_all_off(&rig.part[k]);
        mi_r = mi_w;
        midi_in_overflow = 0;
    }
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    uint64_t keys = fm1_in.keys;
    fm1_icfg_set(ie);
    for (uint64_t moved = keys ^ keys_were; moved; moved &= moved - 1u) {
        uint32_t k = (uint32_t)moved ? (uint32_t)__builtin_ctz((uint32_t)moved) : 32u + (uint32_t)__builtin_ctz((uint32_t)(moved >> 32));
        uint32_t velocity = keys >> k & 1u ? fm1_in.key_vel[k] : 0u;
        if (k < SND_DRUMS) { if (velocity) snd_rig_hit(&rig, k, velocity); }
        else instrument_note(SND_BASS, 24u + k, velocity);
    }
    keys_were = keys;
}

static void rig_track(uint32_t t)
{
    static const uint8_t COST_OF[SND_TRACKS] = {[SND_BASS] = COST_BASS, [SND_LEAD] = COST_LEAD, [SND_STAB] = COST_STAB, [SND_PAD] = COST_PAD, [SND_TRACK_DRUMS] = COST_DRUMS};
    uint32_t since = fm1_ticks();
    snd_rig_track(&rig, t, SND_BLOCK);
    cost_add(COST_OF[t], since);
}

static const uint8_t FAR_HALF[3] = {SND_PAD, SND_BASS, SND_LEAD};

static void instrument_far(void *context)
{
    (void)context;
    for (uint32_t i = 0; i < 3u; i++) rig_track(FAR_HALF[i]);
}

static void instrument_block(int32_t *out, uint32_t n)
{
    if (!rig_ready) { memset(out, 0, 2u * n * sizeof *out); return; }
    uint32_t whole = fm1_ticks(), since;
    instrument_events();
    rig_beats += (float)SND_BLOCK * (RIG_TEMPO / 60.0f / CHIP_RATE);
    if (rig_beats >= 1024.0f) rig_beats -= 1024.0f;
    snd_rig_clock(&rig, rig_beats);
    int far = audio_worker_submit(instrument_far, 0);
    rig_track(SND_TRACK_DRUMS);
    rig_track(SND_STAB);
    since = fm1_ticks();
    if (far) (void)audio_worker_join();
    else instrument_far(0);
    cost_add(COST_WAIT, since);
    since = fm1_ticks();
    snd_rig_mix(&rig, rig_left, rig_right, n);
    cost_add(COST_MIX, since);
    float target = (float)song.master_q12 * (8388352.0f / 4096.0f), step = (target - rig_master) * (1.0f / (float)SND_BLOCK), gain = rig_master;
    for (uint32_t i = 0; i < n; i++) {
        gain += step;
        out[2u * i] = (int32_t)(rig_left[i] * gain);
        out[2u * i + 1u] = (int32_t)(rig_right[i] * gain);
    }
    rig_master = target;
    cost_add(COST_WHOLE, whole);
    instrument_cost.blocks++;
}
