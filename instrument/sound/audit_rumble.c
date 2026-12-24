#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rumble.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { BEAT = 22050, FRAMES = 20 * BEAT };
static float kick[FRAMES + 32], out[FRAMES + 32];

int main(void)
{
    static snd_rumble_t rumble;
    snd_rumble_start(&rumble);
    for (uint32_t i = 0; i < FRAMES; i++) kick[i] = i % BEAT < 4410u ? 0.8f * sinf(6.2831853f * 55.0f / SND_RATE * (float)(i % BEAT)) : 0.0f;
    for (uint32_t at = 0; at < FRAMES; at += 32) snd_rumble_block(&rumble, kick + at, out + at, 32);
    for (uint32_t i = 0; i < FRAMES; i++) CHECK(out[i] == 0.0f, "a rumble at zero sounds at %u", i);
    rumble.amount = 1.0f;
    for (uint32_t at = 0; at < FRAMES; at += 32) snd_rumble_block(&rumble, kick + at, out + at, 32);
    double struck = 0.0, between = 0.0, most = 0.0, step = 0.0;
    for (uint32_t beat = 8; beat < 20; beat++) for (uint32_t i = 0; i < 2205u; i++) {
        double a = out[beat * BEAT + 441u + i], b = out[beat * BEAT + 13230u + i];
        struck += a * a;
        between += b * b;
    }
    for (uint32_t i = 8 * BEAT; i < FRAMES; i++) {
        most = fmax(most, fabs((double)out[i]));
        step = fmax(step, fabs((double)out[i] - (double)out[i - 1]));
    }
    CHECK(most > 0.005 && most < 4.0, "rumble level %g", most);
    CHECK(between > 4.0 * struck, "the rumble does not give way to the kick: %g under it, %g between", struck, between);
    CHECK(step < 0.2 * most, "the rumble jumps by %g of %g", step, most);
    rumble.amount = 0.5f;
    rumble.follow = rumble.build = rumble.peak = rumble.from = rumble.to = rumble.low[1] = rumble.high[1] = NAN;
    snd_rumble_heal(&rumble);
    CHECK(rumble.amount == 0.5f && rumble.follow == 0.0f && rumble.build == 0.0f && rumble.peak == 0.0f && rumble.from == 0.0f && rumble.to == 0.0f && rumble.low[1] == 0.0f && rumble.high[1] == 0.0f, "healing");
    rumble.amount = NAN;
    snd_rumble_heal(&rumble);
    CHECK(rumble.amount == 0.0f && rumble.heard == 0.0f, "a broken amount stays");
    return failed != 0;
}
