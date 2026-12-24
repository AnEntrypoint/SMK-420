#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fast.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void two_sided_has_a_dead_middle_and_full_ends(void)
{
    CHECK(snd_two_sided(SND_MIDDLE) == 0.0f, "middle is not zero");
    CHECK(fabsf(snd_two_sided(SND_TOP) - 1.0f) < 1e-5f, "top is not 1");
    CHECK(fabsf(snd_two_sided(0) + 1.0f) < 1e-5f, "bottom is not -1");
    float near = snd_two_sided(SND_MIDDLE + 287), expected = (287.0f / 8191.0f - 0.03f) / 0.97f;
    CHECK(near > 0.0f && fabsf(near - expected) < 1e-5f, "just past the dead middle gives %g", (double)near);
    float below = snd_two_sided(SND_MIDDLE - 287), wanted = -(287.0f / 8192.0f - 0.03f) / 0.97f;
    CHECK(below < 0.0f && fabsf(below - wanted) < 1e-5f, "just below the dead middle gives %g", (double)below);
    CHECK(snd_two_sided(SND_MIDDLE + 200) == 0.0f && snd_two_sided(SND_MIDDLE - 200) == 0.0f, "inside the dead middle is not zero");
}

static void functions_follow_their_mathematics(void)
{
    CHECK(snd_pow2(0.0f) == 1.0f, "2^0 is %.9f", (double)snd_pow2(0.0f));
    for (float x = -20.0f; x <= 20.0f; x += 0.0625f) {
        double want = pow(2.0, (double)x);
        CHECK(fabs((double)snd_pow2(x) / want - 1.0) < 1e-4, "2^%g is %g", (double)x, (double)snd_pow2(x));
    }
    for (uint32_t i = 0; i < 4096u; i++) {
        uint32_t phase = i << 20;
        double want = sin(6.283185307179586 * (double)i / 4096.0);
        CHECK(fabs((double)snd_sine(phase) - want) < 2e-5, "sine at %u is %g", i, (double)snd_sine(phase));
    }
    CHECK(fabsf(snd_tan(0.25f) - 1.0f) < 1e-4f, "tan of a quarter of a half turn");
    CHECK(fabsf(snd_hertz(69.0f) - 440.0f) < 0.1f && fabsf(snd_hertz(81.0f) - 880.0f) < 0.2f, "note to hertz");
    CHECK(fabsf(snd_sat(10.0f) - 1.0f) < 1e-3f && fabsf(snd_sat(-10.0f) + 1.0f) < 1e-3f, "saturation ends at 1");
    CHECK(fabsf(snd_sat(0.01f) - 0.01f) < 1e-5f, "saturation is straight when small");
    CHECK(snd_power(0.5f, 3) == 0.125f && snd_power(3.0f, 0) == 1.0f && snd_power(3.0f, 4) == 81.0f, "whole powers");
    CHECK(fabsf(snd_fall(0.5f, 22050) - 0.001f) < 2e-5f, "a fall ends 60 dB down after its time");
}

static void broken_and_tiny_numbers_are_stopped(void)
{
    CHECK(snd_sound_number(0.0f) && snd_sound_number(-999999.0f), "sound numbers refused");
    CHECK(!snd_sound_number(2e6f) && !snd_sound_number(NAN) && !snd_sound_number(-INFINITY), "broken numbers accepted");
    CHECK(snd_quiet(1e-6f) == 1e-6f && snd_quiet(-0.5f) == -0.5f, "audible values are removed");
    CHECK(snd_quiet(1e-20f) == 0.0f && snd_quiet(NAN) == 0.0f && snd_quiet(INFINITY) == 0.0f, "tiny or broken values stay");
    CHECK(snd_near(NAN, 0.5f, 0.1f) == 0.5f, "a broken past is not replaced by the target");
    CHECK(snd_near(0.49995f, 0.5f, 0.1f) == 0.5f, "a near value does not arrive");
    CHECK(fabsf(snd_near(0.0f, 1.0f, 0.25f) - 0.25f) < 1e-6f, "a far value moves by its share");
}

static void noise_can_be_skipped(void)
{
    for (uint32_t n = 0; n <= SND_BLOCK; n++) {
        uint32_t seed = 12345u;
        for (uint32_t i = 0; i < n; i++) snd_noise(&seed);
        CHECK(snd_noise_after(12345u, n) == seed, "skipping %u noise values", n);
    }
}

int main(void)
{
    two_sided_has_a_dead_middle_and_full_ends();
    functions_follow_their_mathematics();
    broken_and_tiny_numbers_are_stopped();
    noise_can_be_skipped();
    return failed != 0;
}
