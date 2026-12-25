/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

enum { SEEN_NONE, SEEN_MOVE, SEEN_FLAT, SEEN_POINTS = 32, SEEN_PLACES = 1024 };
typedef struct { int32_t value[SEEN_POINTS]; uint32_t place, from, written; uint8_t kind, writing, pad; } line_view_t;

static int line_shown(const instrument_t *i, uint32_t hold, uint32_t control, line_view_t *to)
{
    what_t w = what_at(i, hold, control);
    uint32_t key = key_of(i, &w, control);
    *to = (line_view_t){.pad = NO_PAD};
    if (key == NO_KEY || !key_repeats(key)) return SEEN_NONE;
    for (const line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) {
        if (e->state != LINE_ON || e->key != key) continue;
        line_t seen = *e;
        if (seen.state != LINE_ON || seen.key != key || seen.pad >= LOOP_COUNT) return SEEN_NONE;
        const loop_t p = i->loops.loop[seen.pad];
        to->pad = seen.pad;
        to->writing = seen.touched == HAND_WRITES;
        to->kind = line_runs(&seen) && seen.span && seen.head < LINE_NODES && seen.tail < LINE_NODES ? SEEN_MOVE : SEEN_FLAT;
        if (to->kind == SEEN_FLAT) { for (uint32_t n = 0; n < SEEN_POINTS; n++) to->value[n] = seen.live; return SEEN_FLAT; }
        uint32_t span = seen.taking ? instrument_tick(i) - p.origin + 1u : loop_full(&p) ? loop_period(&p) : seen.span;
        if (span > LONGEST) span = LONGEST;
        uint8_t touched = seen.touched;
        seen.touched = 0;
        for (uint32_t n = 0; n < SEEN_POINTS; n++) to->value[n] = line_value(&i->lines, &seen, span * n / SEEN_POINTS);
        seen.touched = touched;
        to->place = (seen.taking ? span - 1u : loop_position(&p, instrument_tick(i)) % span) * SEEN_PLACES / span;
        uint32_t from = seen.from % span, written = line_since(&seen, seen.at, seen.from) + 1u;
        to->from = from * SEEN_POINTS / span;
        to->written = touched && !seen.full && written < span ? (written * SEEN_POINTS + span - 1u) / span : (uint32_t)SEEN_POINTS;
        return SEEN_MOVE;
    }
    return SEEN_NONE;
}

#define SEEN_STRIP 1
static uint32_t strip_now(const instrument_t *i) { uint32_t pad = pad_in_hand(i); return controls_hold(&i->controls) == NO_HOLD ? pad : (uint32_t)NOBODY; }
static uint32_t strip_beside(const instrument_t *i, uint32_t touched) { return touched < CONTROL_KNOBS && knob_turns(i, touched) && i->knobs_keep >> touched & 1u ? (uint32_t)NOBODY : strip_now(i); }
static uint32_t strip_works(void) { return 255u; }
static int32_t strip_value(const instrument_t *i, uint32_t pad, uint32_t knob) { return i->loops.loop[pad % LOOP_COUNT].own[knob & 7u]; }
static uint32_t volume_effect(const instrument_t *i, uint32_t of, uint32_t shape) { return (uint32_t)(of < LOOP_COUNT ? i->loops.loop[of].own[OWN_SHAPES + shape % SND_SHAPES] : i->shape[shape % SND_SHAPES]) >> 4; }
static uint32_t automation_now(const instrument_t *i) { return controls_hold(&i->controls) == FADER_BANK && held_pads(i) ? 1u : i->automation ? 2u : 0u; }
static int returns_now(const instrument_t *i, uint32_t hold, uint32_t control, int32_t *rests)
{
    what_t w = what_at(i, hold, control);
    uint32_t key = key_of(i, &w, control);
    *rests = 0;
    for (uint32_t n = 0; w.kind == WHAT_VALUE && n < BRIEF_COUNT; n++) if (i->brief[n].key == key) { *rests = i->brief[n].was; return 1; }
    return 0;
}

#define SEEN_PATCHES 1
static uint32_t patch_number(const instrument_t *i)
{
    int far = mc_there(i) && mc_side(i), kits = patch_page(i) == PATCHES_KITS;
    if (far) return kits ? i->far.kit_number : i->far.sound_number;
    return (uint32_t)(kits ? i->now.value[0][J_KIT] : i->now.value[i->now.sound % SOUND_DRUMS][J_SOUND]);
}
static uint32_t kit_now(const instrument_t *i) { return set_kit(&i->now); }
static int patches_shown(const instrument_t *i) { return controls_hold(&i->controls) == PATCH && (i->ms - i->controls.since[PATCH] >= SHOWN_MS || (i->controls.used >> PATCH & 1u)); }
