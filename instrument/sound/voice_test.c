/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "sounds.h"

static snd_part_t part;
static snd_voice_t voices[8];

static void begin(const snd_patch_t *patch) { snd_part_start(&part, voices, 8, patch, 7); }

static uint32_t play(uint32_t at, uint32_t frames)
{
    for (uint32_t done = 0; done < frames; done += SND_BLOCK, at += SND_BLOCK) snd_part_block(&part, heard_left + at, heard_right + at, SND_BLOCK);
    return at;
}

static uint32_t phrase(const snd_sound_t *sound)
{
    static const uint8_t riff[8] = {0, 0, 12, 0, 3, 0, 10, 7}, chord[3] = {0, 3, 7};
    uint32_t at = 0, kind = sound->patch.kind, root = kind == SND_BASS ? 33 : kind == SND_LEAD ? 57 : 48;
    begin(&sound->patch);
    if (kind == SND_BASS || kind == SND_LEAD) {
        for (uint32_t i = 0; i < 16; i++) {
            snd_part_on(&part, root + riff[i % 8], 110);
            at = play(at, 3840);
            snd_part_off(&part, root + riff[i % 8]);
            at = play(at, 1920);
        }
    } else {
        for (uint32_t i = 0; i < 2; i++) {
            for (uint32_t k = 0; k < 3; k++) snd_part_on(&part, root + chord[k], 110);
            at = play(at, kind == SND_PAD ? 88192 : 7680);
            for (uint32_t k = 0; k < 3; k++) snd_part_off(&part, root + chord[k]);
            at = play(at, kind == SND_PAD ? 66144 : 36864);
        }
    }
    return at;
}

static void silence(void)
{
    for (uint32_t s = 0; s < SND_SOUNDS; s++) {
        begin(&SND_SOUND[s].patch);
        uint32_t n = play(0, 4096);
        CHECK(peak_of(heard_left, n) == 0.0 && peak_of(heard_right, n) == 0.0, "%s sounds without a note", SND_SOUND[s].name);
        snd_part_on(&part, 48, 127);
        play(0, 8192);
        snd_part_all_off(&part);
        for (uint32_t i = 0; i < 40; i++) play(0, 44096);
        n = play(0, 8192);
        CHECK(peak_of(heard_left, n) == 0.0 && peak_of(heard_right, n) == 0.0, "%s does not end: %g", SND_SOUND[s].name, peak_of(heard_left, n));
    }
}

static void loudness(const char *folder)
{
    for (uint32_t s = 0; s < SND_SOUNDS; s++) {
        uint32_t n = phrase(&SND_SOUND[s]);
        double loud = momentary(heard_left, heard_right, n), peak = fmax(peak_of(heard_left, n), peak_of(heard_right, n));
        printf("sound %-12s %7.2f LUFS, peak %5.2f, level now %.3f, even at %.3f\n", SND_SOUND[s].name, loud, peak,
               (double)SND_SOUND[s].patch.level, (double)SND_SOUND[s].patch.level * pow(10.0, (-18.0 - loud) / 20.0));
        CHECK(fabs(loud + 18.0) < 0.5, "%s is at %.2f LUFS", SND_SOUND[s].name, loud);
        CHECK(peak < 2.0, "%s peaks at %.2f", SND_SOUND[s].name, peak);
        if (folder) save_wave(folder, SND_SOUND[s].name, heard_left, heard_right, n);
    }
}

static void same_every_time(void)
{
    static float first[3840];
    begin(&snd_sound(SND_BASS, SND_PSYTRANCE)->patch);
    for (uint32_t i = 0; i < 4; i++) {
        snd_part_on(&part, 33, 100);
        play(0, 3840);
        if (i == 1) memcpy(first, heard_left, sizeof first);
        if (i > 1) {
            double most = 0;
            for (uint32_t k = 256; k < 3840; k++) most = fmax(most, fabs((double)(heard_left[k] - first[k])));
            CHECK(most < 0.01, "a restarted bass note differs by %g", most);
        }
        snd_part_off(&part, 33);
        play(0, 1920);
    }
}

static double settled_jolt(const snd_patch_t *patch, uint32_t control, uint32_t note, double *loudest)
{
    double most = 0;
    for (int32_t value = 0; value <= SND_TOP; value += 4095) {
        begin(patch);
        snd_part_set(&part, control, value);
        for (uint32_t c = 0; c < SND_CONTROLS; c++) part.heard[c] = part.target[c];
        snd_part_on(&part, note, 127);
        play(0, 49152);
        double jolt = jolt_of(heard_left + 64, 49000), peak = peak_of(heard_left, 49152);
        if (jolt > most) most = jolt;
        if (peak > *loudest) *loudest = peak;
        CHECK(peak < 4.0, "control %u at %d peaks at %g", control, value, peak);
    }
    return most;
}

static void travel(void)
{
    for (uint32_t s = 0; s < SND_SOUNDS; s++) for (uint32_t control = 0; control < SND_ATTACK; control++) {
        if (control == SND_WIDTH || control == SND_INTERVAL || control == SND_GLIDE) continue;
        snd_patch_t patch = SND_SOUND[s].patch;
        patch.sustain = 1.0f;
        double loudest = 0, settled = settled_jolt(&patch, control, 45, &loudest);
        begin(&patch);
        snd_part_on(&part, 45, 127);
        play(0, 8192);
        uint32_t at = 0, seed = s * 100 + control;
        for (uint32_t i = 0; i < 40; i++) {
            snd_noise(&seed);
            snd_part_set(&part, control, i & 1 ? (i & 2 ? SND_TOP : 0) : (int32_t)(seed >> 18));
            at = play(at, 1024);
        }
        double moving = jolt_of(heard_left, at), peak = peak_of(heard_left, at);
        CHECK(moving < 2.5 * settled + 0.02, "%s control %u clicks: %.4f against %.4f", SND_SOUND[s].name, control, moving, settled);
        CHECK(peak < 2.0 * loudest + 0.2, "%s control %u jumps to %.2f against %.2f", SND_SOUND[s].name, control, peak, loudest);
    }
}

static void extremes(void)
{
    uint32_t seed = 99;
    for (uint32_t round = 0; round < 400; round++) {
        begin(&SND_SOUND[round % SND_SOUNDS].patch);
        for (uint32_t step = 0; step < 60; step++) {
            snd_noise(&seed);
            uint32_t control = seed >> 8 & 31u, note = seed >> 13 & 127u;
            int32_t value = (int32_t)(seed >> 18);
            if (value < 4096) value = 0;
            if (value > 12288) value = SND_TOP;
            if (control < SND_CONTROLS) snd_part_set(&part, control, value);
            if (seed >> 30) snd_part_on(&part, note, 1u + (note ^ 85u) % 127u);
            else snd_part_off(&part, note);
            uint32_t n = 1u + (seed >> 20 & 31u);
            snd_part_block(&part, heard_left, heard_right, n);
            double peak = fmax(peak_of(heard_left, n), peak_of(heard_right, n));
            CHECK(peak < 12.0, "round %u step %u: %g", round, step, peak);
            if (!(peak < 12.0)) break;
            play(0, 256);
        }
    }
}

static void resonance_holds(void)
{
    for (uint32_t kind = 0; kind < SND_KINDS; kind++) {
        double low = 1e9, high = -1e9;
        for (int32_t value = 0; value < 14745; value += 1638) {
            snd_patch_t patch = snd_sound(kind, SND_TECHNO)->patch;
            patch.sustain = 1.0f;
            begin(&patch);
            snd_part_set(&part, SND_RESONANCE, value);
            snd_part_on(&part, kind == SND_BASS ? 33 : 52, 110);
            play(0, 44096);
            double loud = momentary(heard_left, heard_right, 44096);
            low = fmin(low, loud);
            high = fmax(high, loud);
        }
        printf("resonance, kind %u: loudness moves %.2f dB\n", kind, high - low);
        CHECK(high - low < 5.0, "resonance moves kind %u by %.2f dB", kind, high - low);
    }
}

static void cost(void)
{
    char name[64];
    for (uint32_t s = 0; s < SND_SOUNDS; s++) {
        snd_patch_t patch = SND_SOUND[s].patch;
        patch.sustain = 1.0f;
        begin(&patch);
        snd_part_on(&part, 48, 100);
        snprintf(name, sizeof name, "%.12s, one voice", SND_SOUND[s].name);
        COST(name, snd_part_block(&part, heard_left, heard_right, SND_BLOCK));
    }
    printf("size part %zu, voice %zu, sound %zu bytes\n", sizeof(snd_part_t), sizeof(snd_voice_t), sizeof(snd_sound_t));
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) { cost(); return 0; }
    silence();
    loudness(count > 1 ? given[1] : 0);
    same_every_time();
    resonance_holds();
    travel();
    extremes();
    return finish("voice");
}
