#include <math.h>
#include <stdio.h>
#include <string.h>
#include "reverb.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_reverb_t reverb;
static int16_t memory[SND_REVERB_WORDS];

static void begin(void)
{
    for (uint32_t i = 0; i < SND_REVERB_WORDS; i++) memory[i] = 77;
    snd_reverb_start(&reverb, memory);
}

static void start_tail_and_rooms(void)
{
    begin();
    for (uint32_t i = 0; i < SND_REVERB_WORDS; i++) CHECK(!memory[i], "memory %u is not cleared", i);
    CHECK(reverb.across == 1.0f && reverb.open == 1.0f && reverb.size == 0.8f && reverb.room == SND_HALL && reverb.tail == 3.0f, "a new hall");
    snd_reverb_tail(&reverb, 0);
    CHECK(fabsf(reverb.asked.tail - 0.3f) < 1e-4f, "shortest tail %g", (double)reverb.asked.tail);
    snd_reverb_tail(&reverb, SND_TOP);
    CHECK(fabsf(reverb.asked.tail - 30.0f) < 0.05f, "longest tail %g", (double)reverb.asked.tail);
    reverb.tail = 0.5f;
    snd_reverb_choose_room(&reverb);
    CHECK(reverb.room == SND_ROOM && reverb.size == 0.42f && reverb.size_was == 0.8f && reverb.across == 0.0f, "a short tail takes the small room");
    reverb.tail = 100.0f;
    snd_reverb_choose_room(&reverb);
    CHECK(reverb.room == SND_ROOM, "a room changes in the middle of a change");
    reverb.across = 1.0f;
    snd_reverb_choose_room(&reverb);
    CHECK(reverb.room == SND_ENDLESS && reverb.size == 1.0f && reverb.size_was == 0.42f, "a long tail takes the large room");
    reverb.across = 1.0f;
    snd_reverb_choose_room(&reverb);
    CHECK(reverb.across == 1.0f, "the same room is changed to again");
}

static void healing(void)
{
    begin();
    for (uint32_t i = 0; i < SND_LINES; i++) reverb.low[i] = reverb.feed[i] = NAN;
    reverb.asked.tone = reverb.asked.tail = reverb.tail = reverb.tone = reverb.input = reverb.input_heard = reverb.filled = reverb.sway = reverb.longer = NAN;
    reverb.thinned[0] = reverb.thinned[1] = reverb.from[0] = reverb.from[1] = reverb.to[0] = reverb.to[1] = NAN;
    reverb.across = reverb.open = reverb.spread = reverb.size = NAN;
    reverb.room = SND_ROOM;
    snd_reverb_heal(&reverb);
    for (uint32_t i = 0; i < SND_LINES; i++) CHECK(reverb.low[i] == 0.0f && reverb.feed[i] == 0.0f, "line %u stays broken", i);
    CHECK(reverb.size == 0.42f && reverb.size_was == 0.42f && reverb.across == 1.0f && reverb.open == 1.0f && reverb.spread == 0.62f, "shape stays broken");
    CHECK(reverb.tail == 3.0f && reverb.tone == -0.3f && reverb.tone_target == -0.3f, "knobs stay broken");
    CHECK(reverb.input == 0.0f && reverb.input_heard == 0.0f && reverb.filled == 0.0f && reverb.sway == 0.0f && reverb.longer == 0.0f, "levels stay broken");
    CHECK(reverb.thinned[0] == 0.0f && reverb.thinned[1] == 0.0f && reverb.from[0] == 0.0f && reverb.from[1] == 0.0f && reverb.to[0] == 0.0f && reverb.to[1] == 0.0f, "filters stay broken");
    reverb.asked.tail = 7.0f;
    reverb.asked.tone = 0.5f;
    snd_reverb_heal(&reverb);
    CHECK(reverb.tail == 7.0f && reverb.tone == 0.5f, "healing loses the knobs");
}

static void the_parts_of_the_tank(void)
{
    CHECK(snd_word(0.0f) == 0 && snd_word(0.5f) == 8192 && snd_word(-0.5f) == -8192 && snd_word(3.0f) == 32767 && snd_word(-3.0f) == -32767, "words");
    static int16_t line[200];
    float y[16], in[16], wide[16];
    for (int32_t i = 0; i < 200; i++) line[i] = (int16_t)(i * 100);
    static const float back[4] = {64.0f, 100.0f, 192.0f, 10.0f};
    static const uint32_t first[4] = {146, 110, 18, 18};
    for (uint32_t k = 0; k < 4; k++) {
        snd_line_heard(line, 200, 10, back[k], 0.0f, 0.0f, y, 16);
        for (uint32_t i = 0; i < 16; i++) CHECK(y[i] == (float)line[first[k] + i] / 16384.0f, "back %g gives %g at %u", (double)back[k], (double)y[i], i);
    }
    static const float sway[3] = {3.0f, 7.0f, 8.0f};
    static const uint32_t swayed[3] = {143, 139, 146};
    for (uint32_t k = 0; k < 3; k++) {
        snd_line_heard(line, 200, 10, 64.0f, sway[k], 0.0f, y, 16);
        for (uint32_t i = 0; i < 16; i++) CHECK(fabsf(y[i] - (float)line[swayed[k] + i] / 16384.0f) < 1e-6f, "sway %g gives %g at %u", (double)sway[k], (double)y[i], i);
    }
    static int16_t small[64];
    for (uint32_t i = 0; i < 16; i++) y[i] = 0.01f * (float)i, in[i] = 0.001f * (float)i, wide[i] = 0.02f;
    snd_line_write(small, 64, 56, y, in, wide, -1.0f, 16);
    for (uint32_t i = 0; i < 16; i++) CHECK(small[(56 + i) % 64] == snd_word(y[i] * 0.35355339f + in[i] - wide[i]), "write at %u", i);
    static int16_t all[113];
    uint32_t at = 0;
    for (uint32_t block = 0; block < 16; block++) {
        float x[16] = {0};
        if (!block) x[0] = 0.5f;
        snd_spread(all, 113, at, x, 0.5f, 16);
        at = (at + 16) % 113;
        for (uint32_t i = 0; i < 16; i++) {
            uint32_t t = block * 16 + i;
            float want = t == 0 ? 0.25f : t == 113 ? 0.375f : t == 226 ? -0.1875f : 0.0f;
            CHECK(fabsf(x[i] - want) < 2e-3f, "spreader gives %g at %u", (double)x[i], t);
        }
    }
}

static double energy(uint32_t blocks, float level, uint32_t *t)
{
    double sum = 0.0;
    static uint32_t seed = 1;
    for (uint32_t block = 0; block < blocks; block++) {
        float in[32], nothing[32] = {0}, left[32], right[32];
        for (uint32_t i = 0; i < 32; i++, (*t)++) in[i] = level > 0.0f ? level * snd_noise(&seed) : 0.0f;
        for (uint32_t i = 0; i < 32; i++) right[i] = 9.0f;
        snd_reverb_block(&reverb, in, nothing, left, right, 32);
        for (uint32_t i = 0; i < 32; i++) {
            CHECK(fabsf(left[i]) < 4.0f && fabsf(right[i]) < 4.0f, "reverb gives %g %g", (double)left[i], (double)right[i]);
            sum += (double)left[i] * (double)left[i] + (double)right[i] * (double)right[i];
        }
    }
    return sum;
}

static double fall_of(float tail)
{
    uint32_t t = 0;
    begin();
    reverb.asked.tail = tail;
    energy(1400, 0.0f, &t);
    reverb.still = 0;
    energy(1400, 0.0001f, &t);
    energy(70, 0.4f, &t);
    energy(276, 0.0f, &t);
    double early = energy(138, 0.0f, &t);
    energy(551, 0.0f, &t);
    double late = energy(138, 0.0f, &t);
    CHECK(early > 1e-3, "no tail of %g s: %g", (double)tail, early);
    return 10.0 * log10(early / late);
}

static void the_tail_falls_as_long_as_asked(void)
{
    double short_fall = fall_of(1.0f), long_fall = fall_of(4.0f);
    CHECK(short_fall > 18.0 && short_fall < 55.0, "a tail of 1 s falls %g dB in half a second", short_fall);
    CHECK(long_fall > 3.0 && long_fall < 0.7 * short_fall, "a tail of 4 s falls %g dB against %g", long_fall, short_fall);
}

static void a_frozen_tail_stays(void)
{
    uint32_t t = 0;
    begin();
    energy(400, 0.3f, &t);
    reverb.asked.frozen = 1;
    energy(690, 0.0f, &t);
    double early = energy(690, 0.0f, &t);
    energy(2756, 0.0f, &t);
    double late = energy(690, 0.0f, &t);
    CHECK(early > 1e-3 && late > 0.25 * early && late < 2.0 * early, "frozen %g then %g", early, late);
    CHECK(reverb.sway == 0.0f && reverb.open == 0.0f, "a frozen tank still moves: %g %g", (double)reverb.sway, (double)reverb.open);
    reverb.asked.frozen = 0;
    energy(400, 0.3f, &t);
    CHECK(fabsf(reverb.sway - 3.0f) < 0.01f && reverb.open == 1.0f, "the tank does not move again: %g %g", (double)reverb.sway, (double)reverb.open);
    uint32_t drift = reverb.drift;
    energy(1, 0.3f, &t);
    CHECK(reverb.drift - drift == 107374u * 16u, "drift moves by %u", reverb.drift - drift);
}

static void silence_rests(void)
{
    uint32_t t = 0;
    begin();
    CHECK(energy(400, 0.0f, &t) == 0.0, "a new reverb sounds");
    CHECK(reverb.still == 8193u && reverb.input_heard == reverb.input, "it does not rest: %u", reverb.still);
}

static void what_is_made_ready(void)
{
    begin();
    reverb.tail = 0.5f;
    for (uint32_t i = 0; i < 200; i++) snd_reverb_ready(&reverb, 1.0f, 32);
    CHECK(fabsf(reverb.spread - 0.45f) < 1e-3f, "spread of a short tail %g", (double)reverb.spread);
    reverb.tail = 1.5f;
    for (uint32_t i = 0; i < 200; i++) snd_reverb_ready(&reverb, 1.0f, 32);
    CHECK(fabsf(reverb.spread - 0.62f) < 1e-3f, "spread of a long tail %g", (double)reverb.spread);
    begin();
    reverb.frozen = 1;
    reverb.filled = 0.5f;
    reverb.input = 0.1f;
    snd_reverb_ready(&reverb, 1.0f, 32);
    CHECK(reverb.input < 0.1f, "a full frozen tank takes more in: %g", (double)reverb.input);
}

int main(void)
{
    start_tail_and_rooms();
    healing();
    the_parts_of_the_tank();
    the_tail_falls_as_long_as_asked();
    a_frozen_tail_stays();
    silence_rests();
    what_is_made_ready();
    return failed != 0;
}
