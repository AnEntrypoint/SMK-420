/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "sounds.h"
#include "voice.h"

enum { FRAMES = 30400, VOICES = 5, AT = 22048, TRIES = 64 };
static snd_part_t part;
static snd_voice_t voices[VOICES];
static float left[FRAMES], steady[2][FRAMES];

static const snd_patch_t PLAIN = {.tone = {.sine = 0.9f, .saw = 0.2f, .bite = 0.5f}, .kind = SND_LEAD, .width = 1, .restart = 1, .cutoff = 70.0f, .resonance = 0.3f, .contour = 30.0f, .track = 0.5f,
    .attack = 0.001f, .decay = 3.0f, .sustain = 0.9f, .release = 0.1f, .open_attack = 0.001f, .open_decay = 0.15f, .ratio = 3.0f, .push = 1.0f, .level = 0.4f};

static uint32_t render(snd_patch_t patch, int dirt, float from, float to, uint32_t change, float *out)
{
    float l[SND_BLOCK], r[SND_BLOCK];
    uint32_t settled = 0;
    *(dirt ? &patch.dirt : &patch.band) = from;
    snd_part_start(&part, voices, VOICES, &patch, 3);
    snd_part_on(&part, 48, 100);
    for (uint32_t at = 0; at + SND_BLOCK <= FRAMES; at += SND_BLOCK) {
        if (at == change) *(dirt ? &part.patch.dirt : &part.patch.band) = to;
        for (uint32_t i = 0; i < SND_BLOCK; i++) l[i] = r[i] = 0.0f;
        (void)snd_part_block(&part, l, r, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) out[at + i] = l[i];
        if (at >= change && !settled && fabsf((dirt ? part.dirt : part.band) - to) <= 0.05f * fabsf(to - from)) settled = at + SND_BLOCK - change;
    }
    return settled;
}

int main(void)
{
    snd_patch_t p[4] = {PLAIN, PLAIN, PLAIN, PLAIN};
    p[1].cutoff = 55.0f;
    p[2].resonance = 0.85f;
    p[3].tone = (snd_tone_t){.saw = 1.0f};
    for (int dirt = 0; dirt < 2; dirt++) {
        printf("ERRORFREE %s jolt ratio, worst of %d moments, both ways, four sounds:", dirt ? "dirt" : "band", TRIES);
        uint32_t slowest = 0;
        for (uint32_t n = 0; n < 4; n++) {
            double most = 0;
            for (uint32_t down = 0; down < 2; down++) {
                float from = down ? 1.0f : 0.0f, to = 1.0f - from;
                (void)render(p[n], dirt, from, from, 0xffffffffu, steady[0]);
                (void)render(p[n], dirt, to, to, 0xffffffffu, steady[1]);
                double base = fmax(jolt_of(steady[0] + 12000, 10000), jolt_of(steady[1] + 12000, 10000));
                for (uint32_t t = 0; t < TRIES; t++) {
                    uint32_t c = AT + t * SND_BLOCK, settled = render(p[n], dirt, from, to, c, left);
                    if (settled > slowest) slowest = settled;
                    double ratio = jolt_of(left + c - 4, 2048) / base;
                    if (ratio > most) most = ratio;
                }
            }
            printf(" %.2f", most);
        }
        printf(", 95%% after %.1f ms\n", slowest * 1000.0 / 44100.0);
    }
    return 0;
}
