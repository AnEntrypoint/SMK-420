/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
enum { MOST_BLOCKS = 4000 };
static uint32_t faults;
static void sound_state(const char *when, uint32_t after)
{
    const loops_t *l = &in.loops;
    uint32_t used = 0, bad = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) for (uint32_t b = 0; in.lines.line[n].state != LINE_FREE && b < LINE_PIECES; b++) if (in.lines.line[n].chunk[b] != NO_CHUNK) { used++; bad |= in.lines.line[n].chunk[b] >= LINE_CHUNKS || b * CHUNK_POINTS >= in.lines.line[n].points; }
    bad |= (used != in.lines.used) << 1;
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (in.lines.line[n].state == LINE_ON) bad |= (lines_find(&in.lines, in.lines.line[n].key) != &in.lines.line[n]) << 5;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) bad |= (loop_full(&l->loop[pad]) && l->loop[pad].chain >= CHAIN_COUNT) << 2;
    for (uint32_t b = 0; b < l->backs; b++) bad |= (loop_full(&l->back[b].loop) && l->back[b].loop.chain >= CHAIN_COUNT) << 3;
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) if (l->chain[c].owners) for (uint32_t k = l->chain[c].head; k != NO_NOTE; k = l->note[k].next) bad |= !l->note[k].length << 4;
    if (bad && faults++ < 5u) printf("%s, %u: %u\n", when, after, bad);
}
static void draws(uint32_t control, uint32_t from) { for (uint32_t n = 0; n < 90u; n++) { own_set(&in, NO_HOLD, control, (int32_t)(from + n * 97u) % (VALUE_TOP + 1)); wait(12); } wait(600); }
static uint32_t moves_on(void) { uint32_t on = 0; for (uint32_t n = 0; n < LINE_COUNT; n++) on += in.lines.line[n].state == LINE_ON; return on; }
static uint32_t blocks_of_a_load(void) { uint32_t n = 0; power_on(); bring_asks(&in, 1); for (; n < MOST_BLOCKS && in.bring.state != BRING_NONE; n++) turn(); return n; }
static void a_knob_during_a_load(void)
{
    static const uint8_t CONTROLS[] = {K4, K5, K6, K7, K8, F4};
    uint32_t moves, blocks, lost = 0;
    one_loop();
    for (uint32_t c = 0; c < sizeof CONTROLS; c++) draws(CONTROLS[c], c * 1000u);
    moves = moves_on();
    told("six moves on one loop", moves == sizeof CONTROLS);
    stores();
    blocks = blocks_of_a_load();
    told("they come back", moves_on() == moves && in.notice == SAYS_LOADED);
    printf("a load of %u blocks\n", blocks);
    faults = 0;
    for (uint32_t how = 0; how < 5u; how++) for (uint32_t after = 0; after < blocks; after++) {
        power_on();
        bring_asks(&in, 1);
        for (uint32_t n = 0; n < after; n++) turn();
        for (uint32_t c = 0; c < sizeof CONTROLS; c++) {
            if (how == 0) own_set(&in, NO_HOLD, CONTROLS[c], 9000);
            if (how == 1) { press(BACK); instrument_turn(&in, CONTROLS[c], 600); let(BACK); }
            if (how == 2 && !c) loops_erase(&in.loops, 0, instrument_tick(&in));
            if (how == 3 && !c) undo(&in);
            if (how == 4 && !c) { press(BACK); press(SEQ); let(SEQ); let(BACK); }
            if (how < 2u) turn();
        }
        for (uint32_t n = 0; n < MOST_BLOCKS && in.bring.state != BRING_NONE; n++) { turn(); if (!(n & 15u)) sound_state("a load with a hand on it", after); }
        sound_state("after a load with a hand on it", after);
        lost += in.bring.state != BRING_NONE;
        if (how >= 2u) undo(&in);
        wait(30);
        sound_state("one step back after it", after);
    }
    told("a control moved at any block of a load writes inside its own move", !faults && !lost);
}
static void a_pad_held_while_its_loop_goes(void)
{
    faults = 0;
    for (uint32_t goes = 0; goes < 3u; goes++) for (uint32_t at = 0; at < 1200u; at += 60u) {
        one_loop();
        if (goes == 2u) { stores(); power_on(); instrument_pad(&in, 5, 100); wait(20); instrument_pad(&in, 5, 0); }
        instrument_pad(&in, 0, 100);
        wait(at);
        if (goes == 0) clear_all(&in);
        if (goes == 1) loops_erase(&in.loops, 0, instrument_tick(&in));
        if (goes == 2) loads();
        wait(1300);
        sound_state("a pad held while its loop goes", at);
        undo(&in);
        wait(30);
        sound_state("one step back after it", at);
        undo(&in);
        wait(30);
        instrument_pad(&in, 0, 0);
        wait(30);
        sound_state("two steps back after it", at);
    }
    told("a pad held while its loop goes, then one step back, keeps every chain in place", !faults);
}
static void a_take_thrown_at_its_last_note(void)
{
    faults = 0;
    for (uint32_t how = 0; how < 3u; how++) {
        one_loop();
        stores();
        instrument_pad(&in, 3, 100); wait(20); instrument_pad(&in, 3, 0);
        instrument_key(&in, 20, 100); wait(100); instrument_key(&in, 20, 0); wait(50);
        if (how == 2) bring_asks(&in, 1);
        for (uint32_t n = 0; n < MOST_BLOCKS; n++) {
            uint32_t k = 12u + n % 12u;
            instrument_key(&in, k, 100);
            if (how == 0) { undo(&in); break; }
            if (how == 1) { loops_clear(&in.loops, instrument_tick(&in)); break; }
            if (in.bring.state == BRING_NONE) break;
            turn();
        }
        sound_state("a take thrown at the tick of its last note", how);
        wait(30);
        sound_state("a while after it", how);
    }
    told("a take thrown at the tick of its last note keeps a length for it", !faults);
}
int main(void)
{
    a_knob_during_a_load();
    a_pad_held_while_its_loop_goes();
    a_take_thrown_at_its_last_note();
    return wrong != 0;
}
