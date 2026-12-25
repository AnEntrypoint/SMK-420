/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static uint32_t probe_first, probe_most;
static void probe_counts(void);
#include "jobs.h"

enum { TAPE = 66400, AT = 8, HEARD = 100, WAYS = 5, EDGE = 64, QUIET = 150, RUNS = 12, LONG = 300, PRESSED = 150 };
static snd_drums_t drums, ready;
static snd_rig_t rig;
static snd_jobs_t jobs;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static float left[SND_BLOCK], right[SND_BLOCK], line[3][SND_BLOCK], heard[4][HEARD * SND_BLOCK];
static const char *const WAY[WAYS] = {"drive 6000", "colour 5200", "colour 11200", "drive 12000, colour 5200", "drive full"};
enum { FULL, DULL, FALLS, RISES };

static void dialled(uint32_t drum, uint32_t way)
{
    static const uint16_t DRIVE[WAYS] = {6000, 0, 0, 12000, 16383}, COLOUR[WAYS] = {0, 5200, 11200, 5200, 0};
    if (DRIVE[way]) snd_drum_set(&drums, drum, SND_DRUM_DRIVE, DRIVE[way]);
    if (COLOUR[way]) snd_drum_set(&drums, drum, SND_DRUM_COLOUR, COLOUR[way]);
}

static void drum_heard(uint32_t which, uint32_t drum, uint32_t way, uint32_t turns, uint32_t other)
{
    drums = ready;
    dialled(drum, way);
    for (uint32_t b = 0; b < HEARD; b++) {
        if (b == AT) snd_drum_hit(&drums, drum, 110);
        if (b == turns && other < SND_KITS) snd_drums_kit(&drums, SND_KIT[other]);
        drums.dull = which == DULL || (which == FALLS && b >= turns) || (which == RISES && b < turns);
        snd_drums_block(&drums, left, right, line[0], line[1], line[2], SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) heard[which][b * SND_BLOCK + i] = 0.5f * (left[i] + right[i]);
    }
}

static double bend(const float *x, uint32_t t) { return fabs((double)x[t + 1] - 2.0 * (double)x[t] + (double)x[t - 1]); }

static double around(const float *x, uint32_t t)
{
    double most = 0.0;
    for (uint32_t i = t - EDGE; i < t + EDGE; i++) if ((i + 2u) % SND_BLOCK > 3u) most = fmax(most, bend(x, i));
    return most;
}

static uint32_t joins(void)
{
    static const uint8_t AFTER[] = {1, 3, 8, 20, 45};
    uint32_t wrong = 0, tried = 0, dimmed = 0, pairs = 0;
    double worst = 0.0;
    for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t made = 0; made < 2; made++) {
        snd_drums_start(&ready, SND_KIT[kit], 5);
        for (uint32_t b = 0; made && b < 4000; b++) snd_drums_block(&ready, left, right, line[0], line[1], line[2], SND_BLOCK);
        double most_lost = 0.0, most_bright = 0.0;
        const char *lost_by = "none", *bright_by = "none";
        for (uint32_t drum = 0; drum < SND_DRUMS; drum++) for (uint32_t way = 0; way < WAYS; way++) for (uint32_t changes = 0; changes < 2; changes++) for (uint32_t a = 0; a < sizeof AFTER; a++) {
            uint32_t turns = AT + AFTER[a], other = changes ? (kit + 1u) % (SND_KITS ? SND_KITS : 1u) : SND_KITS, t = turns * SND_BLOCK;
            for (uint32_t which = 0; which < 4; which++) drum_heard(which, drum, way, turns, other);
            double usual = fmax(around(heard[FULL], t), around(heard[DULL], t));
            for (uint32_t which = FALLS; which <= RISES; which++) {
                double here = fmax(fmax(bend(heard[which], t - 1u), bend(heard[which], t)), bend(heard[which], t + 1u));
                tried++;
                if (!isfinite(here) || here > 1.5 * usual + 0.002) {
                    if (!wrong++ || here - usual > worst) printf("  step: kit %s, drum %s, %s, noise %s, %s %u blocks after the strike%s: bend %.4f where %.4f is usual\n", SND_KIT_NAME[kit], SND_KIT[kit][drum].name, WAY[way], made ? "looped" : "live", which == FALLS ? "to half the rate" : "back to the whole", AFTER[a], changes ? ", kit changed" : "", here, usual);
                    worst = fmax(worst, here - usual);
                }
            }
            if (changes || a) continue;
            double power[2] = {0}, bright[2] = {0};
            for (uint32_t w = 0; w < 2; w++) for (uint32_t i = 1; i < HEARD * SND_BLOCK; i++) { double x = heard[w][i], d = x - (double)heard[w][i - 1u]; power[w] += x * x; bright[w] += d * d; }
            if (power[0] < 1e-9) continue;
            double lost = 10.0 * log10(power[1] / power[0] + 1e-12), dim = 10.0 * log10(bright[1] / bright[0] + 1e-12);
            pairs++;
            dimmed += dim < -3.0;
            if (lost < most_lost) { most_lost = lost; lost_by = SND_KIT[kit][drum].name; }
            if (dim < most_bright) { most_bright = dim; bright_by = SND_KIT[kit][drum].name; }
        }
        printf("  %s, noise %s: at half the rate a drum loses at most %.1f dB (%s), its brightness %.1f dB (%s)\n", SND_KIT_NAME[kit], made ? "looped" : "live", most_lost, lost_by, most_bright, bright_by);
    }
    printf("%s joins: %u of %u turns of the rate step; %u of %u drums lose over 3 dB of brightness\n", wrong ? "FAULT" : "ok   ", wrong, tried, dimmed, pairs);
    return wrong != 0;
}

static void rig_ready(uint32_t style, uint32_t kit)
{
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style);
    snd_rig_kit(&rig, kit);
    if (kit & 1u) {
        snd_rig_shared(&rig, SND_SHARED_SHIMMER, 9000);
        snd_rig_shared(&rig, SND_SHARED_FILTER, 5000);
        snd_rig_shared(&rig, SND_SHARED_NOISE, 6000);
    }
}

static void drums_dialled(void)
{
    for (uint32_t d = 0; d < SND_DRUMS; d++) { snd_drum_set(&rig.drums, d, SND_DRUM_DRIVE, 5000); snd_drum_set(&rig.drums, d, SND_DRUM_COLOUR, 6000); }
}

static void chord(uint32_t notes, uint32_t up, uint32_t source, int on)
{
    static const uint8_t LOW[SND_KINDS] = {33, 69, 57, 48}, STEP[6] = {0, 4, 7, 11, 14, 17};
    for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < notes; i++) {
        if (on) snd_part_on_from(&rig.part[k], LOW[k] + STEP[i] + up, 110, source);
        else snd_part_off_from(&rig.part[k], LOW[k] + STEP[i] + up, source);
    }
}

static void struck(uint32_t many) { for (uint32_t d = 0; d < many; d++) snd_rig_hit_from(&rig, d, 100, SND_LIVE); }

static void starts(void)
{
    snd_jobs_early(&jobs);
    snd_rig_early(&rig, 1);
    snd_rig_effects(&rig, SND_BLOCK);
}

static uint32_t leaving(void)
{
    uint32_t n = 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < rig.part[k].count; i++) n += rig.part[k].voices[i].part_of_loud && rig.part[k].voices[i].leaves;
    for (uint32_t d = 0; d < SND_DRUMS; d++) n += rig.drums.voice[d].leaves != 0;
    return n;
}

static void renders(void)
{
    for (uint32_t job = 0; job < SND_JOBS; job++) if (job == SND_JOB_DRUMS_OPEN || job == SND_JOB_PARTS_OPEN) snd_job_run(&rig, job, 0);
    for (uint32_t job = 0; job < SND_JOBS; job++) if (job >= SND_JOB_DRUMS_PIECE && job != SND_JOB_EFFECTS && job != SND_JOB_DRUMS_CLOSE) snd_job_run(&rig, job, 0);
    snd_job_run(&rig, SND_JOB_DRUMS_CLOSE, 0);
    snd_job_run(&rig, SND_JOB_STAB_CLOSE, 0);
    snd_job_run(&rig, SND_JOB_PAD_CLOSE, 0);
    snd_rig_mix_apart(&rig, left, right, SND_BLOCK);
}

typedef struct { uint32_t whole[SND_KINDS], half[SND_KINDS], held[SND_KINDS], halved[SND_KINDS], forced[SND_KINDS], base, less, leaving; } counted_t;
static counted_t counts;

static void probe_counts(void)
{
    counts = (counted_t){0};
    counts.base = snd_rig_shared_cost(&rig) + snd_rig_drums_cost(&rig, &counts.less);
    counts.leaving = leaving();
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        counts.whole[k] = snd_rig_part_costs(&rig, k, &counts.half[k]);
        counts.held[k] = snd_part_holds(&rig.part[k]);
        counts.halved[k] = rig.part[k].halved;
        counts.forced[k] = rig.part[k].forced;
    }
}

static uint32_t turned_back(const counted_t *c, const uint32_t *by_half)
{
    uint32_t late = 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) if (by_half[k] && !rig.part[k].halved) late += c->whole[k] - c->half[k];
    return late;
}

static uint32_t played(const counted_t *c)
{
    uint32_t is = c->base - (rig.drums.dull ? c->less : 0u);
    for (uint32_t k = 0; k < SND_KINDS; k++) is += rig.part[k].halved ? c->half[k] : c->whole[k];
    return is;
}

static int32_t too_low(const counted_t *c) { return (int32_t)played(c) - (int32_t)rig.claimed; }

static uint32_t count_is_whole(void)
{
    static const uint16_t HANDS[] = {80, 126, 275};
    static const char *const WHY[2] = {"taken off twice", "for another reason"};
    uint32_t wrong[2] = {0}, blocks = 0, thinned = 0, pushed = 0, dull = 0, lags = 0, tight = 0, forced_whole = 0;
    int32_t worst[2] = {0}, worst_lag = 0;
    for (uint32_t style = 0; style < SND_STYLES; style++) for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t h = 0; h < 3; h++) for (uint32_t notes = 1; notes < 7; notes++) {
        rig_ready(style, kit);
        drums_dialled();
        int was_low = 0;
        for (uint32_t b = 0; b < QUIET + RUNS; b++) {
            starts();
            if (b == QUIET) { chord(notes, 0, SND_LIVE, 1); struck(2u * notes); }
            snd_rig_beside(&rig, b == QUIET ? HANDS[h] : 80u);
            snd_rig_crowd(&rig);
            counted_t c = counts;
            uint32_t by_half[SND_KINDS], twice = 0;
            int slim = 0;
            for (uint32_t k = 0; k < SND_KINDS; k++) {
                const snd_part_t *p = &rig.part[k];
                uint32_t dark = p->crowded && !c.held[k];
                slim |= p->slim;
                by_half[k] = c.halved[k] || p->forced || dark;
                if (dark && p->forced && !c.halved[k] && !c.forced[k]) twice += c.whole[k] - c.half[k];
            }
            renders();
            if (b < QUIET) continue;
            for (uint32_t k = 0; k < SND_KINDS; k++) forced_whole += rig.part[k].forced && !rig.part[k].halved && c.whole[k] != c.half[k];
            int32_t lag = (int32_t)turned_back(&c, by_half), low = too_low(&c) - lag;
            blocks++;
            pushed += probe_first > probe_most;
            dull += rig.drums.dull != 0;
            thinned += slim != 0;
            lags += lag > 0;
            tight += lag > 0 && rig.claimed + (uint32_t)lag > probe_most;
            if (lag > worst_lag) worst_lag = lag;
            if (lag > 0 && was_low) low += lag;
            was_low = lag > 0;
            if (low <= 2) continue;
            uint32_t other = twice == 0 || lag > 0;
            if (!wrong[other]++ || low > worst[other]) printf("  count: %s: style %u, kit %s, %u notes a track, %u us of controls, block %u after the strike: the rule goes on with %u, what plays counts %u, limit %u; half rate %u%u%u%u, crowded %u%u%u%u, forced %u%u%u%u\n", WHY[other], style, SND_KIT_NAME[kit], notes, b == QUIET ? HANDS[h] : 80u, b - QUIET, rig.claimed, rig.claimed + (uint32_t)low, probe_most, rig.part[0].halved, rig.part[1].halved, rig.part[2].halved, rig.part[3].halved, rig.part[0].crowded, rig.part[1].crowded, rig.part[2].crowded, rig.part[3].crowded, rig.part[0].forced, rig.part[1].forced, rig.part[2].forced, rig.part[3].forced);
            if (low > worst[other]) worst[other] = low;
        }
    }
    for (uint32_t w = 0; w < 2; w++) printf("%s count: too low %s in %u of %u blocks, at most by %d units of both cores\n", wrong[w] ? "FAULT" : "ok   ", WHY[w], wrong[w], blocks, worst[w]);
    printf("said  count: %u blocks over the limit at first, %u with drums at half the rate, %u with thinned stacks; a track that turns back to the whole rate is counted a block late in %u blocks, at most by %d units, in %u of them what plays is then over the limit\n", pushed, dull, thinned, lags, worst_lag, tight);
    printf("%s count: a track forced to half the rate plays at the whole rate in %u blocks\n", forced_whole ? "FAULT" : "ok   ", forced_whole);
    return wrong[0] || wrong[1] || forced_whole;
}

static uint32_t freed_in_time(void)
{
    static const uint16_t HANDS[] = {80, 126, 195, 275};
    uint32_t freed = 0, wrong = 0, worst = 0;
    for (uint32_t style = 0; style < SND_STYLES; style++) for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t h = 0; h < 4; h++) for (uint32_t notes = 1; notes < 7; notes++) for (uint32_t drums_too = 0; drums_too < 13; drums_too += 4) {
        rig_ready(style, kit);
        drums_dialled();
        for (uint32_t b = 0; b < 40; b++) { starts(); snd_rig_beside(&rig, HANDS[h]); snd_rig_crowd(&rig); renders(); }
        for (uint32_t k = 0; k < SND_KINDS; k++) { rig.part[k].forced = rig.part[k].halved = 1; rig.forced[k] = 0; }
        starts();
        chord(notes, 0, SND_LIVE, 1);
        struck(drums_too);
        snd_rig_beside(&rig, HANDS[h]);
        snd_rig_crowd(&rig);
        uint32_t free = 0;
        for (uint32_t k = 0; k < SND_KINDS; k++) free += !rig.part[k].forced;
        renders();
        if (!free) continue;
        freed++;
        uint32_t is = played(&counts);
        if (is <= probe_most + 2u) continue;
        if (!wrong++ || is - probe_most > worst) printf("  freed: style %u, kit %s, %u notes a track, %u drums, %u us of controls: %u tracks are let free, the rule goes on with %u, what plays counts %u, limit %u\n", style, SND_KIT_NAME[kit], notes, drums_too, HANDS[h], free, rig.claimed, is, probe_most);
        if (is - probe_most > worst) worst = is - probe_most;
    }
    printf("%s freed: forced tracks are let free in %u settings, in %u of them what plays is over the limit in that block, at most by %u units\n", wrong || !freed ? "FAULT" : "ok   ", freed, wrong, worst);
    return wrong || !freed;
}

static uint32_t could_go(void)
{
    uint32_t n = 0;
    for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) for (uint32_t i = 0; i < rig.part[k].count; i++) {
        const snd_voice_t *v = &rig.part[k].voices[i];
        n += v->part_of_loud && !v->gate && !v->wait && !v->leaves && rig.now - v->when >= SND_CROWD_STRUCK;
    }
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        const snd_drum_voice_t *v = &rig.drums.voice[d];
        n += v->sounds && !v->leaves && !(rig.drums.kicks >> d & 1u) && !v->burst_left && rig.now - v->when >= SND_CROWD_STRUCK;
    }
    return n;
}

static uint32_t room_at(uint32_t hands)
{
    uint32_t effects = SND_CROWD_EFFECTS + (rig.shines ? 16u : 0u);
    return 2u * (SND_CROWD_LONGEST - 22u - hands) + (effects < hands ? effects : hands);
}

static uint32_t tails_run(uint32_t style, uint32_t kit, uint32_t steady, uint32_t press, uint32_t *at_press, uint32_t *loud, uint32_t *too_many, uint32_t *too_few, int says)
{
    uint32_t dull = 0;
    float usual = (float)SND_CROWD_BESIDE;
    rig_ready(style, kit);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_set(&rig, k, SND_RELEASE, 13000);
    for (uint32_t d = 0; d < SND_DRUMS; d++) snd_drum_set(&rig.drums, d, SND_DRUM_DECAY, 13000);
    drums_dialled();
    for (uint32_t b = 0; b < LONG; b++) {
        starts();
        if (b == 10) chord(4, 0, SND_LIVE, 1);
        if (b == 60) chord(4, 0, SND_LIVE, 0);
        if (b == 90) chord(3, 2, SND_LOOPS, 1);
        if (b == 100 || b == 180 || b == 240) struck(SND_DRUMS);
        if (b == 130) chord(3, 2, SND_LOOPS, 0);
        if (b == 170) chord(2, 5, SND_LIVE, 1);
        uint32_t hands = b == PRESSED ? press : steady;
        usual += ((float)hands - usual) * (1.0f / 128.0f);
        uint32_t rest = (uint32_t)usual < hands ? (uint32_t)usual : hands;
        uint32_t was = rig.shed, loud_was = rig.lost;
        snd_rig_beside(&rig, hands);
        uint32_t room = room_at(rest);
        snd_rig_crowd(&rig);
        uint32_t before = counts.leaving, over = probe_first + 2u * SND_CROWD_EARLY > room ? probe_first + 2u * SND_CROWD_EARLY - room : 0u, enough = (over + 19u) / 20u, marked = rig.shed - was;
        if (b == PRESSED) { *at_press = marked; *loud = rig.lost - loud_was; }
        if (marked && marked + before > enough) {
            uint32_t extra = marked + before - enough;
            if (says && extra > *too_many) printf("  tails: style %u, kit %s, controls %u, press %u, block %u: %u over the limit is %u tails, %u were fading already and %u more are let go\n", style, SND_KIT_NAME[kit], steady, press, b, over, enough, before, marked);
            if (extra > *too_many) *too_many = extra;
        }
        uint32_t missing = rig.claimed > room ? rig.claimed - room : 0u, fading = 20u * leaving();
        if (missing > fading && could_go()) {
            uint32_t short_of = (missing - fading + 19u) / 20u;
            if (says && short_of > *too_few) printf("  tails: style %u, kit %s, controls %u, press %u, block %u: %u over the limit, %u tails fade, the rule believes %u, %u could still go and none does\n", style, SND_KIT_NAME[kit], steady, press, b, missing, fading / 20u, snd_rig_going(&rig), could_go());
            if (short_of > *too_few) *too_few = short_of;
        }
        renders();
        dull += rig.drums.dull != 0;
    }
    return dull;
}

static uint32_t tails(void)
{
    static const uint16_t STEADY[] = {80, 126, 195, 275};
    uint32_t too_many = 0, too_few = 0, settings = 0, pressed = 0, pressed_loud = 0, alone = 0, dull = 0, dull_alone = 0, blocks = 0;
    for (uint32_t style = 0; style < SND_STYLES; style++) for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t h = 0; h < 4; h++) {
        uint32_t at_press = 0, loud = 0, none = 0, no_loud = 0;
        dull += tails_run(style, kit, STEADY[h], 275, &at_press, &loud, &too_many, &too_few, 1);
        dull_alone += tails_run(style, kit, STEADY[h], STEADY[h], &none, &no_loud, &too_many, &too_few, 0);
        settings++;
        blocks += LONG;
        if (STEADY[h] == 275) continue;
        pressed += at_press;
        pressed_loud += loud;
        alone += none;
    }
    printf("%s tails: at most %u more let go than the count asks for, %u settings\n", too_many ? "FAULT" : "ok   ", too_many, settings);
    printf("%s tails: at most %u too few let go while some could, %u settings\n", too_few ? "FAULT" : "ok   ", too_few, settings);
    printf("said  one press of 275 us among light blocks lets %u tails go in its own block, %u of them loud, against %u without the press; each is still rendered in that block, so none of them shortens it; drums at half the rate in %.1f%% of the blocks, %.1f%% without the press\n", pressed, pressed_loud, alone, 100.0 * dull / blocks, 100.0 * dull_alone / blocks);
    return too_many || too_few;
}

static uint32_t stop_kit, stop_low, stop_block;

static void divided(int signal)
{
    (void)signal;
    printf("FAULT stops: a division by zero, kit %s, tune %s, block %u of the tape stop\n", SND_KIT_NAME[stop_kit], stop_low ? "at the bottom" : "in the middle", stop_block);
    fflush(stdout);
    _exit(1);
}

static uint32_t still_tones(void)
{
    uint32_t still = 0;
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        const snd_drum_voice_t *v = &rig.drums.voice[d];
        uint32_t length = rig.drums.hiss_length[d];
        if (!length || !(v->plan.metal > 0.0f) || d == rig.drums.shots) continue;
        for (uint32_t m = 0; m < 6; m++) still += !((v->plan.metal_step[m] + (1u << 31) / length) & ~(0xFFFFFFFFu / length));
    }
    return still;
}

static uint32_t stops(void)
{
    enum { PLAYS = 1500, STOPPED = 1500, AGAIN = 800 };
    uint32_t metal_kits = 0, still = 0, looped = 0, wrong = 0;
    double loudest = 0.0;
    signal(SIGFPE, divided);
    for (stop_kit = 0; stop_kit < SND_KITS; stop_kit++) for (stop_low = 0; stop_low < 2; stop_low++) {
        uint32_t metals = 0;
        rig_ready(0, stop_kit);
        for (uint32_t d = 0; d < SND_DRUMS; d++) {
            metals += SND_KIT[stop_kit][d].metal > 0.0f;
            if (stop_low) snd_drum_set(&rig.drums, d, SND_DRUM_TUNE, 0);
        }
        metal_kits += metals != 0 && !stop_low;
        for (uint32_t b = 0; b < PLAYS + STOPPED + AGAIN; b++) {
            stop_block = b < PLAYS ? 0u : b - PLAYS;
            if (b == PLAYS) snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 1);
            if (b == PLAYS + STOPPED) snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 0);
            if (b % 45u == 0u) struck(SND_DRUMS);
            rig.drums.dull = b / 60u % 2u ? 9 : 0;
            snd_rig_block(&rig, left, right, SND_BLOCK);
            still += still_tones();
            for (uint32_t d = 0; d < SND_DRUMS; d++) looped += rig.drums.voice[d].sounds && rig.drums.voice[d].looped && rig.drums.voice[d].plan.metal > 0.0f;
            for (uint32_t i = 0; i < SND_BLOCK; i++) {
                double x = fmax(fabs((double)left[i]), fabs((double)right[i]));
                if (!isfinite((double)left[i]) || !isfinite((double)right[i]) || x > 1.5) wrong++;
                else loudest = fmax(loudest, x);
            }
        }
    }
    printf("%s stops: tape stop and back in %u kits, %u of them with metal, tune in the middle and at the bottom: %u steps outside the range, loudest %.2f; looped metal in %u blocks, a tone of zero hertz met %u times\n", wrong || !still || !looped ? "FAULT" : "ok   ", (uint32_t)SND_KITS, metal_kits, wrong, loudest, looped, still);
    return wrong || !still || !looped;
}

int main(int count, char **given)
{
    if (count < 2) return 2;
    if (!strcmp(given[1], "joins")) return (int)joins();
    if (!strcmp(given[1], "count")) return (int)count_is_whole();
    if (!strcmp(given[1], "freed")) return (int)freed_in_time();
    if (!strcmp(given[1], "tails")) return (int)tails();
    if (!strcmp(given[1], "stops")) return (int)stops();
    return 2;
}
