#include <math.h>
#include <stdio.h>
#include <string.h>
#include "duck.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_duck_t duck;

static void frames(uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) snd_duck_step(&duck, 1);
}

static void it_dips_and_comes_back(void)
{
    snd_duck_start(&duck);
    CHECK(duck.gain == 1.0f && !duck.moving, "a new duck is not open");
    snd_duck_set(&duck, SND_TOP);
    snd_duck_hit(&duck);
    frames(220);
    CHECK(fabsf(duck.gain - 0.5f) < 0.02f, "half way down after 5 ms: %g", (double)duck.gain);
    frames(221);
    CHECK(duck.gain < 0.01f, "not down after 10 ms: %g", (double)duck.gain);
    snd_duck_start(&duck);
    snd_duck_set(&duck, SND_TOP);
    snd_duck_hit(&duck);
    for (uint32_t at = 0; at < 7056u; at += 32) snd_duck_step(&duck, 32);
    CHECK(fabsf(duck.gain - 0.5f) < 0.03f, "half way back after half the length: %g", (double)duck.gain);
    for (uint32_t at = 0; at < 44100u; at += 32) snd_duck_step(&duck, 32);
    CHECK(duck.gain == 1.0f && !duck.moving, "not open again: %g, moving %d", (double)duck.gain, duck.moving);
    snd_duck_hit(&duck);
    frames(441);
    CHECK(duck.gain < 0.01f, "the second hit does not dip: %g", (double)duck.gain);
}

static void the_length_has_limits(void)
{
    snd_duck_start(&duck);
    snd_duck_length(&duck, 0.001f);
    CHECK(duck.length == 0.05f, "shortest length %g", (double)duck.length);
    snd_duck_length(&duck, 100.0f);
    CHECK(duck.length == 4.0f, "longest length %g", (double)duck.length);
}

static void the_signal_follows(void)
{
    float left[32], right[32];
    snd_duck_start(&duck);
    snd_duck_set(&duck, SND_TOP);
    snd_duck_hit(&duck);
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 1.0f;
    snd_duck_block(&duck, 1.0f, left, right, 32);
    CHECK(left[31] < 0.999f && right[31] < 0.999f && fabsf(left[31] - duck.gain) < 1e-4f, "the first block does not ramp down");
    for (uint32_t i = 0; i < 20; i++) snd_duck_step(&duck, 32);
    float was = duck.gain;
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 1.0f;
    snd_duck_apply(&duck, was, 1.0f, left, right, 32);
    CHECK(was < 0.2f && fabsf(left[0] - was) < 1e-4f && fabsf(right[31] - was) < 1e-4f, "a held dip is not applied: %g at %g", (double)left[0], (double)was);
}

int main(void)
{
    it_dips_and_comes_back();
    the_length_has_limits();
    the_signal_follows();
    return failed != 0;
}
