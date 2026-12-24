/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice.h"
#include "rig.h"

#ifdef RIG
enum { LAST = 4 };
#else
enum { LAST = 3 };
#endif
enum { AFTER = 45, FRAMES = AFTER * SND_BLOCK, MS = 44 };

static snd_rig_t rig, kept, gone_on;
static uint8_t tape[66400] __attribute__((aligned(8)));
static int16_t room[SND_REVERB_WORDS];
static const char *const KIND[4] = {"bass", "lead", "stab", "pad"};
static const char *const HELD[6] = {"note 36", "note 48", "note 60", "note 72", "chord 48 55 60 64", "chord 60 63 67 70"};
static const uint8_t NOTES[6][4] = {{36}, {48}, {60}, {72}, {48, 55, 60, 64}, {60, 63, 67, 70}};

static void play(snd_part_t *part, float *to)
{
    float l[SND_BLOCK] = {0}, r[SND_BLOCK] = {0};
#ifdef RIG
    (void)part;
    snd_rig_block(&rig, l, r, SND_BLOCK);
#else
    snd_part_block(part, l, r, SND_BLOCK);
#endif
    for (uint32_t i = 0; i < SND_BLOCK; i++) { to[2 * i] = l[i]; to[2 * i + 1] = r[i]; }
}

static void step(snd_part_t *part, uint32_t at, uint32_t blocks, float *to)
{
    uint32_t half = blocks / 2u, place = at < half ? at : blocks - 1u - at;
    snd_part_set(part, SND_FILTER, (int32_t)(place * 16383u / half));
#ifdef CROWD
    rig.crowded[part - rig.part] = 100;
#endif
    play(part, to);
}

static double level(const float *x, uint32_t from, uint32_t frames)
{
    double sum = 0.0;
    for (uint32_t i = 2u * from; i < 2u * (from + frames); i++) sum += (double)x[i] * (double)x[i];
    return 10.0 * log10(sum / (2.0 * frames) + 1e-20);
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
        sum = 10.0 * log10(sum / (2.0 * MS) + 1e-20);
        most = sum > most ? sum : most;
    }
    return most;
}

int main(int count, char **given)
{
    uint32_t blocks = count > 1 ? (uint32_t)atoi(given[1]) : 8000u, turns = 0, heard = 0;
    static float before[2 * FRAMES], real[4 * FRAMES], other[4 * FRAMES], block[2 * SND_BLOCK];
    for (uint32_t kind = 0; kind < 4; kind++) for (uint32_t style = 0; style < SND_STYLES; style++) for (int res = -1; res < 3; res++) for (uint32_t held = 0; held < 6; held++) {
        if (snd_sound(kind, style)->patch.mono && held > 3) continue;
        snd_rig_start(&rig, tape, sizeof tape, room);
        snd_rig_sound(&rig, kind, style);
        snd_part_t *part = &rig.part[kind];
        for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 0); snd_rig_set(&rig, t, SND_TRACK_DELAY, 0); }
        if (res >= 0) snd_part_set(part, SND_RESONANCE, res * 8191);
        snd_part_set(part, SND_SUSTAIN, 16383);
        snd_part_set(part, SND_FILTER, 0);
        for (uint32_t b = 0; b < 400; b++) play(part, block);
        for (uint32_t i = 0; i < 4 && NOTES[held][i]; i++) snd_part_on(part, NOTES[held][i], 100);
        for (uint32_t at = 0; at + AFTER < blocks; at++) {
            if (at && at % 400u == 0u) for (uint32_t i = 0; i < 4 && NOTES[held][i]; i++) snd_part_off(part, NOTES[held][i]);
            if (at && at % 400u == 20u) for (uint32_t i = 0; i < 4 && NOTES[held][i]; i++) snd_part_on(part, NOTES[held][i], 100);
            kept = rig;
            memmove(before, before + 2 * SND_BLOCK, sizeof before - sizeof block);
            step(part, at, blocks, real);
            memcpy(before + 2 * (FRAMES - SND_BLOCK), real, sizeof block);
            if (!part->turned || at % 400u < 60u) continue;
            memcpy(real, before, sizeof before);
            memcpy(other, before, sizeof before);
            int halved = part->halved;
            gone_on = rig;
            for (uint32_t b = 1; b < AFTER; b++) step(part, at + b, blocks, real + 2 * (FRAMES - SND_BLOCK) + 2u * SND_BLOCK * b);
            rig = kept;
            audit_rate = !halved;
            for (uint32_t b = 0; b < AFTER; b++) step(part, at + b, blocks, other + 2 * (FRAMES - SND_BLOCK) + 2u * SND_BLOCK * b);
            audit_rate = -1;
            rig = gone_on;
#ifdef CLICK
            for (uint32_t i = 0; i < 2u * SND_BLOCK; i++) real[2 * (FRAMES - SND_BLOCK) + i] += CLICK * powf(0.95f, (float)(i / 2u));
#endif
            double loud = level(real, FRAMES - SND_BLOCK, FRAMES);
            if (loud < -80.0) continue;
            const uint32_t turn = (FRAMES - SND_BLOCK) / MS;
            double first = sharpest(real, turn - 1u, turn + LAST), usual = sharpest(real, 1, turn - 1u), later = sharpest(real, turn + LAST, 2u * turn - 2u), without = sharpest(other, 1, 2u * turn - 2u);
            usual = later > usual ? later : usual;
            usual = without > usual ? without : usual;
            turns++;
            heard += first - usual > 3.0;
            printf("%.1f %.1f %s %s %s resonance %s %s at filter %d\n", first - usual, first - loud, KIND[kind], snd_sound(kind, style)->name, HELD[held], res < 0 ? "as it is" : res == 0 ? "0" : res == 1 ? "half" : "full", halved ? "to half rate" : "to full rate", (int)((at < blocks / 2 ? at : blocks - 1 - at) * 16383u / (blocks / 2)));
        }
    }
    fprintf(stderr, "%u turns in held notes, %u bend the wave 3 dB more than anything within 30 ms on either side and than the same sound that stays at its rate\n", turns, heard);
    return 0;
}
