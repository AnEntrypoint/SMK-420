/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct snd_part;
static const struct snd_part *audit_part;
static int audit_rate, audit_rule = 1;
static unsigned audit_all;
#include "voice.h"
#include "rig.h"
#ifndef EXCESS
#define EXCESS(part) (part)->excess
#endif

enum { SIXTEENTH = 167, BAR = 16 * SIXTEENTH, BARS = 8, BLOCKS = BARS * BAR, AFTER = 45, FRAMES = AFTER * SND_BLOCK, MS = 44, PIECES = BARS * 16, TURNS = 24, REST = 1200 };
static snd_rig_t rig, kept, gone_on;
static uint8_t tape[66400] __attribute__((aligned(8)));
static int16_t room[SND_REVERB_WORDS];
static const uint8_t NOTES[SND_KINDS][5] = {[SND_BASS] = {36}, [SND_LEAD] = {72}, [SND_STAB] = {60, 63, 67, 70}, [SND_PAD] = {48, 55, 60, 63, 67}};
static const char *const KIND[SND_KINDS] = {"bass", "lead", "stab", "pad"};
static const char *const WAY[3] = {"held", "struck", "mixed"};
static uint32_t chord[SND_KINDS] = {1, 1, 4, 5}, struck, dress;
static uint8_t rate[2][SND_KINDS][BLOCKS];

typedef struct { double x[4], y[4]; } sharp_t;
static double sharp_step(sharp_t *s, uint32_t stage, double x)
{
    static const double Q[2] = {0.5411961, 1.3065630};
    double w = 2.0 * M_PI * 9000.0 * 544.0 / 24e6, a = sin(w) / (2.0 * Q[stage]), c = cos(w), one = 1.0 + a, *u = s->x + 2 * stage, *v = s->y + 2 * stage;
    double y = ((1.0 + c) * 0.5 * (x - 2.0 * u[0] + u[1]) + 2.0 * c * v[0] - (1.0 - a) * v[1]) / one;
    u[1] = u[0]; u[0] = x; v[1] = v[0]; v[0] = y;
    return y;
}
static double decibels(double power) { return 10.0 * log10(power + 1e-20); }

static void begin(uint32_t style)
{
    snd_rig_start(&rig, tape, sizeof tape, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style);
    snd_rig_kit(&rig, style % (SND_KITS ? SND_KITS : 1u));
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 0); snd_rig_set(&rig, t, SND_TRACK_DELAY, 0); if (dress) snd_rig_set(&rig, t, SND_TRACK_DRIVE, 6000); if (dress > 1) snd_rig_set(&rig, t, SND_FILTER, 8600); }
}
static void block(float *both)
{
    float l[SND_BLOCK], r[SND_BLOCK];
    snd_rig_block(&rig, l, r, SND_BLOCK);
    if (both) for (uint32_t i = 0; i < SND_BLOCK; i++) { both[2 * i] = l[i]; both[2 * i + 1] = r[i]; }
}
static void events(uint32_t at, int only)
{
    if (at % SIXTEENTH) return;
    uint32_t step = at / SIXTEENTH;
    for (uint32_t k = 0; k < SND_KINDS; k++) if (only < 0 || only == (int)k) for (uint32_t i = 0; i < chord[k]; i++) {
        int again = struck == 1u || (struck == 2u && !(i & 1u));
        uint32_t source = struck == 2u && again ? SND_LOOPS + 1u : SND_LIVE;
        if (again && step % 8u == 6u) snd_part_off_from(&rig.part[k], NOTES[k][i], source);
        if (again ? step % 8u == 0u : !step) snd_part_on_from(&rig.part[k], NOTES[k][i], 100, source);
    }
    if (only >= 0) return;
    if (step % 4u == 0u) snd_rig_hit(&rig, SND_KICK, 110);
    if (step % 4u == 2u) snd_rig_hit(&rig, SND_CLOSED_HAT, 90);
    if (step % 8u == 4u) snd_rig_hit(&rig, SND_SNARE, 110);
}
static void sharp_of(const float *both, uint32_t at, sharp_t *s, double *high, double *whole)
{
    for (uint32_t i = 0; i < SND_BLOCK; i++) {
        double x = 0.5 * ((double)both[2 * i] + (double)both[2 * i + 1]), y = sharp_step(s, 1, sharp_step(s, 0, x));
        high[at / SIXTEENTH] += y * y;
        whole[at / SIXTEENTH] += x * x;
    }
}
static void all_of(uint32_t style, uint32_t rule, uint32_t blocks, uint32_t *least, uint32_t *most, double *high, double *whole)
{
    sharp_t s = {{0}, {0}};
    float both[2 * SND_BLOCK];
    audit_part = 0;
    audit_rule = 1;
    begin(style);
    for (uint32_t b = 0; b < REST; b++) block(0);
    audit_rule = (int)rule;
    *least = ~0u;
    *most = 0;
    for (uint32_t b = 0; b < blocks; b++) {
        events(b, -1);
        block(both);
        if (b > 2) { *least = audit_all < *least ? audit_all : *least; *most = audit_all > *most ? audit_all : *most; }
        if (!high) continue;
        for (uint32_t k = 0; k < SND_KINDS; k++) rate[rule][k][b] = rig.part[k].halved;
        sharp_of(both, b, &s, high, whole);
    }
}

static double level(const float *x, uint32_t from, uint32_t frames)
{
    double sum = 0.0;
    for (uint32_t i = 2u * from; i < 2u * (from + frames); i++) sum += (double)x[i] * (double)x[i];
    return decibels(sum / (2.0 * frames));
}
static double sharpest(const float *x, uint32_t from, uint32_t to)
{
    double most = -200.0;
    for (uint32_t w = from; w < to; w++) {
        double sum = 0.0;
        for (uint32_t i = 2u * MS * w; i < 2u * MS * (w + 1u); i++) {
            double bend = (double)x[i] - 4.0 * (double)x[i + 2] + 6.0 * (double)x[i + 4] - 4.0 * (double)x[i + 6] + (double)x[i + 8];
            sum += bend * bend;
        }
        most = fmax(most, decibels(sum / (2.0 * MS)));
    }
    return most;
}
static void one_block(uint32_t b, uint32_t k, uint32_t halved, float *to) { events(b, (int)k); audit_rate = (int)halved; block(to); }

static uint32_t alone(uint32_t style, uint32_t k, uint32_t rule, double *high, double *whole, double *worst, uint32_t *over)
{
    static float before[2 * FRAMES], real[4 * FRAMES], other[4 * FRAMES], now[2 * SND_BLOCK];
    sharp_t s = {{0}, {0}};
    uint32_t seen = 0;
    audit_rule = 0;
    begin(style);
    audit_part = &rig.part[k];
    audit_rate = rate[rule][k][0];
    for (uint32_t b = 0; b < REST; b++) block(0);
    memset(before, 0, sizeof before);
    for (uint32_t b = 0; b < BLOCKS; b++) {
        uint32_t halved = rate[rule][k][b], was = b ? rate[rule][k][b - 1] : halved;
        if (halved != was) kept = rig;
        one_block(b, k, halved, now);
        sharp_of(now, b, &s, high, whole);
        memmove(before, before + 2 * SND_BLOCK, sizeof before - sizeof now);
        memcpy(before + 2 * (FRAMES - SND_BLOCK), now, sizeof now);
        if (halved == was || !worst || seen >= TURNS || b < AFTER || b + AFTER >= BLOCKS) continue;
        seen++;
        memcpy(real, before, sizeof before);
        memcpy(other, before, sizeof before);
        gone_on = rig;
        for (uint32_t a = 1; a < AFTER; a++) one_block(b + a, k, rate[rule][k][b + a], real + 2 * (FRAMES - SND_BLOCK) + 2u * SND_BLOCK * a);
        rig = kept;
        for (uint32_t a = 0; a < AFTER; a++) one_block(b + a, k, was, other + 2 * (FRAMES - SND_BLOCK) + 2u * SND_BLOCK * a);
        rig = gone_on;
        const uint32_t turn = (FRAMES - SND_BLOCK) / MS;
        double loud = level(real, FRAMES - SND_BLOCK, FRAMES);
        if (loud < -80.0) continue;
        double first = sharpest(real, turn - 1u, turn + 3u), usual = fmax(sharpest(real, 1, turn - 1u), sharpest(real, turn + 3u, 2u * turn - 2u)), without = sharpest(other, 1, 2u * turn - 2u);
        double more = first - fmax(usual, without);
        *over += more > 3.0;
        *worst = fmax(*worst, more);
        if (more > 3.0) printf("STEP %s %s to %s rate at sixteenth %.1f: %.1f dB more than anything near, %.1f dB to the level of the sound\n", snd_sound(k, style)->name, KIND[k], halved ? "half" : "full", (double)b / SIXTEENTH, more, first - loud);
    }
    return seen;
}

static void beat(uint32_t style, uint32_t over, uint32_t limit)
{
    uint32_t least, most, chosen[4] = {0, 0, 0, 0}, best = over ? ~0u : 0u;
    for (uint32_t n = 0; n <= 4; n++) for (uint32_t m = 0; m <= 5; m++) for (uint32_t l = 0; l < 3; l++) {
        chord[SND_LEAD] = 1; dress = l; chord[SND_STAB] = n; chord[SND_PAD] = m;
        all_of(style, 0, BAR / 2, &least, &most, 0, 0);
        if (!n || !m || least > limit) continue;
        if (over ? most > limit && most < best : most <= limit && most > best) { best = most; chosen[0] = 1; chosen[1] = n; chosen[2] = m; chosen[3] = l; }
    }
    if (best == ~0u || !best) { printf("CASE %u %s %s none\n", style, WAY[struck], over ? "over" : "under"); return; }
    dress = chosen[3]; chord[SND_LEAD] = chosen[0]; chord[SND_STAB] = chosen[1]; chord[SND_PAD] = chosen[2];
    double high[2][PIECES] = {{0}}, whole[2][PIECES] = {{0}};
    all_of(style, 0, BLOCKS, &least, &most, high[0], whole[0]);
    uint32_t plain_least = least, plain_most = most;
    all_of(style, 1, BLOCKS, &least, &most, high[1], whole[1]);
    double low = 0, up = 0;
    for (uint32_t i = 0; i < PIECES; i++) { double d = decibels(high[1][i]) - decibels(high[0][i]); low = fmin(low, d); up = fmax(up, d); }
    printf("CASE %u %s %s stab %u pad %u effects %u count %u to %u, mix above 9 kHz %.1f to %+.1f dB\n", style, WAY[struck], over ? "over" : "under", chosen[1], chosen[2], chosen[3], plain_least, plain_most, low, up);
    double loudest = 0;
    for (uint32_t i = 0; i < PIECES; i++) loudest = fmax(loudest, whole[0][i]);
    for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) {
        uint32_t turns[BARS] = {0}, half = 0, all = 0, plain = 0;
        for (uint32_t b = 0; b < BLOCKS; b++) { half += rate[1][k][b]; if (b) { uint32_t t = rate[1][k][b] != rate[1][k][b - 1]; turns[b / BAR] += t; all += t; plain += rate[0][k][b] != rate[0][k][b - 1]; } }
        double h[2][PIECES] = {{0}}, w[2][PIECES] = {{0}}, worst = -99, mean[BARS] = {0};
        uint32_t steps = 0;
        if (memcmp(rate[0][k], rate[1][k], BLOCKS)) { alone(style, k, 0, h[0], w[0], 0, 0); alone(style, k, 1, h[1], w[1], &worst, &steps); }
        double before = 0, fell = 0, rose = 0, share = -200;
        uint32_t jumps = 0;
        for (uint32_t i = 0; i < PIECES; i++) {
            if (h[0][i] <= loudest * 1e-6 && h[1][i] <= loudest * 1e-6) continue;
            double d = decibels(h[1][i]) - decibels(h[0][i]);
            jumps += fabs(d - before) > 3.0;
            before = d;
            fell = fmin(fell, d);
            rose = fmax(rose, d);
            share = fmax(share, decibels(h[0][i] / loudest));
            mean[i / 16] += d / 16;
        }
        printf("TRACK %u %s %s %s %s turns %u plain %u half %.0f%% bars", style, WAY[struck], over ? "over" : "under", KIND[k], snd_sound(k, style)->name, all, plain, 100.0 * half / BLOCKS);
        for (uint32_t i = 0; i < BARS; i++) printf(" %u", turns[i]);
        printf(" | above 9 kHz %.1f to %+.1f dB, %u jumps, at most %.0f dB to the whole, bars", fell, rose, jumps, share);
        for (uint32_t i = 0; i < BARS; i++) printf(" %.1f", mean[i]);
        printf(" | steps over 3 dB %u worst %.1f\n", steps, worst);
    }
}

static void tone(uint32_t kind, uint32_t style, uint32_t note, uint32_t ruled, uint32_t slow, float add)
{
    const uint32_t down = slow > 1 ? 36u : 0u;
    begin(style);
    snd_part_t *part = &rig.part[kind];
    snd_patch_t p = snd_sound(kind, style)->patch;
    p.width = 1;
    p.restart = 1;
    p.cutoff += ((float)note - 48.0f) * p.track - (float)down;
    p.detune = p.interval = p.spread = p.motion = p.glide = p.track = p.tone.noise = 0.0f;
    p.press = p.strike = p.puff = p.bend = p.squelch = p.vary = p.wander = p.grow = p.strum = p.uneven = p.vowel = 0.0f;
    p.attack = 0.002f;
    p.sustain = p.open_sustain = 1.0f;
    snd_part_sound(part, &p);
    audit_part = ruled ? 0 : part;
    audit_rate = 0;
    for (uint32_t b = 0; b < REST; b++) block(0);
    float both[2 * SND_BLOCK];
    for (uint32_t b = 0; b < 3100u * slow; b++) {
        if (b == 50u) snd_part_on(part, note - down, 100);
        if (b == 300u * slow) part->patch.cutoff += add;
        if (ruled) rig.crowded[kind] = 100;
        block(both);
        if (b >= 1050u * slow && b < 3100u * slow) fwrite(both, sizeof both, 1, stdout);
    }
    fprintf(stderr, "%d %.2f %s", part->halved, (double)EXCESS(part), snd_sound(kind, style)->name);
}

static void real(uint32_t kind, uint32_t style, uint32_t note)
{
    for (uint32_t ruled = 0; ruled < 2; ruled++) {
        uint32_t half = 0;
        audit_part = 0;
        begin(style);
        for (uint32_t b = 0; b < REST; b++) block(0);
        for (uint32_t b = 0; b < 1400; b++) {
            if (b == 50u) snd_part_on(&rig.part[kind], note, 100);
            if (ruled) rig.crowded[kind] = 100;
            block(0);
            half += b >= 60u && rig.part[kind].halved;
        }
        printf("%.3f ", (double)half / 1340.0);
    }
}

int main(int count, char **given)
{
    if (count > 4 && !strcmp(given[1], "real")) { real((uint32_t)atoi(given[2]), (uint32_t)atoi(given[3]), (uint32_t)atoi(given[4])); return 0; }
    if (count > 6 && !strcmp(given[1], "tone")) { tone((uint32_t)atoi(given[2]), (uint32_t)atoi(given[3]), (uint32_t)atoi(given[4]), (uint32_t)atoi(given[5]), (uint32_t)atoi(given[6]), count > 7 ? (float)atof(given[7]) : 0.0f); return 0; }
    if (count > 1 && !strcmp(given[1], "styles")) { printf("%u", (unsigned)SND_STYLES); return 0; }
    for (struck = 0; struck < 3; struck++) for (uint32_t over = 0; over < 2; over++) for (uint32_t s = 0; s < SND_STYLES; s++) { beat(s, over, 570); fflush(stdout); }
    return 0;
}
