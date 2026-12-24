#include <math.h>
#include <stdio.h>
#include <string.h>
#include "delay.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { TAPE = 28672 };
static snd_delay_t one, two;
static uint8_t tape_one[TAPE], tape_two[TAPE];

static void begin(snd_delay_t *d, uint8_t *tape)
{
    snd_delay_start(d, tape, TAPE, 2);
}

static void filled(uint8_t *tape)
{
    for (uint32_t i = 0; i < TAPE; i++) tape[i] = snd_press(0.5f * sinf(0.1f * (float)i));
}

static void start_and_times(void)
{
    static const float beats[SND_TIMES] = {0.0625f, 0.125f, 1.0f / 6.0f, 0.1875f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 1.5f, 2.0f};
    begin(&one, tape_one);
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) CHECK(one.heard[c] == one.target[c], "control %u glides in at start", c);
    for (uint32_t place = 0; place < SND_TIMES; place++) {
        snd_delay_time(&one, place, 0.5f);
        float want = beats[place] * 0.5f;
        CHECK(fabsf(one.seconds - want) < 1e-6f, "place %u gives %g s", place, (double)one.seconds);
    }
}

static void feedback_does_not_stay_high(void)
{
    begin(&one, tape_one);
    snd_delay_hold(&one, 5);
    CHECK(one.held == 1, "held is %d", one.held);
    snd_delay_set(&one, SND_DELAY_FEEDBACK, SND_TOP);
    snd_delay_hold(&one, 1);
    CHECK(one.target[SND_DELAY_FEEDBACK] > 1.0f, "a held feedback is cut down");
    snd_delay_hold(&one, 0);
    CHECK(one.held == 0 && one.target[SND_DELAY_FEEDBACK] == 0.95f, "let go it stays at %g", (double)one.target[SND_DELAY_FEEDBACK]);
}

static void the_loop_never_feeds_more_than_its_ceiling(void)
{
    for (int held = 0; held < 2; held++) {
        float ceiling = held ? 1.1f : 0.95f, mid[16], side[16], in[16] = {0};
        begin(&one, tape_one);
        begin(&two, tape_two);
        filled(tape_one);
        filled(tape_two);
        one.held_now = two.held_now = (uint8_t)held;
        one.heard[SND_DELAY_FEEDBACK] = ceiling;
        two.heard[SND_DELAY_FEEDBACK] = ceiling + 0.3f;
        snd_delay_steps(&one, in, mid, side, 16);
        snd_delay_steps(&two, in, mid, side, 16);
        CHECK(!memcmp(tape_one, tape_two, TAPE), "held %d: more than the ceiling is fed back", held);
        begin(&two, tape_two);
        filled(tape_two);
        two.held_now = (uint8_t)held;
        two.heard[SND_DELAY_FEEDBACK] = 0.3f;
        snd_delay_steps(&two, in, mid, side, 16);
        CHECK(memcmp(tape_one, tape_two, TAPE), "held %d: feedback does nothing", held);
    }
}

static void healing_replaces_only_what_is_broken(void)
{
    begin(&two, tape_two);
    begin(&one, tape_one);
    one.seconds = 100.0f;
    one.fixed = NAN;
    one.speed = one.sway = one.sum = one.low = 3.0f;
    for (uint32_t i = 0; i < 2; i++) one.near_in[i] = one.dark[i] = one.from[i] = one.to[i] = 3.0f;
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) one.target[c] = NAN;
    snd_delay_heal(&one);
    CHECK(fabsf(one.seconds - 0.375f) < 1e-6f && one.fixed == 0.0f, "time %g fixed %g", (double)one.seconds, (double)one.fixed);
    CHECK(one.speed == 0.0f && one.sway == 0.0f && one.sum == 0.0f && one.low == 0.0f, "motion survives healing");
    for (uint32_t i = 0; i < 2; i++) CHECK(one.near_in[i] == 0.0f && one.dark[i] == 0.0f && one.from[i] == 0.0f && one.to[i] == 0.0f, "filters survive healing");
    for (uint32_t c = 0; c < SND_DELAY_CONTROLS; c++) {
        CHECK(fabsf(one.target[c] - two.target[c]) < 0.03f, "control %u heals to %g and starts at %g", c, (double)one.target[c], (double)two.target[c]);
        CHECK(one.heard[c] == one.target[c] && one.goal[c] == one.target[c], "control %u glides after healing", c);
    }
    one.target[SND_DELAY_FEEDBACK] = 0.7f;
    one.target[SND_DELAY_SPREAD] = 0.1f;
    snd_delay_heal(&one);
    CHECK(one.target[SND_DELAY_FEEDBACK] == 0.7f && one.target[SND_DELAY_SPREAD] == 0.1f, "healing loses sound settings");
}

static void a_new_time_is_reached_by_gliding(void)
{
    float mid[16], side[16], in[16] = {0};
    begin(&one, tape_one);
    one.fixed = 0.6f;
    snd_delay_time(&one, SND_TIME_BASE, 0.5f);
    snd_delay_listen(&one);
    float goal = one.seconds_now * 22050.0f;
    snd_delay_steps(&one, in, mid, side, 16);
    float first = one.speed;
    CHECK(first > 0.0f && one.distance < goal - 100.0f, "no glide starts");
    snd_delay_steps(&one, in, mid, side, 16);
    CHECK(one.speed > first, "the glide does not gather speed: %g then %g", (double)first, (double)one.speed);
    for (uint32_t i = 0; i < 8000; i++) snd_delay_steps(&one, in, mid, side, 16);
    CHECK(one.distance == goal && one.speed == 0.0f, "arrives at %g of %g, speed %g", (double)one.distance, (double)goal, (double)one.speed);
    one.distance = goal - 0.01f;
    snd_delay_steps(&one, in, mid, side, 16);
    CHECK(one.distance == goal && one.speed == 0.0f, "a small gap stays: %g", (double)(goal - one.distance));
    one.speed = 5.0f;
    one.distance = 10.0f;
    snd_delay_jump(&one);
    CHECK(one.distance == goal && one.speed == 0.0f, "a jump keeps speed or misses");
}

static void the_tape_wavers_and_pans_at_its_rates(void)
{
    float mid[32], side[32], in[32] = {0};
    begin(&one, tape_one);
    one.heard[SND_DELAY_WARBLE] = 0.25f;
    snd_delay_steps(&one, in, mid, side, 32);
    float depth = 0.25f * 22050.0f;
    CHECK(one.sway > 0.0f && one.sway < 0.2f * depth, "warble jumps in: %g", (double)one.sway);
    double wow = (double)one.wow / 4294967296.0, flutter = (double)one.flutter / 4294967296.0, pan = (double)one.pan / 4294967296.0;
    CHECK(fabs(wow / (0.7 * 32 / 22050) - 1.0) < 0.01, "wow turned %g", wow);
    CHECK(fabs(flutter / (6.3 * 32 / 22050) - 1.0) < 0.01, "flutter turned %g", flutter);
    CHECK(fabs(pan / (32 / (2.0 * (double)one.seconds_now * 22050)) - 1.0) < 0.01, "pan turned %g", pan);
    for (uint32_t i = 0; i < 2000; i++) snd_delay_steps(&one, in, mid, side, 32);
    CHECK(fabsf(one.sway - depth) < 0.01f * depth, "warble never arrives: %g of %g", (double)one.sway, (double)depth);
}

static void the_side_moves_within_a_block(void)
{
    float mid[32], side[32], in[32] = {0};
    begin(&one, tape_one);
    filled(tape_one);
    one.heard[SND_DELAY_SPREAD] = 1.0f;
    one.heard[SND_DELAY_WARBLE] = 0.0f;
    one.pan = 0xC0000000u;
    for (uint32_t i = 0; i < 2; i++) snd_delay_steps(&one, in, mid, side, 32);
    snd_delay_steps(&one, in, mid, side, 32);
    int first = -1, last = -1;
    for (int i = 0; i < 32; i++) if (fabsf(mid[i]) > 0.02f) {
        if (first < 0) first = i;
        last = i;
    }
    CHECK(first >= 0 && last - first > 16, "no echo to measure");
    if (first >= 0) CHECK(side[last] / mid[last] - side[first] / mid[first] > 0.008f, "the pan stands within a block: %g to %g", (double)(side[first] / mid[first]), (double)(side[last] / mid[last]));
}

static void any_cut_of_the_blocks_sounds_the_same(void)
{
    enum { FRAMES = 40000 };
    static float sum[FRAMES], left_one[FRAMES], right_one[FRAMES], left_two[FRAMES], right_two[FRAMES];
    for (uint32_t i = 0; i < 2000; i++) sum[i] = 0.8f * sinf(0.07f * (float)i);
    begin(&one, tape_one);
    begin(&two, tape_two);
    for (snd_delay_t *d = &one; d; d = d == &one ? &two : 0) d->target[SND_DELAY_WARBLE] = d->heard[SND_DELAY_WARBLE] = d->target[SND_DELAY_SPREAD] = d->heard[SND_DELAY_SPREAD] = 0.0f;
    for (uint32_t at = 0; at < FRAMES; at += 32) snd_delay_block(&one, sum + at, left_one + at, right_one + at, 32);
    for (uint32_t at = 0; at < FRAMES; at++) snd_delay_block(&two, sum + at, left_two + at, right_two + at, 1);
    float most = 0.0f, apart = 0.0f;
    for (uint32_t i = 0; i < FRAMES; i++) {
        most = fmaxf(most, fabsf(left_one[i]));
        apart = fmaxf(apart, fmaxf(fabsf(left_one[i] - left_two[i]), fabsf(right_one[i] - right_two[i])));
    }
    CHECK(most > 0.05f, "no echo: %g", (double)most);
    CHECK(apart < 1e-4f, "block size changes the echo by %g", (double)apart);
    begin(&one, tape_one);
    one.target[SND_DELAY_SPREAD] = one.heard[SND_DELAY_SPREAD] = 1.0f;
    float wide = 0.0f;
    for (uint32_t at = 0; at < FRAMES; at += 32) {
        snd_delay_block(&one, sum + at, left_one + at, right_one + at, 32);
        for (uint32_t i = at; i < at + 32; i++) wide = fmaxf(wide, fabsf(left_one[i] - right_one[i]));
    }
    CHECK(wide > 0.02f, "a spread echo stays in the middle: %g", (double)wide);
}

static void silence_rests(void)
{
    float sum[32] = {0}, mid[32], side[32], left[32], right[32];
    begin(&one, tape_one);
    uint32_t calls = 0;
    while (calls < 4000 && snd_delay_run(&one, sum, mid, side, 16)) calls++;
    CHECK(calls >= TAPE / 16 && calls <= (TAPE + 64) / 16 + 2, "rests after %u runs", calls);
    for (uint32_t i = 0; i < 16; i++) mid[i] = side[i] = 9.0f;
    one.speed = 2.0f;
    CHECK(!snd_delay_run(&one, sum, mid, side, 16) && one.speed == 0.0f, "rest is left without input");
    for (uint32_t i = 0; i < 16; i++) CHECK(mid[i] == 0.0f && side[i] == 0.0f, "a resting echo sounds");
    for (uint32_t i = 0; i < 32; i++) left[i] = right[i] = 9.0f;
    snd_delay_block(&one, sum, left, right, 32);
    for (uint32_t i = 0; i < 32; i++) CHECK(left[i] == 0.0f && right[i] == 0.0f, "a resting echo leaves the buffer as it was");
    begin(&one, tape_one);
    one.at = TAPE + 5;
    snd_delay_ready(&one, 32);
    CHECK(one.at < TAPE, "the head stays off the tape");
}

int main(void)
{
    start_and_times();
    feedback_does_not_stay_high();
    the_loop_never_feeds_more_than_its_ceiling();
    healing_replaces_only_what_is_broken();
    a_new_time_is_reached_by_gliding();
    the_tape_wavers_and_pans_at_its_rates();
    the_side_moves_within_a_block();
    any_cut_of_the_blocks_sounds_the_same();
    silence_rests();
    return failed != 0;
}
