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
void bench_moves(uint32_t at);
void bench_shared(uint32_t which);
void bench_loops_play(uint32_t drums);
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

static void bench_choose(uint32_t k, uint32_t style)
{
    uint32_t of = 0;
    for (uint32_t i = 0; i < SND_SOUNDS; i++) of += SND_SOUND[i].patch.kind == k;
    style %= of;
    for (uint32_t i = 0; i < SND_SOUNDS; i++) if (SND_SOUND[i].patch.kind == k && !style--) { snd_part_sound(&rig.part[k], &SND_SOUND[i].patch); snd_part_tempo(&rig.part[k], rig.beat); return; }
}

void bench_setup(uint32_t style, uint32_t busy)
{
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) bench_choose(k, style);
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
        if (which & 64u) p->dirt = 0.6f;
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
void bench_sounds(uint32_t style) { for (uint32_t k = 0; k < SND_KINDS; k++) bench_choose(k, style); }
void bench_spring(uint32_t on) { snd_rig_shared(&rig, SND_SHARED_SPRING, (int32_t)on); }
void bench_beside(uint32_t microseconds) { snd_rig_beside(&rig, microseconds); }

void bench_track(uint32_t track) { snd_rig_track(&rig, track, SND_BLOCK); }
void bench_effects(void) { snd_rig_effects(&rig, SND_BLOCK); }
void bench_mix(void) { snd_rig_mix_apart(&rig, left, right, SND_BLOCK); }
void bench_early(void) { snd_rig_early(&rig, 1); snd_jobs_early(&jobs); own[0] = own[1] = (snd_own_t){0}; }
void bench_begin(void) { snd_rig_crowd(&rig); snd_jobs_go(&jobs); }
uint32_t bench_take(uint32_t core) { return snd_jobs_take(&jobs, &own[core], core); }
void bench_job(uint32_t job, uint32_t core) { snd_job_run(&rig, job, core); }
void bench_did(uint32_t core, uint32_t job) { snd_jobs_did(&jobs, &own[core], core, job); }
void bench_shape(uint32_t slots, uint32_t each) { for (uint32_t s = 0; s < slots; s++) for (uint32_t k = 0; k < SND_SHAPES; k++) snd_rig_shape(&rig, s, k, (each > 255u ? s % SND_SHAPES == k : each >> k & 1u) ? 9000 : 0); }
void bench_shapes(uint32_t slots, uint32_t at) { for (uint32_t s = 0; s < slots; s++) snd_rig_shape_step(&rig, s, (float)(at * 7u % 15360u), 15360.0f, 1.3932f); }
static uint32_t dice(uint32_t *seed, uint32_t below) { *seed = *seed * 1664525u + 1013904223u; return (*seed >> 16) % below; }
static void bench_usual(uint32_t *seed, uint32_t first, uint32_t at)
{
    static uint32_t chord, drums[6], every[6], many;
    if (first) {
        bench_setup(dice(seed, SND_KITS), 0);
        for (uint32_t k = 0; k < SND_KINDS; k++) bench_choose(k, dice(seed, 60));
        chord = dice(seed, 2) ? SND_STAB : SND_LEAD;
        many = 4u + dice(seed, 3);
        drums[0] = SND_KICK;
        every[0] = 592;
        for (uint32_t i = 1; i < many; i++) { drums[i] = 1u + dice(seed, SND_DRUMS - 1u); every[i] = 148u << dice(seed, 3); }
        for (uint32_t t = 0; t < SND_TRACKS; t++) {
            snd_rig_set(&rig, t, SND_TRACK_REVERB, dice(seed, 2) ? 0 : 9000);
            snd_rig_set(&rig, t, SND_TRACK_DELAY, dice(seed, 2) ? 0 : 9000);
        }
        snd_rig_set(&rig, dice(seed, SND_TRACKS), SND_FILTER, 3000 + (int32_t)dice(seed, 11000));
        snd_rig_set(&rig, dice(seed, SND_TRACKS), SND_TRACK_DRIVE, (int32_t)dice(seed, 9000));
    }
    if (at % 148u == 0) { snd_part_off_from(&rig.part[SND_BASS], 36, SND_LOOPS + 1u); snd_part_on_from(&rig.part[SND_BASS], 36, 110, SND_LOOPS + 1u); }
    if (at % 592u == 0) bench_strike(chord);
    for (uint32_t i = 0; i < many; i++) if (at % every[i] == 0) snd_rig_hit(&rig, drums[i], 90 + dice(seed, 30));
}

void bench_random(uint32_t *seed, uint32_t first, uint32_t moving, uint32_t at)
{
    if (moving == 3u) { bench_usual(seed, first, at); return; }
    if (first) {
        bench_setup(dice(seed, SND_KITS), 0);
        for (uint32_t k = 0; k < SND_KINDS; k++) { bench_choose(k, dice(seed, 60)); if (dice(seed, 2)) { rig.part[k].patch.cutoff += (float)dice(seed, 40); rig.part[k].patch.sustain = 1.0f; } }
    }
    if (moving) {
        bench_moves(at);
        if (at % (moving == 2u ? 148u : 40u) == 0) bench_loops_play(SND_DRUMS);
    }
    if (dice(seed, 80) == 0) bench_shared(dice(seed, 128));
    if (first || !dice(seed, 60)) for (uint32_t t = 0; t < SND_TRACKS; t++) {
        snd_rig_set(&rig, t, SND_TRACK_DRIVE, dice(seed, 3) ? 0 : (int32_t)dice(seed, SND_TOP));
        snd_rig_set(&rig, t, SND_FILTER, dice(seed, 2) ? SND_MIDDLE : (int32_t)dice(seed, SND_TOP));
        snd_rig_set(&rig, t, SND_TRACK_COLOUR, dice(seed, 2) ? 0 : (int32_t)dice(seed, SND_TOP));
        snd_rig_set(&rig, t, SND_TRACK_REVERB, dice(seed, 2) ? 0 : 11520);
        if (t < SND_KINDS && !dice(seed, 6)) bench_choose(t, dice(seed, 60));
        if (t < SND_KINDS) snd_rig_set(&rig, t, SND_WIDTH, dice(seed, SND_TOP));
    }
    if (!dice(seed, 200)) snd_rig_kit(&rig, dice(seed, SND_KITS));
    for (uint32_t k = 0; k < SND_KINDS; k++) if (first || !dice(seed, 40)) for (uint32_t i = 0; i < 5; i++) if (CHORD[k][i]) { snd_part_off_from(&rig.part[k], CHORD[k][i], SND_LOOPS + 1u); if (dice(seed, 5)) snd_part_on_from(&rig.part[k], CHORD[k][i], 40 + dice(seed, 87), SND_LOOPS + 1u); }
    if (!dice(seed, 12)) for (uint32_t d = 0; d < SND_DRUMS; d++) if (dice(seed, 2)) snd_rig_hit(&rig, d, 30 + dice(seed, 97));
}
static uint32_t snd_rig_wide(snd_rig_t *r, uint32_t t) { return r->page[r->front & 1u].wide[t] || r->page[~r->front & 1u].wide[t]; }
static uint32_t struck[SND_KINDS][8];
uint32_t bench_look(uint32_t track, uint32_t what)
{
    snd_part_t *p = &rig.part[track < SND_KINDS ? track : 0u];
    uint32_t sum = 0, past = 0, live = 0;
    if (what == 9u) return rig.seen;
    if (what == 10u) return rig.shed;
    if (what == 21u) return rig.lost;
    if (what == 20u) return rig.beside;
    if (what == 11u) return rig.part[0].forced + 2u * rig.part[1].forced + 4u * rig.part[2].forced + 8u * rig.part[3].forced + 16u * (rig.part[1].slim + rig.part[2].slim + rig.part[3].slim) + 64u * (rig.drums.dull != 0);
    if (track == SND_TRACK_DRUMS) {
        for (uint32_t d = 0; d < SND_DRUMS; d++) { sum += rig.drums.voice[d].sounds; live += rig.drums.voice[d].sounds && !rig.drums.voice[d].looped; }
    } else for (uint32_t i = 0; i < p->count; i++) { sum += p->voices[i].part_of_loud != 0; past += p->voices[i].part_of_loud && p->voices[i].old != p->old; }
    switch (what) {
    case 0: return sum;
    case 1: return track < SND_KINDS && p->halved;
    case 2: return track < SND_KINDS ? p->stacked : 0u;
    case 3: return track < SND_KINDS && p->now.bite > 0.0f;
    case 4: return track < SND_KINDS ? (p->now.noise > 0.0f) + 2u * (p->now.sub > 0.0f) + 4u * (p->patch.sync != 0) + 8u * (p->patch.vowel > 0.0f) + 16u * (p->now.sine > 0.0f) + 32u * (p->now.pulse > 0.0f) + 64u * (p->now.saw > 0.0f) : live;
    case 5: return rig.drive[track].target > 0.0f || rig.drive[track].heard > 0.0f;
    case 6: return rig.filter[track].position != 0.0f;
    case 7: return !snd_colour_rests(&rig.colour[track]);
    case 8: return past;
    case 12: return (rig.colour[track].heard > 0.0f) + 2u * (rig.colour[track].heard < 0.0f);
    case 13: return snd_drive_works(&rig.drive[track]);
    case 14: return snd_rig_wide(&rig, track);
    case 15: if (track < SND_KINDS) return snd_part_turns(p);
        for (uint32_t i = 0; track < SND_KINDS && i < p->count; i++) { const snd_voice_t *v = &p->voices[i]; sum = i ? sum : 0u; sum += v->part_of_loud && struck[track][i] != v->age; struck[track][i] = v->age; } for (uint32_t d = 0; track == SND_TRACK_DRUMS && d < SND_DRUMS; d++) { sum = d ? sum : 0u; sum += rig.drums.voice[d].sounds && (rig.drums.voice[d].turned || rig.drums.voice[d].moving); } return sum;
    case 16: return track < SND_KINDS && p->now.bite > 0.0f && !p->patch.sync && p->patch.ratio > 0.0f && p->now.sine > 0.0f;
    case 17: return track == SND_TRACK_DRUMS ? rig.drums.voice[rig.drums.making % SND_DRUMS].sounds + 2u * (rig.drums.voice[rig.drums.making % SND_DRUMS].hiss.made < rig.drums.hiss_length[rig.drums.making % SND_DRUMS] + 1024u) : track < SND_KINDS ? (p->patch.motion_shape != 0.0f || p->patch.motion_bite != 0.0f) + 2u * (p->heard[SND_MOTION] > 0.0f) + 4u * (p->patch.press > 0.0f) + 8u * (p->patch.squelch != 0.0f) + 16u * (p->patch.band != 0.0f) + 32u * (p->patch.wander != 0.0f) : 0u;
    case 18: { uint32_t kinds = 0; for (uint32_t d = 0; track == SND_TRACK_DRUMS && d < SND_DRUMS; d++) { const snd_drum_voice_t *v = &rig.drums.voice[d]; if (!v->sounds) continue; kinds += (v->plan.goal[SND_RAMP_WET] > 0.0f || v->ramp[SND_RAMP_WET] > 0.0f); } return kinds; }
    case 19: { uint32_t kinds = 0; for (uint32_t d = 0; track == SND_TRACK_DRUMS && d < SND_DRUMS; d++) { const snd_drum_voice_t *v = &rig.drums.voice[d]; const snd_drum_t *k = snd_drum_of(&rig.drums, d); if (v->sounds) kinds += (k->tone > 0.0f) + 16u * (v->loud > 0.0f && v->ramp[SND_RAMP_INDEX] > 0.0f) + 256u * (v->looped != 0) + 4096u * (k->metal > 0.0f && !v->looped) + 65536u * (v->plan.goal[SND_RAMP_LOW] < 1.0f || v->plan.goal[SND_RAMP_HIGH] > 0.0f); } return kinds; }
    default: return 0;
    }
}
void bench_move(uint32_t at, uint32_t which)
{
    for (uint32_t loop = 0; loop < SND_SHAPED_LOOPS; loop++) for (uint32_t w = 0; w < SND_OWN_COUNT; w++) {
        uint32_t turn = (at * (31u + 6u * w) + loop * 2111u + w * 4801u) & 32767u;
        if (which == w || which == SND_OWN_COUNT) snd_rig_own(&rig, loop, w, (int32_t)(turn < 16384u ? turn : 32767u - turn));
    }
}
void bench_moves(uint32_t at)
{
    bench_move(at, SND_OWN_COUNT);
    for (uint32_t loop = 0; loop < SND_SHAPED_LOOPS; loop++) snd_rig_shape(&rig, loop, loop % SND_SHAPES, (int32_t)((at * 37u + loop * 997u) & 8191u));
    bench_shapes(SND_SHAPED_LOOPS, at);
}
void bench_jump(uint32_t on) { for (uint32_t loop = 0; loop < SND_SHAPED_LOOPS; loop++) for (uint32_t w = 0; w < SND_OWN_COUNT; w++) snd_rig_own(&rig, loop, w, on ? 13000 : w == SND_OWN_FILTER || w == SND_OWN_DECAY ? SND_MIDDLE : 0); }
void bench_shared(uint32_t which)
{
    snd_rig_shared(&rig, SND_SHARED_SHIMMER, which & 1u ? SND_TOP : 0);
    snd_rig_shared(&rig, SND_SHARED_NOISE, which & 2u ? SND_TOP : 0);
    snd_rig_shared(&rig, SND_SHARED_FILTER, which & 4u ? 11000 : SND_MIDDLE);
    snd_rig_shared(&rig, SND_SHARED_LOW_CUT, (which & 8u) != 0);
    snd_rig_shared(&rig, SND_SHARED_GATE_PUMP, which & 16u ? SND_TOP : SND_MIDDLE);
    snd_rig_shared(&rig, SND_SHARED_CHOP, (which & 32u) != 0);
    snd_rig_shared(&rig, SND_SHARED_CLOUD, which & 64u ? SND_TOP : 0);
}
void bench_loops_play(uint32_t drums)
{
    for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < 5; i++) if (CHORD[k][i]) { snd_part_off_from(&rig.part[k], CHORD[k][i], SND_LOOPS + k); snd_part_on_from(&rig.part[k], CHORD[k][i], 110, SND_LOOPS + k); }
    for (uint32_t d = 0; d < drums; d++) snd_rig_hit_from(&rig, d, 110, SND_LOOPS + 4u + d);
}
uint32_t bench_size(void) { return sizeof rig; }
