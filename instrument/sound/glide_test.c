/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "sounds.h"
#include "voice.h"

enum { FRAMES = 30400, VOICES = 5, AT = 22048, TRIES = 64 };
static snd_part_t part;
static snd_voice_t voices[VOICES];
static float low_of[4][FRAMES], high_of[4][FRAMES], mixed[4096];

static const snd_patch_t PLAIN = {.tone = {.sine = 0.9f, .saw = 0.2f, .bite = 0.5f}, .kind = SND_LEAD, .width = 1, .restart = 1, .cutoff = 70.0f, .resonance = 0.3f, .contour = 30.0f, .track = 0.5f,
    .attack = 0.001f, .decay = 3.0f, .sustain = 0.9f, .release = 0.1f, .open_attack = 0.001f, .open_decay = 0.15f, .ratio = 3.0f, .push = 1.0f, .level = 0.4f};

static void render(const snd_patch_t *patch, float *to)
{
    float left[SND_BLOCK], right[SND_BLOCK];
    snd_part_start(&part, voices, VOICES, patch, 3);
    snd_part_on(&part, 48, 100);
    for (uint32_t at = 0; at + SND_BLOCK <= FRAMES; at += SND_BLOCK) {
        for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = right[i] = 0.0f;
        (void)snd_part_block(&part, left, right, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) to[at + i] = left[i];
    }
}

static double band_at(int shape, double s, int i)
{
    if (i < 0) return 0.0;
    int k = i / SND_BLOCK, in = i % SND_BLOCK;
    double was = 1.0 - pow(1.0 - s, k), now = 1.0 - pow(1.0 - s, k + 1);
    if (shape == 0) return now;
    if (shape == 1) return was + (now - was) * (in + 1) / SND_BLOCK;
    return was + (now - was) * (in / 8 + 1) / 4.0;
}

static double worst(uint32_t sound, int shape, double s)
{
    double most = 0;
    for (uint32_t down = 0; down < 2; down++)
        for (uint32_t t = 0; t < TRIES; t++) {
            uint32_t c = AT + t * SND_BLOCK;
            for (uint32_t j = 0; j < 2048 + 64; j++) {
                uint32_t at = c - 64 + j;
                double b = band_at(shape, s, (int)j - 64);
                if (down) b = 1.0 - b;
                mixed[j] = (float)(low_of[sound][at] + b * ((double)high_of[sound][at] - (double)low_of[sound][at]));
            }
            double ratio = jolt_of(mixed + 60, 2048) / fmax(jolt_of(low_of[sound] + 12000, 10000), jolt_of(high_of[sound] + 12000, 10000));
            if (ratio > most) most = ratio;
        }
    return most;
}

int main(void)
{
    snd_patch_t p[4] = {PLAIN, PLAIN, PLAIN, PLAIN};
    p[1].cutoff = 55.0f;
    p[2].resonance = 0.85f;
    p[3].tone = (snd_tone_t){.saw = 1.0f};
    for (uint32_t n = 0; n < 4; n++) {
        p[n].band = 0.0f;
        render(&p[n], low_of[n]);
        p[n].band = 1.0f;
        render(&p[n], high_of[n]);
    }
    static const double S[] = {1.0, 0.5, 0.25, 0.144, 0.072, 0.036, 0.018};
    static const char *const NAME[] = {"step", "ramp", "span"};
    for (int shape = 0; shape < 3; shape++)
        for (uint32_t n = 0; n < 7; n++) {
            if (shape && n > 3) break;
            double s = S[n], ms = s >= 1.0 ? 1000.0 * SND_BLOCK / 44100.0 : ceil(log(0.05) / log(1.0 - s)) * 1000.0 * SND_BLOCK / 44100.0;
            printf("ERRORFREE %s share %.3f, 95%% after %.1f ms: jolt ratio", NAME[shape], s, ms);
            for (uint32_t k = 0; k < 4; k++) printf(" %.2f", worst(k, shape, s));
            printf("\n");
        }
    return 0;
}
