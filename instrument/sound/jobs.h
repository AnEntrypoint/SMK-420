/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "rig.h"

#ifndef SND_FENCE
#define SND_FENCE() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#endif
#ifndef SND_LOAD
#define SND_LOAD(at) __atomic_load_n(at, __ATOMIC_SEQ_CST)
#define SND_STORE(at, value) __atomic_store_n(at, value, __ATOMIC_SEQ_CST)
#endif
#ifndef SND_ARRIVE
#define SND_ARRIVE() ((void)0)
#endif
#ifndef SND_PAUSE
#define SND_PAUSE() ((void)0)
#endif
#ifndef SND_JOB_RUN
#define SND_JOB_RUN(rig, job, core) snd_job_run(rig, job, core)
#endif
#ifndef SND_STUCK
#define SND_STUCK(core) 0
#endif

enum { SND_PAD_PIECES = 3, SND_STAB_PIECES = 4 };
enum {
    SND_JOB_DRUMS_OPEN, SND_JOB_PARTS_OPEN, SND_JOB_JOIN, SND_JOB_STAB_CLOSE, SND_JOB_PAD_CLOSE, SND_JOB_DRUMS_PIECE,
    SND_JOB_STAB_PIECE = SND_JOB_DRUMS_PIECE + SND_DRUM_PIECES, SND_JOB_EFFECTS = SND_JOB_STAB_PIECE + SND_STAB_PIECES,
    SND_JOB_LEAD, SND_JOB_PAD_PIECE, SND_JOB_DRUMS_CLOSE = SND_JOB_PAD_PIECE + SND_PAD_PIECES, SND_JOB_BASS, SND_JOBS
};
_Static_assert(SND_JOBS < 32, "a job is one bit");
#define SND_JOB_BIT(job) (1u << (job))
#define SND_JOB_BITS(first, count) (((1u << (count)) - 1u) << (first))
#define SND_JOB_ALL SND_JOB_BITS(0, SND_JOBS)
#define SND_JOB_SEAL 0x5A3C96E1u
#define SND_JOB_DRUMS_PIECES SND_JOB_BITS(SND_JOB_DRUMS_PIECE, SND_DRUM_PIECES)
#define SND_JOB_STAB_PARTS SND_JOB_BITS(SND_JOB_STAB_PIECE, SND_STAB_PIECES)
#define SND_JOB_PAD_PARTS SND_JOB_BITS(SND_JOB_PAD_PIECE, SND_PAD_PIECES)
#define SND_JOB_FREE (SND_JOB_BIT(SND_JOB_DRUMS_OPEN) | SND_JOB_BIT(SND_JOB_PARTS_OPEN) | SND_JOB_BIT(SND_JOB_EFFECTS) | SND_JOB_BIT(SND_JOB_LEAD) | SND_JOB_BIT(SND_JOB_BASS))

#define SND_JOB_JOINED (SND_JOB_BIT(SND_JOB_STAB_CLOSE) | SND_JOB_BIT(SND_JOB_PAD_CLOSE) | SND_JOB_BIT(SND_JOB_EFFECTS) | SND_JOB_BIT(SND_JOB_LEAD) | SND_JOB_BIT(SND_JOB_BASS))

typedef struct { volatile uint32_t word, seal; } snd_mark_t;
typedef struct { snd_mark_t claimed, owned, done; uint32_t apart[2]; } snd_hand_t;
typedef struct { snd_hand_t hand[2]; snd_mark_t go; } snd_jobs_t;

static inline void snd_mark(snd_mark_t *m, uint32_t word)
{
    SND_STORE(&m->word, word);
    SND_STORE(&m->seal, word ^ SND_JOB_SEAL);
}

static inline int snd_marked(const snd_mark_t *m, uint32_t *word)
{
    uint32_t w = SND_LOAD(&m->word), s = SND_LOAD(&m->seal);
    *word = w;
    return (w ^ s) == SND_JOB_SEAL && !(w & ~SND_JOB_ALL);
}

static void snd_jobs_go(snd_jobs_t *j)
{
    SND_FENCE();
    snd_mark(&j->go, 1);
    SND_FENCE();
}

static void snd_jobs_early(snd_jobs_t *j)
{
    snd_mark(&j->go, 0);
    for (uint32_t core = 0; core < 2; core++) { snd_mark(&j->hand[core].claimed, 0); snd_mark(&j->hand[core].owned, 0); snd_mark(&j->hand[core].done, 0); }
    SND_FENCE();
}

static void snd_jobs_start(snd_jobs_t *j) { snd_jobs_early(j); snd_jobs_go(j); }

static void snd_job_run(snd_rig_t *r, uint32_t job, uint32_t core)
{
    if (job == SND_JOB_DRUMS_OPEN) snd_drums_open(&r->drums, SND_BLOCK);
    else if (job == SND_JOB_PARTS_OPEN) { snd_rig_open(r, SND_STAB); snd_rig_open(r, SND_PAD); }
    else if (job == SND_JOB_JOIN) snd_rig_join(r, SND_BLOCK);
    else if (job == SND_JOB_DRUMS_CLOSE) snd_rig_drums_close(r, SND_BLOCK);
    else if (job == SND_JOB_STAB_CLOSE) snd_rig_close(r, SND_STAB);
    else if (job == SND_JOB_PAD_CLOSE) snd_rig_close(r, SND_PAD);
    else if (job < SND_JOB_STAB_PIECE) snd_drums_piece(&r->drums, job - SND_JOB_DRUMS_PIECE, core, SND_BLOCK);
    else if (job < SND_JOB_EFFECTS) snd_rig_voices(r, SND_STAB, job - SND_JOB_STAB_PIECE, SND_STAB_PIECES, core);
    else if (job == SND_JOB_EFFECTS) snd_rig_effects(r, SND_BLOCK);
    else if (job == SND_JOB_LEAD) snd_rig_track_on(r, SND_LEAD, core, SND_BLOCK);
    else if (job < SND_JOB_PAD_PIECE + SND_PAD_PIECES) snd_rig_voices(r, SND_PAD, job - SND_JOB_PAD_PIECE, SND_PAD_PIECES, core);
    else snd_rig_track_on(r, SND_BASS, core, SND_BLOCK);
}

static uint32_t snd_job_tracks(uint32_t job)
{
    if (job == SND_JOB_EFFECTS || job == SND_JOB_JOIN) return 1u << SND_TRACKS;
    if (job == SND_JOB_DRUMS_CLOSE) return 1u << SND_TRACK_DRUMS;
    if (job == SND_JOB_BASS) return 1u << SND_BASS;
    if (job == SND_JOB_LEAD) return 1u << SND_LEAD;
    if (job == SND_JOB_PARTS_OPEN) return 1u << SND_STAB | 1u << SND_PAD;
    if (job == SND_JOB_PAD_CLOSE || job >= SND_JOB_PAD_PIECE) return 1u << SND_PAD;
    if (job == SND_JOB_STAB_CLOSE || (job >= SND_JOB_STAB_PIECE && job < SND_JOB_EFFECTS)) return 1u << SND_STAB;
    return 1u << SND_TRACK_DRUMS;
}

static uint32_t snd_jobs_pick(uint32_t taken, uint32_t done)
{
    uint32_t ready = SND_JOB_FREE;
    if (done & SND_JOB_BIT(SND_JOB_DRUMS_OPEN)) ready |= SND_JOB_DRUMS_PIECES;
    if (done & SND_JOB_BIT(SND_JOB_PARTS_OPEN)) ready |= SND_JOB_STAB_PARTS | SND_JOB_PAD_PARTS;
    if (!(SND_JOB_DRUMS_PIECES & ~done)) ready |= SND_JOB_BIT(SND_JOB_DRUMS_CLOSE);
    if (!(SND_JOB_STAB_PARTS & ~done)) ready |= SND_JOB_BIT(SND_JOB_STAB_CLOSE);
    if (!(SND_JOB_PAD_PARTS & ~done)) ready |= SND_JOB_BIT(SND_JOB_PAD_CLOSE);
    if (!(SND_JOB_JOINED & ~done)) ready |= SND_JOB_BIT(SND_JOB_JOIN);
    ready &= ~taken;
    return ready ? (uint32_t)__builtin_ctz(ready) : (uint32_t)SND_JOBS;
}

typedef struct { uint32_t claimed, owned, done; } snd_own_t;
enum { SND_TAKE_NONE = SND_JOBS, SND_TAKE_LATER };

static uint32_t snd_jobs_take(snd_jobs_t *j, snd_own_t *own, uint32_t core)
{
    snd_hand_t *mine = &j->hand[core];
    const snd_hand_t *other = &j->hand[core ^ 1u];
    uint32_t claimed, owned, done, go = 1, waits;
    if (core) go = snd_marked(&j->go, &go) && go;
    waits = go ? 0u : SND_JOB_ALL & ~SND_JOB_BIT(SND_JOB_EFFECTS);
    if (!snd_marked(&other->claimed, &claimed) || !snd_marked(&other->done, &done)) return SND_TAKE_LATER;
    if ((claimed | own->claimed) == SND_JOB_ALL) return SND_TAKE_NONE;
    SND_ARRIVE();
    uint32_t job = snd_jobs_pick(claimed | own->claimed | waits, done | own->done);
    if (job >= SND_JOBS) return SND_TAKE_LATER;
    snd_mark(&mine->claimed, own->claimed | 1u << job);
    SND_FENCE();
    int sure = snd_marked(&other->claimed, &claimed);
    if (sure && !(claimed >> job & 1u)) {
        own->claimed |= 1u << job;
        own->owned |= 1u << job;
        if (core) snd_mark(&mine->owned, own->owned);
        return job;
    }
    if (core) { snd_mark(&mine->claimed, own->claimed); SND_FENCE(); return SND_TAKE_LATER; }
    for (uint32_t tries = 0; tries < 256u; tries++) {
        SND_FENCE();
        if (snd_marked(&other->owned, &owned) && owned >> job & 1u) break;
        if (snd_marked(&other->claimed, &claimed) && !(claimed >> job & 1u)) {
            own->claimed |= 1u << job;
            own->owned |= 1u << job;
            return job;
        }
    }
    snd_mark(&mine->claimed, own->claimed);
    SND_FENCE();
    return SND_TAKE_LATER;
}

static void snd_jobs_did(snd_jobs_t *j, snd_own_t *own, uint32_t core, uint32_t job)
{
    own->done |= 1u << job;
    SND_FENCE();
    snd_mark(&j->hand[core].done, own->done);
}

static uint32_t snd_jobs_run(snd_rig_t *r, snd_jobs_t *j, uint32_t core)
{
    snd_own_t own = {0};
    for (;;) {
        uint32_t job = snd_jobs_take(j, &own, core);
        if (job == SND_TAKE_NONE) return 1;
        if (job == SND_TAKE_LATER) {
            if (SND_STUCK(core)) return 0;
            SND_PAUSE();
            continue;
        }
        SND_JOB_RUN(r, job, core);
        snd_jobs_did(j, &own, core, job);
    }
}

static void snd_jobs_rest(snd_rig_t *r, snd_jobs_t *j)
{
    uint32_t claimed[2], done[2];
    for (uint32_t core = 0; core < 2; core++) {
        if (!snd_marked(&j->hand[core].claimed, &claimed[core])) claimed[core] = SND_JOB_ALL;
        if (!snd_marked(&j->hand[core].done, &done[core])) done[core] = 0;
    }
    for (uint32_t job; (job = snd_jobs_pick(claimed[0] | claimed[1], done[0] | done[1])) < SND_JOBS;) {
        SND_JOB_RUN(r, job, 0);
        claimed[0] |= 1u << job;
        done[0] |= 1u << job;
        snd_mark(&j->hand[0].done, done[0]);
    }
}

static void snd_jobs_count(const snd_jobs_t *j, uint32_t *twice, uint32_t *never, uint32_t *unread)
{
    uint32_t done[2];
    for (uint32_t core = 0; core < 2; core++) if (!snd_marked(&j->hand[core].done, &done[core])) { ++*unread; return; }
    for (uint32_t both = done[0] & done[1]; both; both &= both - 1u) ++*twice;
    for (uint32_t none = SND_JOB_ALL & ~(done[0] | done[1]); none; none &= none - 1u) ++*never;
}

static uint32_t snd_jobs_lost(const snd_jobs_t *j)
{
    uint32_t claimed[2], done[2], lost = 0;
    for (uint32_t core = 0; core < 2; core++) {
        if (!snd_marked(&j->hand[core].claimed, &claimed[core])) claimed[core] = SND_JOB_ALL;
        if (!snd_marked(&j->hand[core].done, &done[core])) done[core] = 0;
    }
    uint32_t begun = claimed[0] | claimed[1] | (SND_JOB_ALL & ~SND_JOB_BIT(SND_JOB_JOIN));
    for (uint32_t job = 0; job < SND_JOBS; job++) if ((begun & ~(done[0] | done[1])) >> job & 1u) lost |= snd_job_tracks(job);
    return lost;
}
