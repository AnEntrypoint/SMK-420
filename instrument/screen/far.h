/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "live.h"

enum { FAR_LOOPS = 20, FAR_NUMBERS = 50, FAR_DIALS = 11, FAR_NAMES = 3, FAR_GROUPS = 4, FAR_HEAD = 6 };
enum {
    FAR_ANNOUNCE = 0x01, FAR_BYE = 0x0F, FAR_TIME = 0x10, FAR_LOOP = 0x11, FAR_NAME = 0x12, FAR_VALUES = 0x13, FAR_HOLD = 0x14, FAR_UNDO = 0x15, FAR_LIMITING = 0x16,
    FAR_PLACES = 0x18, FAR_SYNTH = 0x19, FAR_SYNTH_TEXT = 0x1A, FAR_NOT_THERE = 0x1B, FAR_STATES = 0x1C, FAR_OUTLINE = 0x1D, FAR_HOLDS = 0x1E, FAR_PENDING = 0x1F, FAR_MODES = 0x21
};
enum { FAR_IS_EMPTY, FAR_RECORDS, FAR_FINISHING, FAR_PLAYS, FAR_MUTED };
enum { FAR_PAGE_NAME, FAR_FAMILY_NAME, FAR_SOUND_NAME };

typedef struct {
    uint32_t start[FAR_LOOPS], origin, pending_at;
    uint16_t length[FAR_LOOPS], session, tempo, held, needed, places, missing_big, missing_fx;
    uint8_t state[FAR_LOOPS], volume[FAR_LOOPS], holds[FAR_LOOPS], groups[FAR_LOOPS], outline[FAR_LOOPS][SCR_PARTS_MOST];
    uint8_t dial[FAR_DIALS], number[FAR_NUMBERS], not_there[(FAR_NUMBERS + 6) / 7];
    uint8_t there, runs, save, hold, hold_loop, undo, undo_loop, limits, pending, pending_loop, gate, switches, text_of, was_loop;
    char name[FAR_NAMES][12], text[12];
    scr_levels_t levels;
    scr_strip_t strip;
    uint32_t turned_ms, revision, was_shape;
} screen_far_t;

static uint32_t far_two(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 7; }

static void far_text(char to[12], const uint8_t *from, uint32_t count)
{
    uint32_t n = 0;
    for (; n < count && n < 10u; n++) to[n] = (char)from[n];
    to[n] = 0;
}

static void far_pairs(uint8_t to[FAR_LOOPS], const uint8_t *from)
{
    for (uint32_t i = 0; i < FAR_LOOPS; i++) to[i] = from[i / 2u] >> (i & 1u) * 3u & 7u;
}

static void far_states(screen_far_t *f, const uint8_t *from)
{
    far_pairs(f->state, from);
    for (uint32_t i = 0; i < FAR_LOOPS; i++) if (f->state[i] == FAR_IS_EMPTY) {
        f->groups[i] = 0;
        f->length[i] = 0;
        memset(f->outline[i], 0, sizeof f->outline[i]);
    }
}

static int screen_far_message(screen_far_t *f, const uint8_t *frame, uint32_t bytes, uint32_t now64)
{
    static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
    static const uint8_t LEAST[0x22] = {
        [FAR_ANNOUNCE] = 5, [FAR_TIME] = 7, [FAR_LOOP] = 7, [FAR_NAME] = 1, [FAR_VALUES] = 2, [FAR_HOLD] = 6, [FAR_UNDO] = 2, [FAR_LIMITING] = 1, [FAR_PLACES] = 2,
        [FAR_SYNTH] = 2, [FAR_SYNTH_TEXT] = 1, [FAR_NOT_THERE] = 5, [FAR_STATES] = 10, [FAR_OUTLINE] = 18, [FAR_HOLDS] = 10, [FAR_PENDING] = 4, [FAR_MODES] = 2,
    };
    if (bytes < FAR_HEAD + 1u || frame[bytes - 1u] != 0xF7) return 0;
    for (uint32_t i = 0; i < sizeof HEAD; i++) if (frame[i] != HEAD[i]) return 0;
    uint32_t type = frame[5], count = bytes - FAR_HEAD - 1u;
    const uint8_t *b = frame + FAR_HEAD;
    for (uint32_t i = 0; i < count; i++) if (b[i] & 0x80u) return 0;
    if (type >= sizeof LEAST || count < LEAST[type]) return 0;
    f->revision++;
    switch (type) {
    case FAR_ANNOUNCE: {
        uint32_t session = far_two(b + 1);
        if (f->there && session == f->session) return 1;
        uint32_t revision = f->revision;
        if (!f->there) memset(f, 0, sizeof *f);
        f->session = (uint16_t)session;
        f->there = 1;
        f->revision = revision;
        return 1;
    }
    case FAR_BYE: f->there = 0; return 1;
    case FAR_TIME:
        f->runs = b[0] >> 3 & 1u;
        if (b[0] & 1u) f->tempo = (uint16_t)far_two(b + 1);
        f->origin = now64 - far_two(b + 4);
        f->save = b[6];
        return 1;
    case FAR_LOOP:
        if (b[0] >= FAR_LOOPS) return 0;
        f->state[b[0]] = b[1] & 7u;
        f->volume[b[0]] = b[2];
        f->length[b[0]] = (uint16_t)far_two(b + 3);
        f->start[b[0]] = now64 - far_two(b + 5);
        return 1;
    case FAR_NAME:
        if (b[0] != 32u && b[0] != 34u && b[0] != 35u) return 1;
        far_text(f->name[b[0] == 32u ? FAR_PAGE_NAME : b[0] == 34u ? FAR_SOUND_NAME : FAR_FAMILY_NAME], b + 1, count - 1u);
        return 1;
    case FAR_VALUES: for (uint32_t i = 1; i < count && b[0] + i - 1u < FAR_DIALS; i++) f->dial[b[0] + i - 1u] = b[i]; return 1;
    case FAR_SYNTH: for (uint32_t i = 1; i < count && b[0] + i - 1u < FAR_NUMBERS; i++) f->number[b[0] + i - 1u] = b[i]; return 1;
    case FAR_SYNTH_TEXT: f->text_of = b[0]; far_text(f->text, b + 1, count - 1u); return 1;
    case FAR_HOLD: f->hold = b[0]; f->hold_loop = b[1]; f->held = (uint16_t)far_two(b + 2); f->needed = (uint16_t)far_two(b + 4); return 1;
    case FAR_UNDO: f->undo = b[0]; f->undo_loop = b[1]; return 1;
    case FAR_LIMITING: f->limits = b[0] & 1u; return 1;
    case FAR_PLACES: f->places = (uint16_t)far_two(b); return 1;
    case FAR_NOT_THERE:
        f->missing_big = (uint16_t)far_two(b);
        f->missing_fx = (uint16_t)far_two(b + 2);
        for (uint32_t i = 4; i < count && i - 4u < sizeof f->not_there; i++) f->not_there[i - 4u] = b[i];
        return 1;
    case FAR_STATES: far_states(f, b); return 1;
    case FAR_HOLDS: far_pairs(f->holds, b); return 1;
    case FAR_PENDING: f->pending = b[0]; f->pending_loop = b[1]; f->pending_at = now64 + far_two(b + 2); return 1;
    case FAR_MODES: f->gate = b[0]; f->switches = b[1]; return 1;
    case FAR_OUTLINE: {
        uint32_t group = b[1] & 3u;
        if (b[0] >= FAR_LOOPS) return 0;
        if (group > (b[1] >> 2 & 3u)) return 0;
        f->groups[b[0]] = (uint8_t)((b[1] >> 2 & 3u) + 1u);
        for (uint32_t i = 0; i < SCR_OUTLINE; i++) f->outline[b[0]][group * SCR_OUTLINE + i] = b[2u + i / 2u] >> (i & 1u) * 3u & 7u;
        return 1;
    }
    default: return 1;
    }
}

static void scr_far_loop(screen_far_t *f, uint32_t i, uint32_t now64, uint32_t turns, scr_loop_t *to)
{
    static const uint8_t STATE[8] = {SCR_EMPTY, SCR_RECORDS, SCR_RECORDS, SCR_PLAYS, SCR_MUTED};
    to->state = STATE[f->state[i]];
    to->coming = f->state[i] == FAR_FINISHING || (f->pending && f->pending_loop == i && to->state == SCR_RECORDS) ? SCR_PLAYS : to->state;
    to->length = f->length[i];
    to->start = f->start[i] - f->origin;
    to->level = f->volume[i];
    to->sign = f->holds[i] & 1u ? 'D' : f->holds[i] & 2u ? 'K' : f->holds[i] & 4u ? 'I' : 0;
    int sounds = to->state == SCR_PLAYS && f->groups[i];
    if (turns) to->loud = (uint8_t)scr_level_turn(&f->levels, i, sounds ? scr_level_of(f->outline[i], f->groups[i] * (uint32_t)SCR_OUTLINE, now64 - f->start[i], f->length[i], f->volume[i]) : 0u);
}

static void scr_far_strip(screen_far_t *f, uint32_t picked, uint32_t now64, screen_view_t *v)
{
    v->strip = &f->strip;
    v->strip_at = 0;
    if (picked >= 16u || !f->groups[picked] || !f->length[picked]) { if (f->strip.count) { f->strip.count = 0; f->strip.revision++; } f->was_loop = SCR_NOBODY; return; }
    if (f->was_loop != picked || f->was_shape != f->revision) {
        scr_strip_parts(&f->strip, f->outline[picked], f->groups[picked] * (uint32_t)SCR_OUTLINE, f->length[picked], v->loop[picked].state);
        f->was_loop = (uint8_t)picked;
        f->was_shape = f->revision;
    }
    v->strip_at = (uint8_t)((now64 - f->start[picked]) % f->length[picked] * 240u / f->length[picked]);
}

static void screen_far(screen_far_t *f, uint32_t now64, uint32_t now_ms, uint32_t picked, screen_view_t *v)
{
    static const char GATE[5][12] = {"OFF", "1/2 BEAT", "1/8", "DUCK", "SWELL"};
    uint32_t turns = now_ms - f->turned_ms >= SCR_LEVEL_MS, longest = 0, longest_at = 0;
    if (turns) f->turned_ms = now_ms;
    v->beat = now64 - f->origin;
    v->now_ms = now_ms;
    v->runs = f->runs;
    v->tempo = f->tempo;
    v->link = f->there ? SCR_LINK_THERE : SCR_LINK_LOST;
    v->take = SCR_NOBODY;
    v->take_length = 0;
    v->next_free = SCR_NOBODY;
    for (uint32_t i = 0; i < 16u; i++) {
        scr_loop_t *to = &v->loop[i];
        scr_far_loop(f, i, now64, turns, to);
        if (to->state == SCR_RECORDS && v->take == SCR_NOBODY) v->take = (uint8_t)i;
        if (to->state > SCR_RECORDS && to->length > longest) { longest = to->length; longest_at = (now64 - f->start[i]) % longest; }
    }
    for (uint32_t i = 1; i <= 16u && v->next_free == SCR_NOBODY; i++) if (v->loop[(picked + i) % 16u].state == SCR_EMPTY) v->next_free = (uint8_t)((picked + i) % 16u);
    v->picked = v->take != SCR_NOBODY ? v->take : (uint8_t)picked;
    v->bars_of = (uint8_t)(longest > SCR_BAR ? (longest + SCR_BAR - 1u) / SCR_BAR : 0u);
    v->bars_at = (uint8_t)(longest_at / SCR_BAR + 1u);
    scr_far_strip(f, v->picked, now64, v);
    v->family = f->name[FAR_FAMILY_NAME];
    v->sound = f->name[FAR_SOUND_NAME];
    v->limits = f->limits;
    v->erases = f->hold == 1u ? f->hold_loop : f->hold == 2u ? 16u : SCR_NOBODY;
    v->progress = (uint8_t)(f->needed ? f->held >= f->needed ? 100u : f->held * 100u / f->needed : 0u);
    v->missing = v->held && v->page == PAGE_BIG ? f->missing_big : v->held && v->page == PAGE_FX ? f->missing_fx : 0u;
    v->modes[SCR_MODE_GATE] = GATE[f->gate < 5u ? f->gate : 0u];
    v->modes[SCR_MODE_LENGTHS] = f->switches & 1u ? "ANY BEAT" : "POWERS";
    v->modes[SCR_MODE_IN1] = f->switches & 2u ? "FX" : "PLAIN";
    v->modes[SCR_MODE_IN2] = f->switches & 4u ? "FX" : "PLAIN";
}
