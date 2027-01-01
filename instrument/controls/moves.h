/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

static const uint8_t OWN_JOB[OWN_COUNT] = {J_LOOP_LEVEL, J_LOOP_FILTER, J_LOOP_DELAY, J_LOOP_REVERB, J_TRANSPOSE, J_LOOP_DECAY, J_LOOP_DRIVE, J_START, J_PUMP, J_GATE, J_OFFBEAT, J_GALLOP, J_TREMOLO, J_SHORTEN, J_SWELL, J_DROPS, J_LOOP_SPEED, J_NOTE_LENGTH, J_QUANTISE, J_SWING};
_Static_assert((int)J_IN_SET <= (int)JOB_ROOM && (int)KEPT_STEPS == (int)JOB_ROOM && (int)KEPT_COUNT == (int)JOB_ROOM + 1 && (int)J_DROPS == (int)J_COUNT - 1 && (int)OWN_COUNT <= (int)OWN_ROOM && (int)J_DROPS - (int)J_PUMP == 7 && (int)SND_SHAPES == 8, "each value has a key of its own");


_Static_assert((int)KEY_AUTOMATION < (int)LINE_KEYS, "each key has its bit");
static const uint8_t RIG_OWN[OWN_START] = {[OWN_FILTER] = SND_OWN_FILTER + 1, [OWN_DELAY] = SND_OWN_DELAY + 1, [OWN_REVERB] = SND_OWN_REVERB + 1, [OWN_DECAY] = SND_OWN_DECAY + 1, [OWN_DRIVE] = SND_OWN_DRIVE + 1};

static uint32_t own_key(uint32_t pad, uint32_t own) { return KEY_LOOPS + pad * OWN_ROOM + own; }
static uint32_t sound_key(uint32_t sound, uint32_t job) { return slot_of(job, sound) * JOB_ROOM + job; }
static uint32_t own_of(uint32_t job) { uint32_t own = 0; while (own < OWN_COUNT && OWN_JOB[own] != job) own++; return own; }
static int of_loop(uint32_t key) { return key >= KEY_LOOPS && key < KEY_LIVE; }
static uint32_t job_of_key(uint32_t key) { return key < KEY_DRUMS ? key % JOB_ROOM : of_loop(key) && (key - KEY_LOOPS) % OWN_ROOM < OWN_COUNT ? OWN_JOB[(key - KEY_LOOPS) % OWN_ROOM] : (uint32_t)J_NONE; }

static int key_repeats(uint32_t key)
{
    if (key < KEY_DRUMS) return key % JOB_ROOM < J_COUNT && JOB[key % JOB_ROOM].repeats && JOB[key % JOB_ROOM].scope == PER_SOUND;
    if (key < KEY_LOOPS) { uint32_t control = (key - KEY_DRUMS) % CONTROL_COUNT; return (control >= K4 && control <= K8) || control >= F3; }
    return of_loop(key) && (key - KEY_LOOPS) % OWN_ROOM < OWN_COUNT && JOB[OWN_JOB[(key - KEY_LOOPS) % OWN_ROOM]].repeats;
}

static int key_known(uint32_t key)
{
    if (key < KEY_DRUMS) return key % JOB_ROOM < J_IN_SET;
    return key < KEY_LOOPS || (of_loop(key) && (key - KEY_LOOPS) % OWN_ROOM < OWN_COUNT);
}

static int loop_sings(const loops_t *l, uint32_t pad) { return l->loop[pad].chain != NO_CHAIN && l->chain[l->loop[pad].chain].parts & ~(1u << DRUM_PART) & 0xFFu; }
static uint32_t start_steps(const loop_t *p) { uint32_t steps = loop_period(p) / TICKS_A_STEP; return steps ? steps : 1u; }

static void loop_derives(loop_t *p, uint32_t own)
{
    int32_t value = p->own[own], place = JOB[OWN_JOB[own]].places ? (int32_t)job_place(OWN_JOB[own], value) : 0;
    switch (own) {
    case OWN_PITCH: p->transpose = (int8_t)(place - 24); return;
    case OWN_START: p->start = (uint16_t)((uint32_t)place % start_steps(p) * TICKS_A_STEP); return;
    case OWN_NOTE_LENGTH: p->note_length = (uint16_t)(256.0f * snd_pow2(3.0f * snd_two_sided(value)) + 0.5f); return;
    case OWN_QUANTISE: p->quantise = value == VALUE_MIDDLE ? NATURAL : (uint8_t)(value * 128 / VALUE_TOP); return;
    case OWN_SWING: p->swing = (uint8_t)(value * 120 / VALUE_TOP); return;
    default: return;
    }
}

static void loop_paces(loops_t *l, uint32_t pad, int32_t value) { l->pace[pad] = (int8_t)((int32_t)job_place(J_LOOP_SPEED, value) - 2); }

static void own_put(instrument_t *i, uint32_t pad, uint32_t own, int32_t value)
{
    loops_t *l = &i->loops;
    loop_t *p = &l->loop[pad];
    if (p->state == LOOP_EMPTY) return;
    if (value < 0) value = 0;
    if (value > VALUE_TOP) value = VALUE_TOP;
    uint32_t start = p->start, quantise = p->quantise, swing = p->swing;
    p->own[own] = (int16_t)value;
    loop_derives(p, own);
    if (l->changes >> pad & 1u && own != OWN_SPEED) { l->coming[pad].own[own] = (int16_t)value; loop_derives(&l->coming[pad], own); }
    if (own == OWN_SPEED) loop_paces(l, pad, value);
    if (own < OWN_START && RIG_OWN[own]) snd_rig_own(i->rig, pad, RIG_OWN[own] - 1u, value);
    if (own == OWN_LEVEL) snd_rig_level(i->rig, pad, value);
    if (own >= OWN_SHAPES && own < OWN_SHAPES + SND_SHAPES) snd_rig_shape(i->rig, pad, own - OWN_SHAPES, value);
    if (start != p->start || quantise != p->quantise || swing != p->swing) loop_shifts(l, pad, instrument_tick(i));
}

static void live_shapes(instrument_t *i)
{
    i->shaped = (uint8_t)(i->automation ? i->now.sound + 1u : 0u);
    for (uint32_t s = 0; s < SOUND_COUNT; s++) for (uint32_t k = 0; k < SND_SHAPES; k++) snd_rig_shape(i->rig, SND_SHAPED_LOOPS + s, k, i->shaped == s + 1u ? i->shape[k] : 0);
}

static int32_t value_at(const instrument_t *i, uint32_t key)
{
    if (key < KEY_DRUMS) return i->now.value[key / JOB_ROOM][key % JOB_ROOM];
    if (key < KEY_LOOPS) return i->now.drum[(key - KEY_DRUMS) / CONTROL_COUNT][(key - KEY_DRUMS) % CONTROL_COUNT];
    if (key < KEY_LIVE) return i->loops.loop[(key - KEY_LOOPS) / OWN_ROOM].own[(key - KEY_LOOPS) % OWN_ROOM];
    return key == KEY_AUTOMATION ? i->automation : i->shape[key - KEY_LIVE];
}

static brief_t *brief_of(instrument_t *i, uint32_t key)
{
    for (uint32_t n = 0; i->briefs && key != NO_KEY && n < BRIEF_COUNT; n++) if (i->brief[n].key == key) return &i->brief[n];
    return 0;
}

static void value_to(instrument_t *i, uint32_t key, int32_t value)
{
    brief_t *brief = brief_of(i, key);
    if (brief) { brief->was = (int16_t)value; return; }
    if (key < KEY_DRUMS) value_put(i, key / JOB_ROOM, key % JOB_ROOM, value);
    else if (key < KEY_LOOPS) {
        uint32_t drum = (key - KEY_DRUMS) / CONTROL_COUNT, control = (key - KEY_DRUMS) % CONTROL_COUNT;
        if (i->now.drum[drum][control] == value) return;
        i->now.drum[drum][control] = (int16_t)value;
        rig_drum(i->rig, &i->now, drum, control);
    } else if (key < KEY_LIVE) {
        if (value_at(i, key) != value) own_put(i, (key - KEY_LOOPS) / OWN_ROOM, (key - KEY_LOOPS) % OWN_ROOM, value);
    } else if (key >= KEY_MACRO) {
        for (uint32_t n = 0; n < MACROS; n++) if (i->macro[n] == (uint16_t)value) i->macro[n] = 0;
        i->macro[key - KEY_MACRO] = (uint16_t)value;
    } else {
        if (key == KEY_AUTOMATION) i->automation = (uint8_t)value; else i->shape[key - KEY_LIVE] = (int16_t)value;
        live_shapes(i);
    }
}

static void brief_settles(instrument_t *i, brief_t *b)
{
    if (!b) return;
    uint32_t key = b->key;
    b->key = NO_KEY;
    i->briefs--;
    value_to(i, key, b->was);
}

static void briefs_settle(instrument_t *i) { for (uint32_t n = 0; i->briefs && n < BRIEF_COUNT; n++) if (i->brief[n].key != NO_KEY) brief_settles(i, &i->brief[n]); }

static void brief_puts(instrument_t *i, uint32_t hold, uint32_t sound, uint32_t job, int32_t value)
{
    uint32_t key = sound_key(sound, job);
    brief_t *b = brief_of(i, key);
    for (uint32_t n = 0; !b && n < BRIEF_COUNT; n++) if (i->brief[n].key == NO_KEY) { b = &i->brief[n]; *b = (brief_t){.key = (uint16_t)key, .was = (int16_t)value_at(i, key)}; i->briefs++; }
    if (!b) return;
    b->hold = (uint8_t)hold;
    b->left = 0;
    value_put(i, sound, job, value < 0 ? 0 : value > VALUE_TOP ? VALUE_TOP : value);
}

static void brief_sets(instrument_t *i, uint32_t hold, uint32_t control, const what_t *w, int32_t value)
{
    int32_t by = value - i->now.value[slot_of(w->job, w->sound)][w->job];
    int all = hold == GLOBE && control < CONTROL_KNOBS;
    for (uint32_t s = all ? 0u : w->sound; s < (all ? (uint32_t)SOUND_DRUMS : w->sound + 1u); s++) brief_puts(i, hold, s, w->job, i->now.value[slot_of(w->job, s)][w->job] + by);
}

static void briefs_go(instrument_t *i, uint32_t hold)
{
    for (uint32_t n = 0; i->briefs && n < BRIEF_COUNT; n++) {
        brief_t *b = &i->brief[n];
        if (b->key == NO_KEY || b->hold != hold || b->left) continue;
        if (JOB[job_of_key(b->key)].places) { brief_settles(i, b); continue; }
        b->from = (int16_t)value_at(i, b->key);
        b->left = TICKS_A_STEP;
    }
}

static void briefs_run(instrument_t *i, uint32_t ticks)
{
    for (uint32_t n = 0; i->briefs && n < BRIEF_COUNT; n++) {
        brief_t *b = &i->brief[n];
        if (b->key == NO_KEY || !b->left) continue;
        if (b->left <= ticks) { brief_settles(i, b); continue; }
        b->left = (uint16_t)(b->left - ticks);
        if (((n + i->moves_turn) & 3u) == 0u) value_put(i, b->key / JOB_ROOM, b->key % JOB_ROOM, b->was + (b->from - b->was) * (int32_t)b->left / TICKS_A_STEP);
    }
}

static int32_t value_rests(const instrument_t *i, uint32_t key)
{
    static const loop_t PLAIN = LOOP_PLAIN;
    if (key < KEY_DRUMS) return set_base(&i->now, key / JOB_ROOM, key % JOB_ROOM);
    if (key < KEY_LOOPS) return drum_base(&i->now, (key - KEY_DRUMS) / CONTROL_COUNT, (key - KEY_DRUMS) % CONTROL_COUNT);
    return key < KEY_LIVE ? PLAIN.own[(key - KEY_LOOPS) % OWN_ROOM] : 0;
}

static void change_keep(instrument_t *i, uint32_t key, uint32_t pad, int32_t before)
{
    if (i->changes == CHANGE_COUNT) memmove(i->change, i->change + 1, --i->changes * sizeof i->change[0]);
    i->change[i->changes++] = (change_t){(uint16_t)key, i->loops.step, (int16_t)before, (uint8_t)pad};
}

static int changes_newest(const instrument_t *i, uint32_t pad, uint32_t *step)
{
    for (uint32_t n = i->changes; n--;) if (pad == NO_PAD || i->change[n].pad == pad) { *step = i->change[n].step; return 1; }
    return 0;
}

SND_RARE static uint32_t changes_undo(instrument_t *i, uint32_t step, uint32_t pad)
{
    uint32_t done = 0, kept = 0;
    for (uint32_t n = i->changes; n--;) if (i->change[n].step == (uint16_t)step && (pad == NO_PAD || i->change[n].pad == pad)) { value_to(i, i->change[n].key, i->change[n].before); done |= i->change[n].pad < LOOP_COUNT ? 1u << i->change[n].pad : 0u; i->change[n].key = NO_KEY; }
    for (uint32_t n = 0; n < i->changes; n++) if (i->change[n].key != NO_KEY) i->change[kept++] = i->change[n];
    i->changes = (uint8_t)kept;
    return done;
}

static void line_leaves(instrument_t *i, line_t *e, uint32_t step)
{
    if (!of_loop(e->key) || loop_full(&i->loops.loop[e->pad])) value_to(i, e->key, e->before);
    line_sleeps(e, step);
}

static void lines_leave(instrument_t *i, uint32_t step, uint32_t keys_to)
{
    for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && e->key < keys_to) line_leaves(i, e, step);
}

static void take_shapes(instrument_t *i, uint32_t pad)
{
    if (!i->automation) return;
    for (uint32_t k = 0; k < SND_SHAPES; k++) if (!lines_find(&i->lines, own_key(pad, OWN_SHAPES + k))) i->loops.loop[pad].own[OWN_SHAPES + k] = i->shape[k];
    snd_rig_shape_hand(i->rig, SND_SHAPED_LOOPS + i->now.sound, pad, (uint32_t)(((int32_t)(i->loops.loop[pad].origin - i->loops.top) % (int32_t)SND_SHAPE_ROUND + (int32_t)SND_SHAPE_ROUND) % (int32_t)SND_SHAPE_ROUND));
}

SND_RARE static void loops_settle(instrument_t *i, uint32_t step, uint32_t since, int stretches)
{
    loops_t *l = &i->loops;
    for (line_t *e = i->lines.line; l->fresh && e < i->lines.line + LINE_COUNT; e++) {
        if (e->state != LINE_ON || !(l->fresh >> e->pad & 1u)) continue;
        const loop_t *p = &l->loop[e->pad];
        if (p->state == LOOP_EMPTY) line_leaves(i, e, step);
        else if (loop_full(p) && e->taking) { line_fits(&i->lines, e, loop_period(p), since ? since : loop_period(p), stretches); e->loop_born = p->born; }
    }
    for (uint32_t pad = 0; l->fresh; pad++) {
        if (!(l->fresh >> pad & 1u)) continue;
        l->fresh &= (uint16_t)~(1u << pad);
        const loop_t *p = &l->loop[pad];
        int full = loop_full(p);
        if (full && i->took == pad + 1u) take_shapes(i, pad);
        for (uint32_t k = 0; k < SND_SHAPES; k++) snd_rig_shape(i->rig, pad, k, full ? p->own[OWN_SHAPES + k] : 0);
        for (uint32_t own = 0; own < OWN_START; own++) if (RIG_OWN[own]) snd_rig_own(i->rig, pad, RIG_OWN[own] - 1u, full ? p->own[own] : value_rests(i, own_key(pad, own)));
        snd_rig_level(i->rig, pad, full ? p->own[OWN_LEVEL] : OWN_NO_GAIN);
        if (i->took == pad + 1u) i->took = 0;
    }
}

SND_RARE static void steps_back(instrument_t *i, uint32_t step, uint32_t pads)
{
    uint32_t running = lines_step_back(&i->lines, step, pads), empty = 0;
    loops_settle(i, step, 0, 0);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) empty |= (uint32_t)(i->loops.loop[pad].state == LOOP_EMPTY) << pad;
    if (running & empty) for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && i->loops.loop[e->pad].state == LOOP_EMPTY) line_leaves(i, e, step);
    for (line_t *e = i->lines.line; i->loops.stopped && e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && e->gone == (uint16_t)step && pads >> e->pad % 32u & 1u) value_to(i, e->key, e->out);
}

static int loop_has(const loops_t *l, uint32_t pad, uint32_t part, uint32_t drum)
{
    uint32_t chain = l->loop[pad].chain, steps = NOTE_COUNT;
    if (chain == NO_CHAIN || !(l->chain[chain].parts >> part & 1u)) return 0;
    for (uint32_t n = drum == NOBODY ? NO_NOTE : l->chain[chain].head; n != NO_NOTE && steps--; n = l->note[n].next) if (l->note[n].part == DRUM_PART && l->note[n].note == drum) return 1;
    return drum == NOBODY;
}

static uint32_t driver_of(const instrument_t *i, uint32_t key)
{
    const loops_t *l = &i->loops;
    uint32_t now = instrument_tick(i), best = NO_PAD, take = l->take != NO_PAD && l->loop[l->take].state != LOOP_WAITING ? l->take : (uint32_t)NO_PAD;
    if (of_loop(key)) { uint32_t pad = (key - KEY_LOOPS) / OWN_ROOM; return pad == take || (loop_full(&l->loop[pad]) && (int32_t)(l->loop[pad].origin - now) <= 0) ? pad : (uint32_t)NO_PAD; }
    if (key >= KEY_LOOPS) return NO_PAD;
    uint32_t part = key < KEY_DRUMS ? key / JOB_ROOM : (uint32_t)DRUM_PART, drum = key < KEY_DRUMS ? (uint32_t)NOBODY : (key - KEY_DRUMS) / CONTROL_COUNT;
    if (take != NO_PAD && loop_has(l, take, part, drum)) return take;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &l->loop[pad];
        if (loop_sounds(p) && (int32_t)(p->origin - now) <= 0 && loop_has(l, pad, part, drum) && (best == NO_PAD || (int16_t)(p->born - l->loop[best].born) >= 0)) best = pad;
    }
    return best == NO_PAD ? take : best;
}

static uint32_t line_place(const instrument_t *i, const line_t *e, uint32_t now)
{
    const loop_t *p = &i->loops.loop[e->pad];
    return e->taking ? now - p->origin : loop_position(p, now) % loop_period(p);
}

SND_RARE static void speed_flat(instrument_t *i, uint32_t pad, int32_t value)
{
    loops_t *l = &i->loops;
    line_t *e = lines_find(&i->lines, own_key(pad, OWN_SPEED));
    if (e) { value_to(i, e->key, e->before); l->paced &= (uint16_t)~(1u << pad); i->speeds &= (uint16_t)~(1u << pad); }
    loop_t to = loop_wanted(l, pad);
    if (e && l->changes >> pad & 1u) { l->step++; back_keep(l, pad, 0); }
    to.speed = (int8_t)((int32_t)job_place(J_LOOP_SPEED, value) - 2);
    to.own[OWN_SPEED] = (int16_t)place_value(J_LOOP_SPEED, (uint32_t)(to.speed + 2));
    to.held = 0;
    loop_change(l, pad, to);
    if (e) line_sleeps(e, l->step);
}

SND_RARE static void hand_moves(instrument_t *i, uint32_t key, int32_t value, int flat, int again)
{
    lines_t *l = &i->lines;
    line_t *e = lines_find(l, key);
    uint32_t pad = i->loops.stopped ? (uint32_t)NO_PAD : driver_of(i, key);
    int32_t before = value_at(i, key);
    if (i->loops.stopped) { flat = 1; pad = of_loop(key) ? (key - KEY_LOOPS) / OWN_ROOM : e ? e->pad : (uint32_t)NO_PAD; }
    if (of_loop(key) && (key - KEY_LOOPS) % OWN_ROOM == OWN_SPEED && (flat || pad == NO_PAD)) { speed_flat(i, (key - KEY_LOOPS) / OWN_ROOM, value); return; }
    if (e && e->touched && e->pad == pad && flat == !line_runs(e)) {
        e->live = (int16_t)value;
        e->touched = HAND_WRITES;
        e->touched_ms = i->ms;
        value_to(i, key, value);
        return;
    }
    if (pad == NO_PAD && !e && !of_loop(key)) { value_to(i, key, value); return; }
    if (!again) i->loops.step++;
    const change_t *top = i->changes ? &i->change[i->changes - 1u] : 0;
    if (!top || top->key != key || top->step != i->loops.step) change_keep(i, key, pad == NO_PAD && e ? e->pad : pad, before);
    if (pad == NO_PAD) { if (e) line_sleeps(e, i->loops.step); value_to(i, key, value); return; }
    e = lines_begin(l, key, pad, value, before, i->loops.step);
    if (e) {
        const loop_t *p = &i->loops.loop[pad];
        uint32_t now = instrument_tick(i);
        e->touched_ms = i->ms;
        e->out = (int16_t)value;
        e->taking = p->state == LOOP_RECORDING;
        e->loop_born = p->born;
        e->steps = JOB[job_of_key(key)].places != 0;
        if (!flat && !line_moves(l, e, e->taking ? (uint32_t)LONGEST : loop_period(p), line_place(i, e, now), value)) says(i, SAYS_FLAT, pad);
    } else if (!flat) says(i, SAYS_FLAT, pad);
    value_to(i, key, value);
}

static int same_hand(instrument_t *i, uint32_t key)
{
    int same = i->hand_key == key && i->ms - i->hand_ms < TOUCH_MS && i->hand_step == i->loops.step;
    i->hand_key = (uint16_t)key;
    i->hand_ms = i->ms;
    return same;
}

static void hand_turns(instrument_t *i, uint32_t key, int32_t value)
{
    int again = same_hand(i, key);
    hand_moves(i, key, value, controls_pair(&i->controls), again);
    i->hand_step = i->loops.step;
}

static uint32_t line_same_for(const lines_t *l, const line_t *e, uint32_t n, uint32_t place)
{
    uint32_t b = l->node[n].next, left = line_since(e, e->from, place);
    if (!left) left = e->span;
    if (b >= LINE_NODES) return left;
    uint32_t until = line_since(e, l->node[b].at, place), wide = line_since(e, l->node[b].at, l->node[n].at);
    int32_t by = l->node[b].value - l->node[n].value;
    if (by < 0) by = -by;
    if (!e->steps && by) { uint32_t same = LINE_FINE * wide / (uint32_t)by; if (same < until) until = same; }
    return until < left ? until : left;
}

static int line_rests(const instrument_t *i, const line_t *e, uint32_t ticks)
{
    if (!line_runs(e)) return !e->touched && value_at(i, e->key) == e->live;
    return !e->touched && !e->slide && !e->taking && e->rests && ticks < e->span && line_since(e, ticks, e->read_at) < e->rests && value_at(i, e->key) == e->out;
}

static void line_reads(instrument_t *i, line_t *e, uint32_t ticks, uint32_t block)
{
    e->rests = 0;
    int32_t value = e->live;
    uint32_t place = !line_runs(e) || ticks < e->span ? ticks : ticks % e->span;
    if (line_runs(e)) {
        uint32_t n = line_node_at(&i->lines, e, place);
        e->reads = (uint16_t)n;
        value = line_between(&i->lines, e, n, i->lines.node[n].next, place);
        e->rests = (uint16_t)line_same_for(&i->lines, e, n, place);
        e->read_at = (uint16_t)place;
    }
    if (line_runs(e) && !e->steps) {
        uint32_t passed = line_since(e, place, e->from);
        uint32_t went = (uint8_t)(i->moves_turn - e->seen);
        if (passed < e->passed && e->passed - passed > SEAM_TICKS) { e->slide = value == e->out ? 0u : SLIDE_BLOCKS; went = 1u + ticks_at(i->loops.loop[e->pad].speed, passed) / (block + 1u); }
        e->passed = (uint16_t)passed;
        if (went < e->slide) { value = e->out + (value - e->out) * (int32_t)went / e->slide; e->slide = (uint8_t)(e->slide - went); }
        else e->slide = 0;
    }
    e->seen = (uint8_t)i->moves_turn;
    e->out = (int16_t)value;
    value_to(i, e->key, value);
}

SND_RARE static void moves_wake(instrument_t *i)
{
    i->moves_bpm = i->beat.bpm;
    for (uint32_t n = 0; n < LINE_COUNT; n++) i->lines.line[n].due = (uint16_t)i->moves_turn;
}

static void moves_resume(instrument_t *i)
{
    i->speeds = i->speeds_seen = 0;
    i->moves_at = 0;
    i->loops.paced = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        line_t *e = &i->lines.line[n];
        if (e->state != LINE_ON) continue;
        e->passed = e->seen = e->slide = e->rests = e->read_at = 0;
        e->due = (uint16_t)i->moves_turn;
        e->reads = e->base = NO_NODE;
        e->out = e->live;
    }
}

static void moves_begin(instrument_t *i, uint32_t ticks)
{
    briefs_run(i, ticks);
    loops_t *l = &i->loops;
    i->moves_turn++;
    if (l->take != NO_PAD && l->loop[l->take].state == LOOP_RECORDING) i->took = (uint8_t)(l->take + 1u);
    uint32_t scene = l->top ^ (uint32_t)l->step << 1 ^ l->stopped;
    uint32_t faster = i->beat.bpm > i->moves_bpm ? i->beat.bpm - i->moves_bpm : i->moves_bpm - i->beat.bpm;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) scene = scene * 5u + (uint32_t)(int32_t)l->loop[pad].speed;
    if (l->fresh || scene != i->moves_scene || faster > i->moves_bpm / 16u) moves_wake(i);
    i->moves_scene = scene;
    if (l->fresh) loops_settle(i, l->step, 0, 0);
    if (i->shaped != (i->automation ? i->now.sound + 1u : 0u)) live_shapes(i);
}

static int line_of_notes(uint32_t own) { return own == OWN_PITCH || own == OWN_START || (own >= OWN_SPEED && own < OWN_COUNT); }

static void line_sleeps_on(const instrument_t *i, line_t *e, uint32_t inside, int32_t speed, uint32_t ticks)
{
    uint32_t blocks = ticks_at(speed, inside) / (ticks + 1u);
    e->due = (uint16_t)(i->moves_turn + (blocks < MOVES_REST ? blocks : (uint32_t)MOVES_REST));
}

static uint32_t moves_read(instrument_t *i, uint32_t from, uint32_t to, uint32_t room)
{
    loops_t *l = &i->loops;
    uint32_t paced = 0, known = 0, place[LOOP_COUNT], turns = LINE_COUNT / 4u, n = i->moves_at;
    uint32_t half = room < ROOM_TO_SPARE, walk = half ? WALK_COSTS : 2u * WALK_COSTS;
    room = room > walk ? room - walk : 0u;
    for (uint32_t left = half ? LINE_COUNT / 2u : LINE_COUNT; left && turns && room >= MOVE_COSTS; left--, n++) {
        if (n >= LINE_COUNT) { n = 0; i->speeds = i->speeds_seen; i->speeds_seen = 0; }
        line_t *e = &i->lines.line[n];
        if (e->state != LINE_ON) continue;
        uint32_t own = of_loop(e->key) ? ((uint32_t)e->key - KEY_LOOPS) % OWN_ROOM : (uint32_t)OWN_COUNT;
        const loop_t *p = &l->loop[e->pad];
        if (own == OWN_SPEED) { i->speeds_seen |= (uint16_t)(1u << e->pad); i->speeds |= (uint16_t)(1u << e->pad); }
        if (!e->touched && (uint16_t)(e->due - i->moves_turn - 1u) < MOVES_REST) continue;
        turns--;
        int goes = !l->stopped && (e->taking || loop_full(p)) && (int32_t)(p->origin - to) <= 0;
        if (e->touched) e->touched = i->ms - e->touched_ms >= TOUCH_MS ? HAND_OFF : i->ms - e->touched_ms >= HAND_MS ? HAND_RESTS : HAND_WRITES;
        if (l->stopped && line_of_notes(own) && loop_full(p) && !e->taking && e->touched != HAND_WRITES) { room -= MOVE_COSTS; line_reads(i, e, loop_position_from_top(l, p), to - from); continue; }
        if (!goes) { e->due = (uint16_t)(i->moves_turn + 1u); continue; }
        if (!e->taking && !(known >> e->pad & 1u)) { known |= 1u << e->pad; place[e->pad] = line_place(i, e, to); }
        uint32_t ticks = e->taking ? line_place(i, e, to) : place[e->pad];
        if (line_rests(i, e, ticks)) { room -= REST_COSTS; line_sleeps_on(i, e, line_runs(e) ? e->rests - line_since(e, ticks, e->read_at) : LONGEST, p->speed, to - from); continue; }
        room -= MOVE_COSTS;
        if (e->touched == HAND_WRITES) {
            if (!line_goes_on(&i->lines, e, ticks)) says(i, SAYS_FLAT, e->pad);
            e->out = e->live;
            if (line_runs(e)) e->passed = (uint16_t)line_since(e, ticks % e->span, e->from);
        } else {
            line_reads(i, e, ticks, to - from);
            line_sleeps_on(i, e, e->slide ? 0u : line_runs(e) ? e->rests : (uint32_t)LONGEST, p->speed, to - from);
        }
    }
    i->moves_at = (uint8_t)n;
    for (uint32_t pads = l->stopped ? 0u : i->speeds; pads; pads &= pads - 1u) {
        uint32_t pad = (uint32_t)__builtin_ctz(pads);
        const loop_t *p = &l->loop[pad];
        if ((loop_full(p) || l->take == pad) && (int32_t)(p->origin - to) <= 0) paced |= 1u << pad;
    }
    l->paced = (uint16_t)paced;
    return room;
}

static uint32_t shapes_go(instrument_t *i, uint32_t from, uint32_t to, uint32_t room)
{
    const snd_shapes_t *shapes = &i->rig->shapes;
    uint32_t used = shapes->used, late = i->shapes_late, every = (uint32_t)__builtin_popcount(used) > SHAPES_AT_ONCE ? 2u : 1u, turn = i->moves_turn;
    i->shapes_late = 0;
    for (; used; used &= used - 1u) {
        uint32_t slot = (uint32_t)__builtin_ctz(used), its = every == 1u || (turn++ & 1u), costs = SHAPE_COSTS + CURVE_COSTS * (uint32_t)__builtin_popcount(shapes->open[slot]);
        if (!its && !(late >> slot & 1u)) continue;
        if (room < costs) { i->shapes_late |= 1u << slot; continue; }
        room -= costs;
        uint32_t blocks = its ? every : 1u;
        const loop_t *p = slot < LOOP_COUNT ? &i->loops.loop[slot] : 0;
        if (p && loop_full(p)) {
            uint32_t period = loop_period(p), at = (int32_t)(p->origin - to) > 0 ? 0u : loop_position(p, to) % period;
            snd_rig_shape_goes(i->rig, slot, (float)at, (float)period, (float)(to - from) * (p->speed >= 0 ? (float)(1u << p->speed) : 1.0f / (float)(1u << -p->speed)), blocks);
        } else snd_rig_shape_goes(i->rig, slot, p ? 0.0f : (float)((to - i->loops.top) % SND_SHAPE_ROUND), (float)SND_SHAPE_ROUND, (float)(to - from), blocks);
    }
    snd_rig_shapes_glide(i->rig);
    return room;
}
