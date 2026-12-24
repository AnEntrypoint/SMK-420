#include <math.h>
#include <stdio.h>
#include <string.h>
#include "drive.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { WET, HOT, HARD, DARK, HELD };
static snd_drive_t one, two;

static void tone(float *io, uint32_t block, double hertz, double level)
{
    for (uint32_t i = 0; i < 32; i++) io[i] = (float)(level * sin(6.283185307179586 * hertz / 44100.0 * (double)(block * 32 + i)));
}

static void knob_at(snd_drive_t *d, float x, int folds, float split)
{
    snd_drive_start(d, split, folds);
    d->target = d->heard = x;
}

static void healing_and_rest(void)
{
    float left[32], right[32], was[32];
    snd_drive_start(&one, 0.0f, 0);
    one.target = NAN;
    one.heard = NAN;
    one.held = 7.0f;
    one.fresh = 0;
    for (uint32_t i = 0; i < 5; i++) one.ramp[i] = NAN;
    snd_drive_heal(&one);
    CHECK(one.target == 0.0f && one.heard == 0.0f && one.held == 1.0f && one.fresh == 1, "healing leaves it broken");
    for (uint32_t i = 0; i < 5; i++) CHECK(one.ramp[i] == 0.0f, "ramp %u stays", i);
    one.target = 0.4f;
    snd_drive_heal(&one);
    CHECK(one.target == 0.4f && one.heard == 0.4f, "healing loses the knob");
    snd_drive_start(&one, 0.0f, 0);
    one.fresh = 0;
    tone(left, 0, 500.0, 0.3);
    tone(right, 0, 700.0, 0.3);
    memcpy(was, left, sizeof was);
    snd_drive_block(&one, left, right, 32);
    CHECK(!memcmp(left, was, sizeof was) && one.fresh == 1, "a drive at zero works");
}

static void what_the_knob_sets(void)
{
    static const float places[4] = {1.0f / 24.0f, 0.5f, 0.6f, 1.0f};
    float left[32], right[32];
    for (int folds = 0; folds < 2; folds++) for (uint32_t p = 0; p < 4; p++) {
        float x = places[p], body = folds && x > 0.6f ? 0.6f : x;
        float hard = folds ? (x - 0.6f) * 2.5f : x * 2.0f - 1.0f;
        hard = hard < 0.0f ? 0.0f : hard > 1.0f ? 1.0f : hard;
        knob_at(&one, x, folds, 0.0f);
        tone(left, 0, 500.0, 0.3);
        tone(right, 0, 500.0, 0.3);
        snd_drive_block(&one, left, right, 32);
        CHECK(fabsf(one.ramp[WET] - (p ? 1.0f : 0.5f)) < 1e-4f, "wet %g at %g", (double)one.ramp[WET], (double)x);
        CHECK(fabs((double)one.ramp[HOT] / pow(2.0, 5.5 * (double)body) - 1.0) < 1e-3, "gain %g at %g folds %d", (double)one.ramp[HOT], (double)x, folds);
        CHECK(fabsf(one.ramp[HARD] - hard) < 1e-4f, "edge %g at %g folds %d", (double)one.ramp[HARD], (double)x, folds);
        CHECK(one.ramp[DARK] <= 1.0f - 0.49f * x && one.ramp[DARK] >= 1.0f - 0.51f * x, "tone %g at %g", (double)one.ramp[DARK], (double)x);
        CHECK(fabsf(one.ramp[HELD] * one.ramp[HOT] - 1.0f) < 1e-4f, "the first block is not levelled");
    }
}

static void the_past_of_a_silent_drive_is_gone(void)
{
    float a[32], b[32], c[32], d[32];
    knob_at(&one, 0.7f, 0, 120.0f);
    knob_at(&two, 0.7f, 0, 120.0f);
    two.held = 7.0f;
    two.power_in = two.power_out = 3.0f;
    for (uint32_t i = 0; i < 2; i++) two.lean[i] = two.tone[i] = two.low[i][0] = two.low[i][1] = 3.0f;
    for (uint32_t block = 0; block < 100; block++) {
        tone(a, block, 500.0, 0.3);
        tone(b, block, 700.0, 0.3);
        tone(c, block, 500.0, 0.3);
        tone(d, block, 700.0, 0.3);
        snd_drive_block(&one, a, b, 32);
        snd_drive_block(&two, c, d, 32);
        CHECK(!memcmp(a, c, sizeof a) && !memcmp(b, d, sizeof b), "old state is heard in block %u", block);
    }
}

static void the_level_stays_and_no_offset_is_left(float x, int folds)
{
    float left[32], right[32];
    double in = 0.0, out = 0.0, mean = 0.0;
    knob_at(&one, x, folds, 0.0f);
    for (uint32_t block = 0; block < 4000; block++) {
        tone(left, block, 517.0, 0.3);
        tone(right, block, 517.0, 0.3);
        snd_drive_block(&one, left, right, 32);
        CHECK(!memcmp(left, right, sizeof left), "equal sides differ in block %u", block);
        if (block >= 3000) for (uint32_t i = 0; i < 32; i++) {
            out += (double)left[i] * (double)left[i];
            mean += (double)left[i];
            in += 0.045;
        }
    }
    CHECK(sqrt(out / in) > 0.85 && sqrt(out / in) < 1.15, "drive %g folds %d changes the level by %g", (double)x, folds, sqrt(out / in));
    CHECK(fabs(mean / 32000.0) < 0.01, "drive %g leaves an offset of %g", (double)x, mean / 32000.0);
    CHECK(one.made == SND_CURVE + 1, "the curve of a resting knob is never drawn: %u", one.made);
    one.target = x * 0.5f;
    snd_drive_block(&one, left, right, 32);
    CHECK(one.made == 0, "a turning knob keeps the old curve");
}

static void one_side_stands_for_both(void)
{
    float a[32], b[32], c[32];
    knob_at(&one, 0.5f, 0, 120.0f);
    knob_at(&two, 0.5f, 0, 120.0f);
    for (uint32_t block = 0; block < 600; block++) {
        tone(a, block, 90.0, 0.3);
        tone(b, block, 90.0, 0.3);
        tone(c, block, 90.0, 0.3);
        snd_drive_block(&one, a, 0, 32);
        snd_drive_block(&two, b, c, 32);
        for (uint32_t i = 0; i < 32; i++) CHECK(fabsf(a[i] - b[i]) < 1e-3f, "one side differs from two in block %u", block);
    }
    CHECK(one.low[1][0] == one.low[0][0] && one.low[1][1] == one.low[0][1] && one.tone[1] == one.tone[0] && one.lean[1] == one.lean[0], "the other side is left behind");
    CHECK(fabsf(one.power_in / two.power_in - 1.0f) < 1e-3f && fabsf(one.power_out / two.power_out - 1.0f) < 1e-3f, "one side weighs %g %g against %g %g",
          (double)one.power_in, (double)one.power_out, (double)two.power_in, (double)two.power_out);
}

static double changed_by_drive(float split)
{
    float left[32], right[32], was[32];
    double sum = 0.0;
    knob_at(&one, 0.6f, 0, split);
    for (uint32_t block = 0; block < 6000; block++) {
        tone(left, block, 15.0, 0.5);
        tone(right, block, 15.0, 0.5);
        memcpy(was, left, sizeof was);
        snd_drive_block(&one, left, right, 32);
        if (block >= 3000) for (uint32_t i = 0; i < 32; i++) sum += (double)(left[i] - was[i]) * (double)(left[i] - was[i]);
    }
    return sqrt(sum / 96000.0);
}

static void the_limiter_holds_the_ceiling(void)
{
    float left[32], right[32];
    snd_limiter_t limiter;
    CHECK(snd_ceiling(0.5f) == 0.5f && snd_ceiling(-0.6f) == -0.6f, "quiet is touched");
    float was = 0.6f;
    for (float x = 0.61f; x < 4.0f; x += 0.01f) {
        float y = snd_ceiling(x);
        CHECK(y >= was - 1e-6f && y <= 0.8801f && y - was < 0.0101f && snd_ceiling(-x) == -y, "ceiling of %g is %g after %g", (double)x, (double)y, (double)was);
        was = y;
    }
    CHECK(fabsf(snd_ceiling(0.61f) - 0.61f) < 1e-3f && snd_ceiling(10.0f) > 0.875f, "shape of the ceiling");
    snd_limiter_start(&limiter);
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 0.5f;
    snd_limiter_block(&limiter, left, right, 32);
    CHECK(left[0] == 0.5f && right[31] == 0.5f && limiter.reduction == 1.0f, "a quiet block is changed");
    for (uint32_t i = 0; i < 32; i++) left[i] = 2.0f, right[i] = -2.0f;
    snd_limiter_block(&limiter, left, right, 32);
    float held = snd_ceiling(0.7f);
    CHECK(fabsf(limiter.reduction - 0.35f) < 1e-4f, "reduction %g", (double)limiter.reduction);
    CHECK(left[0] > 0.8f && fabsf(left[31] - held) < 1e-3f && fabsf(right[31] + held) < 1e-3f, "the first loud block goes from %g to %g", (double)left[0], (double)left[31]);
    for (uint32_t i = 0; i < 32; i++) left[i] = 2.0f, right[i] = -2.0f;
    snd_limiter_block(&limiter, left, right, 32);
    CHECK(fabsf(left[0] - held) < 1e-3f, "the reduction is forgotten: %g", (double)left[0]);
    for (uint32_t block = 0; block < 6000; block++) {
        for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 0.1f;
        snd_limiter_block(&limiter, left, right, 32);
    }
    CHECK(left[31] == 0.1f && limiter.reduction == 1.0f, "it never lets go: %g", (double)left[31]);
}

int main(void)
{
    healing_and_rest();
    what_the_knob_sets();
    the_past_of_a_silent_drive_is_gone();
    the_level_stays_and_no_offset_is_left(0.5f, 0);
    the_level_stays_and_no_offset_is_left(0.4f, 1);
    one_side_stands_for_both();
    double plain = changed_by_drive(0.0f), clean = changed_by_drive(120.0f);
    CHECK(clean < 0.6 * plain, "the low end is not kept clean: %g against %g", clean, plain);
    the_limiter_holds_the_ceiling();
    return failed != 0;
}
