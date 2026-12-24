/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <stdint.h>
static void waits(void);
static int stuck(uint32_t core);
static void put(volatile uint32_t *at, uint32_t value);
static void fence(void);
#define SND_FENCE() fence()
#define SND_LOAD(at) __atomic_load_n(at, __ATOMIC_SEQ_CST)
#define SND_STORE(at, value) put(at, value)
#define SND_PAUSE() waits()
#define SND_STUCK(core) stuck(core)
#include "jobs.h"
#include "check.h"

enum { TAPE = 66400, BLOCKS = 12000 };
static snd_rig_t rig[2];
static uint8_t tape[2][TAPE];
static int16_t room[2][SND_REVERB_WORDS];
static snd_jobs_t jobs;
static pthread_barrier_t gate;
static uint32_t ran[SND_JOBS], begun, dies_at = ~0u, dead;
static __thread uint32_t waited;
static volatile int over;
static int sends_on;

static struct { volatile uint32_t *at; uint32_t value; } late[2][64];
static uint32_t behind[2], hand, theirs;
static int delays, fenced, meets;
static snd_own_t their;

static void reach(uint32_t core)
{
    for (uint32_t i = 0; i < behind[core]; i++) __atomic_store_n(late[core][i].at, late[core][i].value, __ATOMIC_SEQ_CST);
    behind[core] = 0;
}

static void put(volatile uint32_t *at, uint32_t value)
{
    if (!delays) { __atomic_store_n(at, value, __ATOMIC_SEQ_CST); return; }
    late[hand][behind[hand]].at = at;
    late[hand][behind[hand]++].value = value;
}

static void fence(void)
{
    if (!delays) { __atomic_thread_fence(__ATOMIC_SEQ_CST); return; }
    if (fenced) reach(hand);
    if (hand || !meets) return;
    meets = 0;
    hand = 1;
    theirs = snd_jobs_take(&jobs, &their, 1);
    hand = 0;
}

static void waits(void) { if (++waited % 64u == 0) sched_yield(); }
static int stuck(uint32_t core) { return !core && __atomic_load_n(&dead, __ATOMIC_ACQUIRE); }

static void start(snd_rig_t *r, uint32_t i, int32_t sends)
{
    snd_rig_start(r, tape[i], TAPE, room[i]);
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(r, t, SND_TRACK_REVERB, sends); snd_rig_set(r, t, SND_TRACK_DELAY, sends); snd_rig_set(r, t, SND_TRACK_DRIVE, 9000); }
    snd_rig_shared(r, SND_SHARED_RUMBLE, 9000);
}

static void events(snd_rig_t *r, uint32_t block)
{
    uint32_t luck = block * 2654435761u + 7u;
    for (uint32_t i = 0; i < 5; i++) {
        luck = luck * 1664525u + 1013904223u;
        uint32_t what = luck >> 24, which = luck >> 16 & 255u;
        if (what < 24) snd_rig_hit(r, which % SND_DRUMS, 40u + which % 80u);
        else if (what < 40) snd_part_on(&r->part[which % SND_KINDS], 36u + which % 48u, 100);
        else if (what < 60) snd_part_off(&r->part[which % SND_KINDS], 36u + which % 48u);
        else if (what < 64) snd_rig_set(r, which % SND_TRACKS, SND_FILTER, (int32_t)(luck & 16383u));
        else if (what < 65) snd_drums_kit(&r->drums, SND_KIT[which % SND_KITS]);
        else if (what < 66) snd_rig_sound(r, which % SND_KINDS, which / SND_KINDS % SND_STYLES);
        else if (what < 67 && sends_on) snd_drum_set(&r->drums, which % SND_DRUMS, SND_DRUM_REVERB, (int32_t)(luck & 16383u));
    }
}

static void work(uint32_t core, uint32_t block)
{
    snd_own_t own = {0};
    uint32_t luck = block * 48271u + core;
    for (;;) {
        uint32_t job = snd_jobs_take(&jobs, &own, core);
        if (job == SND_TAKE_NONE) return;
        if (job == SND_TAKE_LATER) { if (SND_STUCK(core)) return; SND_PAUSE(); continue; }
        __atomic_add_fetch(&ran[job], 1, __ATOMIC_RELAXED);
        if (core && __atomic_add_fetch(&begun, 1, __ATOMIC_RELAXED) >= dies_at) { __atomic_store_n(&dead, 1, __ATOMIC_RELEASE); return; }
        snd_job_run(&rig[0], job, core);
        luck = luck * 1664525u + 1013904223u;
        if (luck >> 28 == 0) sched_yield();
        snd_jobs_did(&jobs, &own, core, job);
    }
}

static void *far(void *context)
{
    (void)context;
    for (uint32_t block = 0;; block++) {
        pthread_barrier_wait(&gate);
        if (over) return 0;
        work(1, block);
        pthread_barrier_wait(&gate);
    }
}

static void both(int32_t sends, double allowed)
{
    pthread_t thread;
    sends_on = sends != 0;
    pthread_barrier_init(&gate, 0, 2);
    pthread_create(&thread, 0, far, 0);
    start(&rig[0], 0, sends);
    start(&rig[1], 1, sends);
    double most = 0, loudest = 0;
    uint32_t wrong = 0, shared = 0;
    for (uint32_t block = 0; block < BLOCKS; block++) {
        float left[2][SND_BLOCK], right[2][SND_BLOCK];
        for (uint32_t i = 0; i < SND_JOBS; i++) ran[i] = 0;
        snd_jobs_early(&jobs);
        pthread_barrier_wait(&gate);
        events(&rig[0], block);
        snd_rig_effects(&rig[1], SND_BLOCK);
        events(&rig[1], block);
        snd_jobs_go(&jobs);
        work(0, block);
        pthread_barrier_wait(&gate);
        for (uint32_t i = 0; i < SND_JOBS; i++) wrong += ran[i] != 1;
        uint32_t done = 0;
        CHECK(snd_marked(&jobs.hand[1].done, &done), "block %u: a mark does not read back", block);
        shared += done != 0 && done != SND_JOB_ALL;
        uint32_t twice = 0, never = 0, unread = 0;
        snd_jobs_count(&jobs, &twice, &never, &unread);
        CHECK(!twice && !never && !unread, "block %u: %u jobs twice, %u never, %u marks unread", block, twice, never, unread);
        for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig[1], t, SND_BLOCK);
        for (uint32_t i = 0; i < 2; i++) snd_rig_mix_apart(&rig[i], left[i], right[i], SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) {
            double apart = fabs((double)left[0][i] - (double)left[1][i]) + fabs((double)right[0][i] - (double)right[1][i]), loud = fabs((double)left[1][i]);
            if (apart > most) most = apart;
            if (loud > loudest) loudest = loud;
        }
    }
    CHECK(!wrong, "%u jobs did not run exactly once", wrong);
    CHECK(shared > BLOCKS / 10, "only %u blocks were shared", shared);
    CHECK(most < allowed && loudest > 0.05, "two cores differ from one by %g at a peak of %g", most, loudest);
    printf("jobs: shared %u of %u blocks, furthest from one core %.2g, peak %.2f\n", shared, BLOCKS, most, loudest);
    over = 1;
    pthread_barrier_wait(&gate);
    pthread_join(thread, 0);
    over = 0;
}

static void lost(void)
{
    for (uint32_t when = 1; when <= SND_JOBS; when++) {
        start(&rig[0], 0, 9000);
        for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_on(&rig[0].part[k], 48, 100);
        for (uint32_t d = 0; d < SND_DRUMS; d++) snd_rig_hit(&rig[0], d, 100);
        for (uint32_t i = 0; i < SND_JOBS; i++) ran[i] = 0;
        begun = dead = 0;
        dies_at = when;
        snd_jobs_start(&jobs);
        work(1, when);
        uint32_t kept = 0;
        CHECK(snd_marked(&jobs.hand[1].done, &kept), "a mark does not read back");
        snd_jobs_rest(&rig[0], &jobs);
        uint32_t gone = snd_jobs_lost(&jobs), done;
        CHECK(dead == (when <= SND_JOBS), "the second core did not stop at %u", when);
        CHECK(gone && __builtin_popcount(gone) <= (ran[SND_JOB_PARTS_OPEN] == 1 && when == 2 ? 2 : 1), "job %u: too much is lost: %#x", when, gone);
        CHECK(snd_marked(&jobs.hand[0].done, &done) && !(done & kept), "a finished job ran again");
        for (uint32_t t = 0; t < SND_TRACKS; t++) if (gone >> t & 1u) snd_rig_heal_track(&rig[0], t, SND_BLOCK);
        if (gone >> SND_TRACKS & 1u) snd_rig_heal_shared(&rig[0]);
        dies_at = ~0u;
        float left[SND_BLOCK], right[SND_BLOCK];
        for (uint32_t b = 0; b < 200; b++) {
            snd_jobs_start(&jobs);
            CHECK(snd_jobs_run(&rig[0], &jobs, 0), "one core alone does not finish");
            snd_rig_mix_apart(&rig[0], left, right, SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) CHECK(fabs((double)left[i]) < 4.0, "broken after a loss");
        }
    }
}

static void waits_for_the_word(void)
{
    snd_own_t own = {0};
    snd_jobs_early(&jobs);
    CHECK(snd_jobs_take(&jobs, &own, 1) == SND_JOB_EFFECTS, "the second core does not begin with the effects");
    snd_jobs_did(&jobs, &own, 1, SND_JOB_EFFECTS);
    for (uint32_t i = 0; i < 40; i++) CHECK(snd_jobs_take(&jobs, &own, 1) == SND_TAKE_LATER, "the second core takes a sound before the controls are done");
    for (uint32_t bit = 1; bit < 32; bit++) {
        jobs.go.word ^= 1u << bit;
        CHECK(snd_jobs_take(&jobs, &own, 1) == SND_TAKE_LATER, "a wrong bit %u in the word is believed", bit);
        jobs.go.word ^= 1u << bit;
    }
    snd_jobs_go(&jobs);
    CHECK(snd_jobs_take(&jobs, &own, 1) < SND_JOBS, "the second core does not go on");
}

static void controls(snd_rig_t *r, uint32_t block)
{
    uint32_t luck = block * 2654435761u + 11u;
    for (uint32_t i = 0; i < (block % 64 ? 4u : 60u); i++) {
        luck = luck * 1664525u + 1013904223u;
        int32_t value = (int32_t)(luck >> 5 & 16383u);
        snd_rig_shared(r, luck >> 20 & 31u, value);
        luck = luck * 1664525u + 1013904223u;
        snd_rig_set(r, luck >> 25 & 3u, luck & 16u ? SND_TRACK_REVERB : SND_TRACK_DELAY, value);
        if (i == 0) snd_rig_tempo(r, 0.3f + 0.7f * snd_part_of(value));
        if (i == 1) snd_rig_throw(r, luck >> 21 & 7u, luck >> 25 & 3u, (int)(luck >> 28 & 1u));
        if (i == 2) snd_rig_spring(r, luck >> 28 & 1u, (uint32_t)value);
        if (i == 3) snd_rig_hit(r, (luck >> 20) % SND_DRUMS, 100);
        if (i == 4) snd_rig_kit(r, (luck >> 20) % SND_KITS);
        if (i > 4 && i < 9) snd_rig_sound(r, i - 5u, (luck >> 20) % SND_STYLES);
    }
    if (block % 8 == 0) { snd_part_on(&r->part[SND_STAB], 60, 100); snd_part_off(&r->part[SND_STAB], 60); }
    snd_rig_crowd(r);
}

static void *turns(void *context)
{
    (void)context;
    for (uint32_t block = 0;; block++) {
        pthread_barrier_wait(&gate);
        if (over) return 0;
        snd_rig_effects(&rig[0], SND_BLOCK);
        pthread_barrier_wait(&gate);
    }
}

static void turned_meanwhile(void)
{
    pthread_t thread;
    for (uint32_t i = 0; i < 2; i++) { start(&rig[i], i, 9000); snd_rig_early(&rig[i], 1); }
    pthread_create(&thread, 0, turns, 0);
    uint32_t healed = rig[0].healed, other = 0;
    double loudest = 0;
    for (uint32_t block = 0; block < BLOCKS; block++) {
        float left[SND_BLOCK], right[SND_BLOCK], again[2][SND_BLOCK];
        controls(&rig[1], block);
        for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig[1], t, SND_BLOCK);
        snd_rig_effects(&rig[1], SND_BLOCK);
        snd_rig_mix_apart(&rig[1], again[0], again[1], SND_BLOCK);
        pthread_barrier_wait(&gate);
        controls(&rig[0], block);
        for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig[0], t, SND_BLOCK);
        pthread_barrier_wait(&gate);
        snd_rig_mix_apart(&rig[0], left, right, SND_BLOCK);
        other += memcmp(left, again[0], sizeof left) || memcmp(right, again[1], sizeof right);
        for (uint32_t i = 0; i < SND_BLOCK; i++) loudest = fmax(loudest, fmax(fabs((double)left[i]), fabs((double)right[i])));
    }
    over = 1;
    pthread_barrier_wait(&gate);
    pthread_join(thread, 0);
    over = 0;
    CHECK(!other, "%u blocks sound otherwise when the effects run before the controls and when they run after them", other);
    CHECK(rig[0].healed == healed && loudest > 0.01 && loudest < 1.0, "controls that move while the effects run break them: %u repairs, peak %.3f", rig[0].healed - healed, loudest);
}

static void misread(void)
{
    for (uint32_t bit = 0; bit < 32; bit++) for (uint32_t word = 0; word < 6; word++) {
        snd_jobs_start(&jobs);
        volatile uint32_t *words = &jobs.hand[0].claimed.word;
        words[word] ^= 1u << bit;
        snd_own_t own = {0};
        uint32_t job = snd_jobs_take(&jobs, &own, 1);
        if (word != 2 && word != 3) CHECK(job == SND_TAKE_LATER, "a wrong bit %u in word %u is believed", bit, word);
    }
}

static void counted(void)
{
    for (int with = 0; with < 2; with++) {
        uint32_t twice = 0, never = 0, unread = 0;
        snd_own_t own = {0};
        their = own;
        snd_jobs_start(&jobs);
        fenced = with;
        hand = 0;
        delays = meets = 1;
        uint32_t job = snd_jobs_take(&jobs, &own, 0);
        if (job < SND_JOBS) snd_jobs_did(&jobs, &own, 0, job);
        hand = 1;
        if (theirs < SND_JOBS) snd_jobs_did(&jobs, &their, 1, theirs);
        reach(0);
        reach(1);
        delays = hand = 0;
        snd_jobs_count(&jobs, &twice, &never, &unread);
        CHECK(job < SND_JOBS, "the first core got nothing");
        CHECK(with ? !twice : twice == 1, "%s the fence %u jobs were done twice", with ? "with" : "without", twice);
        CHECK(never == SND_JOBS - 1u - (theirs < SND_JOBS && !twice), "%u jobs were never done", never);
    }
    uint32_t twice = 0, never = 0, unread = 0;
    snd_own_t one = {0}, other = {0};
    snd_jobs_start(&jobs);
    uint32_t job = snd_jobs_take(&jobs, &one, 0);
    snd_mark(&jobs.hand[0].claimed, 0);
    CHECK(snd_jobs_take(&jobs, &other, 1) == job, "a claim that was skipped still counts");
    snd_jobs_did(&jobs, &one, 0, job);
    snd_jobs_did(&jobs, &other, 1, job);
    snd_jobs_count(&jobs, &twice, &never, &unread);
    CHECK(twice == 1 && never == SND_JOBS - 1u && !unread, "a skipped claim counts as %u twice, %u never, %u unread", twice, never, unread);
    jobs.hand[1].done.word ^= 1u;
    snd_jobs_count(&jobs, &twice, &never, &unread);
    CHECK(twice == 1 && never == SND_JOBS - 1u && unread == 1, "a mark that does not read back counts as %u unread", unread);
}

int main(void)
{
    counted();
    both(0, 1e-3);
    both(9000, 1e-2);
    lost();
    waits_for_the_word();
    turned_meanwhile();
    misread();
    return finish("jobs");
}
