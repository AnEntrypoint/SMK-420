/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "rumble.h"
#include "kits.h"

static snd_drums_t drums;
static float kick[LONGEST], to_reverb[SND_BLOCK], to_delay[SND_BLOCK];
static const char *const NAME[SND_DRUMS] = {"KICK", "RIM", "SNARE", "SECOND", "KICK_SHORT", "LOW_PERC", "CLOSED_HAT", "HIGH_PERC", "SHAKER", "TOM", "OPEN_HAT", "RIDE"};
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
    char name[96];
    for (uint32_t drum = 0; drum < SND_DRUMS; drum++) {
        snd_drums_start(&drums, SND_KIT[kit], 1);
        for (uint32_t c = 0; c < 4; c++) { snd_drum_hit(&drums, drum, 127); run(c * 22048, 22048); }
        double loud = momentary(heard_left, heard_right, 88192), peak = peak_of(heard_left, 88192);
        float level = SND_KIT[kit][drum].level;
        int empty = !(SND_KIT[kit][drum].tone > 0.0f || SND_KIT[kit][drum].noise > 0.0f || SND_KIT[kit][drum].click > 0.0f || level > 0.0f);
        printf("kit %s %s %.2f peak %.2f even %.3f\n", SND_KIT_NAME[kit], NAME[drum], loud, peak, (double)level * pow(10.0, (WANT[drum] - loud) / 20.0));
        CHECK(empty || kit >= SND_KITS - SND_PASSED_KITS || fabs(loud - WANT[drum]) < (SND_KIT[kit][drum].noise >= 1.0f ? 1.1 : 0.5), "%s %s is at %.2f LUFS", SND_KIT_NAME[kit], NAME[drum], loud);
        CHECK(!empty || peak == 0.0, "%s %s is empty but sounds at %.2f", SND_KIT_NAME[kit], NAME[drum], peak);
        CHECK(peak < 1.5, "%s %s peaks at %.2f", SND_KIT_NAME[kit], NAME[drum], peak);
    }
    if (!folder) return;
    static const char *const beat[SND_DRUMS] = {"x...x...x...x...", "..............x.", "", "", ".............x..", "...x..x...x..x..", "x.xxx.xxx.xxx.xx", ".x....x..x......", "xxxxxxxxxxxxxxxx", "..........x...x.", "..x...x...x...x.", "x.x.x.x.x.x.x.x."};
    snd_drums_start(&drums, SND_KIT[kit], 1);
    snd_drums_rumble(&drums, kit == 0 || kit == 2 ? 9000 : 0);
    for (uint32_t step = 0; step < 64; step++) {
        for (uint32_t drum = 0; drum < SND_DRUMS; drum++)
            if (beat[drum][0] && beat[drum][step & 15u] == 'x' && (drum == SND_KICK || drum == SND_CLOSED_HAT || step >= drum * 4u)) snd_drum_hit(&drums, drum, step & 1 ? 80 : 115);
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
            uint32_t n = seed >> 20 & 1u ? SND_BLOCK : SND_BLOCK / 2;
            snd_drums_block(&drums, heard_left, heard_right, kick, to_reverb, to_delay, n);
            double peak = peak_of(heard_left, n);
            run(0, 320);
            peak = fmax(peak, peak_of(heard_left, 320));
            CHECK(peak < 12.0, "round %u step %u peaks at %g", round, step, peak);
        }
    }
}

static void only_whole_blocks(void)
{
    static const uint32_t ODD[] = {0, 1, 5, 15, 17, 31, 33, 0x200020u};
    uint32_t written = 0;
    snd_drums_start(&drums, SND_KIT[0], 1);
    snd_drum_hit(&drums, SND_KICK, 110);
    for (uint32_t i = 0; i < 64; i++) heard_left[i] = heard_right[i] = kick[i] = 7.0f;
    for (uint32_t o = 0; o < sizeof ODD / sizeof ODD[0]; o++) snd_drums_block(&drums, heard_left, heard_right, kick, to_reverb, to_delay, ODD[o]);
    for (uint32_t i = 0; i < 64; i++) written += heard_left[i] != 7.0f || heard_right[i] != 7.0f || kick[i] != 7.0f;
    CHECK(!written, "a block of another length than 16 or 32 writes %u places", written);
}

static double bright(const float *x, uint32_t frames)
{
    double steps = 0, all = 1e-18;
    for (uint32_t i = 1; i < frames; i++) { double d = (double)x[i] - (double)x[i - 1]; steps += d * d; all += (double)x[i] * (double)x[i]; }
    return sqrt(steps / all);
}

static double hertz(const float *x, uint32_t frames)
{
    uint32_t first = 0, last = 0, turns = 0;
    for (uint32_t i = 1; i < frames; i++) if (x[i - 1] < 0.0f && x[i] >= 0.0f) { if (!first) first = i; else turns++; last = i; }
    return turns ? 44100.0 * turns / (last - first) : 0.0;
}

static const snd_drum_t SKIN = {.note = 57.0f, .drop = 0.5f, .drop_time = 0.1f, .snap = 1.0f, .decay = 0.4f, .tone = 1.0f, .push = 1.1f, .ring = 0.5f, .ratio = 1.6f, .air = 90.0f, .air_width = 1.0f, .air_decay = 0.05f, .level = 0.4f, .role = SND_ROLE_PLAIN, .name = "SKIN"};
static const snd_drum_t GRAIN = {.note = 40.0f, .drop_time = 0.05f, .decay = 0.01f, .push = 1.0f, .ratio = 1.0f, .noise = 1.0f, .air = 110.0f, .air_width = 0.9f, .air_decay = 0.3f, .level = 0.5f, .role = SND_ROLE_PLAIN, .name = "GRAIN"};

static void with(snd_drum_t *kit, const snd_drum_t *at_3) { for (uint32_t i = 0; i < SND_DRUMS; i++) kit[i] = SKIN; kit[3] = *at_3; snd_drums_start(&drums, kit, 5); }

static void drum_follows_the_hit(void)
{
    static snd_drum_t kit[SND_DRUMS];
    snd_drum_t skin = SKIN;
    double tone[2][2];
    for (uint32_t on = 0; on < 2; on++) for (uint32_t hard = 0; hard < 2; hard++) {
        skin.follow = (float)on;
        with(kit, &skin);
        snd_drum_hit(&drums, 3, hard ? 127 : 45);
        run(0, 8192);
        tone[on][hard] = bright(heard_left, 3000);
    }
    printf("drum follow: brightness %.3f to %.3f at rest, %.3f to %.3f at full\n", tone[0][0], tone[0][1], tone[1][0], tone[1][1]);
    CHECK(tone[1][1] / tone[1][0] > 1.15 && fabs(tone[0][1] / tone[0][0] - 1.0) < 0.02, "a hard hit has the tone of a soft one");
}

static void settings_take_turns(void)
{
    static snd_drum_t kit[SND_DRUMS];
    snd_drum_t skin = SKIN;
    skin.drop = skin.snap = skin.ring = 0.0f;
    skin.other_decay = 0.25f;
    skin.other_note = 5.0f;
    with(kit, &skin);
    double pitch[4], tail[4];
    for (uint32_t i = 0; i < 4; i++) {
        snd_drum_hit(&drums, 3, 110);
        run(0, 44096);
        pitch[i] = hertz(heard_left + 200, 3000);
        tail[i] = rms_of(heard_left + 9000, 3000);
    }
    CHECK(fabs(pitch[1] / pitch[0] - 1.3348) < 0.03 && fabs(pitch[2] / pitch[0] - 1.0) < 0.01 && fabs(pitch[3] / pitch[1] - 1.0) < 0.01, "open and muted do not take turns: %.1f %.1f %.1f %.1f Hz", pitch[0], pitch[1], pitch[2], pitch[3]);
    CHECK(tail[1] < 0.2 * tail[0] && tail[2] > 5.0 * tail[1], "the muted hit rings on: %.4f after %.4f", tail[1], tail[0]);
}

static void noise_swells(void)
{
    static snd_drum_t kit[SND_DRUMS];
    for (uint32_t looped = 0; looped < 2; looped++) {
        snd_drum_t grain = GRAIN;
        grain.air_attack = 0.02f;
        with(kit, &grain);
        if (looped) run(0, 88192);
        snd_drum_hit(&drums, 3, 127);
        run(0, 8192);
        CHECK(drums.voice[3].looped == looped, "the grain is not played from the %s", looped ? "loop" : "noise");
        double first = rms_of(heard_left, 128), later = rms_of(heard_left + 800, 512);
        CHECK(later > 4.0 * first && later > 0.01, "%s noise does not swell: %.4f then %.4f", looped ? "looped" : "live", first, later);
    }
}

static void bursts_have_their_spacing(void)
{
    static snd_drum_t kit[SND_DRUMS];
    snd_drum_t grain = GRAIN;
    grain.bursts = 8.0f;
    grain.burst_gap = 0.03f;
    grain.air_decay = 0.03f;
    with(kit, &grain);
    run(0, 88192);
    snd_drum_hit(&drums, 3, 127);
    run(0, 22048);
    uint32_t rises = 0;
    for (uint32_t i = 0; i < 9; i++) {
        uint32_t at = i * 1323u;
        double fresh = rms_of(heard_left + at + 32, 256), old = rms_of(heard_left + at + 1000, 256);
        rises += fresh > 2.0 * old;
    }
    CHECK(rises == 9, "%u of 9 bursts are heard", rises);
}

static void jobs_come_from_the_kit(void)
{
    static snd_drum_t kit[SND_DRUMS];
    for (uint32_t i = 0; i < SND_DRUMS; i++) kit[i] = SKIN;
    kit[2] = GRAIN;
    kit[2].metal = 0.7f;
    kit[2].role = SND_ROLE_CLOSES;
    kit[7] = GRAIN;
    kit[7].air_decay = 1.5f;
    kit[7].role = SND_ROLE_CLOSED;
    kit[9].role = SND_ROLE_KICK;
    kit[9].vary = 1.0f;
    snd_drums_start(&drums, SND_KIT[0], 1);
    run(0, 88192);
    snd_drums_kit(&drums, kit);
    CHECK(drums.kicks == 1u << 9 && drums.closes == 1u << 2 && drums.closed == 1u << 7 && !drums.throws, "the jobs are not the kit's");
    run(0, 88192);
    snd_drum_hit(&drums, 7, 127);
    run(0, 4096);
    snd_drum_hit(&drums, SND_CLOSED_HAT, 127);
    run(0, 4096);
    CHECK(drums.voice[7].sounds, "a drum without the job closes another");
    snd_drum_hit(&drums, 2, 127);
    run(0, 4096);
    CHECK(!drums.voice[7].sounds, "the drum that closes leaves the other sounding");
    run(0, 176384);
    static float first[4096];
    for (uint32_t i = 0; i < 4; i++) {
        snd_drum_hit(&drums, 9, 120);
        run(0, 44096);
        if (i) CHECK(!memcmp(first, heard_left, sizeof first), "a kick varies from hit to hit");
        else memcpy(first, heard_left, sizeof first);
    }
    for (uint32_t noisy = 1; noisy <= SND_DRUMS; noisy++) {
        for (uint32_t i = 0; i < SND_DRUMS; i++) { kit[i] = i < noisy ? GRAIN : SKIN; kit[i].air_decay = 0.05f + 0.1f * (float)i; if (i < 2) { kit[i].metal = 0.5f; kit[i].role = SND_ROLE_CLOSES; } }
        snd_drums_kit(&drums, kit);
        uint32_t used = 0;
        for (uint32_t i = 0; i < SND_DRUMS; i++) { CHECK(drums.hiss_at[i] == used && (drums.hiss_length[i] != 0) == (i < noisy), "drum %u of %u noisy ones has no room of its own", i, noisy); used += drums.hiss_length[i]; }
        CHECK(used <= SND_HISS_WORDS, "%u noisy drums take %u of %u words", noisy, used, SND_HISS_WORDS);
        for (uint32_t i = 0; i < SND_DRUMS; i++) snd_drum_hit(&drums, i, 127);
        run(0, 88192);
        CHECK(peak_of(heard_left, 88192) < 12.0, "a full kit reaches %.2f", peak_of(heard_left, 88192));
    }
}

static void plan_is_whole(void)
{
    static snd_drums_t other;
    uint32_t seed = 11, kit = 0;
    snd_drums_start(&drums, SND_KIT[0], 1);
    for (uint32_t step = 0; step < 6000; step++) {
        snd_noise(&seed);
        uint32_t drum = (seed >> 8) % SND_DRUMS;
        snd_drum_voice_t *v = &drums.voice[drum];
        if (seed >> 29 == 0) kit = (seed >> 20) % SND_KITS;
        else if (seed >> 29 == 1) v->choke = seed >> 20 & 1u ? 1.0f : 0.0f;
        else if (seed >> 29 == 2) drums.fall = seed >> 20 & 1u ? 0.0f : -12.0f * snd_part_of((int32_t)(seed >> 12 & 16383u));
        else snd_drum_set(&drums, drum, (seed >> 24) % SND_DRUM_CONTROLS, (int32_t)(seed >> 10 & 16383u));
        drums.kit = SND_KIT[kit];
        snd_drum_settle(&drums, drum);
        snd_drum_plan(v, &SND_KIT[kit][drum], drums.fall);
        other.voice[drum] = *v;
        other.voice[drum].planned = 0;
        snd_drum_plan(&other.voice[drum], &SND_KIT[kit][drum], drums.fall);
        const snd_drum_plan_t *a = &v->plan, *b = &other.voice[drum].plan;
        CHECK(a->kit == b->kit && a->choke == v->choke && a->tune == drums.fall && !memcmp(a, b, sizeof *a), "step %u: the plan of drum %u is not the one made whole", step, drum);
    }
}

static void dull_hit(uint32_t block, uint32_t drum)
{
    if (block % 150 == 0) snd_drum_hit(&drums, drum, 110);
}

static void half_the_rate_joins(void)
{
    enum { MADE = 1500, HEARD = 900 };
    static float played[3][HEARD * SND_BLOCK];
    static snd_drums_t ready;
    double worst = -200.0, bright = 0.0, deepest = -200.0;
    static snd_drum_t bright_kit[SND_DRUMS];
    memcpy(bright_kit, SND_KIT[0], sizeof bright_kit);
    for (uint32_t drum = SND_CLOSED_HAT; drum <= SND_OPEN_HAT; drum++) bright_kit[drum] = (snd_drum_t){.air = 128.0f, .air_width = 0.9f, .air_high = 0.9f, .air_decay = 0.2f, .noise = 1.0f, .level = 0.6f, .push = 1.0f, .name = "Hat in air"};
    for (uint32_t s = 0; s <= SND_KITS; s++) {
        const snd_drum_t *of = s < SND_KITS ? SND_KIT[s] : bright_kit;
        snd_drums_start(&drums, of, 5);
        for (uint32_t block = 0; block < MADE; block++) run(0, SND_BLOCK);
        ready = drums;
        for (uint32_t drum = 0; drum < SND_DRUMS; drum++) for (uint32_t way = 0; way < 2; way++) {
            for (uint32_t twin = 0; twin < 3; twin++) {
                drums = ready;
                snd_drum_set(&drums, drum, SND_DRUM_DRIVE, way ? 6000 : 0);
                snd_drum_set(&drums, drum, SND_DRUM_COLOUR, way ? 7000 : 9500);
                for (uint32_t block = 0; block < HEARD; block++) {
                    dull_hit(block, drum);
                    drums.dull = twin == 2 || (twin && block / 37 % 2u) ? 9 : 0;
                    run(0, SND_BLOCK);
                    memcpy(played[twin] + block * SND_BLOCK, heard_left, SND_BLOCK * 4);
                }
            }
            double jolt = jolt_of(played[1], HEARD * SND_BLOCK), before = fmax(jolt_of(played[0], HEARD * SND_BLOCK), jolt_of(played[2], HEARD * SND_BLOCK)), low[2][3] = {{0}}, power[2] = {0}, high[2][2] = {{0}}, band[2] = {0}, whole = 0.0;
            for (uint32_t i = 0; i < HEARD * SND_BLOCK; i++) {
                for (uint32_t w = 0; w < 2; w++) {
                    double x = w ? (double)played[0][i] : (double)played[1][i] - (double)played[0][i];
                    for (uint32_t p = 0; p < 3; p++) x = low[w][p] += 0.18 * (x - low[w][p]);
                    power[w] += x * x;
                }
                whole += (double)played[0][i] * (double)played[0][i];
                for (uint32_t w = 0; w < 2; w++) {
                    double x = (double)played[2u * w][i];
                    high[w][0] += 0.45 * (x - high[w][0]);
                    x -= high[w][0];
                    high[w][1] += 0.45 * (x - high[w][1]);
                    x -= high[w][1];
                    band[w] += x * x;
                }
            }
            if (power[1] <= 1e-9) continue;
            double apart = 10.0 * log10(power[0] / power[1] + 1e-12), loss = 10.0 * log10(band[1] / (band[0] + 1e-12) + 1e-12);
            double under = 10.0 * log10(power[0] / (whole + 1e-12) + 1e-12);
            worst = fmax(worst, apart);
            deepest = fmax(deepest, apart < -14.0 ? -200.0 : under);
            bright = fmin(bright, loss);
            CHECK(apart < -14.0 || under < -29.0, "kit %u drum %u %s at half the rate may be heard as another drum: below 700 Hz %.1f dB from the same band, %.1f dB under the whole drum, way %u", s, drum, of[drum].name, apart, under, way);
            CHECK(loss > -9.0 && loss < 3.0, "%s at half the rate has %.1f dB above 5 kHz, way %u", of[drum].name, loss, way);
            CHECK(jolt < 1.3 * before + 0.03, "%s clicks as its rate changes: %.4f, %.4f without", of[drum].name, jolt, before);
        }
    }
    printf("drums at half the rate: below 700 Hz at most %.1f dB from the same band, where over -14 at most %.1f dB under the whole drum; %.1f dB above 5 kHz\n", worst, deepest, bright);
}

static void colour_is_the_same_at_half_the_rate(void)
{
    static const float LOW[3] = {1.0f, 0.2f, 0.35f}, HIGH[3] = {0.1f, 0.0f, 0.05f};
    for (uint32_t c = 0; c < 3; c++) for (double hertz = 200.0; hertz < 3300.0; hertz *= 2.0) {
        double power[2] = {0};
        for (uint32_t half = 0; half < 2; half++) {
            static snd_drum_voice_t v;
            float out[SND_BLOCK];
            uint32_t n = half ? SND_BLOCK / 2 : SND_BLOCK;
            v = (snd_drum_voice_t){0};
            v.ramp[SND_RAMP_LOW] = v.plan.goal[SND_RAMP_LOW] = LOW[c];
            v.ramp[SND_RAMP_HIGH] = v.plan.goal[SND_RAMP_HIGH] = HIGH[c];
            for (uint32_t block = 0; block < 900; block++) {
                for (uint32_t i = 0; i < n; i++) out[i] = (float)sin(6.283185307 * hertz * (double)(block * n + i) / (half ? 22050.0 : 44100.0));
                snd_drum_colour(&v, out, n, (int)half);
                if (block >= 200) for (uint32_t i = 0; i < n; i++) power[half] += (double)out[i] * (double)out[i] / (double)n;
            }
        }
        double apart = 10.0 * log10(power[1] / power[0]);
        CHECK(fabs(apart) < 0.8, "colour %u at %.0f Hz is %.2f dB apart at half the rate", c, hertz, apart);
    }
}

static void dials_arrive_in_time(void)
{
    static float trace[3][400][SND_DRUM_LEVEL];
    for (uint32_t way = 0; way < 3; way++) {
        snd_drums_start(&drums, SND_KIT[0], 1);
        run(0, 80000);
        uint32_t seed = 21;
        for (uint32_t block = 0; block < 400; block++) {
            uint32_t others = way == 0 ? 5u : way == 1 ? 6u : 5u + (block & 1u);
            for (uint32_t i = 1; i < 8; i++) { drums.voice[i].sounds = i <= others; drums.voice[i].of = &SND_KIT[0][i]; }
            if (block % 100 == 0) snd_drum_hit(&drums, SND_KICK, 100);
            drums.voice[0].sounds = 1;
            if (block % 80 == 0) for (uint32_t c = 0; c < SND_DRUM_LEVEL; c++) { snd_noise(&seed); snd_drum_set(&drums, 0, c, (int32_t)(seed >> 18)); }
            run(0, SND_BLOCK);
            for (uint32_t c = 0; c < SND_DRUM_LEVEL; c++) trace[way][block][c] = drums.voice[0].heard[c];
        }
    }
    static const float RANGE[SND_DRUM_LEVEL] = {48.0f, 6.0f, 1.0f, 2.0f, 2.0f, 1.0f};
    for (uint32_t way = 1; way < 3; way++) for (uint32_t c = 0; c < SND_DRUM_LEVEL; c++) for (uint32_t block = 0; block < 400; block++) {
        float now = trace[way][block][c], want = trace[0][block][c], step = trace[0][block][c] - (block ? trace[0][block - 1u][c] : want), next = (block < 399 ? trace[0][block + 1u][c] : want) - want;
        float least = 1.2f * (fabsf(step) > fabsf(next) ? fabsf(step) : fabsf(next)) + 0.04f * RANGE[c];
        CHECK(fabsf(now - want) < least, "with %s drums dial %u is at %.3f in block %u, not %.3f", way == 1 ? "seven" : "six and seven", c, (double)now, block, (double)want);
        if (block % 80 == 79) CHECK(fabsf(now - want) < 0.001f * RANGE[c], "with %s drums dial %u does not arrive: %.4f, %.4f", way == 1 ? "seven" : "six and seven", c, (double)now, (double)want);
        if (block % 80) CHECK((now - trace[way][block - 1u][c]) * (want - trace[0][block - 1u][c]) >= -1e-9f, "with %s drums dial %u turns back in block %u", way == 1 ? "seven" : "six and seven", c, block);
    }
}

static void noise_anywhere(void)
{
    static snd_drum_t kit[SND_DRUMS];
    for (uint32_t late = 0; late < 2; late++) for (uint32_t drum = 0; drum < SND_DRUMS; drum++) {
        memcpy(kit, SND_KIT[0], sizeof kit);
        snd_drums_start(&drums, kit, 5);
        kit[drum].noise = 0.4f;
        kit[drum].air_decay = 0.2f;
        for (uint32_t i = 0; i < SND_DRUMS; i++) drums.voice[i].planned = 0;
        if (!late) snd_drums_kit(&drums, kit);
        for (uint32_t i = 0; i < 6; i++) { snd_drum_hit(&drums, drum, 127); run(0, 16384); }
        CHECK(peak_of(heard_left, 16384) < 4.0 && (late || drums.hiss_length[drum]), "noise on drum %u has no room", drum);
    }
}

static void hat_never_repeats(void)
{
    snd_drums_start(&drums, SND_KIT[0], 1);
    run(0, 88192);
    snd_drum_set(&drums, SND_CLOSED_HAT, SND_DRUM_DECAY, SND_TOP);
    run(0, 88192);
    snd_drum_hit(&drums, SND_CLOSED_HAT, 127);
    run(0, 16384);
    double most = 0;
    for (uint32_t lag = 3900; lag <= 4300; lag++) {
        double both = 0, one = 1e-18, two = 1e-18;
        for (uint32_t i = 200; i < 7000; i++) { double x = (double)heard_left[i], y = (double)heard_left[i + lag]; both += x * y; one += x * x; two += y * y; }
        most = fmax(most, both / sqrt(one * two));
    }
    printf("closed hat at its longest: likeness %.2f after about 93 ms\n", most);
    CHECK(most < 0.6, "the closed hat repeats itself: %.2f", most);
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

static void a_drum_rings_out(void)
{
    static float stays[2][16384];
    double least = 99, most = -99;
    for (uint32_t a = 0; a < SND_KITS; a++) for (uint32_t drum = 0; drum < SND_DRUMS; drum++) for (uint32_t own = 0; own < 2; own++) {
        snd_drum_t other[SND_DRUMS];
        memcpy(other, SND_KIT[(a + 1u) % SND_KITS], sizeof other);
        if (own) for (uint32_t i = 0; i < SND_DRUMS; i++) { other[i].role = SND_ROLE_PLAIN; other[i].noise = i & 1u ? 0.0f : 0.7f; other[i].air_decay = 0.9f - 0.07f * (float)i; }
        for (uint32_t twin = 0; twin < 2; twin++) {
            snd_drums_start(&drums, SND_KIT[a], 5);
            run(0, 163840);
            snd_drum_hit(&drums, drum, 110);
            run(0, 1600);
            if (twin) snd_drums_kit(&drums, other);
            run(1600, 14784);
            for (uint32_t i = 0; i < 16384; i++) stays[twin][i] = heard_left[i];
        }
        double was = rms_of(stays[0] + 1600, 6400), now = rms_of(stays[1] + 1600, 6400);
        if (was < 1e-4) continue;
        double apart = 20.0 * log10(now / was + 1e-9), own_most = was, own_least = was;
        for (uint32_t seed = 6; seed < 14u && fabs(apart) >= 2.0; seed++) {
            snd_drums_start(&drums, SND_KIT[a], seed);
            run(0, 163840);
            snd_drum_hit(&drums, drum, 110);
            run(0, 1600);
            run(1600, 14784);
            double hit = rms_of(heard_left + 1600, 6400);
            own_most = fmax(own_most, hit);
            own_least = fmin(own_least, hit);
        }
        if (fabs(apart) >= 2.0) snd_drums_kit(&drums, other);
        CHECK(fabs(apart) < 2.0 || (now < 1.1 * own_most && now > 0.9 * own_least), "%s %s rings on %.1f dB away when the kit changes", SND_KIT_NAME[a], NAME[drum], apart);
        least = apart < least ? apart : least;
        most = apart > most ? apart : most;
        snd_drum_hit(&drums, drum, 110);
        run(0, 32);
        CHECK(drums.voice[drum].plan.kit == &other[drum], "a new hit does not come from the new kit");
    }
    printf("drums after a change of kit: %.2f to %.2f dB from a twin without one\n", least, most);
    for (uint32_t round = 0; round < 60; round++) {
        if (!(round % 6u)) { snd_drums_start(&drums, SND_KIT[0], round + 1); run(0, 80000); }
        for (uint32_t i = 0; i < SND_DRUMS; i++) snd_drum_hit(&drums, i, 120);
        run(0, 800);
        static snd_drums_t same;
        same = drums;
        snd_drums_kit(&drums, SND_KIT[(round * 5u + 1u) % SND_KITS]);
        run(800, 16000);
        double changed = peak_of(heard_left, 16800);
        drums = same;
        run(800, 16000);
        CHECK(changed < 1.1 * peak_of(heard_left, 16800) + 0.2, "all drums through a change of kit reach %g, %g without one", changed, peak_of(heard_left, 16800));
        snd_drums_kit(&drums, SND_KIT[(round * 5u + 1u) % SND_KITS]);
    }
}

static void a_colour_put_back_leaves_nothing(void)
{
    for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t drum = 0; drum < SND_DRUMS; drum++) for (uint32_t dull = 0; dull < 2; dull++) {
        uint32_t block = 0;
        snd_drums_start(&drums, SND_KIT[kit], 3);
        snd_drum_set(&drums, drum, SND_DRUM_COLOUR, 13000);
        for (; block < 40; block++) run(0, SND_BLOCK);
        snd_drum_hit(&drums, drum, 100);
        for (; block < 60; block++) run(0, SND_BLOCK);
        snd_drum_set(&drums, drum, SND_DRUM_COLOUR, SND_MIDDLE);
        for (; block < 30000 && drums.voice[drum].sounds; block++) { drums.dull = dull ? 9 : 0; run(0, SND_BLOCK); }
        CHECK(!drums.voice[drum].sounds, "%s %s never ends once its colour is put back: it stands at %g", SND_KIT_NAME[kit], NAME[drum], (double)drums.voice[drum].last);
    }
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
    drum_follows_the_hit();
    settings_take_turns();
    noise_swells();
    bursts_have_their_spacing();
    jobs_come_from_the_kit();
    plan_is_whole();
    only_whole_blocks();
    dials_arrive_in_time();
    half_the_rate_joins();
    colour_is_the_same_at_half_the_rate();
    noise_anywhere();
    hat_never_repeats();
    choke_and_rumble();
    a_drum_rings_out();
    a_colour_put_back_leaves_nothing();
    extremes();
    return finish("drums");
}
