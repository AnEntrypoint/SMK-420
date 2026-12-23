/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <time.h>
#include "link_far.h"
static uint64_t nanos(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec; }
static uint64_t block_takes(int type, uint32_t count)
{
    uint64_t least = ~(uint64_t)0;
    uint8_t body[32];
    memset(body, 9, sizeof body);
    for (uint32_t n = 0; n < 400u; n++) {
        if (type >= 0) for (uint32_t k = 0; k < MOST_A_BLOCK; k++) tells(k % LINK_PORTS, (uint32_t)type, body, count);
        in.link.up = up = 7;
        for (uint32_t p = 0; p < LINK_PORTS; p++) in.link.room[p] = 64;
        frames += SND_BLOCK;
        uint64_t begun = nanos();
        instrument_run(&in, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK);
        uint64_t took = nanos() - begun;
        if (took < least) least = took;
        in.link.r = in.link.w;
        if (n % 100u == 99u) announces(0, 1);
    }
    return least;
}

int main(void)
{
    power_on();
    up = 7;
    turn(1);
    announces(0, 1);
    turn(1);
    MUST("the link is there", in.far.there);
    uint64_t quiet = block_takes(-1, 0), most = 0;
    uint32_t worst = 0;
    for (uint32_t type = 0x10; type < FAR_TYPES; type++) { uint64_t took = block_takes((int)type, 32); if (took > most) { most = took; worst = type; } }
    printf("%u frames at most in one block; here a block without them takes %llu ns, with the worst type 0x%02x %llu ns, %.0f ns a frame\n", MOST_A_BLOCK, (unsigned long long)quiet, worst, (unsigned long long)most, (double)(most - quiet) / MOST_A_BLOCK);
    return 0;
}
