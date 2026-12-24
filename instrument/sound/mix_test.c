/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "rig.h"

enum { TAPE = 28672, SECOND = 44096, HALF = 22048 };
static snd_rig_t rig;
static snd_delay_t delay;
static snd_colour_t colour;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static const char *const NAME[SND_TRACKS] = {"bass", "lead", "stab", "pad", "drums"};

static void begin(void)
{
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 0); snd_rig_set(&rig, t, SND_TRACK_DELAY, 0); }
}

static void run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) snd_rig_block(&rig, heard_left + at, heard_right + at, SND_BLOCK);
}

static void steady(uint32_t kind, uint32_t note)
{
    snd_patch_t patch = {.tone = {.sine = 1.0f, .duty = 0.5f}, .kind = (uint8_t)kind, .width = 1, .cutoff = 120.0f, .attack = 0.001f, .decay = 1.0f, .sustain = 1.0f, .release = 0.02f,
        .open_attack = 0.001f, .open_decay = 0.3f, .speed = 0.3f, .ratio = 1.0f, .push = 1.0f, .level = 0.12f};
    snd_part_sound(&rig.part[kind], &patch);
    snd_part_on(&rig.part[kind], note, 110);
}

static void strike(uint32_t track, uint32_t note) { if (track < SND_KINDS) steady(track, note); else snd_rig_hit(&rig, SND_TOM, 110); }

static void levels(void)
{
    static const struct { int32_t value; double decibels; } WANT[] = {{-1, 0.0}, {12288, 0.0}, {6144, -12.04}, {SND_TOP, 5.0}};
    for (uint32_t t = 0; t < SND_TRACKS; t++) {
        double one[2] = {0};
        for (uint32_t i = 0; i < 4; i++) {
            begin();
            if (WANT[i].value >= 0) snd_rig_set(&rig, t, SND_TRACK_LEVEL, WANT[i].value);
            run(0, SECOND);
            strike(t, 69);
            run(0, HALF);
            for (uint32_t s = 0; s < 2; s++) {
                double loud = rms_of(s ? heard_right : heard_left, HALF);
                if (!i) one[s] = loud;
                CHECK(loud > 1e-3, "%s is not heard on side %u at %d", NAME[t], s, WANT[i].value);
                CHECK(fabs(decibels(loud / one[s]) - WANT[i].decibels) < 0.4, "%s at %d is %.2f dB on side %u, not %.2f", NAME[t], WANT[i].value, decibels(loud / one[s]), s, WANT[i].decibels);
            }
        }
        CHECK(t == SND_TRACK_DRUMS || fabs(decibels(one[0] / one[1])) < 0.1, "%s leans to a side by %.2f dB", NAME[t], decibels(one[0] / one[1]));
        begin();
        snd_rig_set(&rig, t, SND_TRACK_LEVEL, 0);
        run(0, SECOND);
        strike(t, 69);
        run(0, HALF);
        CHECK(peak_of(heard_left, HALF) < 1e-4 && peak_of(heard_right, HALF) < 1e-4, "%s sounds with its level shut", NAME[t]);
        begin();
        strike(t, 69);
        run(0, 4096);
        snd_rig_set(&rig, t, SND_TRACK_LEVEL, 0);
        run(4096, HALF);
        for (uint32_t s = 0; s < 2; s++) {
            const float *x = s ? heard_right : heard_left;
            double settled = jolt_of(x + 2048, 2048), fading = jolt_of(x + 4096, 8192);
            CHECK(t == SND_TRACK_DRUMS || fading < 4.0 * settled + 1e-3, "%s clicks as its level shuts: %.5f, %.5f before", NAME[t], fading, settled);
        }
    }
}

static void drums_keep_their_way_up(void)
{
    begin();
    run(0, 4096);
    snd_rig_hit(&rig, SND_KICK, 120);
    static float bus[SECOND];
    for (uint32_t at = 0; at < SECOND; at += SND_BLOCK) {
        snd_rig_block(&rig, heard_left + at, heard_right + at, SND_BLOCK);
        memcpy(bus + at, rig.page[~rig.front & 1u].bus[SND_TRACK_DRUMS].left, SND_BLOCK * 4);
    }
    for (uint32_t s = 0; s < 2; s++) {
        const float *x = s ? heard_right : heard_left;
        double most = 0;
        for (uint32_t late = 0; late < 256; late++) {
            double sum = 0;
            for (uint32_t i = 256; i < 20000; i++) sum += (double)x[i] * (double)bus[i - late];
            if (fabs(sum) > fabs(most)) most = sum;
        }
        CHECK(most > 0.0, "the kick leaves upside down on side %u", s);
    }
}

static void duck_law(void)
{
    static snd_duck_t d;
    float left[SND_BLOCK], right[SND_BLOCK];
    snd_duck_start(&d);
    for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = 0.3f; right[i] = -0.7f; }
    snd_duck_block(&d, 1.0f, left, right, SND_BLOCK);
    for (uint32_t i = 0; i < SND_BLOCK; i++) CHECK(left[i] == 0.3f && right[i] == -0.7f, "a duck at rest changes the sound");
    snd_duck_length(&d, 0.0f);
    CHECK(d.length == 0.05f, "the shortest duck is %g s", (double)d.length);
    snd_duck_length(&d, 99.0f);
    CHECK(d.length == 4.0f, "the longest duck is %g s", (double)d.length);
    snd_duck_length(&d, 0.2f);
    for (int32_t depth = 4096; depth <= 16384; depth += 4096) {
        double deep = depth >= SND_TOP ? 1.0 : depth / 16383.0, was = 1.0, least = 1.0;
        snd_duck_set(&d, depth > SND_TOP ? SND_TOP : depth);
        snd_duck_hit(&d);
        for (uint32_t block = 1; block <= 600; block++) {
            for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = 1.0f; right[i] = -2.0f; }
            snd_duck_block(&d, 1.0f, left, right, SND_BLOCK);
            double t = block * SND_BLOCK / 44100.0, now = (double)left[SND_BLOCK - 1u];
            for (uint32_t i = 0; i < SND_BLOCK; i++) CHECK(fabsf(right[i] + 2.0f * left[i]) < 1e-5f, "the duck is %g left and %g right", (double)left[i], (double)right[i] * -0.5);
            for (uint32_t i = 1; i < SND_BLOCK; i++) CHECK(fabsf(left[i] - left[i - 1u]) < 0.012f, "the duck jumps by %g", (double)(left[i] - left[i - 1u]));
            double x = t < 0.010 ? t / 0.010 : fmin((t - 0.010) / 0.2, 1.0), curve = x * x * (3.0 - 2.0 * x), want = t < 0.010 ? 1.0 - deep * curve : 1.0 - deep + deep * curve;
            CHECK(fabs(now - want) < (t < 0.010 ? 0.002 : t < 0.014 ? 0.12 : 0.03), "a duck of %.2f is at %.3f after %.1f ms, not %.3f", deep, now, t * 1000.0, want);
            least = fmin(least, now);
            was = now;
        }
        CHECK(fabs(least - (1.0 - deep)) < 0.02, "a duck of %.2f goes down to %.3f", deep, least);
        CHECK(was == 1.0 && d.gain == 1.0f && !d.moving, "a duck of %.2f ends at %g", deep, was);
    }
    snd_duck_set(&d, SND_TOP);
    snd_duck_hit(&d);
    for (uint32_t block = 0; block < 150; block++) snd_duck_step(&d, SND_BLOCK);
    float half = d.gain;
    CHECK(half > 0.3f && half < 0.7f, "half way back the duck is at %g", (double)half);
    snd_duck_hit(&d);
    for (uint32_t block = 0; block < 14; block++) { float before = d.gain; snd_duck_step(&d, SND_BLOCK); CHECK(d.gain <= before, "a second hit lifts the duck from %g to %g", (double)before, (double)d.gain); }
    snd_duck_set(&d, 2000);
    d.gain = 0.4f;
    snd_duck_hit(&d);
    for (uint32_t block = 0; block < 13; block++) { snd_duck_step(&d, SND_BLOCK); CHECK(d.gain < 0.41f, "a shallow hit lifts a deep duck to %g", (double)d.gain); }
}

static void ducks_every_part(void)
{
    static const double SHARE[SND_KINDS] = {1.0, 0.55, 0.7, 0.85};
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        begin();
        snd_rig_shared(&rig, SND_SHARED_DUCK, SND_TOP / 2);
        snd_rig_shared(&rig, SND_SHARED_DUCK_LENGTH, SND_TOP);
        steady(k, 69);
        run(0, SECOND);
        double before[2] = {rms_of(heard_left + SECOND - 4009, 4009), rms_of(heard_right + SECOND - 4009, 4009)};
        snd_duck_hit(&rig.duck);
        run(0, 3 * SECOND);
        for (uint32_t s = 0; s < 2; s++) {
            const float *x = s ? heard_right : heard_left;
            double deep = rms_of(x + 1000, 1002) / before[s], half = rms_of(x + 44541 - 501, 1002) / before[s], back = rms_of(x + 110000, 4009) / before[s];
            CHECK(fabs(deep - (1.0 - 0.5 * SHARE[k])) < 0.02, "%s ducks to %.3f on side %u, not %.3f", NAME[k], deep, s, 1.0 - 0.5 * SHARE[k]);
            CHECK(fabs(half - (1.0 - 0.25 * SHARE[k])) < 0.03, "%s is at %.3f on side %u half way, not %.3f", NAME[k], half, s, 1.0 - 0.25 * SHARE[k]);
            CHECK(fabs(back - 1.0) < 0.01, "%s comes back to %.3f on side %u", NAME[k], back, s);
        }
    }
    for (uint32_t ducks = 0; ducks < 2; ducks++) for (uint32_t drum = 0; drum < SND_DRUMS; drum++) {
        begin();
        snd_rig_shared(&rig, SND_SHARED_DUCK, SND_TOP);
        snd_rig_shared(&rig, SND_SHARED_KICK_DUCKS, (int32_t)ducks);
        snd_rig_hit(&rig, drum, 100);
        run(0, 640);
        int kick = drum == SND_KICK || drum == SND_KICK_SHORT;
        CHECK((rig.duck.gain < 0.1f) == (ducks && kick), "drum %u ducks to %.2f with ducking by the kick %u", drum, (double)rig.duck.gain, ducks);
    }
}

static void sends_arrive(void)
{
    for (uint32_t t = 0; t < SND_TRACKS; t++) for (uint32_t to = 0; to < 2; to++) for (uint32_t open = 0; open < 2; open++) {
        begin();
        snd_rig_set(&rig, t, to ? SND_TRACK_DELAY : SND_TRACK_REVERB, open ? SND_TOP : 0);
        snd_rig_shared(&rig, SND_SHARED_TAIL, 10000);
        run(0, 8192);
        strike(t, 69);
        run(0, 8192);
        if (t < SND_KINDS) snd_part_off(&rig.part[t], 69);
        else for (uint32_t d = 0; d < SND_DRUMS; d++) rig.drums.voice[d].choke = 0.0f;
        run(8192, 3 * HALF);
        for (uint32_t s = 0; s < 2; s++) {
            double later = rms_of((s ? heard_right : heard_left) + 16384, 40000);
            if (open) CHECK(later > 1e-3, "%s sent to the %s is %.1f dB on side %u", NAME[t], to ? "delay" : "reverb", decibels(later), s);
            else CHECK(later < 1e-4, "%s not sent to the %s leaves %.1f dB on side %u", NAME[t], to ? "delay" : "reverb", decibels(later), s);
        }
    }
}

static double hertz_of(const float *x, uint32_t n)
{
    double first = -1, last = 0;
    uint32_t turns = 0;
    for (uint32_t i = 1; i < n; i++) if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
        last = i - 1 + (double)-x[i - 1] / ((double)x[i] - (double)x[i - 1]);
        if (first < 0) first = last; else turns++;
    }
    return turns ? turns * 44100.0 / (last - first) : 0.0;
}

static void punches_do_what_they_say(void)
{
    begin();
    snd_rig_shared(&rig, SND_SHARED_NOISE, SND_TOP);
    run(0, 3 * SECOND);
    double left = rms_of(heard_left + SECOND, SECOND), right = rms_of(heard_right + SECOND, SECOND), both = 0;
    for (uint32_t i = SECOND; i < 2 * SECOND; i++) both += (double)heard_left[i] * (double)heard_right[i] / SECOND;
    CHECK(fabs(decibels(left / 0.0924)) < 1.0 && fabs(decibels(right / 0.0924)) < 1.0, "full noise is %.4f and %.4f", left, right);
    CHECK(fabs(both) < 0.1 * left * right, "the noise is the same on both sides: %.2f", both / (left * right));
    snd_rig_shared(&rig, SND_SHARED_CHOP, 1);
    run(0, 3 * SECOND);
    for (uint32_t s = 0; s < 2; s++) {
        uint32_t quiet = 0;
        for (uint32_t i = SECOND; i < 3 * SECOND; i++) quiet += fabsf((s ? heard_right : heard_left)[i]) < 1e-3f;
        CHECK(quiet > 0.36 * 2 * SECOND && quiet < 0.55 * 2 * SECOND, "chop is shut %.0f %% of the time on side %u", 50.0 * quiet / SECOND, s);
    }
    snd_rig_shared(&rig, SND_SHARED_CHOP, 0);
    run(0, 2 * SECOND);
    CHECK(fabs(decibels(rms_of(heard_left + SECOND, SECOND) / left)) < 0.5, "after chop the noise is %.1f dB off", decibels(rms_of(heard_left + SECOND, SECOND) / left));
    double first[2] = {0}, last[2] = {0};
    for (uint32_t press = 0; press < 2; press++) {
        snd_rig_shared(&rig, SND_SHARED_SWEEP, 1);
        run(0, 3 * SECOND);
        first[press] = rms_of(heard_left + 4096, 8192);
        last[press] = rms_of(heard_left + 5 * HALF, HALF);
        snd_rig_shared(&rig, SND_SHARED_SWEEP, 0);
        run(0, 2 * SECOND);
        CHECK(fabs(decibels(rms_of(heard_right + SECOND, SECOND) / right)) < 0.5, "after a sweep the noise is %.1f dB off", decibels(rms_of(heard_right + SECOND, SECOND) / right));
    }
    CHECK(last[0] < 0.9 * first[0] && fabs(decibels(first[1] / first[0])) < 1.0 && fabs(decibels(last[1] / last[0])) < 1.0, "a sweep goes from %.4f to %.4f and the next from %.4f to %.4f", first[0], last[0], first[1], last[1]);
    begin();
    steady(SND_LEAD, 69);
    run(0, SECOND);
    double before = rms_of(heard_right + HALF, HALF), was = hertz_of(heard_left + HALF, HALF);
    snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 1);
    run(0, SECOND);
    double middle = hertz_of(heard_left + 10700, 700);
    CHECK(fabs(was - 440.0) < 1.0 && middle > 170.0 && middle < 270.0, "half way through a tape stop %.0f Hz is %.0f Hz", was, middle);
    CHECK(peak_of(heard_left + 30000, 10000) < 1e-4 && peak_of(heard_right + 30000, 10000) < 1e-4, "a stopped tape sounds");
    snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 0);
    run(0, SECOND);
    CHECK(fabs(decibels(rms_of(heard_right + HALF, HALF) / before)) < 0.2 && fabs(hertz_of(heard_left + HALF, HALF) - 440.0) < 1.0, "after a tape stop it is %.1f dB and %.1f Hz", decibels(rms_of(heard_right + HALF, HALF) / before), hertz_of(heard_left + HALF, HALF));
}

static void a_kit_brings_its_spring(void)
{
    double loud[3][2];
    for (uint32_t way = 0; way < 3; way++) for (uint32_t hard = 0; hard < 2; hard++) {
        begin();
        snd_rig_spring(&rig, way > 0, way > 1 ? 12000 : 0);
        run(0, SECOND);
        CHECK(rig.reverb.tank == (way > 0), "the kit's spring is %u", rig.reverb.tank);
        snd_rig_hit(&rig, SND_RIM, hard ? 120 : 40);
        run(0, 12800);
        loud[way][hard] = rms_of(heard_left + 9600, 3200);
        snd_rig_hit(&rig, SND_CLOSED_HAT, 1);
        CHECK(rig.reverb.spring.crash < 0.01f, "a drum that is not thrown strikes the spring");
    }
    CHECK(loud[2][1] > 1e-3 && loud[2][1] > 20.0 * loud[1][1] && loud[2][1] > 1.5 * loud[2][0], "a rim strikes the spring to %.5f, softly to %.5f, unasked to %.5f", loud[2][1], loud[2][0], loud[1][1]);
}

static void broken_time_mends(void)
{
    for (uint32_t which = 0; which < 3; which++) {
        begin();
        steady(SND_LEAD, 69);
        run(0, SECOND);
        double before = rms_of(heard_left + HALF, HALF);
        if (which == 0) rig.beat = NAN;
        if (which == 1) rig.beat = 4000.0f;
        if (which == 2) rig.position = NAN;
        rig.duck.gain = NAN;
        run(0, SECOND);
        CHECK(rig.healed == 1 && rig.beat == 0.5f && rig.position >= 0.0f && rig.position < 8.0f, "broken time %u: healed %u times, a beat of %g at %g", which, rig.healed, (double)rig.beat, (double)rig.position);
        CHECK(fabs(decibels(rms_of(heard_left + HALF, HALF) / before)) < 0.5, "broken time %u: %.1f dB off afterwards", which, decibels(rms_of(heard_left + HALF, HALF) / before));
    }
}

static void crush_law(void)
{
    float left[SND_BLOCK], right[SND_BLOCK];
    const double SIZE = pow(2.0, -3.5);
    for (int32_t v = -40; v <= 40; v++) {
        float x = 0.0131f * (float)v;
        snd_colour_start(&colour);
        snd_colour_crush(&colour, SND_TOP);
        for (uint32_t block = 0; block < 200; block++) {
            for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = x; right[i] = -0.7f * x; }
            snd_crush_block(&colour, left, right, SND_BLOCK);
        }
        double l = (double)left[31], r = (double)right[31];
        CHECK(fabs(l - SIZE * round((double)x / SIZE)) < 1e-3 || fabs(fabs(remainder((double)x, SIZE)) - 0.5 * SIZE) < 1e-3, "crushed %.4f is %.4f left", (double)x, l);
        CHECK(fabs(r - SIZE * round(-0.7 * (double)x / SIZE)) < 1e-3 || fabs(fabs(remainder(-0.7 * (double)x, SIZE)) - 0.5 * SIZE) < 1e-3, "crushed %.4f is %.4f right", -0.7 * (double)x, r);
    }
    uint32_t seed = 3, changes[2] = {0};
    float was[2] = {0};
    for (uint32_t block = 0; block < 1378; block++) {
        for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = snd_noise(&seed); right[i] = snd_noise(&seed); }
        snd_crush_block(&colour, left, right, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) { changes[0] += fabsf(left[i] - was[0]) > 1e-4f; changes[1] += fabsf(right[i] - was[1]) > 1e-4f; was[0] = left[i]; was[1] = right[i]; }
    }
    for (uint32_t s = 0; s < 2; s++) CHECK(changes[s] > 1750 && changes[s] < 1960, "full crush holds %.1f samples on side %u", 44096.0 / changes[s], s);
    snd_colour_crush(&colour, 0);
    for (uint32_t block = 0; block < 400; block++) {
        for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = 0.123f; right[i] = -0.321f; }
        snd_crush_block(&colour, left, right, SND_BLOCK);
    }
    CHECK(left[31] == 0.123f && right[31] == -0.321f, "crush at rest leaves %g and %g", (double)left[31], (double)right[31]);
}

static void colour_run(uint32_t from, uint32_t frames) { for (uint32_t at = from; at < from + frames; at += SND_BLOCK) snd_colour_block(&colour, heard_left + at, heard_right + at, 0.25f, SND_BLOCK); }

static void colour_law(void)
{
    double place[2][2];
    for (uint32_t late = 0; late < 2; late++) {
        uint32_t hit = 16384 + late * 60000;
        snd_colour_start(&colour);
        snd_colour_set(&colour, SND_TOP);
        memset(heard_left, 0, 100000 * 4);
        memset(heard_right, 0, 100000 * 4);
        heard_left[hit] = heard_right[hit] = 0.5f;
        colour_run(0, 98304);
        for (uint32_t s = 0; s < 2; s++) {
            const float *x = s ? heard_right : heard_left;
            uint32_t most = 8;
            for (uint32_t i = 8; i < 240; i++) if (fabsf(x[hit + i]) > fabsf(x[hit + most])) most = i;
            double echo = 0;
            for (uint32_t i = most - 2; i <= most + 2; i++) echo += (double)x[hit + i];
            place[late][s] = most;
            CHECK(fabs(echo) > 0.2 && fabs(echo) < 0.6, "the flanger's echo is %.3f on side %u", echo, s);
            CHECK(most >= 10 && most <= 226, "the flanger's echo comes after %u samples", most);
        }
        CHECK(place[late][0] != place[late][1], "the flanger is the same on both sides");
    }
    CHECK(place[0][0] != place[1][0] && place[0][1] != place[1][1], "the flanger stands still");
    for (uint32_t way = 0; way < 2; way++) {
        snd_colour_start(&colour);
        for (uint32_t i = 0; i < 5 * SECOND; i++) heard_left[i] = heard_right[i] = 0.4f * sinf(6.2831853f * 441.0f / SND_RATE * (float)(i % 44100));
        snd_colour_set(&colour, way ? SND_TOP : 0);
        colour_run(0, 5 * SECOND);
        double sharp = fmax(jolt_of(heard_left + HALF, 4 * SECOND), jolt_of(heard_right + HALF, 4 * SECOND)), clean = 0.4 * pow(2.0 * sin(M_PI * 441.0 / 44100.0), 4.0);
        CHECK(sharp < 0.012 + 4.0 * clean, "the %s clicks as it turns: %.5f, a clean tone %.5f", way ? "flanger" : "phaser", sharp, clean);
        CHECK(fabs(decibels(rms_of(heard_left + HALF, 4 * SECOND) / rms_of(heard_right + HALF, 4 * SECOND))) < 2.0, "the %s leans to a side", way ? "flanger" : "phaser");
        snd_colour_set(&colour, SND_MIDDLE);
        for (uint32_t i = 0; i < SECOND; i++) heard_left[i] = heard_right[i] = 0.4f;
        colour_run(0, SECOND);
        CHECK(heard_left[SECOND - 1] == 0.4f && heard_right[SECOND - 1] == 0.4f, "the %s at rest changes the sound", way ? "flanger" : "phaser");
        memset(heard_left, 0, SECOND * 4);
        memset(heard_right, 0, SECOND * 4);
        snd_colour_set(&colour, way ? SND_TOP : 0);
        colour_run(0, SECOND);
        CHECK(peak_of(heard_left, SECOND) == 0.0 && peak_of(heard_right, SECOND) == 0.0, "the %s starts with a rest of what went before: %g", way ? "flanger" : "phaser", peak_of(heard_left, SECOND));
    }
}

static float fed[LONGEST];

static void delay_run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) {
        float sum[SND_BLOCK];
        for (uint32_t i = 0; i < SND_BLOCK; i++) sum[i] = 2.0f * fed[at + i];
        snd_delay_block(&delay, sum, heard_left + at, heard_right + at, SND_BLOCK);
    }
}

static void delay_begin(void)
{
    snd_delay_start(&delay, tape, TAPE, 2);
    snd_delay_set(&delay, SND_DELAY_WARBLE, 0);
    snd_delay_set(&delay, SND_DELAY_FEEDBACK, 0);
}

static void burst(uint32_t at)
{
    memset(fed, 0, sizeof fed);
    for (uint32_t i = 0; i < 2000; i++) fed[at + i] = 0.6f * sinf(6.2831853f * 700.0f / SND_RATE * (float)i) * sinf(SND_PI * (float)i / 2000.0f);
}

static void delay_law(void)
{
    static const double NOTE[] = {1.0 / 16, 1.0 / 8, 1.0 / 6, 3.0 / 16, 1.0 / 4, 1.0 / 3, 3.0 / 8, 1.0 / 2, 2.0 / 3, 3.0 / 4, 1.0, 3.0 / 2, 2.0};
    CHECK(SND_TIMES == sizeof NOTE / sizeof *NOTE, "the delay has %d times", SND_TIMES);
    delay_begin();
    for (uint32_t place = 0; place < SND_TIMES; place++) {
        snd_delay_time(&delay, place, 0.5f);
        CHECK(fabs((double)delay.seconds - 0.5 * NOTE[place]) < 1e-6, "time %u is %.4f of a beat, not %.4f", place, 2.0 * (double)delay.seconds, NOTE[place]);
    }
    snd_delay_time(&delay, 12, 4.0f);
    CHECK((double)delay.seconds * 22050.0 < TAPE - 100 && (double)delay.seconds * 22050.0 >= TAPE / 2 - 200, "a time longer than the tape becomes %.3f s", (double)delay.seconds);
    for (uint32_t spread = 0; spread < 2; spread++) {
        delay_begin();
        snd_delay_set(&delay, SND_DELAY_SPREAD, spread ? SND_TOP : 0);
        snd_delay_set(&delay, SND_DELAY_FEEDBACK, 12000);
        snd_delay_time(&delay, 7, 0.5f);
        burst(SECOND);
        delay_run(0, 3 * SECOND);
        double lean[4];
        for (uint32_t i = 0; i < 4; i++) { uint32_t at = SECOND + 11025 * (i + 1); lean[i] = decibels(rms_of(heard_left + at, 2000) / rms_of(heard_right + at, 2000)); CHECK(fmax(rms_of(heard_right + at, 2000), rms_of(heard_left + at, 2000)) > 1e-3, "repeat %u is missing", i + 1); }
        if (!spread) CHECK(!memcmp(heard_left, heard_right, 3 * SECOND * 4), "repeats without spread differ from left to right");
        else for (uint32_t i = 0; i < 4; i++) CHECK(fabs(lean[i]) > 6.0 && (i == 0 || lean[i] * lean[i - 1] < 0.0), "repeats do not go from side to side: %.1f %.1f %.1f %.1f dB", lean[0], lean[1], lean[2], lean[3]);
    }
    for (uint32_t i = 0; i < LONGEST; i++) fed[i] = 0.3f * sinf(6.2831853f * 1000.0f / SND_RATE * (float)(i % 44100));
    for (uint32_t bent = 0; bent < 2; bent++) {
        delay_begin();
        snd_delay_set(&delay, SND_DELAY_WARBLE, bent ? SND_TOP : 0);
        delay_run(0, 8 * SECOND);
        double most[2] = {0};
        for (uint32_t at = 2 * SECOND; at + 7000 < 8 * SECOND; at += 1200) { most[0] = fmax(most[0], fabs(hertz_of(heard_left + at, 1500) - 1000.0)); most[1] = fmax(most[1], fabs(hertz_of(heard_left + at, 7000) - 1000.0)); }
        printf("warble %u: 1000 Hz moves by %.1f Hz, slowly by %.1f\n", bent, most[0], most[1]);
        if (bent) CHECK(most[0] > 10.0 && most[0] < 24.0 && most[1] > 4.0 && most[1] < 11.0, "full warble moves 1000 Hz by %.1f Hz, slowly by %.1f", most[0], most[1]);
        else CHECK(most[0] < 0.5, "without warble 1000 Hz moves by %.2f Hz", most[0]);
    }
    delay_begin();
    snd_delay_time(&delay, 7, 0.5f);
    delay_run(0, 3 * SECOND);
    snd_delay_time(&delay, 10, 0.5f);
    delay_run(0, 6 * SECOND);
    double least = 1000.0;
    for (uint32_t at = 0; at < 2 * SECOND; at += 500) least = fmin(least, hertz_of(heard_left + at, 1500));
    CHECK(least > 150.0 && least < 960.0, "a longer time bends 1000 Hz to %.0f Hz", least);
    CHECK((double)delay.distance == 0.5 * 22050.0 && delay.speed == 0.0f, "the tape rests at %g with %g", (double)delay.distance, (double)delay.speed);
    CHECK(fabs(hertz_of(heard_left + 5 * SECOND, HALF) - 1000.0) < 0.1, "the tape does not come to rest");
    for (uint32_t held = 0; held < 2; held++) {
        begin();
        snd_rig_set(&rig, SND_LEAD, SND_TRACK_DELAY, SND_TOP);
        snd_rig_shared(&rig, SND_SHARED_TIME, 7);
        snd_rig_shared(&rig, SND_SHARED_FEEDBACK_HELD, (int32_t)held);
        snd_rig_shared(&rig, SND_SHARED_FEEDBACK, SND_TOP);
        steady(SND_LEAD, 69);
        run(0, HALF);
        snd_part_off(&rig.part[SND_LEAD], 69);
        run(0, 11 * SECOND);
        double early = rms_of(heard_left + SECOND, HALF), late = rms_of(heard_left + 10 * SECOND, HALF);
        CHECK(held ? late > 0.5 * early : late < 0.35 * early, "full feedback, held %u, goes from %.4f to %.4f in nine seconds", held, early, late);
        snd_rig_shared(&rig, SND_SHARED_FEEDBACK_HELD, 0);
        run(0, 11 * SECOND);
        run(0, 11 * SECOND);
        CHECK(rms_of(heard_left + 10 * SECOND, HALF) < 0.1 * early, "feedback let go stays at %.4f of %.4f", rms_of(heard_left + 10 * SECOND, HALF), early);
    }
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) return 0;
    levels();
    drums_keep_their_way_up();
    duck_law();
    ducks_every_part();
    sends_arrive();
    punches_do_what_they_say();
    a_kit_brings_its_spring();
    broken_time_mends();
    crush_law();
    colour_law();
    delay_law();
    return finish("mix");
}
