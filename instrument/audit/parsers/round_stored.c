/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
#include "lines_sound.h"
static uint32_t moves_on(void) { uint32_t on = 0; for (uint32_t n = 0; n < LINE_COUNT; n++) on += in.lines.line[n].state == LINE_ON && line_runs(&in.lines.line[n]); return on; }
static void a_loop(uint32_t length)
{
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    uint32_t from = instrument_tick(&in) - length;
    (void)loops_record(&in.loops, 0, from, 0);
    for (uint32_t n = 0; n < 4u; n++) (void)chain_add(&in.loops, in.loops.loop[0].chain, (note_t){(uint16_t)(length / 4u * n), 40, 0, (uint8_t)(50u + n), 100, 0, 0});
    (void)loops_finish(&in.loops, from + length, 0);
    in.loops.any_beat = 1;
    wait(300);
}
static void turns_for(uint32_t key, uint32_t ms, uint32_t every, uint32_t pause)
{
    for (uint32_t n = 0; n * every < ms; n++) { hand_turns(&in, key, (int32_t)((n * 1024u + 300u) % (VALUE_TOP + 1))); wait(every); if (pause && n == ms / every / 2u) wait(pause); }
    in.hand_key = NO_KEY;
}
int main(void)
{
    static const uint32_t LENGTH[] = {240, 480, 960, 1920, 3840}, EVERY[] = {3, 9, 23, 60}, PAUSE[] = {0, 130, 300, 480};
    uint32_t lost = 0, runs = 0, unlike = 0, steps_too = 0;
    for (uint32_t stepped = 0; stepped < 2u; stepped++) for (uint32_t l = 0; l < 5u; l++) for (uint32_t e = 0; e < 4u; e++) for (uint32_t p = 0; p < 4u; p++) for (uint32_t ms = 60; ms <= 3000u; ms += ms < 500u ? 110u : 610u) {
        uint32_t key = 0;
        while (key < KEY_DRUMS && !(key_repeats(key) && (JOB[job_of_key(key)].places != 0) == (stepped != 0))) key++;
        if (key >= KEY_DRUMS) { key = KEY_LOOPS; while (key < KEY_LOOPS + OWN_ROOM && !(key_repeats(key) && (key - KEY_LOOPS) != OWN_SPEED && (JOB[job_of_key(key)].places != 0) == (stepped != 0))) key++; if (key == KEY_LOOPS + OWN_ROOM) continue; }
        a_loop(LENGTH[l]);
        turns_for(key, ms, EVERY[e], PAUSE[p]);
        wait(700);
        turns_for(own_key(0, OWN_SHAPES), 100, 20, 0);
        turns_for(own_key(0, OWN_SHAPES + 1u), 100, 20, 0);
        wait(700);
        uint32_t there = moves_on();
        const line_t *first = lines_find(&in.lines, key);
        int whole = !first || line_can_be_read(&in.lines, first);
        stores();
        loads();
        uint32_t back = moves_on();
        runs++;
        unlike += (back == there) != whole;
        if (back == there) continue;
        steps_too += stepped;
        if (lost++ < 4u) { printf("loop of %u ticks, control %u%s turned for %u ms, a value each %u ms, a rest of %u ms: %u moves stored, %u come back, notice %u\n", LENGTH[l], key, stepped ? " in places" : "", ms, EVERY[e], PAUSE[p], there, back, in.notice); if (first) line_talks(&in.lines, first); }
    }
    printf("%u of %u sets lose moves, %u of them with places; %u unlike what the reader asks\n", lost, runs, steps_too, unlike);
    told("a control turned past its loop is stored with the moves after it", !lost);
    return wrong != 0;
}
