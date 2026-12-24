#include <math.h>
#include <stdio.h>
#include <string.h>
#include "filter.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_filter_t filter;

static void octaves_are_logarithms(void)
{
    for (float x = 0.001f; x < 1000.0f; x *= 1.0713f) CHECK(fabs((double)snd_octaves(x) - log2((double)x)) < 2e-4, "octaves of %g are %g", (double)x, (double)snd_octaves(x));
}

static double gain(float position, float resonance, double hertz, double level)
{
    float left[32], right[32];
    double most = 0.0;
    uint32_t t = 0;
    snd_filter_start(&filter, 100.0f, 8000.0f);
    filter.position = position;
    filter.target_resonance = resonance;
    for (uint32_t block = 0; block < 600; block++) {
        for (uint32_t i = 0; i < 32; i++, t++) left[i] = right[i] = (float)(level * sin(6.283185307179586 * hertz / 44100.0 * (double)t));
        snd_filter_block(&filter, left, right, 32);
        for (uint32_t i = 0; i < 32; i++) CHECK(isfinite(left[i]) && !memcmp(&left[i], &right[i], sizeof left[i]), "sides differ or break");
        if (block >= 450) for (uint32_t i = 0; i < 32; i++) most = fmax(most, fabs((double)left[i]));
    }
    return most / level;
}

static void back_is_low_pass_and_forward_high_pass(void)
{
    double pass = gain(-1.0f, 0.0f, 30.0, 0.05), corner = gain(-1.0f, 0.0f, 100.0, 0.05), stop = gain(-1.0f, 0.0f, 400.0, 0.05);
    CHECK(pass > 0.9 && pass < 1.1, "low pass keeps %g below", pass);
    CHECK(corner > 0.6 && corner < 0.8, "low pass gives %g at its corner", corner);
    CHECK(stop < 0.02, "low pass lets %g through two octaves up", stop);
    pass = gain(1.0f, 0.0f, 16000.0, 0.05);
    stop = gain(1.0f, 0.0f, 500.0, 0.05);
    CHECK(pass > 0.85 && pass < 1.15, "high pass keeps %g above", pass);
    CHECK(stop < 0.01, "high pass lets %g through", stop);
}

static void resonance_lifts_the_corner_and_stays_bounded(void)
{
    double flat = gain(-1.0f, 0.0f, 100.0, 0.02), peaked = gain(-1.0f, 0.5f, 100.0, 0.02);
    CHECK(peaked > 2.0 * flat && peaked < 5.0, "resonance gives %g against %g", peaked, flat);
    CHECK(filter.trim < 0.85f && filter.trim > 0.6f, "resonance is not trimmed: %g", (double)filter.trim);
    double loud = gain(-1.0f, 1.0f, 100.0, 4.0);
    CHECK(loud * 4.0 < 20.0, "full resonance grows to %g", loud * 4.0);
}

static void healing_and_rest(void)
{
    float left[32], right[32], was[32];
    snd_filter_start(&filter, 100.0f, 8000.0f);
    filter.position = filter.target_resonance = NAN;
    filter.heard = filter.wet = filter.resonance = filter.trim = NAN;
    filter.side = 1;
    for (uint32_t i = 0; i < 4; i++) filter.state[0][i] = filter.state[1][i] = NAN;
    snd_filter_heal(&filter);
    CHECK(filter.position == 0.0f && filter.target_resonance == 0.0f && filter.heard == 0.0f && filter.wet == 0.0f && filter.resonance == 0.0f && filter.trim == 1.0f && filter.side == 0, "healing leaves it broken");
    for (uint32_t i = 0; i < 4; i++) CHECK(filter.state[0][i] == 0.0f && filter.state[1][i] == 0.0f, "state %u stays", i);
    filter.position = -0.5f;
    filter.target_resonance = 0.25f;
    snd_filter_heal(&filter);
    CHECK(filter.position == -0.5f && filter.target_resonance == 0.25f && filter.resonance == 0.25f, "healing loses the knobs");
    snd_filter_start(&filter, 100.0f, 8000.0f);
    filter.side = 1;
    for (uint32_t i = 0; i < 4; i++) filter.state[0][i] = filter.state[1][i] = 1.0f;
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = was[i] = 0.01f * (float)i;
    snd_filter_block(&filter, left, right, 32);
    CHECK(!memcmp(left, was, sizeof was) && !memcmp(right, was, sizeof was) && filter.side == 0, "the open middle changes the sound");
    for (uint32_t i = 0; i < 4; i++) CHECK(filter.state[0][i] == 0.0f && filter.state[1][i] == 0.0f, "state %u rings on in the middle", i);
    filter.position = -0.7f;
    for (uint32_t block = 0; block < 100; block++) {
        for (uint32_t i = 0; i < 32; i++) left[i] = 0.1f * sinf(0.02f * (float)(block * 32 + i));
        snd_filter_block(&filter, left, 0, 32);
    }
    for (uint32_t i = 0; i < 4; i++) CHECK(filter.state[1][i] == filter.state[0][i] && filter.state[0][i] != 0.0f, "one side does not stand for both");
}

static snd_send_t room, tape;

static void sends_at(float cut, float to_room, float to_tape, int mono)
{
    float left[33], right[33], sum[33] = {0}, difference[33] = {0}, echo[33] = {0};
    snd_send_start(&room, cut);
    snd_send_start(&tape, cut);
    room.target = to_room;
    tape.target = to_tape;
    for (uint32_t i = 0; i < 33; i++) left[i] = 1.0f, right[i] = 0.5f;
    snd_send_block(&room, &tape, 0.0f, 0.0f, left, mono ? left : right, sum, difference, echo, 32);
    float other = mono ? 1.0f : 0.5f;
    for (uint32_t i = 0; i < 32; i++) {
        float ramp = 0.144f * (float)(i + 1) / 32.0f;
        float wet_room = to_room > 0.0f ? ramp : 0.0f, wet_tape = to_tape > 0.0f ? ramp : 0.0f;
        CHECK(fabsf(sum[i] - wet_room * (1.0f + other)) < 1e-5f, "room gets %g at %u (%g %g %d)", (double)sum[i], i, (double)to_room, (double)to_tape, mono);
        CHECK(fabsf(difference[i] - wet_room * (1.0f - other)) < 1e-5f, "room's width gets %g at %u (%g %g %d)", (double)difference[i], i, (double)to_room, (double)to_tape, mono);
        CHECK(fabsf(echo[i] - wet_tape * (1.0f + other)) < 1e-5f, "echo gets %g at %u (%g %g %d)", (double)echo[i], i, (double)to_room, (double)to_tape, mono);
    }
    CHECK(sum[32] == 0.0f && difference[32] == 0.0f && echo[32] == 0.0f, "a send writes past its block");
}

static void sends_take_their_share(void)
{
    for (int mono = 0; mono < 2; mono++) {
        sends_at(0.0f, 1.0f, 1.0f, mono);
        sends_at(0.0f, 1.0f, 0.0f, mono);
        sends_at(0.0f, 0.0f, 1.0f, mono);
        sends_at(0.0f, 0.0f, 0.0f, mono);
    }
    snd_send_start(&room, 0.0f);
    snd_send_set(&room, SND_TOP);
    CHECK(fabsf(room.target - 1.0f) < 1e-5f, "a full send is %g", (double)room.target);
    snd_send_set(&room, SND_TOP / 2);
    CHECK(fabsf(room.target - 0.25f) < 1e-3f, "a half send is %g", (double)room.target);
}

static void a_cut_send_takes_no_low_end(void)
{
    float left[32], sum[32], difference[32], echo[32], still = 0.0f, fast = 0.0f, tape_still = 0.0f, tape_fast = 0.0f;
    for (int high = 0; high < 2; high++) {
        snd_send_start(&room, 300.0f);
        snd_send_start(&tape, 300.0f);
        room.target = tape.target = 1.0f;
        for (uint32_t block = 0; block < 600; block++) {
            for (uint32_t i = 0; i < 32; i++) {
                left[i] = high ? (i & 1u ? 0.25f : -0.25f) : 0.25f;
                sum[i] = difference[i] = echo[i] = 0.0f;
            }
            snd_send_block(&room, &tape, 0.0f, 0.0f, left, left, sum, difference, echo, 32);
        }
        for (uint32_t i = 0; i < 32; i++) {
            if (high) fast = fmaxf(fast, fabsf(sum[i])), tape_fast = fmaxf(tape_fast, fabsf(echo[i]));
            else still = fmaxf(still, fabsf(sum[i])), tape_still = fmaxf(tape_still, fabsf(echo[i]));
        }
    }
    CHECK(still < 0.01f && tape_still < 0.01f, "an offset is sent: %g %g", (double)still, (double)tape_still);
    CHECK(fast > 0.4f && tape_fast > 0.4f, "the top is not sent: %g %g", (double)fast, (double)tape_fast);
    room.target = tape.target = 0.0f;
    for (uint32_t block = 0; block < 600; block++) snd_send_block(&room, &tape, 0.0f, 0.0f, left, left, sum, difference, echo, 32);
    room.low[0][0] = room.low[1][1] = tape.low[0][1] = 1.0f;
    snd_send_block(&room, &tape, 0.0f, 0.0f, left, left, sum, difference, echo, 32);
    CHECK(room.low[0][0] == 0.0f && room.low[1][1] == 0.0f && tape.low[0][1] == 0.0f, "a closed send keeps its past");
}

int main(void)
{
    octaves_are_logarithms();
    back_is_low_pass_and_forward_high_pass();
    resonance_lifts_the_corner_and_stays_bounded();
    healing_and_rest();
    sends_take_their_share();
    a_cut_send_takes_no_low_end();
    return failed != 0;
}
