/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice.h"
#include "rig.h"

static snd_rig_t rig;
static uint8_t tape[66400] __attribute__((aligned(8)));
static int16_t room[SND_REVERB_WORDS];

static void run(uint32_t blocks, int heard)
{
    while (blocks--) {
        float l[SND_BLOCK], r[SND_BLOCK], both[2 * SND_BLOCK];
        snd_rig_block(&rig, l, r, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) { both[2 * i] = l[i]; both[2 * i + 1] = r[i]; }
#ifdef RED
        static float last[2];
        for (uint32_t i = 0; i < 2 * SND_BLOCK; i++) { float x = both[i]; both[i] = 1.05f * (0.8f * x + 0.2f * last[i & 1u]); last[i & 1u] = x; }
#endif
        if (heard) fwrite(both, sizeof both, 1, stdout);
    }
}

int main(int count, char **given)
{
    if (count < 6) return 2;
    int n[10] = {0};
    for (int i = 2; i < count && i < 12; i++) n[i - 2] = atoi(given[i]);
    snd_rig_start(&rig, tape, sizeof tape, room);
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 0); snd_rig_set(&rig, t, SND_TRACK_DELAY, 0); }
    if (!strcmp(given[1], "drum")) {
        snd_rig_kit(&rig, (uint32_t)n[0]);
        run(1600, 0);
        for (int i = 0; i < n[2]; i++) { snd_rig_hit(&rig, (uint32_t)n[1], (uint32_t)n[3]); run(2048, 1); run(1u + 37u * (uint32_t)i % 64u, 0); }
    } else if (!strcmp(given[1], "fresh")) {
        for (int i = 0; i < n[2]; i++) {
            snd_rig_kit(&rig, (uint32_t)(n[0] + 1) % 6u);
            run(1600, 0);
            snd_rig_kit(&rig, (uint32_t)n[0]);
            run((uint32_t)i * 689u / (uint32_t)n[2], 0);
            snd_rig_hit(&rig, (uint32_t)n[1], (uint32_t)n[3]);
            run(2048, 1);
        }
    } else if (!strcmp(given[1], "ring")) {
        uint32_t drum = (uint32_t)n[1], at = 0;
        snd_rig_kit(&rig, (uint32_t)n[0]);
        if (n[4] >= 0) snd_drum_set(&rig.drums, drum, SND_DRUM_DECAY, n[4]);
        run(1600, 0);
        for (int i = 0; i < n[2]; i++) {
            snd_rig_hit(&rig, drum, (uint32_t)n[3]);
            for (int b = 0; b < n[5]; b++, at++) {
#ifdef STRAY
                uint32_t was = rig.drums.voice[drum].from;
                run(1, 1);
                if (b && drum != SND_CLOSED_HAT && rig.drums.voice[drum].from != was + SND_BLOCK) fprintf(stderr, "%u\n", at);
#else
                run(1, 1);
#endif
            }
            run(3000 + 37 * (uint32_t)i, 0);
        }
    } else if (!strcmp(given[1], "rumble")) {
        snd_rig_shared(&rig, SND_SHARED_RUMBLE, n[0]);
        run(1600, 0);
        for (int i = 0; i < n[1]; i++) { snd_rig_hit(&rig, SND_KICK, 60); run(689, 1); }
    } else if (!strcmp(given[1], "noise")) {
        snd_rig_shared(&rig, SND_SHARED_NOISE, 8000);
        run(1600, 0);
        run((uint32_t)n[0], 1);
    } else if (!strcmp(given[1], "breath")) {
        snd_patch_t p = snd_sound((uint32_t)n[0], 0)->patch;
        p.tone = (snd_tone_t){.noise = 0.5f, .duty = 0.5f};
        p.width = 1;
        p.detune = p.interval = p.spread = p.motion = p.glide = p.contour = p.track = p.resonance = 0.0f;
        p.attack = 0.002f;
        p.sustain = p.open_sustain = 1.0f;
        p.cutoff = (float)n[1];
        snd_part_sound(&rig.part[n[0]], &p);
        run(1600, 0);
        snd_part_on(&rig.part[n[0]], 60, 100);
        run(400, 0);
        run((uint32_t)n[2], 1);
    } else if (!strcmp(given[1], "real")) {
        snd_rig_sound(&rig, (uint32_t)n[0], (uint32_t)n[1]);
        snd_rig_set(&rig, (uint32_t)n[0], SND_SHAPE, n[3]);
        snd_rig_set(&rig, (uint32_t)n[0], SND_RESONANCE, n[4]);
        snd_rig_set(&rig, (uint32_t)n[0], SND_FILTER, n[5]);
        run(1600, 0);
        snd_part_on(&rig.part[n[0]], (uint32_t)n[2], 100);
        run(800, 1);
    } else if (!strcmp(given[1], "sound")) {
        snd_rig_sound(&rig, (uint32_t)n[0], (uint32_t)n[1]);
        run(400, 0);
        for (int i = 0; i < n[3]; i++) { snd_part_on(&rig.part[n[0]], (uint32_t)n[2], 100); run(400, 1); snd_part_off(&rig.part[n[0]], (uint32_t)n[2]); run(624, 1); run(1u + 37u * (uint32_t)i % 64u, 0); }
    } else {
        const uint32_t slow = n[6] ? 8u : 1u, down = n[6] ? 36u : 0u;
        snd_part_t *part = &rig.part[n[0]];
        snd_patch_t p = snd_sound((uint32_t)n[0], (uint32_t)n[1])->patch;
        p.width = 1;
        p.restart = 1;
        p.detune = p.interval = p.spread = p.motion = p.glide = p.contour = p.track = p.tone.noise = 0.0f;
        p.attack = 0.002f;
        p.sustain = p.open_sustain = 1.0f;
        p.cutoff = 60.0f - (float)down;
        snd_part_sound(part, &p);
        snd_rig_set(&rig, (uint32_t)n[0], SND_SHAPE, n[3]);
        snd_rig_set(&rig, (uint32_t)n[0], SND_RESONANCE, n[4]);
        run(1600, 0);
        snd_part_on(part, (uint32_t)n[2] - down, 100);
        run(100 * slow, 0);
#ifdef HALF
        if (!strcmp(given[1], "edge")) {
            float last = 0.0f;
            for (float cut = 60.0f; cut <= 134.0f; cut += 0.25f) { part->patch.cutoff = cut; run(40, 0); if (part->halved) last = cut; }
            printf("%.0f", (double)last * 100.0);
            return 0;
        }
#endif
        part->patch.cutoff = (float)n[5] * 0.01f - (float)down;
        run(1024 * slow, 0);
        run(2048 * slow, 1);
    }
    return 0;
}
