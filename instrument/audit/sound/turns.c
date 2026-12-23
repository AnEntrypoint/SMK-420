/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice.h"
#include "rig.h"

enum { AFTER = 45, FRAMES = AFTER * SND_BLOCK, MS = 44, WINDOWS = FRAMES / MS };

static snd_rig_t rig, kept, gone_on;
static uint8_t tape[66400] __attribute__((aligned(8)));
static int16_t room[SND_REVERB_WORDS];
static const char *const KIND[4] = {"bass", "lead", "stab", "pad"};
static const char *const HELD[6] = {"note 36", "note 48", "note 60", "note 72", "chord 48 55 60 64", "chord 60 63 67 70"};
static const uint8_t NOTES[6][4] = {{36}, {48}, {60}, {72}, {48, 55, 60, 64}, {60, 63, 67, 70}};

static void play(snd_part_t *part, float *to)
{
    float l[SND_BLOCK] = {0}, r[SND_BLOCK] = {0};
    snd_part_block(part, l, r, SND_BLOCK);
    for (uint32_t i = 0; i < SND_BLOCK; i++) { to[2 * i] = l[i]; to[2 * i + 1] = r[i]; }
}

static void step(snd_part_t *part, uint32_t at, uint32_t blocks, float *to)
{
    uint32_t half = blocks / 2u, place = at < half ? at : blocks - 1u - at;
    snd_part_set(part, SND_FILTER, (int32_t)(place * 16383u / half));
    play(part, to);
}

static double level(const float *x, uint32_t from, uint32_t frames)
{
    double sum = 0.0;
    for (uint32_t i = 2u * from; i < 2u * (from + frames); i++) sum += (double)x[i] * (double)x[i];
    return 10.0 * log10(sum / (2.0 * frames) + 1e-20);
}

static void sharp(float *x)
{
    for (uint32_t side = 0; side < 2; side++) for (int pass = 0; pass < 2; pass++) {
        float low = x[side];
        for (uint32_t i = side; i < 2u * FRAMES; i += 2) { low += 0.25f * (x[i] - low); x[i] -= low; }
    }
}

static int ascending(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

int main(int count, char **given)
{
    uint32_t blocks = count > 1 ? (uint32_t)atoi(given[1]) : 8000u, turns = 0, heard = 0;
    static float real[2 * FRAMES], other[2 * FRAMES], apart[2 * FRAMES], block[2 * SND_BLOCK];
    for (uint32_t kind = 0; kind < 4; kind++) for (uint32_t style = 0; style < 6; style++) for (int res = -1; res < 3; res++) for (uint32_t held = 0; held < 6; held++) {
        if (snd_sound(kind, style)->patch.mono && held > 3) continue;
        snd_rig_start(&rig, tape, sizeof tape, room);
        snd_rig_sound(&rig, kind, style);
        snd_part_t *part = &rig.part[kind];
        if (res >= 0) snd_part_set(part, SND_RESONANCE, res * 8191);
        snd_part_set(part, SND_SUSTAIN, 16383);
        snd_part_set(part, SND_FILTER, 0);
        for (uint32_t b = 0; b < 400; b++) play(part, block);
        for (uint32_t i = 0; i < 4 && NOTES[held][i]; i++) snd_part_on(part, NOTES[held][i], 100);
        for (uint32_t at = 0; at + AFTER < blocks; at++) {
            kept = rig;
            step(part, at, blocks, real);
            if (!part->turned) continue;
            int halved = part->halved;
            gone_on = rig;
            for (uint32_t b = 1; b < AFTER; b++) step(part, at + b, blocks, real + 2u * SND_BLOCK * b);
            rig = kept;
            audit_rate = !halved;
            for (uint32_t b = 0; b < AFTER; b++) step(part, at + b, blocks, other + 2u * SND_BLOCK * b);
            audit_rate = -1;
            rig = gone_on;
            double loud = level(real, 0, FRAMES);
            if (loud < -80.0) continue;
            for (uint32_t i = 0; i < 2u * FRAMES; i++) apart[i] = real[i] - other[i];
            double whole = level(apart, 0, 2u * MS);
            sharp(apart);
            double later[WINDOWS], first = -200.0;
            uint32_t n = 0;
            for (uint32_t w = 0; w < WINDOWS; w++) {
                double x = level(apart, w * MS, MS);
                if (w < 3) first = x > first ? x : first;
                else if (w >= 10) later[n++] = x;
            }
            qsort(later, n, sizeof *later, ascending);
            turns++;
            heard += first - loud > -60.0 && first - later[n / 2] > 6.0;
            printf("%.1f %.1f %.1f %s %s %s resonance %s %s at filter %d\n", first - loud, first - later[n / 2], whole - loud, KIND[kind], snd_sound(kind, style)->name, HELD[held], res < 0 ? "as it is" : res == 0 ? "0" : res == 1 ? "half" : "full", halved ? "to half rate" : "to full rate", (int)((at < blocks / 2 ? at : blocks - 1 - at) * 16383u / (blocks / 2)));
        }
    }
    fprintf(stderr, "%u turns, %u with a click over -60 dB and 6 dB over what follows\n", turns, heard);
    return 0;
}
