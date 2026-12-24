/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "colour.h"
#include "drive.h"
#include "duck.h"
#include "filter.h"
#include "reverb.h"

static float in[LONGEST], other[LONGEST];
static int16_t room[SND_REVERB_WORDS + 8];
static snd_filter_t filter;
static snd_drive_t drive;
static snd_colour_t colour;
static snd_limiter_t limiter;
static snd_duck_t duck;
static snd_reverb_t reverb;
static snd_send_t send, unsent;
static int which;

enum { FILTER, FILTER_RINGING, DRIVE_WARM, DRIVE_BASS, DRIVE_DRUMS, COLOUR, CRUSH, STAGES };
static const char *const STAGE[STAGES] = {"filter", "filter ringing", "drive warm", "drive bass", "drive drums", "phaser and flanger", "crush"};

static void begin(int stage)
{
    which = stage;
    snd_filter_start(&filter, 60.0f, 6000.0f);
    if (stage == FILTER_RINGING) { snd_filter_resonance(&filter, 14000); filter.resonance = filter.target_resonance; }
    snd_colour_start(&colour);
    snd_drive_start(&drive, stage == DRIVE_BASS ? 120.0f : 0.0f, stage == DRIVE_DRUMS);
}

static void turn(int32_t value)
{
    if (which <= FILTER_RINGING) snd_filter_set(&filter, value);
    else if (which == COLOUR) snd_colour_set(&colour, value);
    else if (which == CRUSH) snd_colour_crush(&colour, value);
    else snd_drive_set(&drive, value);
}

static void run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) {
        memcpy(heard_left + at, in + at, SND_BLOCK * 4);
        memcpy(heard_right + at, in + at, SND_BLOCK * 4);
        if (which <= FILTER_RINGING) snd_filter_block(&filter, heard_left + at, heard_right + at, SND_BLOCK);
        else if (which == COLOUR) snd_colour_block(&colour, heard_left + at, heard_right + at, 0.25f, SND_BLOCK);
        else if (which == CRUSH) snd_crush_block(&colour, heard_left + at, heard_right + at, SND_BLOCK);
        else snd_drive_block(&drive, heard_left + at, heard_right + at, SND_BLOCK);
    }
}

static void tone(float hertz, float level) { for (uint32_t i = 0; i < LONGEST; i++) in[i] = level * sinf(6.2831853f * hertz / SND_RATE * (float)(i % 44100)); }

static double through(int stage, int32_t value, float hertz)
{
    tone(hertz, 0.3f);
    begin(stage);
    turn(value);
    run(0, 66144);
    return decibels(rms_of(heard_left + 22050, 44094) / rms_of(in + 22050, 44094));
}

static void stages(void)
{
    for (int stage = 0; stage < STAGES; stage++) {
        memset(in, 0, sizeof in);
        begin(stage);
        for (uint32_t i = 0; i < 20; i++) { turn((int32_t)(i * 7919u % 16384u)); run(i * 2048, 2048); }
        CHECK(peak_of(heard_left, 40960) == 0.0, "%s sounds without input", STAGE[stage]);
        tone(130.0f, 0.4f);
        begin(stage);
        turn(stage <= FILTER_RINGING || stage == COLOUR ? SND_MIDDLE : 0);
        run(0, 8192);
        CHECK(!memcmp(heard_left, in, 32768), "%s is not clean at rest", STAGE[stage]);
        double settled = 0, loudest = 0;
        for (int32_t value = 0; value <= SND_TOP; value += 1023) {
            begin(stage);
            turn(value);
            run(0, 66144);
            settled = fmax(settled, jolt_of(heard_left + 44100, 22000));
            loudest = fmax(loudest, peak_of(heard_left, 66144));
        }
        begin(stage);
        uint32_t seed = (uint32_t)stage;
        for (uint32_t i = 0; i < 200; i++) {
            snd_noise(&seed);
            turn(i & 1 ? (i & 2 ? SND_TOP : 0) : (int32_t)(seed >> 18));
            run(i * 2048, 2048);
        }
        double moving = jolt_of(heard_left, 409600), peak = peak_of(heard_left, 409600);
        printf("%s: jolt %.4f moving, %.4f settled, peak %.2f of %.2f\n", STAGE[stage], moving, settled, peak, loudest);
        if (stage != CRUSH) CHECK(moving < 3.0 * settled + (stage == FILTER ? 0.03 : stage == COLOUR ? 0.05 : stage == FILTER_RINGING ? 0.25 : 0.02), "%s clicks: %.4f against %.4f", STAGE[stage], moving, settled);
        CHECK(peak < 2.0 * loudest + 0.3, "%s jumps to %.2f", STAGE[stage], peak);
        for (uint32_t i = 0; i < LONGEST; i++) in[i] = 6.0f * snd_noise(&seed);
        for (uint32_t i = 0; i < 2000; i++) {
            snd_noise(&seed);
            turn((int32_t)(seed >> 18));
            if (stage <= FILTER_RINGING && !(i & 7u)) snd_filter_resonance(&filter, i & 8u ? SND_TOP : (int32_t)(seed >> 18));
            run(i * 256, 256);
        }
        CHECK(peak_of(heard_left, 512000) < 60.0, "%s runs away: %g", STAGE[stage], peak_of(heard_left, 512000));
    }
}

static void filter_law(void)
{
    double low = through(FILTER, 0, 1000.0f), kept = through(FILTER, 0, 30.0f), high = through(FILTER, SND_TOP, 500.0f), top = through(FILTER, SND_TOP, 12000.0f);
    printf("filter shut: 1 kHz %.1f dB, 30 Hz %.1f dB; thin: 500 Hz %.1f dB, 12 kHz %.1f dB\n", low, kept, high, top);
    CHECK(low < -50.0 && kept > -3.0 && high < -50.0 && top > -3.0, "the filter's ends are wrong");
    CHECK(through(FILTER_RINGING, 4096, 40.0f) > -6.0, "resonance loses the lows");
    begin(FILTER);
    memset(in, 0, sizeof in);
    in[0] = 0.5f;
    snd_filter_resonance(&filter, 14000);
    turn(4096);
    run(0, 220512);
    CHECK(rms_of(heard_left + 200000, 20000) < 1e-3, "the filter sings before the last tenth");
    begin(FILTER);
    for (uint32_t i = 0; i < 4000; i++) in[i] = 0.3f;
    snd_filter_resonance(&filter, SND_TOP);
    turn(4096);
    run(0, 220512);
    double sings = rms_of(heard_left + 200000, 20000);
    printf("filter sings at %.3f\n", sings);
    CHECK(sings > 0.05 && sings < 3.0, "the filter does not sing at the end: %g", sings);
}

static void drive_law(void)
{
    static const float pitches[3] = {55.0f, 220.0f, 1200.0f};
    for (int stage = DRIVE_WARM; stage <= DRIVE_DRUMS; stage++) for (uint32_t p = 0; p < 3; p++) {
        double low = 1e9, high = -1e9;
        for (int32_t value = 0; value <= SND_TOP; value += 1023) {
            double level = through(stage, value, pitches[p]);
            low = fmin(low, level);
            high = fmax(high, level);
        }
        printf("%s at %.0f Hz moves %.1f to %.1f dB\n", STAGE[stage], (double)pitches[p], low, high);
        CHECK(low > -3.0 && high < 3.0, "%s does not hold its level", STAGE[stage]);
    }
}

static void limit(void)
{
    uint32_t seed = 8;
    snd_limiter_start(&limiter);
    for (uint32_t i = 0; i < 441024; i += SND_BLOCK) {
        float level = i < 44096 ? 0.5f : i < 220512 ? 12.0f : 0.5f;
        for (uint32_t k = 0; k < SND_BLOCK; k++) { heard_left[i + k] = in[i + k] = level * snd_noise(&seed); heard_right[i + k] = -heard_left[i + k]; }
        snd_limiter_block(&limiter, heard_left + i, heard_right + i, SND_BLOCK);
    }
    CHECK(!memcmp(heard_left, in, 44096 * 4), "the limiter touches a quiet mix");
    CHECK(peak_of(heard_left, 441024) <= 0.881 && peak_of(heard_right, 441024) <= 0.881, "the limiter lets %.3f through", peak_of(heard_left, 441024));
    CHECK(!memcmp(heard_left + 440000, in + 440000, 1000), "the limiter does not let go");
}

static void ducking(void)
{
    tone(110.0f, 0.5f);
    snd_duck_start(&duck);
    snd_duck_set(&duck, SND_TOP);
    double least = 1;
    for (uint32_t i = 0; i < 220512; i += SND_BLOCK) {
        if (i % 22048 == 0 || i == 23008 || i == 23328) snd_duck_hit(&duck);
        memcpy(heard_left + i, in + i, SND_BLOCK * 4);
        memcpy(heard_right + i, in + i, SND_BLOCK * 4);
        snd_duck_block(&duck, 1.0f, heard_left + i, heard_right + i, SND_BLOCK);
        least = fmin(least, (double)duck.gain);
        if (i % 22048 == 21984) CHECK(duck.gain >= 1.0f, "the duck is still at %.3f before the next hit", (double)duck.gain);
    }
    printf("duck: least %.3f, jolt %.5f\n", least, jolt_of(heard_left, 220512));
    CHECK(least < 0.02, "the duck stops at %.3f", least);
    CHECK(jolt_of(heard_left, 220512) < 0.02, "the duck clicks: %.4f", jolt_of(heard_left, 220512));
}

static void room_block(uint32_t at)
{
    float sum[SND_BLOCK], difference[SND_BLOCK];
    for (uint32_t i = 0; i < SND_BLOCK; i++) { sum[i] = in[at + i] + other[at + i]; difference[i] = in[at + i] - other[at + i]; }
    snd_reverb_block(&reverb, sum, difference, heard_left + at, heard_right + at, SND_BLOCK);
}

static void room_run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) room_block(at);
}

static void room_noise(uint32_t from, uint32_t frames, float level)
{
    uint32_t seed = 77;
    memset(in, 0, sizeof in);
    memset(other, 0, sizeof other);
    for (uint32_t i = from; i < from + frames; i++) { in[i] = level * snd_noise(&seed); other[i] = level * snd_noise(&seed); }
}

static double spring_rms(uint32_t from, uint32_t frames) { return rms_of(heard_left + from, frames) + rms_of(heard_right + from, frames); }

static void spring_run(uint32_t from, uint32_t steps, float level, uint32_t *seed)
{
    for (uint32_t at = from; at < from + steps; at += 16) {
        float sum[16], difference[16];
        for (uint32_t i = 0; i < 16; i++) { sum[i] = level * snd_noise(seed); difference[i] = 0.5f * level * snd_noise(seed); }
        snd_reverb_low(&reverb, sum, difference, heard_left + at, heard_right + at, 16);
    }
}

static double spring_band(uint32_t from, uint32_t frames, double hertz)
{
    double a = 0, b = 0;
    for (uint32_t i = 0; i < frames; i++) { double w = 0.5 - 0.5 * cos(2.0 * M_PI * i / frames), turn = 2.0 * M_PI * hertz * i / 22050.0; a += w * (double)heard_left[from + i] * cos(turn); b += w * (double)heard_left[from + i] * sin(turn); }
    return sqrt(a * a + b * b);
}

static void spring(void)
{
    uint32_t seed = 7;
    double loud[2];
    for (uint32_t i = 0; i < 8; i++) room[SND_REVERB_WORDS + i] = 0x55AA;
    for (uint32_t tank = 0; tank < 2; tank++) {
        snd_reverb_start(&reverb, room);
        snd_reverb_tail(&reverb, 8000);
        snd_reverb_tank(&reverb, tank);
        spring_run(0, 22048, 0.0f, &seed);
        CHECK(reverb.tank == tank && peak_of(heard_left, 22048) == 0.0, "tank %u sounds without input", tank);
        spring_run(0, 44096, 0.3f, &seed);
        loud[tank] = spring_rms(22048, 22048);
    }
    CHECK(fabs(decibels(loud[1] / loud[0])) < 6.0, "the spring is %.1f dB beside the room", decibels(loud[1] / loud[0]));
    spring_run(0, 441000 / 16 * 16, 0.0f, &seed);
    CHECK(peak_of(heard_left + 400000, 16000) < 1e-4, "the spring does not end: %g", peak_of(heard_left + 400000, 16000));
    snd_reverb_strike(&reverb, SND_TOP);
    spring_run(0, 176400, 0.0f, &seed);
    double crash = peak_of(heard_left, 22048), later = rms_of(heard_left + 154000, 16000), early = rms_of(heard_left, 16000);
    CHECK(crash > 0.15 && crash < 2.0, "a struck spring peaks at %.2f", crash);
    CHECK(later < 0.1 * early, "a struck spring rings on: %.4f after %.4f", later, early);
    double least[2] = {1e9, 1e9};
    for (uint32_t high = 0; high < 2; high++) {
        double best = 0;
        for (uint32_t at = 600; at < 1500; at += 20) { double is = spring_band(at, 200, high ? 4200.0 : 700.0); if (is > best) { best = is; least[high] = at; } }
    }
    printf("spring: %.1f dB beside the room, struck %.2f, 700 Hz at %.1f ms, 4200 Hz at %.1f ms\n", decibels(loud[1] / loud[0]), crash, least[0] / 22.05, least[1] / 22.05);
    CHECK(least[1] > least[0] + 20.0, "the spring does not bend: %.0f and %.0f", least[0], least[1]);
    snd_reverb_tail(&reverb, SND_TOP);
    double peak = 0, moving = 0;
    for (uint32_t i = 0; i < 400; i++) {
        snd_noise(&seed);
        if (i % 7 == 0) snd_reverb_tone(&reverb, (int32_t)(seed >> 18));
        if (i % 9 == 0) snd_reverb_freeze(&reverb, (int)(seed >> 31));
        if (i % 11 == 0) snd_reverb_strike(&reverb, (int32_t)(seed >> 18));
        if (i % 40 == 39) snd_reverb_tank(&reverb, i / 40 & 1u);
        spring_run(0, 1600, 0.5f, &seed);
        peak = fmax(peak, fmax(peak_of(heard_left, 1600), peak_of(heard_right, 1600)));
        for (uint32_t s = 1; s < 1600; s++) moving = fmax(moving, fabs((double)heard_left[s] - (double)heard_left[s - 1]));
    }
    CHECK(peak < 4.0 && moving < 4.0, "the tank breaks up: %.2f, %.2f", peak, moving);
    for (uint32_t i = 0; i < 8; i++) CHECK(room[SND_REVERB_WORDS + i] == 0x55AA, "the spring writes past its memory");
}

static void reverberation(void)
{
    for (uint32_t i = 0; i < 8; i++) room[SND_REVERB_WORDS + i] = 0x55AA;
    snd_reverb_start(&reverb, room);
    memset(in, 0, sizeof in);
    memset(other, 0, sizeof other);
    room_run(0, 44096);
    CHECK(peak_of(heard_left, 44096) == 0.0, "the reverb sounds without input");
    for (int32_t value = 0; value <= 13000; value += 2600) {
        snd_reverb_start(&reverb, room);
        snd_reverb_tail(&reverb, value);
        snd_reverb_tone(&reverb, SND_TOP);
        room_noise(0, 88192, 0.3f);
        room_run(0, 528000);
        double full = rms_of(heard_left + 70000, 17000), want = (double)reverb.tail;
        uint32_t until = 88192 + (uint32_t)(want * 0.5 * 44100.0), window = want < 1.0 ? 1024 : 8192;
        if (until + window < 528000) {
            double fell = decibels(rms_of(heard_left + until, window) / full);
            printf("reverb tail %.2f s: wet %.3f of 0.173, %.1f dB after half of it\n", want, full, fell);
            CHECK(fell < -20.0 && fell > -42.0, "a tail of %.2f s falls %.1f dB in half of it", want, fell);
        }
        CHECK(full > 0.02 && full < 0.35, "the reverb's level is %.3f at %.2f s", full, want);
    }
    snd_reverb_start(&reverb, room);
    room_noise(0, 44096, 0.4f);
    room_run(0, 44096);
    snd_reverb_freeze(&reverb, 1);
    room_run(44096, 441024);
    double early = rms_of(heard_left + 88192, 44096), late = rms_of(heard_left + 440000, 44096);
    printf("reverb frozen: %.4f, %.4f eight seconds later\n", early, late);
    CHECK(fabs(decibels(late / early)) < 1.0 && early > 0.005, "the frozen reverb moves %.2f dB", decibels(late / early));
    snd_reverb_freeze(&reverb, 0);
    memset(in, 0, sizeof in);
    memset(other, 0, sizeof other);
    room_run(0, 528000);
    CHECK(peak_of(heard_left + 500000, 20000) < 1e-3, "the reverb does not end: %g", peak_of(heard_left + 500000, 20000));
    for (uint32_t i = 0; i < LONGEST; i++) in[i] = other[i] = 0.4f * sinf(6.2831853f * 200.0f / SND_RATE * (float)(i % 44100));
    snd_reverb_start(&reverb, room);
    room_run(0, 88192);
    double settled = jolt_of(heard_left + 44096, 44000);
    uint32_t seed = 4;
    for (uint32_t i = 0; i < 80; i++) {
        snd_noise(&seed);
        snd_reverb_tail(&reverb, (int32_t)(seed >> 18));
        snd_noise(&seed);
        snd_reverb_tone(&reverb, (int32_t)(seed >> 18));
        if (i % 9 == 0) snd_reverb_freeze(&reverb, (int)(seed >> 31));
        room_run(i * 4096, 4096);
    }
    double moving = jolt_of(heard_left, 327680), peak = peak_of(heard_left, 327680);
    printf("reverb travel: jolt %.4f moving, %.4f settled, peak %.2f\n", moving, settled, peak);
    CHECK(moving < 3.0 * settled + 0.02 && peak < 2.0, "the reverb clicks: %.4f, peak %.2f", moving, peak);
    room_noise(0, LONGEST, 4.0f);
    snd_reverb_tail(&reverb, SND_TOP);
    snd_reverb_freeze(&reverb, 0);
    room_run(0, 528000);
    CHECK(peak_of(heard_left, 528000) < 8.0, "the reverb runs away: %g", peak_of(heard_left, 528000));
    for (uint32_t i = 0; i < 8; i++) CHECK(room[SND_REVERB_WORDS + i] == 0x55AA, "the reverb writes past its memory");
}

static void sending(void)
{
    static const float pitches[2] = {40.0f, 1000.0f};
    double levels[2];
    for (uint32_t p = 0; p < 2; p++) {
        tone(pitches[p], 0.5f);
        memset(heard_left, 0, sizeof heard_left);
        memset(heard_right, 0, sizeof heard_right);
        snd_send_start(&send, 180.0f);
        snd_send_set(&send, SND_TOP);
        snd_send_start(&unsent, 150.0f);
        for (uint32_t i = 0; i < 44096; i += SND_BLOCK) snd_send_block(&send, &unsent, 0.0f, 0.0f, in + i, in + i, heard_left + i, heard_right + i, other + i, SND_BLOCK);
        levels[p] = decibels(0.5 * rms_of(heard_left + 22050, 22000) / rms_of(in + 22050, 22000));
        CHECK(peak_of(heard_right, 44096) == 0.0, "the send makes one side from two equal ones");
    }
    printf("send: 40 Hz %.1f dB, 1 kHz %.1f dB\n", levels[0], levels[1]);
    CHECK(levels[0] < -20.0 && levels[1] > -1.0, "the send does not keep the bass out");
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) {
        room_noise(0, 4096, 0.3f);
        #define FROM memcpy(heard_left, in, 128); memcpy(heard_right, other, 128)
        begin(FILTER); turn(4096);
        COST("one-knob filter, stereo", FROM; snd_filter_block(&filter, heard_left, heard_right, SND_BLOCK));
        for (int stage = DRIVE_WARM; stage <= DRIVE_DRUMS; stage++) { begin(stage); turn(14000); COST(STAGE[stage], FROM; snd_drive_block(&drive, heard_left, heard_right, SND_BLOCK)); }
        for (int32_t side = 0; side < 2; side++) { begin(COLOUR); turn(side ? 14000 : 2000); COST(side ? "flanger" : "phaser", FROM; snd_colour_block(&colour, heard_left, heard_right, 0.25f, SND_BLOCK)); }
        begin(CRUSH); turn(9000);
        COST("crush", FROM; snd_crush_block(&colour, heard_left, heard_right, SND_BLOCK));
        snd_limiter_start(&limiter);
        COST("limiter", FROM; snd_limiter_block(&limiter, heard_left, heard_right, SND_BLOCK));
        snd_duck_start(&duck); snd_duck_set(&duck, SND_TOP);
        COST("duck", FROM; if (!(round_ & 255)) snd_duck_hit(&duck); snd_duck_block(&duck, 1.0f, heard_left, heard_right, SND_BLOCK));
        snd_send_start(&send, 180.0f); snd_send_set(&send, 9000);
        snd_send_start(&unsent, 150.0f);
        COST("send", snd_send_block(&send, &unsent, 0.0f, 0.0f, in, other, heard_left, heard_right, other + 64, SND_BLOCK); memset(heard_left, 0, 128));
        snd_reverb_start(&reverb, room);
        COST("reverb", snd_reverb_block(&reverb, in, other, heard_left, heard_right, SND_BLOCK));
        printf("size filter %zu, drive %zu, limiter %zu, duck %zu, send %zu, reverb %zu bytes and %zu of memory\n", sizeof filter, sizeof drive,
               sizeof limiter, sizeof duck, sizeof send, sizeof reverb, (size_t)SND_REVERB_WORDS * 2);
        return 0;
    }
    stages();
    filter_law();
    drive_law();
    limit();
    ducking();
    sending();
    reverberation();
    spring();
    return finish("chain");
}
