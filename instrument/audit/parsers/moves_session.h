/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
enum { MOVES = 60, BIN = 16, BINS = 8192 / BIN, STEP = 128 };

static uint32_t any_key(void)
{
    uint32_t kind = next(), key = kind & 3u ? own_key(kind >> 4, next() % OWN_ROOM) : kind & 4u ? sound_key(in.now.sound, next() % J_COUNT) : next_two() % KEY_LIVE;
    while (!key_repeats(key)) key = (key + 1u) % KEY_LIVE;
    return key;
}
static int loop_of_key_is_there(uint32_t key) { return !of_loop(key) || loop_full(&in.loops.loop[(key - KEY_LOOPS) / OWN_ROOM]); }

static void a_touch(uint32_t key, uint32_t shape, uint32_t size)
{
    int32_t value = (int32_t)(next_two() % (VALUE_TOP + 1u)), by = ((int32_t)next() - 128) * 8;
    for (uint32_t n = 1u + (shape & 63u); n && loop_of_key_is_there(key); n--) {
        hand_turns(&in, key, value);
        turn(size);
        value = shape & 64u && !(n & 7u) ? VALUE_TOP - value : value_fit(value + by);
    }
}

static void a_touch_undone(uint32_t key, uint32_t shape)
{
    if (in.loops.take != NO_PAD || in.loops.stopped || in.loops.changes || in.swapped || lines_find(&in.lines, key) || !loop_of_key_is_there(key) || driver_of(&in, key) == NO_PAD) { a_touch(key, shape, LARGE); return; }
    int32_t was = value_at(&in, key);
    in.hand_key = NO_KEY;
    a_touch(key, shape, LARGE);
    undo(&in);
    if (value_at(&in, key) != was || lines_find(&in.lines, key)) {
        if (getenv("AUDIT_TALKS")) fprintf(stderr, "key %u was %d, is %d, move %d\n", key, was, value_at(&in, key), lines_find(&in.lines, key) != 0);
        KNOWN('u', "one step back takes a whole touch back", 0);
    }
}

static uint32_t shape_of(const line_t *e)
{
    uint32_t sum = e->nodes * 65599u + e->span + (uint32_t)e->live;
    for (uint32_t left = e->nodes, n = e->head; left; left--, n = in.lines.node[n].next) sum = sum_of(sum, in.lines.node[n].at * 16384u + (uint32_t)in.lines.node[n].value);
    return sum;
}
static void a_move_replaced_and_back(uint32_t which, uint32_t shape)
{
    const line_t *e = 0;
    for (uint32_t n = 0; n < LINE_COUNT && !e; n++) { const line_t *at = &in.lines.line[(n + which) % LINE_COUNT]; if (at->state == LINE_ON && !at->taking && at->nodes) e = at; }
    if (!e || in.loops.take != NO_PAD || in.loops.stopped || in.loops.changes || in.swapped) return;
    ticks(TOUCH_MS * 3u);
    if (e->state != LINE_ON) return;
    uint32_t key = e->key, was = shape_of(e), used = in.lines.used;
    in.hand_key = NO_KEY;
    a_touch(key, shape & 15u, STEP);
    undo(&in);
    e = lines_find(&in.lines, key);
    if (used + 700u < LINE_NODES) KNOWN('u', "one step back brings the former move back", e && shape_of(e) == was);
}
static void a_take_with_a_touch(uint32_t pad, uint32_t shape)
{
    if (in.loops.take != NO_PAD || in.loops.stopped || in.half_double) return;
    loops_erase(&in.loops, pad, instrument_tick(&in));
    loops_settle(&in, in.loops.step, 0, 0);
    instrument_pad(&in, pad, 100); ticks(40); instrument_pad(&in, pad, 0);
    instrument_key(&in, 30, 100); ticks(100); instrument_key(&in, 30, 0);
    a_touch(own_key(pad, OWN_SHAPES + (shape & 7u)), shape, LARGE);
    ticks(shape * 8u);
    a_touch(own_key(pad, OWN_SHAPES + (shape & 7u)), shape >> 2, LARGE);
    instrument_pad(&in, pad, 100); ticks(40); instrument_pad(&in, pad, 0);
}

static void a_flat_touch(uint32_t key, uint32_t shape)
{
    button(KNOB_BANK, 1);
    button(FADER_BANK, 1);
    turn(SMALL);
    a_touch(key, shape & 7u, STEP);
    const line_t *e = lines_find(&in.lines, key);
    int flat = !e || !e->nodes;
    button(FADER_BANK, 0);
    button(KNOB_BANK, 0);
    KNOWN('n', "both banks held set the whole loop flat", flat);
}

static const line_t *a_short_move(void)
{
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &in.lines.line[n];
        const loop_t *p = &in.loops.loop[e->pad % LOOP_COUNT];
        if (e->state == LINE_ON && !e->taking && e->nodes && loop_full(p) && (int32_t)(p->origin - instrument_tick(&in)) <= 0 && loop_period(p) <= BINS * BIN && loop_ticks(p, loop_period(p)) <= 8000u && !(in.loops.changes >> e->pad & 1u) && in.loops.take != e->pad) return e;
    }
    return 0;
}
static void each_round_the_same(void)
{
    static int16_t least[BINS], most[BINS];
    if (in.loops.stopped || in.loops.take != NO_PAD) return;
    ticks(TOUCH_MS * 3u);
    const line_t *e = a_short_move();
    if (!e || in.loops.stopped) return;
    const loop_t *p = &in.loops.loop[e->pad];
    uint32_t key = e->key, bins = (loop_period(p) + BIN - 1u) / BIN, turns_a_round = loop_ticks(p, loop_period(p)) / 5u + 2u, wide = (6u << (p->speed > 0 ? p->speed : 0)) * 12u / BIN + 2u;
    for (uint32_t b = 0; b < bins; b++) { least[b] = VALUE_TOP; most[b] = 0; }
    for (uint32_t round = 0; round < 2u; round++) for (uint32_t n = 0; n < turns_a_round; n++) {
        turn(STEP);
        if (e->state != LINE_ON || e->key != key || !e->nodes) return;
        int32_t value = value_at(&in, key), low = VALUE_TOP, high = 0;
        uint32_t bin = loop_position(p, instrument_tick(&in)) % loop_period(p) / BIN;
        if (!round) { if (value < least[bin]) least[bin] = (int16_t)value; if (value > most[bin]) most[bin] = (int16_t)value; continue; }
        for (uint32_t b = 0; b <= 2u * wide; b++) { uint32_t at = (bin + bins * 64u + b - wide) % bins; if (least[at] < low) low = least[at]; if (most[at] > high) high = most[at]; }
        uint32_t here = bin * BIN, reach = (wide + 2u) * BIN;
        for (uint32_t left = e->nodes, n = e->head; left; left--, n = in.lines.node[n].next) {
            uint32_t away = line_since(e, in.lines.node[n].at, here % e->span);
            if (away > reach && e->span - away > reach) continue;
            if (in.lines.node[n].value < low) low = in.lines.node[n].value;
            if (in.lines.node[n].value > high) high = in.lines.node[n].value;
        }
        if ((value < low - 40 || value > high + 40) && getenv("AUDIT_TALKS")) fprintf(stderr, "key %u at %u of %u: %d, the round before %d to %d\n", key, bin * BIN, loop_period(p), value, low, high);
        KNOWN('w', "each round of a move is the same", value >= low - 40 && value <= high + 40);
    }
}

#if WHOLE
static void a_take_thrown_and_back(uint32_t pad, uint32_t shape)
{
    if (in.loops.take != NO_PAD || in.loops.stopped || in.half_double) return;
    loops_erase(&in.loops, pad, instrument_tick(&in));
    loops_settle(&in, in.loops.step, 0, 0);
    instrument_pad(&in, pad, 100); ticks(40); instrument_pad(&in, pad, 0);
    instrument_key(&in, 30, 100); ticks(100); instrument_key(&in, 30, 0);
    ticks(shape * 16u);
    instrument_key(&in, 31, 100); ticks(60); instrument_key(&in, 31, 0);
    ticks(next() * 4u);
    undo(&in);
    ticks(next() * 4u);
    (void)pad_undo(&in, pad);
}
static void a_value_of_one_loop(uint32_t what, uint32_t flat)
{
    uint32_t pad = what & 15u, own = next() % OWN_COUNT, key = own_key(pad, own);
    if (!loop_full(&in.loops.loop[pad])) return;
    hand_moves(&in, key, (int32_t)(next_two() % (VALUE_TOP + 1u)), flat & 1u || !key_repeats(key), 0);
}
#endif

static int moves_session(void)
{
    memset(buttons, 0, sizeof buttons);
    memset(keys, 0, sizeof keys);
    memset(pads, 0, sizeof pads);
    keys[HELD_KEY] = 1;
    memset(stub_chip, 0xFF, sizeof stub_chip);
    places_find(&in.places, &STUB_FLASH);
    for (uint32_t n = 0; from_fuzzer < fuzzer_end && n < MOVES; n++) {
        static const uint8_t HOLD[4] = {NO_HOLD, PARA, SEQ, NO_HOLD};
        uint32_t op = next() % (WHOLE ? 22u : 20u), what = next();
        loops_t *l = &in.loops;
        if (getenv("AUDIT_TALKS")) fprintf(stderr, "%u ms op %u what %u, take %u stopped %u moves %u\n", in.ms, op, what, l->take, l->stopped, in.lines.used);
        switch (op) {
        case 0: case 1: a_touch(any_key(), what, what & 128u ? LARGE : STEP); break;
        case 2: { uint32_t control = next() % CONTROL_COUNT; in.picked = (uint8_t)(what >> 4); for (uint32_t k = 1u + (what & 15u); k; k--) { own_set(&in, HOLD[what & 3u], control, (int32_t)(next_two() % (VALUE_TOP + 1u))); turn(LARGE); } break; }
        case 3: a_touch_undone(any_key(), what); break;
        case 4: a_flat_touch(any_key(), what); break;
        case 5: ticks(what * 32u); break;
        case 6: ticks(what * 4u); break;
        case 7: in.picked = (uint8_t)(what & 15u); loop_set(&in, what & 16u ? K1 : K2, what & 16u ? J_COPY : J_ROOM, place_value(J_COPY, what >> 5)); break;
        case 8: speed_all(&in, in.half_double ? 0 : what & 1u ? 1 : -1); break;
        case 9: instrument_pad(&in, what & 15u, 100); ticks(40); instrument_pad(&in, what & 15u, 0); break;
        case 10: undo(&in); break;
        case 11: (void)pad_undo(&in, what & 15u); break;
        case 12: button(PLAY, 1); turn(SMALL); button(PLAY, 0); break;
        case 13: if (what < 16u) clear_all(&in); else if (what < 160u) { loops_erase(l, what & 15u, instrument_tick(&in)); loops_settle(&in, l->step, 0, 0); } else loops_top(l, instrument_tick(&in)); break;
        case 14: in.now.sound = (uint8_t)(what % SOUND_DRUMS); if (what & 32u) value_to(&in, KEY_AUTOMATION, !in.automation); break;
        case 15: { uint32_t k = what % KEY_COUNT; if (k != HELD_KEY) { keys[k] ^= 1u; instrument_key(&in, k, keys[k] ? 100 : 0); } break; }
        case 18: a_move_replaced_and_back(what, next()); break;
        case 19: a_take_with_a_touch(what & 15u, next()); break;
#if WHOLE
        case 16: case 17: loads_whole(); break;
        case 20: a_take_thrown_and_back(what & 15u, next()); break;
        case 21: a_value_of_one_loop(what, next()); break;
#else
        case 16: each_round_the_same(); break;
        case 17: in_range(); if (!set_aside && !comes_back()) KNOWN0('f', "a set just written comes back as it was", 0); if (!set_aside && !moves_back) KNOWN0('m', "the moves of a set just written come back as they were", 0); break;
#endif
        }
        turn(SMALL);
        if (set_aside) return 0;
    }
    if (in.half_double) speed_all(&in, 0);
#if WHOLE
    if (in.loops.take != NO_PAD) (void)take_ends(&in);
    loads_whole();
    return 0;
#endif
    in_range();
    if (set_aside) return 0;
    moves_back = 1;
    if (!comes_back()) KNOWN0('f', "a set just written comes back as it was", 0);
    if (!moves_back) KNOWN0('m', "the moves of a set just written come back as they were", 0);
    each_round_the_same();
    if (set_aside) return 0;
    hands_off();
    silence();
    return 0;
}
