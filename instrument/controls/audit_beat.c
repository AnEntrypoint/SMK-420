#include <stdio.h>
#include <stdlib.h>
#include "beat.h"

static int bad;
#define EXPECT(ok) do { if (!(ok)) { bad = 1; printf("FAIL line %d: %s\n", __LINE__, #ok); } } while (0)

static uint32_t phase(const beat_t *b) { return (beat_now(b) - b->bar) % BAR_TICKS; }
static void follower(beat_t *b) { beat_start(b); beat_heard(b, 120000, 1024, 1); }

static void the_range_is_40_to_240(void)
{
    beat_t b;
    beat_start(&b);
    EXPECT(b.bpm == 120000 && !b.follows && !b.steer && b.step == beat_step(120000));
    EXPECT(b.at == (uint64_t)BAR_TICKS << 32 && b.bar == BAR_TICKS);
    beat_tempo(&b, 240000);
    EXPECT(b.bpm == 240000);
    beat_tempo(&b, 240001);
    EXPECT(b.bpm == 240000);
    beat_tempo(&b, 39999);
    EXPECT(b.bpm == 40000);
    beat_start(&b);
    beat_heard(&b, 240001, 0, 0);
    beat_heard(&b, 39999, 0, 0);
    EXPECT(!b.follows && b.bpm == 120000);
    beat_heard(&b, 240000, 0, 0);
    EXPECT(b.follows && b.far_bpm == 240000 && b.bpm == 240000);
    beat_start(&b);
    beat_heard(&b, 40000, 0, 0);
    EXPECT(b.follows && b.far_bpm == 40000);
}

static void apart_is_the_nearer_way_round_the_bar(void)
{
    EXPECT(beat_apart(0) == 0);
    EXPECT(beat_apart(1919) == 1919);
    EXPECT(beat_apart(1920) == -1920);
    EXPECT(beat_apart(3000) == -840);
    EXPECT(beat_apart(-1920) == -1920);
    EXPECT(beat_apart(-1921) == 1919);
    EXPECT(beat_apart(-3000) == 840);
    EXPECT(beat_apart(2 * BAR_TICKS + 5) == 5);
    EXPECT(beat_apart(-2 * BAR_TICKS - 5) == -5);
}

static void the_first_word_jumps_only_when_it_may(void)
{
    beat_t b;
    follower(&b);
    EXPECT(phase(&b) == 960);
    EXPECT(b.steer == 0 && b.step == b.plain);
    uint64_t at = b.at;
    beat_heard(&b, 120000, 1024, 1);
    EXPECT(b.at == at);
    beat_heard(&b, 120000, 2048, 1);
    EXPECT(b.at == at + ((uint64_t)960 << 32));
    beat_start(&b);
    at = b.at;
    beat_heard(&b, 120000, 1024, 0);
    EXPECT(b.at == at);
    EXPECT(b.steer == STEER_MOST && b.step > b.plain);
}

static void the_least_late_word_steers(void)
{
    beat_t b;
    beat_start(&b);
    beat_heard(&b, 120000, 4075, 0);
    EXPECT(b.steer == -5208);
    beat_heard(&b, 120000, 4086, 0);
    EXPECT(b.steer == -2604);
}

static void a_new_tempo_or_a_new_leader_starts_over(void)
{
    beat_t b;
    follower(&b);
    beat_heard(&b, 130000, 2048, 1);
    EXPECT(phase(&b) == 1920 && b.steer == 0);
    follower(&b);
    beat_alone(&b);
    beat_heard(&b, 120000, 2048, 1);
    EXPECT(phase(&b) == 1920 && b.steer == 0);
    beat_start(&b);
    beat_heard(&b, 120000, 1024, 0);
    beat_run(&b, 100000);
    EXPECT(b.slewed > 0);
    beat_heard(&b, 130000, 1024, 0);
    EXPECT(b.slewed == 0);
}

static void alone_it_runs_at_its_own_tempo(void)
{
    beat_t b;
    beat_start(&b);
    beat_heard(&b, 120000, 1024, 0);
    beat_alone(&b);
    EXPECT(!b.follows && !b.steer && b.step == beat_step(120000));
    beat_tempo(&b, 100000);
    EXPECT(b.step == beat_step(100000));
}

static void the_bar_moves_only_when_far_behind(void)
{
    beat_t b;
    beat_start(&b);
    beat_top_at(&b, BAR_TICKS);
    beat_run(&b, 100000);
    EXPECT(beat_now(&b) >= 2 * BAR_TICKS && b.bar == BAR_TICKS);
    uint32_t top = 0x40000000u;
    b.bar = top;
    b.at = (uint64_t)(top + (1u << 22) + 100u) << 32;
    beat_run(&b, 0);
    EXPECT(beat_now(&b) - b.bar < BAR_TICKS);
    EXPECT((b.bar - top) % BAR_TICKS == 0);
}

int main(void)
{
    the_range_is_40_to_240();
    apart_is_the_nearer_way_round_the_bar();
    the_first_word_jumps_only_when_it_may();
    the_least_late_word_steers();
    a_new_tempo_or_a_new_leader_starts_over();
    alone_it_runs_at_its_own_tempo();
    the_bar_moves_only_when_far_behind();
    return bad;
}
