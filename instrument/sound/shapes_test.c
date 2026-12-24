/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "shapes.h"

static const char *const name_of[SND_SHAPES] = {"PUMP", "GATE", "OFFBEAT", "GALLOP", "TREMOLO", "SHORTEN", "SWELL", "DROPS"};
static snd_shapes_t shapes;

static void settle(snd_shapes_t *s, uint32_t loop, uint32_t shape, float x)
{
    snd_shapes_start(s);
    snd_shape_set(s, loop, shape, (int32_t)(x * SND_TOP));
    s->heard[loop][shape] = s->target[loop][shape];
}

static float gain_at(const float *x, double place, double length, float ticks) { uint32_t open = 0; for (uint32_t k = 0; k < SND_SHAPES; k++) open |= (uint32_t)(x[k] > 0.0f) << k; return snd_shape_at(x, open, (float)fmod(place, length), (float)length, ticks, 0); }

static const double SHARED_MEAN_AND_LEAN[SND_SHAPES][8][2] = {
    {{0.96127, 0.96501}, {0.90426, 0.91799}, {0.82896, 0.85431}, {0.73539, 0.77326}, {0.62354, 0.67410}, {0.54969, 0.60499}, {0.50094, 0.55607}, {0.45219, 0.50586}},
    {{0.92187, 0.91768}, {0.75000, 0.74424}, {0.57813, 0.56953}, {0.50000, 0.48868}, {0.50000, 0.48682}, {0.50000, 0.48496}, {0.50000, 0.48311}, {0.50000, 0.48242}},
    {{0.91797, 0.92152}, {0.72503, 0.74319}, {0.51479, 0.54522}, {0.39997, 0.43349}, {0.37500, 0.40538}, {0.34991, 0.37726}, {0.32515, 0.34965}, {0.30066, 0.32210}},
    {{0.90476, 0.90728}, {0.77053, 0.78752}, {0.64417, 0.67471}, {0.56571, 0.60095}, {0.52364, 0.55678}, {0.48316, 0.51423}, {0.44428, 0.47330}, {0.40699, 0.43401}},
    {{0.82143, 0.81752}, {0.64286, 0.63895}, {0.50000, 0.49609}, {0.50000, 0.49609}, {0.50000, 0.49609}, {0.50000, 0.49609}, {0.50000, 0.49609}, {0.50000, 0.49609}},
    {{0.94423, 0.93934}, {0.66934, 0.66053}, {0.36162, 0.35142}, {0.19393, 0.18558}, {0.12075, 0.11438}, {0.08866, 0.08352}, {0.07418, 0.06969}, {0.06764, 0.06347}},
    {{0.87360, 0.87802}, {0.60930, 0.63114}, {0.37948, 0.41646}, {0.32984, 0.37009}, {0.33003, 0.37954}, {0.33093, 0.42331}, {0.33197, 0.47365}, {0.33246, 0.49772}},
    {{0.89478, 0.82468}, {0.80273, 0.74210}, {0.69019, 0.64234}, {0.59375, 0.52307}, {0.49731, 0.37667}, {0.38477, 0.26717}, {0.29272, 0.18695}, {0.18750, 0.13599}},
};

static void same_as_the_mc420(void)
{
    for (uint32_t shape = 0; shape < SND_SHAPES; shape++) for (uint32_t amount = 1; amount <= 8; amount++) {
        double mean = 0.0, lean = 0.0;
        for (uint32_t place = 0; place < 256; place++) {
            snd_spot_t at = snd_spot_of(place * 15u, 0.0f);
            double level = (double)snd_curve(shape, (float)amount / 8.0f, &at, 0.0065f);
            mean += level / 256.0;
            lean += level * place / 32768.0;
        }
        const double *told = SHARED_MEAN_AND_LEAN[shape][amount - 1u];
        CHECK(fabs(mean - told[0]) < 1e-4 && fabs(lean - told[1]) < 1e-4, "%s at %u of 8 is not the MC-420's: %.5f %.5f for %.5f %.5f", name_of[shape], amount, mean, lean, told[0], told[1]);
    }
}

static void rests_and_never_louder(void)
{
    snd_shapes_start(&shapes);
    for (uint32_t l = 0; l < SND_SHAPED; l++) { for (uint32_t k = 0; k < SND_SHAPES; k++) snd_shape_set(&shapes, l, k, 0); snd_shape_step(&shapes, l, 77.0f, 3840.0f, 1.4f); }
    CHECK(!shapes.used, "a loop without them is worked on");
    for (uint32_t l = 0; l < SND_SHAPED; l++) CHECK(shapes.gain[l] == 1.0f, "at rest gain %u is %g", l, (double)shapes.gain[l]);
    uint32_t seed = 5;
    for (uint32_t t = 0; t < 400000; t++) {
        float x[SND_SHAPES];
        for (uint32_t k = 0; k < SND_SHAPES; k++) { seed = seed * 1664525u + 1013904223u; x[k] = seed >> 30 ? (float)(seed >> 8 & 65535u) / 65535.0f : seed >> 29 & 1u ? 1.0f : 0.0f; }
        seed = seed * 1664525u + 1013904223u;
        float length = (float)(1u + (seed >> 4) % 65535u), place = length * (float)(seed >> 20) / 4096.0f, g = snd_shape_at(x, seed & 255u, place, length, 0.3f + (float)(seed & 15u), seed >> 9 & 8191u);
        CHECK(g >= 0.0f && g <= 1.0f, "gain %g at %g of %g", (double)g, (double)place, (double)length);
    }
}

static void every_other_block_sounds_the_same(void)
{
    static snd_shapes_t each, other;
    for (uint32_t shape = 0; shape < SND_SHAPES; shape++) for (uint32_t amount = 1; amount <= 8; amount++) {
        settle(&each, 3, shape, (float)amount / 8.0f);
        settle(&other, 3, shape, (float)amount / 8.0f);
        float apart = 0.0f, next;
        for (uint32_t block = 0; block < 6000u; block++) {
            float place = (float)fmod(block * 1.3932, 3840.0);
            snd_shape_step(&each, 3, place, 3840.0f, 1.3932f);
            if (!(block & 1u)) snd_shape_goes(&other, 3, place, 3840.0f, 1.3932f, 2);
            snd_shapes_glide(&other);
            next = each.gain[3];
            if (block > 4u && block & 1u) { apart = fmaxf(apart, fabsf(other.gain[3] - next)); }
            else if (block > 4u) CHECK(fabsf(other.gain[3] - next) < (shape == SND_SHAPE_SHORTEN ? 0.25f : 0.13f), "%s at %u of 8 is %.3f for %.3f between two readings", name_of[shape], amount, (double)other.gain[3], (double)next);
        }
        CHECK(apart < 0.002f, "%s at %u of 8 is %.4f away where it is read", name_of[shape], amount, (double)apart);
    }
}

static void deeper_with_the_dial(void)
{
    for (uint32_t k = 0; k < SND_SHAPES; k++) {
        double was = 1.0;
        printf("%-8s mean level", name_of[k]);
        for (uint32_t step = 0; step <= 64; step++) {
            settle(&shapes, 3, k, (float)step / 64.0f);
            double sum = 0;
            for (uint32_t p = 0; p < 3840; p++) sum += (double)gain_at(shapes.heard[3], p, 3840.0, 1.4f) / 3840.0;
            if (!(step & 15u)) printf(" %.2f", sum);
            CHECK(fabs(sum - was) < 0.08, "%s leaps from %.3f to %.3f at %u of 64", name_of[k], was, sum, step);
            was = sum;
        }
        printf("\n");
        CHECK(was < 0.8, "%s at full leaves %.2f of the level", name_of[k], was);
    }
}

static void pattern_stays(void)
{
    settle(&shapes, 2, SND_SHAPE_DROPS, 0.5f);
    uint32_t out = 0;
    for (uint32_t s = 0; s < 64; s++) {
        float a = gain_at(shapes.heard[2], s * 240 + 60, 15360.0, 1.4f);
        for (uint32_t pass = 1; pass < 40; pass++) CHECK(a == gain_at(shapes.heard[2], (double)pass * 15360.0 + s * 240 + 60, 15360.0, 1.4f), "slice %u is another one in pass %u", s, pass);
        out += a < 0.5f;
    }
    CHECK(out > 12 && out < 52, "%u of 64 slices fall out at half", out);
}

static void take_sounds_as_played(void)
{
    const uint32_t live = SND_SHAPED_LOOPS + 1u;
    for (uint32_t origin = 0; origin < 15360; origin += 401) for (uint32_t bars = 1; bars < 9; bars += 3) {
        snd_shapes_start(&shapes);
        for (uint32_t k = 0; k < SND_SHAPES; k++) snd_shape_set(&shapes, live, k, 1000 + (int32_t)k * 1700);
        for (uint32_t k = 0; k < SND_SHAPES; k++) shapes.heard[live][k] = shapes.target[live][k];
        snd_shape_hand(&shapes, live, 6, origin);
        for (uint32_t at = 0; at + 8u < bars * 3840u; at += 7) {
            snd_shape_step(&shapes, live, (float)((origin + at) % 15360u), 15360.0f, 1.0f);
            snd_shape_step(&shapes, 6, (float)at, (float)(bars * 3840u), 1.0f);
            CHECK(fabsf(shapes.gain[6] - shapes.gain[live]) < 1e-4f, "a take from %u on has %.3f at %u, played with %.3f", origin, (double)shapes.gain[6], at, (double)shapes.gain[live]);
        }
        float kept = shapes.gain[6];
        for (uint32_t k = 0; k < SND_SHAPES; k++) snd_shape_set(&shapes, live, k, 0);
        for (uint32_t n = 0; n < 400; n++) snd_shape_step(&shapes, live, 100.0f, 15360.0f, 1.0f);
        CHECK(shapes.gain[live] == 1.0f && !(shapes.used >> live & 1u), "the live side stays on");
        CHECK(shapes.gain[6] == kept, "the live side moves a loop");
    }
}

static void edges_on_time(void)
{
    const double speeds[] = {0.7, 1.39, 2.79, 5.6, 11.2};
    for (uint32_t v = 0; v < 5; v++) for (uint32_t shape = SND_SHAPE_GATE; shape <= SND_SHAPE_OFFBEAT; shape++) for (uint32_t shift = 0; shift < 50; shift++) {
        const double ticks = speeds[v], strikes = shape == SND_SHAPE_GATE ? 720.0 : 480.0;
        settle(&shapes, 0, shape, 1.0f);
        double place = strikes - ticks * (8.0 + shift / 50.0), last = 0.0, closed = 0.0;
        while (place + ticks <= strikes) {
            snd_shape_step(&shapes, 0, (float)place, 3840.0f, (float)ticks);
            if (shapes.gain[0] <= 0.0f) closed = place;
            last = (double)shapes.gain[0];
            place += ticks;
        }
        snd_shape_step(&shapes, 0, (float)place, 3840.0f, (float)ticks);
        last = (double)shapes.gain[0];
        CHECK(last > 0.999, "shape %u at %.2f ticks: a note on its place begins at %.3f", shape, ticks, last);
        const double edge = (4.5 * ticks < 57.6 ? 4.5 * ticks : 57.6) * (shape == SND_SHAPE_GATE ? 1.0 : 1.5);
        CHECK(strikes - closed <= edge + 2.01 * ticks, "shape %u at %.2f ticks opens %.2f blocks too early", shape, ticks, (strikes - closed) / ticks);
        settle(&shapes, 0, shape, 1.0f);
    }
    const double ticks = 1.39;
    double least = 1e9, most = -1e9;
    settle(&shapes, 0, SND_SHAPE_OFFBEAT, 1.0f);
    for (uint32_t s = 0; s < 50; s++) {
        double from = 380.0 + ticks * s / 50.0, middle = from - 0.5 * ticks;
        for (double at = from; at < 560.0; at += ticks) middle += (1.0 - (double)gain_at(shapes.heard[0], at, 3840.0, (float)ticks)) * ticks;
        least = middle < least ? middle : least;
        most = middle > most ? middle : most;
    }
    printf("the middle of an edge lies within %.4f blocks wherever the blocks fall\n", (most - least) / ticks);
    CHECK(most - least < 0.02 * ticks, "the middle of an edge wanders by %.3f blocks", (most - least) / ticks);
}

static double splash(const float *x, uint32_t n)
{
    double low = 0, most = 0, second = 0, share = 1.0 - exp(-2.0 * M_PI * 3000.0 / 44100.0);
    for (uint32_t i = 0; i < n; i++) {
        low += share * ((double)x[i] - low);
        second += share * ((double)x[i] - low - second);
        double high = (double)x[i] - low - second;
        if (i > 400 && fabs(high) > most) most = fabs(high);
    }
    return most;
}

static void edges_are_clean(void)
{
    enum { N = SND_BLOCK * 2756 };
    static float by_block[N], by_sample[N], cut[N];
    const double ticks_a_sample = 1920.0 / 44100.0;
    for (uint32_t hertz = 55; hertz <= 220; hertz *= 2) {
        settle(&shapes, 0, SND_SHAPE_GATE, 1.0f);
        const float ticks = (float)(32.0 * ticks_a_sample);
        float gain = 1.0f;
        for (uint32_t i = 0; i < N; i += SND_BLOCK) {
            float to = gain_at(shapes.heard[0], (i + SND_BLOCK) * ticks_a_sample, 3840.0, ticks);
            for (uint32_t k = 0; k < SND_BLOCK; k++) {
                double x = 0.5 * sin(2.0 * M_PI * hertz * (i + k) / 44100.0), place = (i + k + 1) * ticks_a_sample;
                by_block[i + k] = (float)(x * (double)(gain + (to - gain) * (float)(k + 1u) / (float)SND_BLOCK));
                by_sample[i + k] = (float)(x * (double)gain_at(shapes.heard[0], place, 3840.0, ticks));
                cut[i + k] = (float)(x * (fmod(place, 240.0) < 120.0 ? 1.0 : 0.0));
            }
            gain = to;
        }
        double block = splash(by_block, N), sample = splash(by_sample, N), hard = splash(cut, N);
        printf("GATE at full on %u Hz: above 3 kHz %.1f dB by block, %.1f by sample, %.1f cut without an edge\n", hertz, decibels(block / 0.5), decibels(sample / 0.5), decibels(hard / 0.5));
        CHECK(block < 0.0178 * hard, "an edge drawn by block is only %.1f dB under a cut without one", decibels(hard / block));
    }
}

static void seam_and_steps(void)
{
    for (uint32_t k = 0; k < SND_SHAPES; k++) for (uint32_t odd = 0; odd < 3; odd++) {
        const double length = odd == 0 ? 3840.0 : odd == 1 ? 3700.0 : 1000.5, ticks = 1.39;
        settle(&shapes, 1, k, 1.0f);
        snd_shape_step(&shapes, 1, 0.0f, (float)length, (float)ticks);
        float was = shapes.gain[1], most = 0.0f;
        for (double at = ticks; at < 5.0 * length; at += ticks) {
            snd_shape_step(&shapes, 1, (float)fmod(at, length), (float)length, (float)ticks);
            most = fabsf(shapes.gain[1] - was) > most ? fabsf(shapes.gain[1] - was) : most;
            was = shapes.gain[1];
        }
        CHECK(most < 0.56f, "%s moves by %.2f in one block, loop of %.1f", name_of[k], (double)most, length);
    }
}

static void level_is_a_gain(void)
{
    static const struct { int32_t value; float gain; } LAW[] = {{0, 0.0f}, {4096, 0.1111f}, {8192, 0.4445f}, {12288, 1.0f}, {16383, 1.7778f}};
    for (uint32_t n = 0; n < sizeof LAW / sizeof LAW[0]; n++) {
        snd_shapes_start(&shapes);
        snd_shape_level(&shapes, 2, LAW[n].value);
        float was = 1.0f, most = 0.0f;
        for (uint32_t b = 0; b < 400u; b++) { snd_shapes_glide(&shapes); most = fmaxf(most, fabsf(shapes.loud[2] - was)); was = shapes.loud[2]; }
        CHECK(fabsf(shapes.loud[2] - LAW[n].gain) < 0.002f, "level %d gives %g", LAW[n].value, (double)shapes.loud[2]);
        CHECK(most < 0.2f, "level %d jumps by %g", LAW[n].value, (double)most);
        CHECK(shapes.loud[1] == 1.0f && shapes.loud[17] == 1.0f, "level %d reaches another loop", LAW[n].value);
    }
}

int main(void)
{
    level_is_a_gain();
    same_as_the_mc420();
    rests_and_never_louder();
    every_other_block_sounds_the_same();
    deeper_with_the_dial();
    pattern_stays();
    take_sounds_as_played();
    edges_on_time();
    edges_are_clean();
    seam_and_steps();
    return finish("shapes");
}
