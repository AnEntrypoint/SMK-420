/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "kits.h"

static snd_drums_t drums;
static float kick[LONGEST], to_reverb[SND_BLOCK], to_delay[SND_BLOCK];
static const char *const NAME[SND_DRUMS] = {"KICK", "RIM", "SNARE", "CLAP", "KICK_SHORT", "LOW_PERC", "CLOSED_HAT", "HIGH_PERC", "SHAKER", "TOM", "OPEN_HAT", "RIDE"};
static const double WANT[SND_DRUMS] = {-15, -25, -20, -20, -17, -22, -28, -25, -28, -20, -25, -26};

static void run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) snd_drums_block(&drums, heard_left + at, heard_right + at, kick + at, to_reverb, to_delay, SND_BLOCK);
}

static void silence(uint32_t kit)
{
    snd_drums_start(&drums, SND_KIT[kit], 1);
    snd_drums_rumble(&drums, SND_TOP);
    run(0, 8192);
    CHECK(peak_of(heard_left, 8192) == 0.0, "kit %u sounds without a hit", kit);
    snd_drums_rumble(&drums, 0);
    for (uint32_t drum = 0; drum < SND_DRUMS; drum++) snd_drum_hit(&drums, drum, 127);
    run(0, 441024);
    CHECK(peak_of(heard_left + 440000, 1000) == 0.0, "kit %u does not end", kit);
}

static void loudness(uint32_t kit, const char *folder)
{
    char name[40];
    for (uint32_t drum = 0; drum < SND_DRUMS; drum++) {
        snd_drums_start(&drums, SND_KIT[kit], 1);
        for (uint32_t c = 0; c < 4; c++) { snd_drum_hit(&drums, drum, 127); run(c * 22048, 22048); }
        double loud = momentary(heard_left, heard_right, 88192), peak = peak_of(heard_left, 88192);
        float level = SND_KIT[kit][drum].level;
        printf("kit %s %s %.2f peak %.2f even %.3f\n", SND_KIT_NAME[kit], NAME[drum], loud, peak, (double)level * pow(10.0, (WANT[drum] - loud) / 20.0));
        CHECK(fabs(loud - WANT[drum]) < (SND_KIT[kit][drum].noise >= 1.0f ? 1.1 : 0.5), "%s %s is at %.2f LUFS", SND_KIT_NAME[kit], NAME[drum], loud);
        CHECK(peak < 1.5, "%s %s peaks at %.2f", SND_KIT_NAME[kit], NAME[drum], peak);
    }
    if (!folder) return;
    static const char *const beat[SND_DRUMS] = {"x...x...x...x...", "..............x.", "", "....x.......x...", ".............x..", "...x..x...x..x..", "x.xxx.xxx.xxx.xx", ".x....x..x......", "xxxxxxxxxxxxxxxx", "..........x...x.", "..x...x...x...x.", "x.x.x.x.x.x.x.x."};
    snd_drums_start(&drums, SND_KIT[kit], 1);
    snd_drums_rumble(&drums, kit == 0 || kit == 2 ? 9000 : 0);
    for (uint32_t step = 0; step < 64; step++) {
        for (uint32_t drum = 0; drum < SND_DRUMS; drum++)
            if (beat[drum][0] && beat[drum][step & 15u] == 'x' && (drum == SND_KICK || drum == SND_CLOSED_HAT || step >= drum * 4)) snd_drum_hit(&drums, drum, step & 1 ? 80 : 115);
        run(step * 5120, 5120);
    }
    for (uint32_t i = 0; i < 327680; i++) { heard_left[i] *= 0.6f; heard_right[i] *= 0.6f; }
    snprintf(name, sizeof name, "kit %s", SND_KIT_NAME[kit]);
    save_wave(folder, name, heard_left, heard_right, 327680);
}

static void travel(uint32_t kit)
{
    static const uint8_t tones[4] = {SND_KICK, SND_TOM, SND_LOW_PERC, SND_HIGH_PERC};
    static snd_drum_t calm[SND_DRUMS];
    memcpy(calm, SND_KIT[kit], sizeof calm);
    for (uint32_t drum = 0; drum < SND_DRUMS; drum++) { calm[drum].decay = 20.0f; calm[drum].noise = calm[drum].click = 0.0f; }
    for (uint32_t t = 0; t < 4; t++) for (uint32_t control = 0; control < SND_DRUM_CONTROLS; control++) {
        double settled = 0;
        for (int32_t value = 0; value <= SND_TOP; value += 2047) {
            snd_drums_start(&drums, calm, 1);
            snd_drum_set(&drums, tones[t], control, value);
            memcpy(drums.voice[tones[t]].heard, drums.voice[tones[t]].target, sizeof drums.voice[0].heard);
            snd_drum_hit(&drums, tones[t], 127);
            run(0, 22048);
            settled = fmax(settled, jolt_of(heard_left + 4096, 17000));
        }
        snd_drums_start(&drums, calm, 1);
        snd_drum_hit(&drums, tones[t], 127);
        run(0, 4096);
        uint32_t seed = t * 9 + control;
        for (uint32_t i = 0; i < 40; i++) {
            snd_noise(&seed);
            snd_drum_set(&drums, tones[t], control, i & 1 ? (i & 2 ? SND_TOP : 0) : (int32_t)(seed >> 18));
            run(4096 + i * 1024, 1024);
        }
        double moving = jolt_of(heard_left + 4096, 40960);
        CHECK(moving < 3.0 * settled + 0.035, "kit %u %s control %u clicks: %.4f against %.4f", kit, NAME[tones[t]], control, moving, settled);
    }
}

static void extremes(void)
{
    uint32_t seed = 21;
    for (uint32_t round = 0; round < 50; round++) {
        snd_drums_start(&drums, SND_KIT[round % SND_KITS], round);
        for (uint32_t step = 0; step < 200; step++) {
            snd_noise(&seed);
            int32_t value = (int32_t)(seed >> 18);
            if (value < 4096) value = 0;
            if (value > 12288) value = SND_TOP;
            snd_drum_set(&drums, seed >> 8 & 15u, (seed >> 12 & 7u) % SND_DRUM_CONTROLS, value);
            snd_drum_hit(&drums, seed >> 15 & 15u, 1u + (seed >> 20 & 126u));
            if (!(step & 31u)) snd_drums_rumble(&drums, value);
            uint32_t n = 1u + (seed >> 20 & 31u);
            snd_drums_block(&drums, heard_left, heard_right, kick, to_reverb, to_delay, n);
            double peak = peak_of(heard_left, n);
            run(0, 320);
            peak = fmax(peak, peak_of(heard_left, 320));
            CHECK(peak < 12.0, "round %u step %u peaks at %g", round, step, peak);
        }
    }
}

static void choke_and_rumble(void)
{
    snd_drums_start(&drums, SND_KIT[0], 1);
    snd_drum_hit(&drums, SND_OPEN_HAT, 127);
    run(0, 4096);
    snd_drum_hit(&drums, SND_CLOSED_HAT, 127);
    run(4096, 4096);
    CHECK(!drums.voice[SND_OPEN_HAT].sounds, "the closed hat leaves the open hat sounding");
    snd_drums_start(&drums, SND_KIT[0], 1);
    snd_drums_rumble(&drums, SND_TOP);
    for (uint32_t i = 0; i < 16; i++) { snd_drum_hit(&drums, SND_KICK, 127); run(i * 22048, 22048); }
    double under = rms_of(heard_left + 15 * 22048 + 256, 2048), between = 0;
    for (uint32_t i = 0; i < 352768; i++) heard_right[i] = heard_left[i] - kick[i];
    under = rms_of(heard_right + 15 * 22048 + 256, 2048);
    between = rms_of(heard_right + 15 * 22048 + 18000, 4000);
    printf("drum rumble %.4f under the kick, %.4f before the next\n", under, between);
    CHECK(between > 2.0 * under && between > 0.05 && between < 0.6, "the rumble does not breathe: %.4f %.4f", under, between);
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) {
        char name[40];
        snd_drums_start(&drums, SND_KIT[0], 1);
        COST("no drum", snd_drums_block(&drums, heard_left, heard_right, kick, to_reverb, to_delay, SND_BLOCK));
        for (uint32_t drum = 0; drum <= SND_DRUMS; drum++) {
            snprintf(name, sizeof name, "%s", drum < SND_DRUMS ? NAME[drum] : "all twelve and rumble");
            snd_drums_start(&drums, SND_KIT[0], 1);
            if (drum == SND_DRUMS) snd_drums_rumble(&drums, 9000);
            COST(name, for (uint32_t k = 0; k < SND_DRUMS; k++) if ((k == drum || drum == SND_DRUMS) && !(round_ & 127)) snd_drum_hit(&drums, k, 100);
                       snd_drums_block(&drums, heard_left, heard_right, kick, to_reverb, to_delay, SND_BLOCK));
        }
        printf("size drums %zu, kit %zu bytes\n", sizeof drums, sizeof SND_KIT[0]);
        return 0;
    }
    for (uint32_t kit = 0; kit < SND_KITS; kit++) { silence(kit); loudness(kit, count > 1 ? given[1] : 0); travel(kit); }
    choke_and_rumble();
    extremes();
    return finish("drums");
}
