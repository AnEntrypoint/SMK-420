/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "sounds.h"
#include "voice.h"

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
        CHECK(s >= SND_KINDS * SND_STYLES || fabs(loud + 18.0) < 0.5, "%s is at %.2f LUFS", SND_SOUND[s].name, loud);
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
    for (uint32_t s = 0; s < SND_SOUNDS; s++) for (uint32_t control = 0; control < SND_CONTROLS; control++) {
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
        CHECK(moving < 2.5 * settled + 0.022 * fmax(1.0, loudest), "%s %u control %u clicks: %.4f against %.4f at a peak of %.2f", SND_SOUND[s].name, SND_SOUND[s].number, control, moving, settled, loudest);
        CHECK(peak < 2.0 * loudest + 0.2, "%s control %u jumps to %.2f against %.2f", SND_SOUND[s].name, control, peak, loudest);
    }
}

static void only_whole_blocks(void)
{
    static const uint32_t ODD[] = {0, 1, 5, 15, 17, 31, 33, 0x200020u};
    uint32_t written = 0;
    begin(&SND_SOUND[0].patch);
    snd_part_on(&part, 48, 110);
    for (uint32_t i = 0; i < 64; i++) heard_left[i] = heard_right[i] = 7.0f;
    for (uint32_t o = 0; o < sizeof ODD / sizeof ODD[0]; o++) snd_part_block(&part, heard_left, heard_right, ODD[o]);
    for (uint32_t i = 0; i < 64; i++) written += heard_left[i] != 7.0f || heard_right[i] != 7.0f;
    CHECK(!written, "a block of another length than 16 or 32 writes %u places", written);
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
            uint32_t n = seed >> 20 & 1u ? SND_BLOCK : SND_BLOCK / 2;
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

static snd_patch_t pure(void)
{
    return (snd_patch_t){.tone = {.duty = 0.5f, .sub = 1.0f}, .kind = SND_LEAD, .width = 1, .restart = 1, .cutoff = 128.0f, .attack = 0.001f, .decay = 0.2f,
                         .sustain = 1.0f, .release = 0.02f, .open_attack = 0.001f, .open_decay = 0.2f, .speed = 0.3f, .ratio = 1.0f, .push = 1.0f, .level = 0.5f};
}

static double strength_at(double note, uint32_t from, uint32_t n)
{
    double turn = 2.0 * M_PI * 440.0 * pow(2.0, (note - 69.0) / 12.0) / 44100.0, real = 0, imaginary = 0;
    for (uint32_t i = 0; i < n; i++) {
        double fade = 0.5 - 0.5 * cos(2.0 * M_PI * i / n);
        real += fade * (double)heard_left[from + i] * cos(turn * i);
        imaginary += fade * (double)heard_left[from + i] * sin(turn * i);
    }
    return 4.0 * sqrt(real * real + imaginary * imaginary) / n;
}

static void interval(void)
{
    double before = -25;
    for (uint32_t step = 0; step <= 64; step++) {
        snd_patch_t patch = pure();
        patch.tone = (snd_tone_t){.sine = 0.5f, .duty = 0.5f};
        patch.width = 2;
        begin(&patch);
        snd_part_set(&part, SND_INTERVAL, (int32_t)(step * SND_TOP / 64u));
        double apart = (double)part.target[SND_INTERVAL];
        CHECK(apart >= before && apart == floor(apart), "interval %u goes from %g to %g", step, before, apart);
        before = apart;
        play(0, 4096);
        snd_part_on(&part, 69, 127);
        play(0, 40960);
        double first = strength_at(69.0, 4096, 32768), second = strength_at(69.0 + apart, 4096, 32768);
        CHECK(first > 0.05 && second > 0.5 * first, "interval %g is not heard: %.4f against %.4f", apart, second, first);
        if (step == 0) CHECK(apart == -24.0, "the interval starts at %g", apart);
        if (step == 32) CHECK(apart == 0.0, "the interval in the middle is %g", apart);
    }
    CHECK(before == 24.0, "the interval ends at %g", before);
}

static double turns_per_second(uint32_t from, uint32_t n)
{
    double first = -1, last = 0;
    uint32_t count = 0;
    for (uint32_t i = from + 1; i < from + n; i++) if (heard_left[i - 1] < 0.0f && heard_left[i] >= 0.0f) {
        last = i - (double)heard_left[i] / (double)(heard_left[i] - heard_left[i - 1]);
        if (first < 0) first = last; else count++;
    }
    return count ? count * 44100.0 / (last - first) : 0.0;
}

static void glide(void)
{
    for (int32_t value = 0; value <= SND_TOP; value += 1638) {
        snd_patch_t patch = pure();
        patch.restart = 0;
        begin(&patch);
        snd_part_set(&part, SND_GLIDE, value);
        uint32_t gates = 0;
        snd_part_on(&part, 69, 127);
        play(0, 8192);
        snd_part_on(&part, 81, 127);
        for (uint32_t i = 0; i < 8; i++) gates += voices[i].gate;
        CHECK(gates == (value > SND_MIDDLE ? 1u : 2u), "glide at %d holds %u voices", value, gates);
        if (value <= SND_MIDDLE) continue;
        double seconds = (double)part.patch.glide, there = 880.0 * pow(2.0, -0.5 / 12.0);
        play(0, 49152);
        uint32_t at = 0;
        while (at < 48000 && turns_per_second(at, 256) < there) at += 32;
        double took = (at + 128) / 44100.0;
        printf("glide at %5d: %.3f s set, %.3f s heard\n", value, seconds, took);
        CHECK(fabs(took - 0.92 * seconds) < 0.12 * seconds + 0.012, "a glide of %.3f s takes %.3f s", seconds, took);
        CHECK(fabs(turns_per_second(44100, 4096) - 880.0) < 2.0, "the glide ends at %.1f Hz", turns_per_second(44100, 4096));
        snd_part_off(&part, 81);
        play(0, 49152);
        CHECK(fabs(turns_per_second(44100, 4096) - 440.0) < 1.0, "letting go returns to %.1f Hz", turns_per_second(44100, 4096));
        snd_part_off(&part, 69);
        play(0, 8192);
        CHECK(peak_of(heard_left + 6144, 2048) < 1e-3, "the last key of a glide does not end the note");
    }
}

static void width(void)
{
    static float middle[88192], side[88192];
    for (uint32_t kind = SND_LEAD; kind < SND_KINDS; kind++) {
        double before = -1, low = 1e9, high = -1e9;
        for (int32_t value = 0; value <= SND_TOP; value += 2340) {
            snd_patch_t patch = snd_sound(kind, SND_TECHNO)->patch;
            patch.sustain = 1.0f;
            patch.detune = 20.0f;
            patch.interval = 0.0f;
            begin(&patch);
            snd_part_set(&part, SND_WIDTH, value);
            patch = part.patch;
            begin(&patch);
            snd_part_on(&part, 57, 110);
            play(0, 88192);
            for (uint32_t i = 0; i < 88192; i++) { middle[i] = 0.5f * (heard_left[i] + heard_right[i]); side[i] = 0.5f * (heard_left[i] - heard_right[i]); }
            double apart = rms_of(side, 88192) / rms_of(middle, 88192), loud = momentary(heard_left, heard_right, 88192);
            if (value == 0) CHECK(rms_of(side, 88192) == 0.0, "kind %u is not mono at zero width", kind);
            CHECK(apart > before - 0.02, "kind %u: width %d narrows from %.3f to %.3f", kind, value, before, apart);
            before = apart;
            low = fmin(low, loud);
            high = fmax(high, loud);
        }
        printf("width, kind %u: side %.2f of the middle at the top, loudness moves %.2f dB\n", kind, before, high - low);
        CHECK(before > 0.35 && before < 1.0, "kind %u is %.2f wide at the top", kind, before);
        CHECK(high - low < 4.0, "width moves kind %u by %.2f dB", kind, high - low);
    }
}

static double height_at(double seconds) { return peak_of(heard_left + (uint32_t)(seconds * 44100.0), 64); }

static void held_note_stays_taken_from_no_one(void)
{
    uint32_t sound = 0;
    while (sound + 1u < SND_SOUNDS && SND_SOUND[sound].patch.mono) sound++;
    begin(&SND_SOUND[sound].patch);
    snd_part_on(&part, 48, 100);
    for (uint32_t i = 0; i < 5000u; i++) {
        snd_part_on(&part, 60u + i % 5u, 100);
        snd_part_off(&part, 60u + i % 5u);
    }
    snd_part_on(&part, 80, 100);
    uint32_t held = 0;
    for (uint32_t i = 0; i < 8u; i++) held += voices[i].key == 48 && voices[i].gate;
    CHECK(held == 1u, "a held note was taken from %s with voices free", SND_SOUND[sound].name);
}

static void envelope(void)
{
    static const int32_t at[6] = {0, 3000, 7000, 9000, 10500, 14000};
    for (uint32_t i = 0; i < 6; i++) {
        snd_patch_t patch = pure();
        begin(&patch);
        snd_part_set(&part, SND_ATTACK, at[i]);
        double seconds = (double)part.patch.attack;
        snd_part_on(&part, 81, 127);
        play(0, 176384);
        uint32_t frame = 0;
        while (frame < 176000 && peak_of(heard_left + frame, 64) < 0.475) frame += 16;
        double took = (frame + 32) / 44100.0;
        printf("attack at %5d: %.4f s set, %.4f s heard\n", at[i], seconds, took);
        CHECK(fabs(took - 0.887 * seconds) < 0.05 * seconds + 0.002, "an attack of %.4f s takes %.4f s", seconds, took);

        patch = pure();
        begin(&patch);
        snd_part_set(&part, SND_DECAY, at[i]);
        snd_part_set(&part, SND_SUSTAIN, SND_TOP / 4);
        seconds = (double)part.patch.decay;
        snd_part_on(&part, 81, 127);
        play(0, 352800 / SND_BLOCK * SND_BLOCK);
        double half = height_at(0.001 + 0.1 * seconds) / 0.5, rest = height_at(0.01 + 1.2 * seconds) / 0.5;
        if (seconds > 0.05) CHECK(fabs(half - 0.625) < 0.04, "a decay of %.4f s is at %.3f after a tenth", seconds, half);
        CHECK(fabs(rest - 0.25) < 0.01, "a decay of %.4f s rests at %.3f", seconds, rest);

        patch = pure();
        begin(&patch);
        snd_part_set(&part, SND_RELEASE, at[i]);
        seconds = (double)part.patch.release;
        snd_part_on(&part, 81, 127);
        play(0, 8192);
        snd_part_off(&part, 81);
        play(0, 352800 / SND_BLOCK * SND_BLOCK);
        double tenth = height_at(0.1 * seconds) / 0.5, end = height_at(seconds + 0.002) / 0.5;
        if (seconds > 0.02) CHECK(fabs(tenth - 0.5) < 0.04, "a release of %.4f s is at %.3f after a tenth", seconds, tenth);
        CHECK(end < 0.002, "a release of %.4f s ends at %.4f", seconds, end);
    }
    for (int32_t value = 0; value <= SND_TOP; value += 1638) {
        snd_patch_t patch = pure();
        begin(&patch);
        snd_part_set(&part, SND_SUSTAIN, value);
        snd_part_on(&part, 81, 127);
        play(0, 44096);
        double rest = height_at(0.9) / 0.5;
        CHECK(fabs(rest - (double)value / SND_TOP) < 0.01, "sustain at %d rests at %.3f", value, rest);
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
    interval();
    glide();
    width();
    envelope();
    held_note_stays_taken_from_no_one();
    only_whole_blocks();
    extremes();
    return finish("voice");
}
