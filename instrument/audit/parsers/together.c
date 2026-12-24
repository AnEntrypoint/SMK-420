/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
enum { PLAIN_KEYS, KO_KEYS, REPEATS, ARPS, IN_A_TAKE, TAKE_WAITS, LOOP_PLAYS, CHORDS_ON, STATES };
enum { HANGS_VOICE, HANGS_KO, HANGS_LOOP, HANGS_CHOICE, HANGS_FINGER, GHOST, BEGUN, KINDS };
static const char *const STATE[STATES] = {"plain", "KO keys", "note repeat", "arp", "in a take", "take waits", "loop plays", "chord"};
static const char *const KIND[KINDS] = {"no voice hangs", "no note hangs on the KO line", "no loop note hangs", "no choice stays open", "no key stays down", "a press that was a choice leaves no hit in the take", "a press that was a choice does not begin the take"};
static uint8_t ko[128], status, data[2], have;
static uint32_t found[KINDS], chosen_after, chosen_before, runs;
static instrument_t in_state;
static snd_rig_t rig_state;
static uint32_t frames_state;
static void listens(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)ports; (void)tick;
    if (byte >= 0xF8u) return;
    if (byte & 0x80u) { status = byte; have = 0; return; }
    data[have++] = byte;
    if (have < 2u) return;
    have = 0;
    if ((status & 0xF0u) == 0x90u && data[1]) ko[data[0]] = 1;
    else if ((status & 0xE0u) == 0x80u) ko[data[0]] = 0;
    else if ((status & 0xF0u) == 0xB0u && data[0] == 123u) memset(ko, 0, sizeof ko);
}
static void begins(uint32_t state)
{
    if (state == IN_A_TAKE || state == LOOP_PLAYS) one_loop(); else power_on();
    in.out.send = listens;
    if (state == KO_KEYS) in.route.out = 1;
    if (state == REPEATS) { in.now.repeats = 1; repeat_set(&in); }
    if (state == ARPS) { in.now.arps = 1u << in.now.sound; arps_set(&in, in.now.sound); }
    if (state == CHORDS_ON) in.now.chords = 1u << in.now.sound;
    wait(2600);
    if (state == IN_A_TAKE) { instrument_pad(&in, 1, 100); wait(20); instrument_pad(&in, 1, 0); wait(300); }
    if (state == TAKE_WAITS) { instrument_pad(&in, 0, 100); wait(20); instrument_pad(&in, 0, 0); wait(300); }
    in_state = in; rig_state = rig; frames_state = frames;
}
static void is_wrong(uint32_t kind, uint32_t state, uint32_t button, uint32_t key, int32_t late, uint32_t hold, uint32_t order, uint32_t two)
{
    if (found[kind]++ < 5u) printf("%s: %s, button %u, key %u, button %d ms after the key, both held %u ms, %s let go first%s\n", KIND[kind], STATE[state], button, key, late, hold, order ? "button" : "key", two ? ", a second key 5 ms after the first" : "");
}
static void one_way(uint32_t state, uint32_t button, uint32_t key, int32_t late, uint32_t hold, uint32_t order, uint32_t two)
{
    in = in_state; rig = rig_state; frames = frames_state;
    memset(ko, 0, sizeof ko);
    have = 0;
    runs++;
    if (late < 0) { press(button); wait((uint32_t)-late); }
    instrument_key(&in, key, 100);
    if (two) { wait(5); instrument_key(&in, key + 2u, 100); }
    if (late >= 0) { if (late) wait((uint32_t)late); press(button); }
    turn();
    int chosen = in.choices != 0;
    if (chosen) { if (late >= 0) chosen_after++; else chosen_before++; }
    wait(hold);
    if (two && order) instrument_key(&in, key + 2u, 0);
    if (order) let(button); else instrument_key(&in, key, 0);
    wait(9);
    if (order) instrument_key(&in, key, 0); else let(button);
    if (two && !order) { wait(9); instrument_key(&in, key + 2u, 0); }
    wait(40);
    if (in.choices) is_wrong(HANGS_CHOICE, state, button, key, late, hold, order, two);
    if (fingers(&in) || in.drum_held != NOBODY) is_wrong(HANGS_FINGER, state, button, key, late, hold, order, two);
    if (chosen && !two && state == IN_A_TAKE && in.loops.take == 1u && in.loops.chain[in.loops.loop[1].chain].count) is_wrong(GHOST, state, button, key, late, hold, order, two);
    if (chosen && !two && state == TAKE_WAITS && in.loops.take == 0u && in.loops.loop[0].state != LOOP_WAITING) is_wrong(BEGUN, state, button, key, late, hold, order, two);
    in.now.value[0][J_ROLL] = in.now.value[0][J_REPEAT_LATCH] = 0;
    in.now.arps = in.now.repeats = 0;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_ARP_LATCH] = 0; arps_set(&in, s); }
    repeat_set(&in);
    if (in.loops.take != NO_PAD) (void)take_ends(&in);
    loops_stop(&in.loops, instrument_tick(&in));
    wait(60);
    uint32_t gates = 0, notes = 0;
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) gates += rig.part[s].voices[v].gate != 0;
    for (uint32_t n = 0; n < 128u; n++) notes += ko[n];
    if (gates) is_wrong(HANGS_VOICE, state, button, key, late, hold, order, two);
    if (notes) is_wrong(HANGS_KO, state, button, key, late, hold, order, two);
    if (in.loops.soundings) is_wrong(HANGS_LOOP, state, button, key, late, hold, order, two);
}
int main(void)
{
    static const int32_t LATE[] = {-31, -12, -2, 0, 12, 27, 34};
    static const uint32_t KEY[] = {0, 3, 9, 11, 20};
    for (uint32_t state = 0; state < STATES; state++) {
        begins(state);
        for (uint32_t button = 0; button < BUTTON_COUNT; button++) for (uint32_t k = 0; k < 5u; k++) for (uint32_t l = 0; l < 7u; l++) for (uint32_t way = 0; way < 4u; way++) for (uint32_t two = 0; two < (state == PLAIN_KEYS || state == KO_KEYS ? 2u : 1u); two++) one_way(state, button, KEY[k], LATE[l], way & 2u ? 220u : 8u, way & 1u, two);
    }
    printf("%u ways, %u choices with the key first, %u with the button first\n", runs, chosen_after, chosen_before);
    for (uint32_t kind = 0; kind < KINDS; kind++) { printf("%u ", found[kind]); told(KIND[kind], !found[kind] && chosen_after); }
    return wrong != 0;
}
