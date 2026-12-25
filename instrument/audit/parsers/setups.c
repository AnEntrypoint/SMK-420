/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#ifndef OPEN_ONES
#define OPEN_ONES 0
#endif
#include <string.h>
#include "hands.h"
#include "lines_sound.h"
#include "stored_form.h"
enum { PADS = 3, SETUPS = 2, KEYS = 7, MOST_OPS = 14, DEEP = 16, SPAN = 3840, FREE_SETUP = 6 };
enum { DO_TOUCH, DO_KEEP, DO_FREE, DO_CALL, DO_ERASE, DO_RECORD, STORE_SET, STORE_LOOPS, DO_LOAD, STEP_BACK, ACTS };
static const char *const OP[ACTS] = {"touch", "keep", "empty", "call", "erase", "record", "store set", "store loops", "load", "undo"};
typedef struct { uint32_t shape; uint8_t on, pad, loop; } move_t;
typedef struct { move_t run[KEYS]; uint8_t loop[PADS]; } world_t;
typedef struct { move_t run[KEYS]; uint8_t used; } setup_t;
typedef struct { world_t world; setup_t setup[SETUPS]; uint8_t swap, set; } past_t;
typedef struct { uint8_t op, which; } act_t;
static world_t world, stored_world;
static setup_t setup[SETUPS], stored_setup[SETUPS];
static past_t past[DEEP];
static uint32_t pasts, loops_made, stored_holds, control_key[KEYS], calls, wakes, loaded, undone;
static uint8_t stored_chip[sizeof stub_chip];
static instrument_t in_first;
static snd_rig_t rig_first;
static uint32_t frames_first;
static char why[200];

static uint32_t shape_of(const line_t *e)
{
    uint32_t sum = e->nodes;
    for (uint32_t left = e->nodes, n = e->head; left; left--, n = in.lines.node[n].next) sum = (sum ^ (in.lines.node[n].at * 16384u + (uint32_t)in.lines.node[n].value)) * 16777619u;
    return sum;
}
static int in_setup(uint32_t k) { return k < 5u; }
static void turns_a_knob(uint32_t key, uint32_t seed) { for (uint32_t n = 0; n < 5u; n++) { hand_turns(&in, key, (int32_t)((seed * 977u + n * 2300u) % VALUE_TOP)); wait(23); } wait(700); in.hand_key = NO_KEY; }
static void takes(uint32_t pad)
{
    instrument_pad(&in, pad, 100); wait(20); instrument_pad(&in, pad, 0);
    for (uint32_t n = 0; n < 4u; n++) { instrument_key(&in, 20, 100); wait(200); instrument_key(&in, 20, 0); wait(250); }
    instrument_pad(&in, pad, 100); wait(20); instrument_pad(&in, pad, 0);
    wait(2500);
}
static void a_setup_key(uint32_t s, uint32_t ms) { press(PATCH); wait(420); instrument_key(&in, FREE_SETUP + s, 100); wait(ms); instrument_key(&in, FREE_SETUP + s, 0); wait(20); let(PATCH); wait(700); }
static void writes(uint32_t what) { in.store.what = (uint8_t)what; in.store.place = 1; in.store.state = STORE_WRITES; for (uint32_t n = 0; n < 4000u && in.store.state == STORE_WRITES; n++) turn(); in.store.state = STORE_CLOSED; }
static void erases(uint32_t pad) { loops_erase(&in.loops, pad, instrument_tick(&in)); loops_settle(&in, in.loops.step, 0, 0); wait(30); }

static void keeps_past(int swap, int set)
{
    if (swap) for (uint32_t n = pasts; n--;) if (past[n].swap) { memmove(past, past + n + 1u, (pasts - n - 1u) * sizeof *past); pasts -= n + 1u; break; }
    if (pasts == DEEP) { memmove(past, past + 1, sizeof *past * --pasts); }
    past[pasts].world = world;
    memcpy(past[pasts].setup, setup, sizeof setup);
    past[pasts].swap = (uint8_t)swap;
    past[pasts++].set = (uint8_t)set;
}
static move_t moved_to(move_t m, const world_t *from)
{
    if (!m.on || m.loop != from->loop[m.pad]) return (move_t){0};
    m.loop = world.loop[m.pad];
    return m;
}
static int does(act_t a, uint32_t n)
{
    uint32_t k = a.which % KEYS, s = a.which % SETUPS, pad = a.which % PADS;
    switch (a.op) {
    case DO_TOUCH: {
        if (of_loop(control_key[k]) && !world.loop[(control_key[k] - KEY_LOOPS) / OWN_ROOM]) return 0;
        keeps_past(0, 0);
        turns_a_knob(control_key[k], n * 7u + a.which);
        const line_t *e = lines_find(&in.lines, control_key[k]);
        world.run[k] = e && line_runs(e) ? (move_t){shape_of(e), 1, e->pad, world.loop[e->pad]} : (move_t){0};
        return 1; }
    case DO_KEEP: if (setup[s].used) return 0; a_setup_key(s, 60); if (!in.moment[FREE_SETUP + s].used) { snprintf(why, sizeof why, "the setup was not kept"); return -1; } setup[s].used = 1; memcpy(setup[s].run, world.run, sizeof world.run); return 1;
    case DO_FREE: if (!setup[s].used) return 0; a_setup_key(s, 1200); if (in.moment[FREE_SETUP + s].used) { snprintf(why, sizeof why, "the setup was not emptied"); return -1; } memset(&setup[s], 0, sizeof setup[s]); if (!in.swapped) for (k = pasts; k--;) if (past[k].swap) { memmove(past, past + k + 1u, (pasts - k - 1u) * sizeof *past); pasts -= k + 1u; break; } return 1;
    case DO_CALL:
        if (!setup[s].used) return 0;
        keeps_past(1, 0);
        a_setup_key(s, 60);
        if (in.swapped != SWAPPED_MOMENT) { snprintf(why, sizeof why, "the setup was not called"); return -1; }
        calls++;
        for (k = 0; k < KEYS; k++) if (in_setup(k)) { move_t m = setup[s].run[k]; world.run[k] = m.on && m.loop && m.loop == world.loop[m.pad] ? m : (move_t){0}; wakes += world.run[k].on; }
        return 1;
    case DO_ERASE:
        if (!world.loop[pad]) return 0;
        keeps_past(0, 0);
        erases(pad);
        world.loop[pad] = 0;
        for (k = 0; k < KEYS; k++) if (world.run[k].on && world.run[k].pad == pad) world.run[k] = (move_t){0};
        return 1;
    case DO_RECORD: if (world.loop[pad] || loop_full(&in.loops.loop[pad])) return 0; keeps_past(0, 0); takes(pad); if (!loop_full(&in.loops.loop[pad])) { snprintf(why, sizeof why, "the take on pad %u is not there", pad); return -1; } world.loop[pad] = (uint8_t)++loops_made; return 1;
    case STORE_SET: case STORE_LOOPS:
        writes(a.op == STORE_LOOPS);
        stored_holds = a.op == STORE_LOOPS ? HOLDS_LOOPS : HOLDS_SET;
        stored_world = world;
        memcpy(stored_setup, setup, sizeof setup);
        return 1;
    case DO_LOAD: {
        if (!stored_holds) return 0;
        keeps_past(1, stored_holds == HOLDS_SET);
        loads();
        wait(100);
        loaded++;
        for (pad = 0; pad < PADS; pad++) world.loop[pad] = stored_world.loop[pad] ? (uint8_t)++loops_made : 0u;
        for (k = 0; k < KEYS; k++) world.run[k] = moved_to(stored_world.run[k], &stored_world);
        if (stored_holds == HOLDS_SET) for (s = 0; s < SETUPS; s++) { setup[s].used = stored_setup[s].used; for (k = 0; k < KEYS; k++) setup[s].run[k] = in_setup(k) ? moved_to(stored_setup[s].run[k], &stored_world) : (move_t){0}; }
        return 1; }
    case STEP_BACK:
        if (!pasts) return 0;
        undo(&in);
        wait(100);
        undone++;
        world = past[--pasts].world;
        if (past[pasts].set) memcpy(setup, past[pasts].setup, sizeof setup);
        return 1;
    }
    return 0;
}
static int right_now(void)
{
    const char *wrong_line = lines_are_sound(&in.lines, 1);
    if (wrong_line) { snprintf(why, sizeof why, "%s", wrong_line); return 0; }
    for (uint32_t pad = 0; pad < PADS; pad++) if (loop_full(&in.loops.loop[pad]) != (world.loop[pad] != 0)) { snprintf(why, sizeof why, "pad %u has %s loop", pad + 1u, world.loop[pad] ? "no" : "a"); return 0; }
    for (uint32_t k = 0; k < KEYS; k++) {
        const line_t *e = lines_find(&in.lines, control_key[k]);
        int on = e && line_runs(e);
        if (on != world.run[k].on) { snprintf(why, sizeof why, "the move of control %u %s", k, on ? "runs and should not" : "should run and does not"); return 0; }
        if (on && (e->pad != world.run[k].pad || shape_of(e) != world.run[k].shape)) { snprintf(why, sizeof why, "another move runs on control %u", k); return 0; }
    }
    return 1;
}
static void again(void)
{
    in = in_first; rig = rig_first; frames = frames_first;
    memset(stub_chip, 0xFF, sizeof stub_chip);
    memset(&world, 0, sizeof world); memset(setup, 0, sizeof setup); memset(&stored_world, 0, sizeof stored_world); memset(stored_setup, 0, sizeof stored_setup);
    pasts = stored_holds = 0;
    loops_made = 2;
    world.loop[0] = 1; world.loop[1] = 2;
}
static int tells;
static void tell(const char *what)
{
    printf("  %s: step %u, swapped %u at %u, notice %u, loops born %u %u %u\n", what, in.loops.step, in.swapped, in.swapped_step, in.notice, in.loops.loop[0].born, in.loops.loop[1].born, in.loops.loop[2].born);
    fflush(stdout);
    for (const line_t *e = in.lines.line; e < in.lines.line + LINE_COUNT; e++) if (e->state != LINE_FREE) printf("    control %u pad %u state %u kept %x born %u gone %u woke %u loop %u bends %u\n", e->key, e->pad, e->state, e->kept, e->born, e->gone, e->woke, e->loop_born, e->nodes);
}
static int plays_right(const act_t *a, uint32_t count)
{
    again();
    for (uint32_t n = 0; n < count; n++) { int did = does(a[n], n); if (tells) tell(OP[a[n].op]); if (did < 0 || (did && !right_now())) return 0; }
    return 1;
}
static uint32_t dice = 1;
static uint32_t rolls(uint32_t n) { dice = dice * 1103515245u + 12345u; return (dice >> 16) % n; }
static void model(uint32_t many)
{
    static const uint8_t OFTEN[] = {DO_TOUCH, DO_TOUCH, DO_TOUCH, DO_TOUCH, DO_KEEP, DO_KEEP, DO_KEEP, DO_FREE, DO_CALL, DO_CALL, DO_CALL, DO_CALL, DO_ERASE, DO_RECORD, DO_RECORD, STORE_SET, STORE_SET, STORE_LOOPS, STORE_LOOPS, DO_LOAD, DO_LOAD, DO_LOAD, STEP_BACK, STEP_BACK, STEP_BACK, STEP_BACK};
    act_t best[MOST_OPS];
    uint32_t fails = 0, shortest = MOST_OPS + 1u;
    for (uint32_t run = 0; run < many; run++) {
        act_t a[MOST_OPS];
        uint32_t count = 3u + rolls(MOST_OPS - 2u);
        for (uint32_t n = 0; n < count; n++) a[n] = (act_t){OFTEN[rolls(sizeof OFTEN)], (uint8_t)rolls(210)};
        a[0] = (act_t){DO_TOUCH, (uint8_t)rolls(4)};
        a[1] = (act_t){DO_KEEP, (uint8_t)rolls(SETUPS)};
        if (run % 10u == 0u) { const act_t anew[] = {a[0], a[1], {DO_ERASE, 0}, {DO_RECORD, 0}, {DO_ERASE, 1}, {DO_RECORD, 1}, {DO_CALL, a[1].which}}; memcpy(a, anew, sizeof anew); if (count < 7u) count = 7; }
        if (plays_right(a, count)) continue;
        fails++;
        if (fails > 25u) continue;
        for (uint32_t n = 0; n < count;) { act_t less[MOST_OPS]; memcpy(less, a, sizeof a); memmove(less + n, less + n + 1u, (count - n - 1u) * sizeof *a); if (count > 1u && !plays_right(less, count - 1u)) { memcpy(a, less, sizeof a); count--; n = 0; } else n++; }
        if (count < shortest) { shortest = count; memcpy(best, a, sizeof a); }
    }
    printf("%u runs, %u calls woke %u moves, %u loads, %u steps back, %u runs unlike the model\n", many, calls, wakes, loaded, undone, fails);
    if (fails) {
        tells = 1;
        (void)plays_right(best, shortest);
        tells = 0;
        printf("shortest:");
        for (uint32_t n = 0; n < shortest; n++) { printf(" %s %u%s", OP[best[n].op], best[n].op == DO_TOUCH ? best[n].which % KEYS : best[n].op == STORE_SET || best[n].op == STORE_LOOPS || best[n].op == DO_LOAD || best[n].op == STEP_BACK ? 0u : best[n].which % (best[n].op == DO_ERASE || best[n].op == DO_RECORD ? 3u : 2u), n + 1u < shortest ? "," : ""); }
        printf(" -> %s\n", why);
    }
    told("store, load, undo and setups give the moves of a plain model", !fails && wakes > many / 3u);
}

static void sixteen(uint32_t length)
{
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        uint32_t from = instrument_tick(&in) - length;
        (void)loops_record(&in.loops, pad, from, 0);
        for (uint32_t n = 0; n < 4u; n++) (void)chain_add(&in.loops, in.loops.loop[pad].chain, (note_t){(uint16_t)(length / 4u * n), 60, 0, (uint8_t)(pad % 5u == DRUM_PART ? n : 40u + pad + n), 100, (uint8_t)(pad % 5u), 0});
        (void)loops_finish(&in.loops, from + length, 0);
    }
    in.loops.any_beat = 1;
    wait(300);
}
static void head_of_a_set(uint32_t loops)
{
    stored_bytes = 0;
    say_byte(PART_TEMPO); say_number(12000);
    say_byte(PART_NOW); say_two(SND_KIT_NUMBER[0]); for (uint32_t n = 0; n < SOUND_DRUMS; n++) say_two(SND_SOUND[0].number); say_byte(0);
    say_byte(PART_LOOPS); say_byte(1);
    for (uint32_t pad = 0; pad < loops; pad++) { form_loop(pad, SPAN, SPAN, 0, 1, loops - pad); say_byte(0); say_number(0); say_number(1); form_note(0, 60, 40, 100, 0); }
    say_byte(0);
    say_byte(PART_LINES);
}
static void brings(void) { say_byte(0); say_byte(PART_END); power_on(); seal(1, HOLDS_SET); places_find(&in.places, &STUB_FLASH); loads(); }
static uint32_t in_state(uint32_t state) { uint32_t n = 0; for (const line_t *e = in.lines.line; e < in.lines.line + LINE_COUNT; e++) n += e->state == state; return n; }
static void a_line(uint32_t pad, uint32_t bits, uint32_t kept, uint32_t key) { form_line(pad, bits, kept, key, 100, 200, 2); form_round(SPAN, 0, 100, 0); form_node(0, 500); form_node(960, 700); }

static void first_bytes(void)
{
    uint32_t odd = 0, runs = 0, high = 0;
    for (uint32_t b = 0; b < 256u; b++) {
        head_of_a_set(LOOP_COUNT);
        uint32_t pad = b & 31u, can = pad && pad <= LOOP_COUNT;
        a_line(pad - 1u, b & 0xE0u, 0xFFFFu, own_key(can ? pad - 1u : 0u, OWN_LEVEL));
        if (!pad) { head_of_a_set(LOOP_COUNT); say_byte(b); if (b & 32u) say_two(0xFFFFu); say_two(own_key(0, OWN_LEVEL)); }
        else a_line(0, 0, 0, sound_key(0, MAP[PAGE_FIXED][SIDE_SMK][K4]));
        brings();
        const char *w = lines_are_sound(&in.lines, 1);
        uint32_t on = in_state(LINE_ON), asleep = in_state(LINE_ASLEEP), wants_asleep = can && (b & 96u) == 96u, wants_on = can ? 2u - wants_asleep : pad != 0u;
        for (const line_t *e = in.lines.line; e < in.lines.line + LINE_COUNT; e++) high += e->state != LINE_FREE && e->kept & ~((1u << MOMENTS) - 1u);
        if (can && (b & 96u) == 64u) { runs += on != 1u; odd += w != 0; continue; }
        if ((w || on != wants_on || asleep != wants_asleep) && odd++ < 5u) printf("first byte %u: %u run, %u sleep, wanted %u and %u, %s\n", b, on, asleep, wants_on, wants_asleep, w ? w : "sound");
    }
    if (OPEN_ONES) { printf("asleep without keys: %u of 64 first bytes wake the move\n", runs * 1u); told("a move said to sleep for no setup does not run", !runs); return; }
    told("each first byte of a move is read as it says", !odd);
    told("bits of setups that are not there are thrown away", !high);
}
static void spans(void)
{
    static const uint32_t SPANS[] = {0, 1, 239, 240, 3840, 61440, 61441, 65535, 65536, 65536 + 240, 65536 + 3840, 131072 + 3840, 0x80000000u + 3840u, 0xFFFF0F00u};
    uint32_t odd = 0;
    for (uint32_t n = 0; n < sizeof SPANS / sizeof *SPANS; n++) for (uint32_t how = 0; how < 4u; how++) {
        uint32_t much = SPANS[n], good = how == 0 ? much >= SHORTEST && much <= LONGEST : how == 2u ? 0u : much < LONGEST;
        head_of_a_set(LOOP_COUNT);
        if (how == 2u && much < 3u) continue;
        form_line(0, 0, 0, own_key(0, OWN_LEVEL), 100, 200, how == 2u ? much : 2u);
        form_round(how == 0 ? much : SPAN, 0, 0, 0);
        form_node(how == 3u ? much : 0, 500);
        form_node(how == 1u ? much : 60, 700);
        a_line(1, 0, 0, own_key(1, OWN_LEVEL));
        brings();
        const char *w = lines_are_sound(&in.lines, 1);
        uint32_t on = lines_find(&in.lines, own_key(0, OWN_LEVEL)) != 0;
        if ((w || on != good) && odd++ < 6u) printf("%s %u: the move %s, %s\n", how == 0 ? "span" : how == 1u ? "distance" : how == 2u ? "bends" : "first place", much, on ? "is taken" : "is refused", w ? w : "sound");
    }
    told("a span or a count past 16 bits is refused, not cut, and a bend that lies wrong is left out", !odd);
}

static void ranges(void)
{
    static const uint32_t PLACES[] = {0, SPAN - 1, SPAN, SPAN + 1, 65535};
    uint32_t odd = 0;
    for (uint32_t f = 0; f < 5u; f++) for (uint32_t a = 0; a < 5u; a++) {
        head_of_a_set(LOOP_COUNT);
        form_line(0, 0, 0, own_key(0, OWN_LEVEL), 100, 200, 2);
        form_round(SPAN, PLACES[f], PLACES[a], 0);
        form_node(0, 500);
        form_node(60, 700);
        brings();
        int on = lines_find(&in.lines, own_key(0, OWN_LEVEL)) != 0;
        if (on != (PLACES[f] < SPAN && PLACES[a] < SPAN) && odd++ < 4u) printf("begun at %u, written at %u of %u: %s\n", PLACES[f], PLACES[a], (uint32_t)SPAN, on ? "taken" : "refused");
    }
    for (uint32_t more = 0; more < 3u; more++) {
        head_of_a_set(LOOP_COUNT);
        form_line(0, 0, 0, own_key(0, OWN_LEVEL), 100, 200, 3);
        form_round(SPAN, 0, 0, 0);
        form_node(0, 500);
        form_node(SPAN / 2, 700);
        form_node(SPAN / 2 - 1u + more, 900);
        brings();
        int on = lines_find(&in.lines, own_key(0, OWN_LEVEL)) != 0;
        const char *w = lines_are_sound(&in.lines, 1);
        if ((!on || w) && odd++ < 8u) printf("bends over %u of %u ticks: %s, %s\n", (uint32_t)SPAN - 1u + more, (uint32_t)SPAN, on ? "taken" : "refused", w ? w : "sound");
    }
    head_of_a_set(LOOP_COUNT + 1u);
    brings();
    if (loop_full(&in.loops.loop[0]) || in.notice != SAYS_FULL) { odd++; printf("a set with a seventeenth loop is taken\n"); }
    told("places past the end of a move and a seventeenth loop are refused", !odd);
}

static uint32_t keys_there(uint32_t *to, int of_setups)
{
    uint32_t count = 0;
    for (uint32_t key = 0; key < KEY_LIVE && count < 400u; key++) if (key_repeats(key) && !(of_loop(key) && (key - KEY_LOOPS) % OWN_ROOM == OWN_SPEED) && (!of_setups || key < KEY_LOOPS || (key - KEY_LOOPS) % OWN_ROOM == OWN_LEVEL) && driver_of(&in, key) != NO_PAD) to[count++] = key;
    return count;
}
static void crowd(uint32_t values, const char *what)
{
    static uint32_t key[400], shape[LINE_COUNT];
    static uint16_t was[LINE_COUNT], slept[LINE_COUNT], slept_born[LINE_COUNT];
    static uint8_t slept_kept[LINE_COUNT];
    sixteen(SPAN * 4u);
    uint32_t count = keys_there(key, 1), all = keys_there(key, 0), lost = 0, flat = 0, kept_lost = 0, most = 0, given = 0, kept_given = 0;
    (void)count;
    for (uint32_t round = 0; round < 4u; round++) {
        wait(700);
        for (uint32_t k = 0; k < all && k < (round < 3u ? 50u : 130u); k++) {
            uint32_t unkept_gone = 0, kept_gone = 0, unkept_left = 0;
            for (uint32_t n = 0; n < LINE_COUNT; n++) { const line_t *e = &in.lines.line[n]; was[n] = e->state == LINE_ON && line_runs(e) && !e->touched ? e->key : NO_KEY; shape[n] = was[n] == NO_KEY ? 0u : shape_of(e); slept[n] = e->state == LINE_ASLEEP || (e->state == LINE_ON && e->key == key[k]) ? e->key : NO_KEY; slept_born[n] = e->born; slept_kept[n] = (uint8_t)line_kept(e); }
            in.notice = SAYS_NOTHING;
            for (uint32_t v = 0; v < values; v++) { hand_turns(&in, key[k], (int32_t)((v & 1u ? 12000u : 1000u) + (v * 37u + k) % 900u)); turn(); turn(); turn(); turn(); }
            flat += in.notice == SAYS_FLAT;
            if (in.lines.used > most) most = in.lines.used;
            for (uint32_t n = 0; n < LINE_COUNT; n++) {
                const line_t *e = &in.lines.line[n];
                if (slept[n] != NO_KEY) { int gone = e->state != LINE_ASLEEP || e->key != slept[n] || e->born != slept_born[n]; unkept_gone += gone && !slept_kept[n]; kept_gone += gone && slept_kept[n]; unkept_left += !gone && !slept_kept[n]; }
                if (was[n] == NO_KEY || was[n] == key[k]) continue;
                int gone = !(e->state == LINE_ON && e->key == was[n] && shape_of(e) == shape[n]);
                if (gone && lost < 4u) printf("round %u, control %u of %u (key %u): the move of key %u is %s, key %u, touched %u\n", round, k, all, key[k], was[n], e->state == LINE_ON ? "another" : "gone", e->key, e->touched);
                lost += gone;
            }
            if (kept_gone && unkept_left) kept_lost++;
            given += unkept_gone;
            kept_given += kept_gone;
            const char *w = lines_are_sound(&in.lines, 1);
            if (w) { printf("%s\n", w); lost++; break; }
        }
        if (round != 1u) lines_keep(&in, round, 1);
    }
    printf("%s: %u controls, %u moves run, %u sleep, most bends %u, told flat %u times, gave up %u sleeping ones of no setup and %u of a setup\n", what, all, in_state(LINE_ON), in_state(LINE_ASLEEP), most, flat, given, kept_given);
    char text[120];
    snprintf(text, sizeof text, "%s: no running move is given up", what); told(text, !lost && given + kept_given);
    snprintf(text, sizeof text, "%s: a move of a setup goes after those of none", what); told(text, !kept_lost && given && (kept_given || values > 9u));
    static uint32_t on_key[LINE_COUNT], on_shape[LINE_COUNT];
    uint32_t on = 0, back = 0;
    wait(700);
    for (const line_t *e = in.lines.line; e < in.lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && line_can_be_read(&in.lines, e)) { on_key[on] = e->key; on_shape[on++] = shape_of(e); }
    writes(0);
    loads();
    for (uint32_t n = 0; n < on; n++) { const line_t *e = lines_find(&in.lines, on_key[n]); back += e && shape_of(e) == on_shape[n]; }
    printf("%s: stored %u, back %u, notice %u\n", what, on, back, in.notice);
    snprintf(text, sizeof text, "%s: a crowded set comes back with its running moves", what); told(text, back == on && on);
}

static void first_of_all(void)
{
    one_loop();
    takes(1);
    uint32_t jobs[2] = {MAP[PAGE_FIXED][SIDE_SMK][K4], MAP[PAGE_FIXED][SIDE_SMK][K5]};
    control_key[0] = sound_key(0, jobs[0]); control_key[1] = sound_key(0, jobs[1]);
    for (uint32_t pad = 0; pad < PADS; pad++) control_key[2u + pad] = own_key(pad, OWN_LEVEL);
    control_key[5] = own_key(0, OWN_SHAPES); control_key[6] = own_key(1, OWN_SHAPES + 1u);
    in.now.sound = 0;
    in_first = in; rig_first = rig; frames_first = frames;
}
static void wrong_loop(void)
{
    memset(stub_chip, 0xFF, sizeof stub_chip);
    uint32_t found = 0, called = 0;
    for (uint32_t before = 0; before < 6u; before++) for (uint32_t after = 0; after < 5u; after++) {
        again();
        for (uint32_t n = 0; n < before; n++) turns_a_knob(control_key[3], n);
        uint32_t age = in.loops.step - in.loops.loop[0].born;
        writes(1);
        erases(0);
        takes(0);
        turns_a_knob(control_key[2], 5);
        a_setup_key(0, 60);
        for (uint32_t n = 0; n < after; n++) turns_a_knob(control_key[3], n);
        uint32_t born = in.loops.loop[0].born;
        loads();
        wait(100);
        uint32_t born_now = in.loops.loop[0].born;
        a_setup_key(0, 60);
        called += in.swapped == SWAPPED_MOMENT;
        const line_t *e = lines_find(&in.lines, control_key[2]);
        if (!e || !line_runs(e)) continue;
        if (found++ < 3u) printf("loops stored at age %u; new take on pad 1, its level moved, setup kept, %u touches on pad 2, loops loaded, setup called: the move of the new take (born %u) runs on the loaded loop (born %u)\n", age, after, born, born_now);
    }
    printf("%u of 30 ways, %u setups called\n", found, called);
    told("a setup does not wake a move on another loop after LOOPS is loaded", !found && called == 30u);
}
static void back_past_a_setup(void)
{
    again();
    turns_a_knob(control_key[2], 1);
    writes(0);
    turns_a_knob(control_key[2], 9);
    uint32_t mine = shape_of(lines_find(&in.lines, control_key[2]));
    loads(); wait(100);
    a_setup_key(1, 60);
    a_setup_key(1, 60);
    undo(&in); wait(100);
    undo(&in); wait(100);
    const line_t *e = lines_find(&in.lines, control_key[2]);
    int there = e && shape_of(e) == mine;
    printf("after load, setup, undo, undo: the former move %s, set aside %d\n", there ? "runs" : "does not run", e ? (e->kept & KEPT_ASIDE) != 0 : -1);
    if (!there) return;
    a_setup_key(2, 60);
    turns_a_knob(control_key[2], 20);
    a_setup_key(2, 60);
    e = lines_find(&in.lines, control_key[2]);
    told("a setup kept after two steps back past a load knows the running move", e && shape_of(e) == mine);
    again();
    turns_a_knob(control_key[2], 1);
    writes(0);
    turns_a_knob(control_key[2], 9);
    loads(); wait(100);
    a_setup_key(1, 60); a_setup_key(1, 60);
    undo(&in); wait(100);
    undo(&in); wait(100);
    loads(); wait(100);
    undo(&in); wait(100);
    e = lines_find(&in.lines, control_key[2]);
    told("a second load after them and one step back keeps the running move", e && shape_of(e) == mine);
}
int main(int argc, char **argv)
{
    uint32_t many = argc > 1 ? (uint32_t)atoi(argv[1]) : 500u;
    first_of_all();
    if (!OPEN_ONES) { wrong_loop(); first_bytes(); first_of_all(); spans(); ranges(); crowd(3, "more than 96 moves"); crowd(60, "more than 3072 bends"); first_of_all(); }
    else { first_bytes(); first_of_all(); back_past_a_setup(); return wrong != 0; }
    model(many);
    return wrong != 0;
}
