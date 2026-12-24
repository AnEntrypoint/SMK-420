/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "delay.h"

enum { TAPE = 28672 };
static snd_delay_t delay;
static uint8_t tape[TAPE + 16];
static float in[LONGEST];

static void begin(void)
{
    memset(tape, 0xA5, sizeof tape);
    snd_delay_start(&delay, tape, TAPE, 2);
}

static const float *doubled(uint32_t at)
{
    static float sum[SND_BLOCK];
    for (uint32_t i = 0; i < SND_BLOCK; i++) sum[i] = 2.0f * in[at + i];
    return sum;
}

static void run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) snd_delay_block(&delay, doubled(at), heard_left + at, heard_right + at, SND_BLOCK);
}

static void burst(uint32_t at, uint32_t frames, float level)
{
    memset(in, 0, sizeof in);
    for (uint32_t i = 0; i < frames; i++)
        in[at + i] = level * sinf(6.2831853f * 700.0f / SND_RATE * (float)i) * sinf(SND_PI * (float)i / (float)frames);
}

static void silence(void)
{
    begin();
    memset(in, 0, sizeof in);
    run(0, 88192);
    CHECK(peak_of(heard_left, 88192) == 0.0 && peak_of(heard_right, 88192) == 0.0, "delay sounds without input");
    burst(0, 4096, 0.8f);
    run(0, 528000);
    double tail = fmax(peak_of(heard_left + 500000, 28000), peak_of(heard_right + 500000, 28000));
    CHECK(tail == 0.0, "delay tail stays at %g", tail);
    for (uint32_t i = TAPE; i < TAPE + 16; i++) CHECK(tape[i] == 0xA5, "delay writes past its memory");
}

static void on_time(void)
{
    static float both[LONGEST];
    for (uint32_t place = 0; place < SND_TIMES; place++) for (float beat = 0.3f; beat < 0.9f; beat += 0.13f) {
        begin();
        snd_delay_set(&delay, SND_DELAY_WARBLE, 0);
        snd_delay_time(&delay, place, beat);
        double want = (double)(SND_TIME_BEATS[place] * beat);
        while (want > 1.291) want *= 0.5;
        memset(in, 0, sizeof in);
        run(0, 88192);
        burst(88192, 600, 0.6f);
        run(88192, 88192);
        double sum = 0, moment = 0;
        for (uint32_t i = 88192; i < 88192 + (uint32_t)(want * 44100.0 * 1.5) + 200; i++) {
            both[i] = heard_left[i] + heard_right[i];
            double power = (double)both[i] * (double)both[i];
            sum += power;
            moment += power * (i - 88192 - 300);
        }
        double late = moment / sum / 44100.0 - want;
        CHECK(fabs(late) < 0.003, "place %u at %.2f s a beat is %.4f s off", place, (double)beat, late);
    }
}

static void feedback(void)
{
    begin();
    burst(0, 8192, 0.9f);
    snd_delay_hold(&delay, 1);
    snd_delay_set(&delay, SND_DELAY_FEEDBACK, SND_TOP);
    snd_delay_set(&delay, SND_DELAY_TONE, SND_TOP);
    run(0, 264000);
    double held = rms_of(heard_left + 220000, 44000), peak = peak_of(heard_left, 264000);
    CHECK(held > 0.05, "held feedback dies: %g", held);
    CHECK(peak < 1.5, "held feedback peaks at %g", peak);
    snd_delay_hold(&delay, 0);
    run(264000, 264000);
    double after = rms_of(heard_left + 480000, 44000);
    CHECK(after < 0.8 * held, "released feedback stays at %g of %g", after, held);
    begin();
    snd_delay_set(&delay, SND_DELAY_FEEDBACK, SND_TOP);
    snd_delay_set(&delay, SND_DELAY_TONE, SND_TOP);
    double first = 0, last = 0, most = 0;
    for (uint32_t part = 0; part < 10; part++) {
        burst(0, part ? 0 : 8192, 0.9f);
        run(0, 264000);
        last = rms_of(heard_left, 264000);
        if (!part) first = last;
        most = fmax(most, peak_of(heard_left, 264000));
    }
    CHECK(last < 0.05 * first && most < 1.5, "full feedback that nobody holds is still at %g of %g after a minute, peak %g", last, first, most);
    begin();
    snd_delay_hold(&delay, 1);
    snd_delay_set(&delay, SND_DELAY_FEEDBACK, SND_TOP);
    for (uint32_t part = 0; part < 10; part++) { burst(0, 264000, 0.9f); run(0, 264000); CHECK(peak_of(heard_left, 264000) < 1.5, "held feedback under loud sound peaks at %g", peak_of(heard_left, 264000)); }
    printf("delay full feedback without a hold: %.5f of %.4f after a minute\ndelay feedback held %.3f, 6 s after release %.3f, peak %.2f\n", last, first, held, after, peak);
}

static double below(uint32_t from, uint32_t frames)
{
    double low = 0, power = 0;
    for (uint32_t i = from; i < from + frames; i++) { low += 0.028 * ((double)heard_left[i] + (double)heard_right[i] - low); power += low * low; }
    return power + 1e-15;
}

static void repeats_get_thinner(void)
{
    double lost[2];
    for (uint32_t thin = 0; thin < 2; thin++) {
        begin();
        delay.fixed = 0.355f;
        snd_delay_time(&delay, 3, 0.9f);
        snd_delay_set(&delay, SND_DELAY_WARBLE, 0);
        snd_delay_set(&delay, SND_DELAY_FEEDBACK, 13000);
        if (thin) snd_delay_set(&delay, SND_DELAY_THIN, SND_TOP);
        memset(in, 0, sizeof in);
        run(0, 88192);
        burst(88192, 4096, 0.6f);
        run(88192, 88192);
        double early = rms_of(heard_left + 88192 + 14000, 7000), before = rms_of(heard_left + 88192 + 6000, 7000);
        CHECK(early > 30.0 * before, "a fixed time of 355 ms is not kept: %g before, %g after", before, early);
        lost[thin] = 10.0 * log10(below(88192 + 4 * 15655, 7000) / below(88192 + 15655, 7000));
    }
    printf("below 200 Hz the fourth repeat lies %.1f dB under the first, %.1f dB when thinned\n", lost[0], lost[1]);
    CHECK(lost[1] < lost[0] - 9.0, "thinning takes no lows out: %.1f and %.1f dB", lost[0], lost[1]);
}

static void travel(void)
{
    memset(in, 0, sizeof in);
    for (uint32_t i = 0; i < LONGEST; i++) in[i] = 0.5f * sinf(6.2831853f * 220.0f / SND_RATE * (float)i);
    for (uint32_t control = 0; control <= SND_DELAY_CONTROLS; control++) {
        double settled = 0;
        for (int32_t value = 0; value <= SND_TOP; value += 4095) {
            begin();
            snd_delay_set(&delay, control, value);
            run(0, 132000);
            settled = fmax(settled, jolt_of(heard_left + 88000, 44000));
        }
        begin();
        run(0, 88000);
        uint32_t seed = control + 5;
        for (uint32_t i = 0; i < 100; i++) {
            snd_noise(&seed);
            if (control < SND_DELAY_CONTROLS) snd_delay_set(&delay, control, i & 1 ? (i & 2 ? SND_TOP : 0) : (int32_t)(seed >> 18));
            else snd_delay_time(&delay, (seed >> 16) % SND_TIMES, 0.45f);
            run(88000 + i * 3200, 3200);
        }
        double moving = jolt_of(heard_left + 88000, 320000), peak = peak_of(heard_left + 88000, 320000);
        printf("delay control %u: jolt %.4f moving, %.4f settled, peak %.2f\n", control, moving, settled, peak);
        CHECK(moving < (control < SND_DELAY_CONTROLS ? 3.0 : 10.0) * settled + 0.02, "delay control %u clicks: %.4f against %.4f", control, moving, settled);
        CHECK(peak < 2.0, "delay control %u peaks at %.2f", control, peak);
    }
}

static void extremes(void)
{
    uint32_t seed = 3;
    begin();
    for (uint32_t i = 0; i < LONGEST; i++) in[i] = 4.0f * snd_noise(&seed);
    for (uint32_t step = 0; step < 4000; step++) {
        snd_noise(&seed);
        snd_delay_set(&delay, (seed >> 9 & 7u) % SND_DELAY_CONTROLS, (int32_t)(seed >> 18));
        if (seed >> 29 == 0) snd_delay_hold(&delay, seed >> 20 & 1u);
        if (seed >> 28 == 3) snd_delay_time(&delay, seed >> 12 & 15u, 0.05f + (float)(seed >> 20 & 255u) * 0.02f);
        uint32_t n = 1u + (seed >> 14 & 31u);
        snd_delay_block(&delay, in + step, heard_left, heard_right, n);
        CHECK(peak_of(heard_left, n) < 2.5 && peak_of(heard_right, n) < 2.5, "delay reaches %g", peak_of(heard_left, n));
        run(0, 640);
    }
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) {
        begin();
        burst(0, 44100, 0.5f);
        COST("delay, thinned by 2", snd_delay_block(&delay, in, heard_left, heard_right, SND_BLOCK));
        printf("size delay %zu bytes and %u bytes of tape\n", sizeof delay, TAPE);
        return 0;
    }
    silence();
    on_time();
    feedback();
    repeats_get_thinner();
    travel();
    extremes();
    return finish("delay");
}
