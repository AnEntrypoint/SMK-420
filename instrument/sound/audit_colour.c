#include <math.h>
#include <stdio.h>
#include <string.h>
#include "colour.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_colour_t colour;

static void healing_leaves_nothing_of_the_broken_past(void)
{
    snd_colour_start(&colour);
    colour.target = NAN;
    colour.crush = INFINITY;
    colour.heard = colour.crush_heard = NAN;
    colour.count = 7.0f;
    colour.filled = 99;
    for (uint32_t k = 0; k < 2; k++) {
        colour.back[k] = colour.sway[k] = colour.hold[k] = NAN;
        for (uint32_t i = 0; i < 4; i++) colour.stage[k][i] = NAN;
    }
    snd_colour_heal(&colour);
    CHECK(colour.target == 0.0f && colour.crush == 0.0f && colour.heard == 0.0f && colour.crush_heard == 0.0f, "controls stay broken");
    CHECK(colour.count == 1.0f && colour.filled == 0, "count %g filled %u", (double)colour.count, colour.filled);
    for (uint32_t k = 0; k < 2; k++) {
        CHECK(colour.back[k] == 0.0f && colour.sway[k] == 0.0f && colour.hold[k] == 0.0f, "side %u stays broken", k);
        for (uint32_t i = 0; i < 4; i++) CHECK(colour.stage[k][i] == 0.0f, "stage %u %u stays broken", k, i);
    }
    colour.target = -0.5f;
    colour.crush = 0.25f;
    snd_colour_heal(&colour);
    CHECK(colour.target == -0.5f && colour.crush == 0.25f, "healing loses sound settings");
}

static void crushed(float l_in, float r_in, float *l_out, float *r_out)
{
    float left[32], right[32];
    snd_colour_start(&colour);
    colour.crush = colour.crush_heard = 1.0f;
    for (uint32_t i = 0; i < 32; i++) left[i] = l_in, right[i] = r_in;
    snd_crush_block(&colour, left, right, 32);
    *l_out = left[31];
    *r_out = right[31];
}

static void crush_rounds_to_the_nearest_step(void)
{
    float steps = snd_pow2(3.5f), l, r;
    crushed(2.4f / steps, -2.4f / steps, &l, &r);
    CHECK(fabsf(l * steps - 2.0f) < 1e-3f && fabsf(r * steps + 2.0f) < 1e-3f, "2.4 steps give %g and %g", (double)(l * steps), (double)(r * steps));
    crushed(-2.6f / steps, 2.6f / steps, &l, &r);
    CHECK(fabsf(l * steps + 3.0f) < 1e-3f && fabsf(r * steps - 3.0f) < 1e-3f, "2.6 steps give %g and %g", (double)(l * steps), (double)(r * steps));
    crushed(0.5f, -0.5f, &l, &r);
    CHECK(fabsf(l - 0.5f) <= 0.5f / steps + 1e-3f && fabsf(r + 0.5f) <= 0.5f / steps + 1e-3f, "crush changes the level: %g %g", (double)l, (double)r);
}

static void crush_comes_holds_and_goes(void)
{
    float left[32], right[32];
    snd_colour_start(&colour);
    snd_colour_crush(&colour, SND_TOP);
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 0.01f * (float)i;
    snd_crush_block(&colour, left, right, 32);
    float moved = 0.0f;
    for (uint32_t i = 16; i < 32; i++) moved = fmaxf(moved, fabsf(left[i] - 0.01f * (float)i));
    CHECK(moved > 0.005f, "the first block of a crush is dry: %g", (double)moved);
    for (uint32_t block = 0; block < 2000; block++) {
        for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = block < 1000 ? 0.0f : 0.5f;
        snd_crush_block(&colour, left, right, 32);
    }
    CHECK(colour.crush_heard == colour.crush && colour.crush > 0.999f, "crush never arrives: %g", (double)colour.crush_heard);
    CHECK(fabsf(left[31] - 0.5f) < 0.05f, "the held sample never renews: %g", (double)left[31]);
    uint32_t changes = 0;
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 0.05f * (float)i;
    snd_crush_block(&colour, left, right, 32);
    for (uint32_t i = 1; i < 32; i++) if (left[i] != left[i - 1]) changes++;
    CHECK(changes >= 1 && changes <= 3, "a full crush renews %u times in a block", changes);
    snd_colour_crush(&colour, 0);
    for (uint32_t block = 0; block < 2000; block++) snd_crush_block(&colour, left, right, 32);
    colour.count = 0.3f;
    snd_crush_block(&colour, left, right, 32);
    CHECK(colour.count == 1.0f, "an idle crush does not take the next sample at once");
}

static void rest_clears_what_rang(void)
{
    float left[32] = {0}, right[32] = {0};
    snd_colour_start(&colour);
    for (uint32_t k = 0; k < 2; k++) for (uint32_t i = 0; i < 4; i++) colour.stage[k][i] = 0.5f;
    colour.back[0] = colour.back[1] = 0.5f;
    colour.filled = 40;
    snd_colour_block(&colour, left, right, 1.0f, 32);
    for (uint32_t k = 0; k < 2; k++) for (uint32_t i = 0; i < 4; i++) CHECK(colour.stage[k][i] == 0.0f, "stage %u %u rings on", k, i);
    CHECK(colour.back[0] == 0.0f && colour.back[1] == 0.0f && colour.filled == 0, "feedback or line stays filled");
}

static double phaser_gain(double hertz)
{
    float left[32], right[32];
    double most = 0.0;
    uint32_t t = 0;
    snd_colour_start(&colour);
    snd_colour_set(&colour, 0);
    for (uint32_t block = 0; block < 600; block++) {
        for (uint32_t i = 0; i < 32; i++, t++) left[i] = right[i] = 0.02f * (float)sin(6.283185307179586 * hertz / 44100.0 * (double)t);
        colour.phase = 0;
        snd_colour_block(&colour, left, right, 0.0f, 32);
        if (block >= 400) for (uint32_t i = 0; i < 32; i++) most = fmax(most, fabs((double)left[i]));
    }
    CHECK(colour.heard < -0.99f, "the phaser never arrives: %g", (double)colour.heard);
    return most / 0.02;
}

static void the_phaser_has_its_peak_and_notch(void)
{
    double peak = phaser_gain(587.33), notch = phaser_gain(587.33 * 0.4142);
    CHECK(peak > 2.2 && peak < 3.2, "gain at the middle of the sweep %g", peak);
    CHECK(notch < 0.75, "gain at the notch %g", notch);
}

static void the_sweep_runs_at_its_rate(void)
{
    float left[32] = {0}, right[32] = {0};
    snd_colour_start(&colour);
    snd_colour_set(&colour, SND_TOP);
    snd_colour_block(&colour, left, right, 2.0f, 32);
    double turned = (double)colour.phase / 4294967296.0;
    CHECK(fabs(turned - 2.0 * 32.0 / 44100.0) < 1e-6, "the sweep turned %g in a block", turned);
    CHECK(colour.heard > 0.0f || colour.filled > 0, "a flanger does not start");
}

static void the_flanger_echoes_at_its_delay(void)
{
    static float left[1024], right[1024];
    snd_colour_start(&colour);
    snd_colour_set(&colour, SND_TOP);
    for (uint32_t block = 0; block < 200; block++) {
        float l[32] = {0}, r[32] = {0};
        colour.phase = 0;
        snd_colour_block(&colour, l, r, 0.0f, 32);
    }
    CHECK(colour.heard > 0.99f, "the flanger never arrives: %g", (double)colour.heard);
    memset(left, 0, sizeof left);
    memset(right, 0, sizeof right);
    left[0] = right[0] = 0.5f;
    for (uint32_t at = 0; at < 1024; at += 32) {
        colour.phase = 0;
        snd_colour_block(&colour, left + at, right + at, 0.0f, 32);
    }
    uint32_t first_left = 0, first_right = 0;
    for (uint32_t i = 1; i < 1024 && !first_left; i++) if (fabsf(left[i]) > 0.1f) first_left = i;
    for (uint32_t i = 1; i < 1024 && !first_right; i++) if (fabsf(right[i]) > 0.1f) first_right = i;
    CHECK(first_left >= 116 && first_left <= 118, "left echo after %u frames", first_left);
    CHECK(first_right >= 213 && first_right <= 216, "right echo after %u frames", first_right);
    float one = fabsf(left[first_left]) + fabsf(left[first_left + 1]);
    CHECK(fabsf(one - 0.35f) < 0.02f, "echo level %g", (double)one);
    float again = 0.0f;
    for (uint32_t i = 2 * first_left - 3; i <= 2 * first_left + 3; i++) again += fabsf(left[i]);
    CHECK(again > 0.08f, "the flanger does not feed back: %g", (double)again);
}

static void a_change_of_rate_keeps_the_time_in_the_line(void)
{
    static int16_t was[SND_COMB];
    for (uint32_t thin = 1; thin <= 2; thin++) {
        snd_colour_start(&colour);
        colour.at = 17;
        for (uint32_t i = 0; i < SND_COMB; i++) colour.comb[i] = was[i] = (int16_t)(40 * (int32_t)i - 3000);
        snd_colour_comb(&colour, thin);
        uint32_t last = 16u, end = SND_COMB - 1u;
        for (uint32_t i = 1; i < SND_COMB / 2u - 1u; i++) {
            if (thin == 2u) CHECK(colour.comb[(last - i) & end] == was[(last - 2u * i) & end], "halving at %u", i);
            else {
                CHECK(colour.comb[(last - 2u * i) & end] == was[(last - i) & end], "doubling at %u", i);
                CHECK(colour.comb[(last - 2u * i - 1u) & end] == (was[(last - i) & end] + was[(last - i - 1u) & end]) / 2, "doubling between at %u", i);
            }
        }
    }
}

int main(void)
{
    healing_leaves_nothing_of_the_broken_past();
    crush_rounds_to_the_nearest_step();
    crush_comes_holds_and_goes();
    rest_clears_what_rang();
    the_phaser_has_its_peak_and_notch();
    the_sweep_runs_at_its_rate();
    the_flanger_echoes_at_its_delay();
    a_change_of_rate_keeps_the_time_in_the_line();
    return failed != 0;
}
