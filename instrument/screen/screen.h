/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "faces.h"
#include "pages.h"

#ifndef SCR_LEVEL_BARS
#define SCR_LEVEL_BARS 0
#endif

enum { SCR_EMPTY, SCR_RECORDS, SCR_PLAYS, SCR_MUTED };
enum { SCR_PICKS_LOOP, SCR_PICKS_NOTHING, SCR_PICKS_DRUM, SCR_PICKS_KICK };
enum { SCR_LINK_NONE, SCR_LINK_THERE, SCR_LINK_LOST };
enum { SCR_TO_SMK, SCR_TO_MC420, SCR_TO_KO };
enum { SCR_NOBODY = 255, SCR_LOW_KEY = CONTROL_COUNT, SCR_BEAT = 64, SCR_BAR = 4 * SCR_BEAT, SCR_MARKS = 96 };
enum { SCR_STORE_CLOSED, SCR_STORE_OPENING, SCR_STORE_EMPTY_PLACE, SCR_STORE_REPLACES, SCR_STORE_PLAYS, SCR_STORE_WRITES, SCR_STORE_DONE, SCR_STORE_FAILED, SCR_STORE_FULL };

enum { SCR_MODE_GATE, SCR_MODE_LENGTHS, SCR_MODE_IN1, SCR_MODE_IN2, SCR_MODES };
typedef struct { uint32_t start; uint16_t length; uint8_t state, coming, level, loud; char sign; } scr_loop_t;
typedef struct { uint8_t x, w, y, h; } scr_mark_t;
typedef struct { uint32_t key, made; uint16_t revision; uint8_t count, bars, state; scr_mark_t mark[SCR_MARKS]; } scr_strip_t;

typedef struct {
    uint32_t beat, now_ms;
    int32_t value[CONTROL_COUNT], base[CONTROL_COUNT], cutoff, resonance, envelope[4];
    scr_loop_t loop[16];
    const scr_strip_t *strip;
    const char *given[CONTROL_COUNT], *sound, *family, *flags, *state, *chosen, *notice, *notice_small, *notice_value;
    const char *store_what, *store_where, *store_now[3], *store_there[3], *modes[SCR_MODES];
    uint16_t tempo, choices, filled, moves, missing, take_length;
    uint8_t filters, loud[3], strip_at, runs, link, side, keys_to, low_to, take, picked, next_free, page, held, touched, erases, progress, store, station, alarm, limits, bars_at, bars_of, picks, inputs;
} screen_view_t;

enum {
    SCR_CELL_LOOP = 0, SCR_CELL_LOUD = 16, SCR_CELL_PLACE = 32, SCR_CELL_BAR = 48, SCR_CELL_TEMPO, SCR_CELL_NAME, SCR_CELL_VALUE, SCR_CELL_LABEL, SCR_CELL_ARC = SCR_CELL_LABEL + 8,
    SCR_CELL_STRIP = SCR_CELL_ARC + 8, SCR_CELL_PANEL, SCR_CELL_BOTTOM, SCR_CELLS = SCR_CELL_BOTTOM + 12
};
enum {
    SCR_DRAWS_NOTHING, SCR_DRAWS_LOOP, SCR_DRAWS_LOUD, SCR_DRAWS_PLACE, SCR_DRAWS_BAR, SCR_DRAWS_TEXT, SCR_DRAWS_TEXTS, SCR_DRAWS_ARC, SCR_DRAWS_KEY, SCR_DRAWS_FADER,
    SCR_DRAWS_FILTER, SCR_DRAWS_ENVELOPE, SCR_DRAWS_PROGRESS, SCR_DRAWS_STRIP, SCR_DRAWS_PANEL
};
enum { SCR_FACE_LABEL, SCR_FACE_TEXT, SCR_FACE_VALUE, SCR_FACE_HERO, SCR_FACE_GIANT, SCR_FACE_HUGE };
enum { SCR_TOP_PLAY, SCR_TOP_TAKE, SCR_TOP_HOLD, SCR_TOP_STORE };
enum { SCR_LOW_CURVES, SCR_LOW_PANEL, SCR_LOW_KEYS, SCR_LOW_STRIP, SCR_LOW_STORE };

typedef struct {
    uint8_t kind, x, y, w, h, face, align, lit, inset, key;
    uint16_t ink, paper, second;
    int16_t at, more[5];
    char text[16], small[16];
} __attribute__((aligned(4))) scr_cell_t;
_Static_assert(sizeof(scr_cell_t) == 60, "cells are compared by their bytes");

enum { SCR_BAND = 24, SCR_PIXELS = 120 * SCR_BAND, SCR_COLUMN = 8, SCR_COLUMNS = 30, SCR_BANDS = 4, SCR_PANEL_BANDS = 10 };
typedef struct { uint8_t x, y, w, h; } screen_rect_t;
typedef struct {
    uint32_t seen, drawn[SCR_CELLS], focus[SCR_BANDS][SCR_COLUMNS], curve[2][SCR_BANDS][SCR_COLUMNS], panel[SCR_PANEL_BANDS][SCR_COLUMNS];
    scr_cell_t cell;
    const scr_strip_t *strip;
    int16_t edges[2];
    uint8_t reached[SCR_CELLS], next, touched, top, low, current, tall, band, left, right, above, below, focus_left, clean, again;
} screen_t;

#define SCR_RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define SCR_INK SCR_RGB(243, 238, 248)
#define SCR_GROUND 0
enum { SCR_FADER_FOOT = 44 };
#define SCR_SHADE SCR_RGB(44, 41, 56)
#define SCR_FAINT SCR_RGB(140, 134, 160)
#define SCR_RED SCR_RGB(235, 24, 36)
#define SCR_DARK_RED SCR_RGB(110, 12, 20)
#define SCR_DEEP_RED SCR_RGB(64, 0, 8)
#define SCR_GREEN SCR_RGB(40, 220, 90)
#define SCR_DARK_GREEN SCR_RGB(10, 78, 34)
#define SCR_YELLOW SCR_RGB(255, 205, 40)
#define SCR_DARK_YELLOW SCR_RGB(84, 66, 8)
static const uint16_t SCR_SIDE_INK[3] = {SCR_RGB(255, 168, 56), SCR_RGB(84, 164, 255), SCR_RGB(64, 220, 190)};

static void scr_say(char *to, uint32_t room, const char *from)
{
    uint32_t i = 0;
    while (to[i]) i++;
    while (from && *from && i + 1u < room) to[i++] = *from++;
    to[i] = 0;
}

static void scr_say_number(char *to, uint32_t room, int32_t number)
{
    char digits[12];
    uint32_t i = sizeof digits - 1u, size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    digits[i] = 0;
    do digits[--i] = (char)('0' + size % 10u); while (size /= 10u);
    if (number < 0) digits[--i] = '-';
    scr_say(to, room, digits + i);
}

static void scr_say_tenths(char *to, uint32_t room, int32_t tenths)
{
    if (tenths < 0) { scr_say(to, room, "-"); tenths = -tenths; }
    scr_say_number(to, room, tenths / 10);
    scr_say(to, room, ".");
    scr_say_number(to, room, tenths % 10);
}

static uint32_t scr_doubled(uint32_t from, uint32_t octaves_q12)
{
    uint32_t part = octaves_q12 & 4095u, curve = 4096u + part - (part * (4096u - part) >> 12) * 1409u / 4096u;
    uint64_t whole = (uint64_t)from << (octaves_q12 >> 12);
    return (uint32_t)(whole * curve >> 12);
}

static void scr_say_hertz(char *to, uint32_t room, uint32_t tenths)
{
    if (tenths >= 10000u) { scr_say_tenths(to, room, (int32_t)((tenths + 500u) / 1000u)); scr_say(to, room, "k"); }
    else scr_say_number(to, room, (int32_t)((tenths + 5u) / 10u));
}

static void scr_say_milliseconds(char *to, uint32_t room, uint32_t microseconds)
{
    if (microseconds >= 1000000u) { scr_say_tenths(to, room, (int32_t)((microseconds + 50000u) / 100000u)); scr_say(to, room, "s"); }
    else if (microseconds >= 10000u) scr_say_number(to, room, (int32_t)((microseconds + 500u) / 1000u));
    else scr_say_tenths(to, room, (int32_t)((microseconds + 50u) / 100u));
}

static int32_t scr_from_middle(int32_t value)
{
    int32_t away = value - 8192, dead = 246, span = 8191 - dead;
    int32_t past = away > dead ? away - dead : away < -dead ? away + dead : 0;
    int32_t percent = (past * 200 / span + (past < 0 ? -1 : 1)) / 2;
    return past ? percent ? percent : past < 0 ? -1 : 1 : 0;
}

static void scr_say_signed(char *to, uint32_t room, int32_t number)
{
    if (number > 0) scr_say(to, room, "+");
    scr_say_number(to, room, number);
}


static int32_t scr_input_level(int32_t value)
{
    int32_t level = 12;
    for (uint32_t step = 16383u * 62u; level > -48 && (uint32_t)value * 64u < step; level--) step = step * 3867u / 4096u;
    return level;
}

static void scr_say_value(char *to, uint32_t room, uint32_t shows, uint32_t places, int32_t value, const char *given)
{
    static const char *const SPEEDS[5] = {"x1/4", "x1/2", "x1", "x2", "x4"};
    int32_t percent = (value * 200 / VALUE_TOP + 1) / 2, middle = scr_from_middle(value);
    int32_t place = places > 1u ? (value * (int32_t)(places - 1u) + VALUE_TOP / 2) / VALUE_TOP : 0;
    to[0] = 0;
    if (given && *given) { scr_say(to, room, given); return; }
    switch (shows) {
    case SCR_PERCENT: scr_say_number(to, room, percent); break;
    case SCR_FEEDBACK: scr_say_number(to, room, percent * 11 / 10); break;
    case SCR_TWO_WAY: scr_say_signed(to, room, middle); break;
    case SCR_GATE_PUMP: case SCR_PHASER: case SCR_SUB_NOISE: scr_say_number(to, room, middle < 0 ? -middle : middle); break;
    case SCR_GLIDE:
        if (middle <= 0) scr_say(to, room, "OFF");
        else { scr_say_number(to, room, middle * 5); scr_say(to, room, "ms"); }
        break;
    case SCR_SPEED: scr_say(to, room, SPEEDS[place > 4 ? 4 : place]); break;
    case SCR_BARS: case SCR_COUNT: scr_say_number(to, room, place + (shows == SCR_BARS)); break;
    case SCR_FILTER: case SCR_FILTER_BASS: case SCR_FILTER_PAD:
        if (!middle) scr_say(to, room, "OPEN");
        else if (middle < 0) scr_say_hertz(to, room, shows == SCR_FILTER_BASS ? scr_doubled(600u, (uint32_t)(100 + middle) * 337u) : scr_doubled(1500u, (uint32_t)(100 + middle) * 283u));
        else scr_say_hertz(to, room, scr_doubled(200u, (uint32_t)middle * (shows == SCR_FILTER_BASS ? 123u : shows == SCR_FILTER_PAD ? 285u : 337u)));
        break;
    case SCR_LOW_CUT:
        if (!percent) scr_say(to, room, "OPEN");
        else scr_say_hertz(to, room, scr_doubled(200u, (uint32_t)value * 5u / 2u));
        break;
    case SCR_HIGH_CUT:
        if (percent >= 100) scr_say(to, room, "OPEN");
        else scr_say_hertz(to, room, scr_doubled(200u, (uint32_t)value * 5u / 2u));
        break;
    case SCR_SEMITONES: scr_say_signed(to, room, places ? place - (int32_t)(places - 1u) / 2 : ((value < VALUE_MIDDLE ? value / 128 : 64 + ((value - VALUE_MIDDLE) * 63 + VALUE_TOP - VALUE_MIDDLE - 1) / (VALUE_TOP - VALUE_MIDDLE)) * 24 + 63) / 127 - 12); break;
    case SCR_LEVEL:
        if (value < 164) scr_say(to, room, "OFF");
        else if (value >= 12288) scr_say_signed(to, room, (value - 12288) * 6 / 4095);
        else scr_say_number(to, room, -(12288 - value) * 60 / 12124);
        break;
    case SCR_INPUT:
        if (value < 512) scr_say(to, room, "OFF");
        else { scr_say_signed(to, room, scr_input_level(value)); scr_say(to, room, "dB"); }
        break;
    case SCR_TIMES:
        scr_say(to, room, "x");
        { uint32_t tenths = scr_doubled(12500u, (uint32_t)value * 3u / 2u) / 10000u; if (tenths >= 95u) scr_say_number(to, room, (int32_t)((tenths + 5u) / 10u)); else scr_say_tenths(to, room, (int32_t)tenths); }
        break;
    case SCR_TEMPO: scr_say_tenths(to, room, 400 + (value * 2000 + VALUE_TOP / 2) / VALUE_TOP); break;
    case SCR_SECONDS: scr_say_milliseconds(to, room, scr_doubled(300000u, (uint32_t)value * 5u / 3u)); break;
    case SCR_ATTACK: scr_say_milliseconds(to, room, scr_doubled(1000u, (uint32_t)value * 3u)); break;
    case SCR_DECAY: scr_say_milliseconds(to, room, scr_doubled(5000u, (uint32_t)value * 11u / 4u)); break;
    case SCR_MILLISECONDS: scr_say_number(to, room, value * 120 / VALUE_TOP); scr_say(to, room, "ms"); break;
    case SCR_SWING: scr_say_number(to, room, 50 + value * 25 / VALUE_TOP); break;
    case SCR_ON: scr_say(to, room, value > 8192 ? "ON" : "OFF"); break;
    default: scr_say(to, room, "-"); break;
    }
}

typedef struct { uint8_t face, times; } scr_style_t;
static const scr_style_t SCR_STYLE[6] = {{0, 1}, {1, 1}, {0, 2}, {1, 2}, {2, 2}, {2, 4}};

static const scr_glyph_t *scr_glyph(const scr_face_t *f, char letter)
{
    uint8_t code = (uint8_t)letter;
    if (code >= 'a' && code <= 'z') code -= 32;
    return code < f->first || code > f->last ? 0 : &f->glyphs[code - f->first];
}

static int32_t scr_wide_of(uint32_t style, const char *text)
{
    const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
    int32_t wide = 0;
    for (; *text; text++) { const scr_glyph_t *g = scr_glyph(f, *text); wide += g ? g->advance : 0; }
    return (wide * SCR_STYLE[style].times + 8) >> 4;
}

static uint32_t scr_job(const screen_view_t *v, uint32_t control)
{
    static const uint8_t OF_DRUM[CONTROL_COUNT] = {J_REVERB, J_DELAY, J_TIME, J_TONE, J_RESONANCE, J_DRIVE, J_PITCH, J_SHAPE, J_KEYS, J_LOOPS, J_DRUMS, J_LENGTH};
    if (v->inputs && v->held && v->page == PAGE_GLOBE && control == K1) return J_FAR_INPUT;
    if (v->station && !v->held && control < CONTROL_KNOBS) return v->side ? SCR_STATION[control] : job_at(PAGE_PARA, SIDE_SMK, control);
    if (v->held && v->page == PAGE_LOOPS && v->picks) return v->picks == SCR_PICKS_KICK && control == K3 ? SCR_RUMBLE : v->picks >= SCR_PICKS_DRUM ? OF_DRUM[control] : MAP[PAGE_FIXED][v->side][control];
    if (v->held && v->page == PAGE_PATCH && v->side && control == K4) return SCR_FILTER_TYPE;
    return job_at(v->page, v->side, control);
}

static int scr_of_hold(const screen_view_t *v, uint32_t control)
{
    if (v->page == PAGE_LOOPS && v->picked != SCR_NOBODY) return 1;
    return scr_job(v, control) != MAP[PAGE_FIXED][v->side][control];
}

static uint32_t scr_places(uint32_t job) { return job < J_COUNT ? JOB[job].places : 0u; }

static uint32_t scr_shows(const screen_view_t *v, uint32_t job) { return job == J_FILTER ? v->filters : job == J_ALL_FILTER ? (uint32_t)SCR_FILTER_PAD : SCR_JOB[job].shows; }

static const char *scr_name(uint32_t job, int32_t value)
{
    int32_t middle = scr_from_middle(value);
    switch (job) {
    case SCR_CUTOFF: return "CUTOFF";
    case SCR_FILTER_TYPE: return "TYPE";
    case SCR_RUMBLE: return "RUMBLE";
    case J_GATE_PUMP: return middle < 0 ? "GATE" : middle > 0 ? "PUMP" : JOB[job].name;
    case J_PHASER: return middle < 0 ? "PHASER" : middle > 0 ? "FLANGER" : "PHASER";
    case J_SUB_NOISE: return middle < 0 ? "SUB" : middle > 0 ? "NOISE" : JOB[job].name;
    case J_GLIDE: return middle > 0 ? "GLIDE" : middle < 0 ? "POLY" : "MONO";
    case J_FILTER: case J_ALL_FILTER: return middle < 0 ? "LOWPASS" : middle > 0 ? "HIGHPASS" : "FILTER";
    default: return JOB[job].name;
    }
}

static uint32_t scr_origin(uint32_t job)
{
    if (job == SCR_CUTOFF) return FROM_RIGHT;
    if (job >= J_COUNT) return FROM_ZERO;
    return JOB[job].draw != IN_PLACES ? JOB[job].draw : SCR_JOB[job].shows == SCR_SEMITONES ? FROM_MIDDLE : FROM_ZERO;
}

static int scr_blink(const screen_view_t *v) { return v->runs ? !(v->beat >> 5 & 1u) : !(v->now_ms >> 8 & 1u); }
static int scr_takes(const screen_view_t *v) { return v->take < 16u; }
static uint16_t scr_side_ink(const screen_view_t *v) { return SCR_SIDE_INK[v->side ? SCR_TO_MC420 : SCR_TO_SMK]; }
static uint16_t scr_ground(const screen_view_t *v) { return scr_takes(v) ? SCR_DEEP_RED : SCR_GROUND; }

static uint32_t scr_top(const screen_view_t *v)
{
    if (v->store) return SCR_TOP_STORE;
    if (v->held) return SCR_TOP_HOLD;
    return scr_takes(v) && v->touched == SCR_NOBODY && !v->notice && v->erases == SCR_NOBODY ? SCR_TOP_TAKE : SCR_TOP_PLAY;
}

static uint32_t scr_low(const screen_view_t *v)
{
    if (v->store) return SCR_LOW_STORE;
    if (!v->held) return scr_takes(v) ? SCR_LOW_PANEL : SCR_LOW_CURVES;
    if (v->page == PAGE_PARA && v->touched < SCR_LOW_KEY) return SCR_LOW_CURVES;
    return SCR_PAGE[v->page].low[0][0] ? SCR_LOW_KEYS : v->page == PAGE_BIG ? SCR_LOW_CURVES : SCR_LOW_STRIP;
}

static void scr_state_inks(uint32_t state, uint16_t *ink, uint16_t *paper)
{
    static const uint16_t INKS[4][2] = {{SCR_SHADE, SCR_GROUND}, {SCR_RED, SCR_DARK_RED}, {SCR_GREEN, SCR_DARK_GREEN}, {SCR_YELLOW, SCR_DARK_YELLOW}};
    *ink = INKS[state & 3u][0];
    *paper = INKS[state & 3u][1];
}

static int scr_bars(const screen_view_t *v) { return SCR_LEVEL_BARS || (v->held && v->page == PAGE_LOOPS); }

static void scr_loop_row(const screen_view_t *v, uint32_t row, uint8_t *y, uint8_t *h)
{
    int used[2] = {v->next_free < 8u, v->next_free >= 8u && v->next_free < 16u};
    for (uint32_t pad = 0; pad < 16u; pad++) if (v->loop[pad].state != SCR_EMPTY) used[pad / 8u] = 1;
    uint32_t first = used[0] == used[1] ? 32u : used[0] ? 48u : 16u;
    *y = (uint8_t)(row ? first : 0u);
    *h = (uint8_t)(row ? 64u - first : first);
}

static uint16_t scr_sound_ink(char sign, int dim)
{
    static const uint8_t INKS[7][4] = {{'D', 255, 220, 200}, {'B', 0, 50, 255}, {'L', 255, 0, 150}, {'S', 0, 220, 255}, {'P', 120, 0, 255}, {'K', 0, 50, 255}, {'I', 255, 0, 150}};
    uint32_t i = 0, part = dim ? 3u : 1u;
    while (i < 6u && INKS[i][0] != (uint8_t)sign) i++;
    return SCR_RGB(INKS[i][1] / part, INKS[i][2] / part, INKS[i][3] / part);
}

static void scr_describe_loop(const screen_view_t *v, uint32_t pad, scr_cell_t *c)
{
    const scr_loop_t *l = &v->loop[pad];
    int changes = l->coming != l->state;
    uint32_t state = changes && scr_blink(v) ? l->coming : l->state;
    uint8_t y, h;
    scr_loop_row(v, pad / 8u, &y, &h);
    *c = (scr_cell_t){.kind = SCR_DRAWS_LOOP, .x = (uint8_t)(pad % 8u * 30u), .y = y, .w = scr_bars(v) ? 22 : 28, .h = (uint8_t)(h - 8u), .face = h > 32u ? SCR_FACE_VALUE : SCR_FACE_TEXT};
    c->lit = v->picked == pad;
    if (v->erases == pad) c->paper = scr_blink(v) ? SCR_RED : SCR_SHADE;
    else if (state != SCR_EMPTY) {
        scr_state_inks(state, &c->paper, &c->ink);
        if (state == SCR_PLAYS) c->ink = SCR_GROUND;
        if (state == SCR_MUTED) { uint16_t bright = c->paper; c->paper = c->ink; c->ink = bright; }
        if (state == SCR_RECORDS) { c->ink = SCR_INK; if (!changes && !scr_blink(v)) c->paper = SCR_DARK_RED; }
    } else if (l->state == SCR_EMPTY && v->next_free == pad) { c->paper = SCR_DEEP_RED; c->more[0] = 1; }
    if (l->state == SCR_EMPTY) return;
    c->text[0] = l->sign;
    if (!v->held || (v->page != PAGE_LOOPS && v->page != PAGE_SEQ) || l->state == SCR_RECORDS || v->erases == pad) return;
    int dim = l->state == SCR_MUTED || (v->page == PAGE_LOOPS && v->picked < 16u && !c->lit);
    c->paper = scr_sound_ink(l->sign, dim);
    c->ink = !dim && (l->sign == 'D' || l->sign == 'S') ? SCR_GROUND : SCR_INK;
}

static void scr_describe_loud(const screen_view_t *v, uint32_t pad, scr_cell_t *c)
{
    const scr_loop_t *l = &v->loop[pad];
    uint8_t y, h;
    scr_loop_row(v, pad / 8u, &y, &h);
    uint32_t left = scr_bars(v) ? 22u : 28u;
    *c = (scr_cell_t){.kind = SCR_DRAWS_LOUD, .x = (uint8_t)(pad % 8u * 30u + left), .y = y, .w = (uint8_t)(30u - left), .h = (uint8_t)(h - 8u), .ink = SCR_INK};
    c->key = c->h;
    if (l->state == SCR_EMPTY || !scr_bars(v)) return;
    c->lit = 1;
    if (v->held && v->page == PAGE_LOOPS) c->at = (int16_t)(l->level * c->h / 127);
    else if (l->state != SCR_MUTED) c->at = (int16_t)(l->loud * c->h / 4);
}

static void scr_describe_place(const screen_view_t *v, uint32_t pad, scr_cell_t *c)
{
    const scr_loop_t *l = &v->loop[pad];
    uint8_t y, h;
    scr_loop_row(v, pad / 8u, &y, &h);
    *c = (scr_cell_t){.kind = SCR_DRAWS_PLACE, .x = (uint8_t)(pad % 8u * 30u), .y = (uint8_t)(y + h - 8u), .w = 30, .h = 8};
    if (l->state == SCR_EMPTY) return;
    scr_state_inks(l->state, &c->ink, &c->second);
    c->lit = 1;
    c->at = l->length && l->state != SCR_RECORDS ? (int16_t)((v->beat - l->start) % l->length * 28u / l->length) : 28;
}

static void scr_say_taken(const screen_view_t *v, char *to, uint32_t room)
{
    uint32_t taken = v->beat - v->loop[v->take].start;
    scr_say_number(to, room, (int32_t)(taken / SCR_BAR) + 1);
    scr_say(to, room, ".");
    scr_say_number(to, room, (int32_t)(taken % SCR_BAR / SCR_BEAT) + 1);
}

static void scr_say_take(const screen_view_t *v, char *to, uint32_t room)
{
    scr_say(to, room, v->loop[v->take].coming == SCR_PLAYS ? "LOOP " : "REC ");
    scr_say_number(to, room, v->take + 1);
}

static void scr_describe_bar(const screen_view_t *v, scr_cell_t *c)
{
    *c = (scr_cell_t){.kind = SCR_DRAWS_BAR, .y = 64, .w = 120, .h = 20, .paper = SCR_SHADE, .ink = SCR_SIDE_INK[v->keys_to], .second = SCR_SIDE_INK[v->low_to]};
    if (!v->runs) c->ink = c->second = SCR_FAINT;
    c->at = (int16_t)(v->beat % SCR_BAR * 120u / SCR_BAR);
    if (!scr_takes(v) || !v->held) return;
    c->kind = SCR_DRAWS_TEXTS;
    c->paper = SCR_RED;
    c->ink = SCR_INK;
    c->face = SCR_FACE_TEXT;
    c->align = 2;
    c->at = 0;
    scr_say_take(v, c->small, sizeof c->small);
    scr_say_taken(v, c->text, sizeof c->text);
}

static void scr_describe_tempo(const screen_view_t *v, scr_cell_t *c)
{
    *c = (scr_cell_t){.kind = SCR_DRAWS_TEXTS, .x = 120, .y = 64, .w = 120, .h = 20, .ink = v->link == SCR_LINK_LOST ? SCR_RED : SCR_INK, .face = SCR_FACE_TEXT, .align = 2};
    if (v->link == SCR_LINK_LOST) { scr_say(c->text, sizeof c->text, "NO LINK"); return; }
    scr_say_tenths(c->text, sizeof c->text, v->tempo);
    if (!v->bars_of) return;
    scr_say_number(c->small, sizeof c->small, v->bars_at);
    scr_say(c->small, sizeof c->small, "/");
    scr_say_number(c->small, sizeof c->small, v->bars_of);
}

static const char *scr_name_at(const screen_view_t *v, uint32_t control, int32_t value)
{
    static const char LOOP[16][8] = {"LOOP 1", "LOOP 2", "LOOP 3", "LOOP 4", "LOOP 5", "LOOP 6", "LOOP 7", "LOOP 8", "LOOP 9", "LOOP 10", "LOOP 11", "LOOP 12", "LOOP 13", "LOOP 14", "LOOP 15", "LOOP 16"};
    uint32_t job = scr_job(v, control);
    if (job == J_FAR_INPUT && v->inputs > 1u) return v->inputs == 2u ? "INPUT 2" : "INPUTS";
    return job >= J_LEVEL_1 && job <= J_LEVEL_4 ? LOOP[(v->picked < 16u ? v->picked / 4u * 4u : 0u) + job - J_LEVEL_1] : scr_name(job, value);
}

static void scr_describe_touched(const screen_view_t *v, scr_cell_t *name, scr_cell_t *value)
{
    uint32_t control = v->touched, job = scr_job(v, control), shows = scr_shows(v, job), places = scr_places(job);
    scr_say(name->text, sizeof name->text, scr_name_at(v, control, v->value[control]));
    if (v->missing >> control & 1u) { scr_say(value->text, sizeof value->text, "-"); return; }
    scr_say_value(value->text, sizeof value->text, shows, places, v->value[control], v->given[control]);
    int32_t away = v->value[control] - v->base[control];
    if (v->moves >> control & 1u) scr_say(name->small, sizeof name->small, "MOVES");
    else if ((away > 160 || away < -160) && shows != SCR_GIVEN) {
        char base[12];
        scr_say_value(base, sizeof base, shows, places, v->base[control], 0);
        scr_say(name->small, sizeof name->small, "BASE ");
        scr_say(name->small, sizeof name->small, base);
    }
}

static void scr_describe_focus(const screen_view_t *v, scr_cell_t *name, scr_cell_t *value)
{
    uint16_t ground = scr_ground(v);
    *name = (scr_cell_t){.kind = SCR_DRAWS_TEXTS, .y = 154, .w = 112, .h = 40, .ink = SCR_INK, .second = SCR_FAINT, .paper = ground, .face = SCR_FACE_VALUE};
    *value = (scr_cell_t){.kind = SCR_DRAWS_TEXT, .x = 112, .y = 154, .w = 128, .h = 40, .ink = scr_side_ink(v), .paper = ground, .face = SCR_FACE_HERO, .align = 2};
    if (v->store) {
        static const char *const DOING[9] = {"", "STORE", "STORE", "STORE", "PLAY FIRST", "WRITING", "STORED", "NOT STORED", "STORE"};
        scr_say(name->text, sizeof name->text, DOING[v->store % 9u]);
        scr_say(name->small, sizeof name->small, v->store == SCR_STORE_FAILED ? "OLD ONE SAFE" : v->store == SCR_STORE_PLAYS ? "STOPS SOUND" : v->store_what);
        value->ink = v->store == SCR_STORE_REPLACES || v->store == SCR_STORE_FAILED ? SCR_RED : SCR_INK;
        if (v->store == SCR_STORE_OPENING) { value->kind = SCR_DRAWS_PROGRESS; value->at = v->progress; }
        else scr_say(value->text, sizeof value->text, v->store_where);
    } else if (v->erases != SCR_NOBODY) {
        scr_say(name->text, sizeof name->text, v->erases < 16 ? "ERASE " : "CLEAR ALL");
        if (v->erases < 16) scr_say_number(name->text, sizeof name->text, v->erases + 1);
        value->kind = SCR_DRAWS_PROGRESS;
        value->ink = SCR_RED;
        value->at = v->progress;
    } else if (v->notice && !(v->alarm && (v->held || v->touched != SCR_NOBODY))) {
        value->ink = v->alarm ? SCR_RED : SCR_INK;
        if (!v->notice_value) { name->w = 4; value->x = 4; value->w = 236; scr_say(value->text, sizeof value->text, v->notice); return; }
        scr_say(name->text, sizeof name->text, v->notice);
        scr_say(name->small, sizeof name->small, v->notice_small);
        scr_say(value->text, sizeof value->text, v->notice_value);
    } else if (v->touched != SCR_NOBODY && v->touched >= SCR_LOW_KEY) {
        scr_say(name->text, sizeof name->text, SCR_PAGE[v->page].title);
        scr_say(value->text, sizeof value->text, v->chosen ? v->chosen : SCR_PAGE[v->page].low[v->touched - SCR_LOW_KEY]);
    } else if (v->touched != SCR_NOBODY) scr_describe_touched(v, name, value);
    else if (v->held) {
        scr_say(name->text, sizeof name->text, SCR_PAGE[v->page].title);
        scr_say(value->text, sizeof value->text, v->page == PAGE_PATCH ? v->sound : v->state);
    } else {
        scr_say(name->text, sizeof name->text, v->family);
        scr_say(name->small, sizeof name->small, v->flags);
        scr_say(value->text, sizeof value->text, v->sound);
    }
}

static void scr_place_label(const screen_view_t *v, uint32_t at, scr_cell_t *c)
{
    int32_t from[4], wide[4];
    for (uint32_t i = 0; i < 4u; i++) {
        uint32_t knob = i * 2u + (at & 1u);
        wide[i] = v->missing >> knob & 1u ? 0 : scr_wide_of(SCR_FACE_TEXT, SCR_JOB[scr_job(v, knob)].brief);
        from[i] = (int32_t)knob * 30 + 15 - wide[i] / 2;
        int32_t least = i ? from[i - 1u] + wide[i - 1u] + 3 : 0;
        if (from[i] < least) from[i] = least;
    }
    for (int32_t i = 3, most = 240; i >= 0; most = from[i--] - 3) if (from[i] + wide[i] > most) from[i] = most - wide[i];
    uint32_t i = at / 2u;
    int32_t left = i ? (from[i - 1u] + wide[i - 1u] + from[i]) / 2 : 0, right = i < 3u ? (from[i] + wide[i] + from[i + 1u]) / 2 : 240;
    c->x = (uint8_t)left;
    c->w = (uint8_t)(right - left);
    c->inset = (uint8_t)(from[i] - left);
    c->key = (uint8_t)wide[i];
    c->more[0] = (int16_t)(from[0] + from[1] * 3 + from[2] * 7 + from[3] * 31 + wide[0] * 5 + wide[1] * 11 + wide[2] * 13 + wide[3] * 17);
}

static void scr_describe_label(const screen_view_t *v, uint32_t at, scr_cell_t *c)
{
    *c = (scr_cell_t){0};
    if (v->store) {
        uint32_t line = at / 2u, there = at & 1u;
        if (line > 2u) return;
        *c = (scr_cell_t){.kind = SCR_DRAWS_TEXT, .x = (uint8_t)(there * 120u), .y = (uint8_t)(line ? 85u + line * 23u : 84u), .w = 120, .h = (uint8_t)(line ? 23u : 24u), .ink = there ? SCR_FAINT : SCR_INK, .face = SCR_FACE_TEXT, .align = (uint8_t)(there * 2u)};
        scr_say(c->text, sizeof c->text, there ? v->store_there[line] : v->store_now[line]);
        return;
    }
    if (!v->held) return;
    *c = (scr_cell_t){.kind = SCR_DRAWS_TEXT, .y = (uint8_t)(at & 1u ? 134 : 84), .h = 20, .paper = scr_ground(v), .face = SCR_FACE_TEXT, .align = 1};
    scr_place_label(v, at, c);
    c->ink = v->touched == at ? SCR_INK : scr_of_hold(v, at) ? scr_side_ink(v) : SCR_FAINT;
    if (!(v->missing >> at & 1u)) scr_say(c->text, sizeof c->text, SCR_JOB[scr_job(v, at)].brief);
}

static int16_t scr_turned(int32_t value) { return (int16_t)((value * 128 + VALUE_TOP / 2) / VALUE_TOP); }

static void scr_describe_arc(const screen_view_t *v, uint32_t knob, scr_cell_t *c)
{
    *c = (scr_cell_t){0};
    if (v->store || scr_top(v) == SCR_TOP_TAKE) return;
    *c = (scr_cell_t){.kind = SCR_DRAWS_ARC, .x = (uint8_t)(knob * 30u), .y = v->held ? 104 : 124, .w = 30, .h = 30, .paper = scr_ground(v)};
    c->ink = v->held && !scr_of_hold(v, knob) ? SCR_FAINT : scr_side_ink(v);
    c->align = (uint8_t)scr_origin(scr_job(v, knob));
    c->lit = v->touched == knob;
    c->at = v->missing >> knob & 1u ? -1 : scr_turned(v->value[knob]);
    c->more[0] = scr_turned(v->base[knob]);
    if (c->more[0] - c->at < 4 && c->at - c->more[0] < 4) c->more[0] = -1;
    c->more[1] = v->moves >> knob & 1u;
}

static void scr_describe_strip(const screen_view_t *v, scr_cell_t *c)
{
    uint32_t top = scr_top(v);
    *c = (scr_cell_t){0};
    if (top == SCR_TOP_STORE || (top == SCR_TOP_HOLD && scr_low(v) != SCR_LOW_STRIP)) return;
    *c = (scr_cell_t){.kind = SCR_DRAWS_STRIP, .y = top == SCR_TOP_HOLD ? 194 : 84, .w = 240, .h = top == SCR_TOP_HOLD ? 46 : 40};
    if (!v->strip) return;
    scr_state_inks(v->strip->state ? v->strip->state : SCR_PLAYS, &c->ink, &c->second);
    c->more[0] = (int16_t)v->strip->revision;
    c->more[1] = v->strip->bars;
    c->more[2] = (int16_t)((uintptr_t)v->strip >> 2);
    c->at = v->strip_at;
}

static void scr_describe_panel(const screen_view_t *v, scr_cell_t *c)
{
    uint32_t top = scr_top(v);
    *c = (scr_cell_t){0};
    if (!scr_takes(v) || (top != SCR_TOP_TAKE && scr_low(v) != SCR_LOW_PANEL)) return;
    int ends = v->loop[v->take].coming == SCR_PLAYS;
    *c = (scr_cell_t){.kind = SCR_DRAWS_PANEL, .y = top == SCR_TOP_TAKE ? 124 : 194, .w = 240, .h = top == SCR_TOP_TAKE ? 116 : 46, .paper = ends ? SCR_GREEN : SCR_RED, .ink = ends ? SCR_GROUND : SCR_INK};
    c->more[0] = (int16_t)v->take_length;
    scr_say_take(v, c->small, sizeof c->small);
    scr_say_taken(v, c->text, sizeof c->text);
}

static const uint8_t SCR_MODE_KEY[SCR_MODES] = {3, 1, 8, 10};
static const char SCR_MODE_RESTS[SCR_MODES][8] = {"OFF", "POWERS", "PLAIN", "PLAIN"};

static const char *scr_mode_on(const screen_view_t *v, uint32_t mode)
{
    const char *now = v->modes[mode], *rests = SCR_MODE_RESTS[mode];
    if (!now) return 0;
    for (uint32_t i = 0; now[i] == rests[i]; i++) if (!now[i]) return 0;
    return now;
}

static void scr_describe_mode(const screen_view_t *v, uint32_t key, scr_cell_t *c)
{
    for (uint32_t mode = 0; mode < SCR_MODES; mode++) {
        const char *on = SCR_MODE_KEY[mode] == key ? scr_mode_on(v, mode) : 0;
        if (!on) continue;
        c->lit = 1;
        if (mode > SCR_MODE_LENGTHS) continue;
        c->text[0] = 0;
        scr_say(c->text, 4, on);
    }
}

static void scr_describe_choice(const screen_view_t *v, uint32_t key, scr_cell_t *c)
{
    static const uint8_t FROM[12] = {0, 0, 35, 51, 69, 103, 103, 137, 153, 171, 187, 205}, UNTIL[12] = {35, 51, 69, 103, 103, 137, 153, 171, 187, 205, 240, 240};
    static const uint8_t LEFT[12] = {1, 18, 35, 52, 69, 103, 120, 137, 154, 171, 188, 205};
    int black = 0x54A >> key & 1, bare = v->page == PAGE_PATCH && key < 10u && !(v->filled >> key & 1u);
    *c = (scr_cell_t){.kind = SCR_DRAWS_KEY, .x = FROM[key], .y = (uint8_t)(black ? 194 : 217), .w = (uint8_t)(UNTIL[key] - FROM[key]), .h = 23, .face = SCR_FACE_LABEL, .align = 1};
    c->inset = (uint8_t)(LEFT[key] - FROM[key]);
    c->key = 33;
    c->lit = v->choices >> key & 1u;
    scr_say(c->text, sizeof c->text, SCR_PAGE[v->page].low[key]);
    if (v->page == PAGE_GLOBE) scr_describe_mode(v, key, c);
    c->paper = c->lit ? scr_side_ink(v) : bare ? SCR_GROUND : black ? SCR_SHADE : SCR_RGB(205, 200, 214);
    c->ink = bare && !c->lit ? SCR_FAINT : c->lit || !black ? SCR_GROUND : SCR_INK;
}

static void scr_describe_fader(const screen_view_t *v, uint32_t fader, scr_cell_t *c)
{
    uint32_t control = CONTROL_KNOBS + fader, job = scr_job(v, control);
    int moving = job == J_KEYS || job == J_LOOPS || job == J_DRUMS;
    *c = (scr_cell_t){.kind = SCR_DRAWS_FADER, .x = (uint8_t)(160u + fader * 20u), .y = 194, .w = 20, .h = 46, .ink = v->limits && job == J_LOOPS ? SCR_RED : scr_side_ink(v), .second = SCR_SHADE, .key = SCR_FADER_FOOT};
    c->lit = v->touched == control;
    c->at = (int16_t)(v->value[control] * 42 / VALUE_TOP);
    c->more[0] = c->at;
    if (v->moves >> control & 1u) c->more[1] = c->at < 21 ? 12 : SCR_FADER_FOOT - 9;
    if (moving && v->loud[fader] != SCR_NOBODY) c->at = (int16_t)(v->loud[fader] * 42 / 127);
}

static void scr_describe_bottom(const screen_view_t *v, uint32_t part, scr_cell_t *c)
{
    uint32_t low = scr_low(v);
    *c = (scr_cell_t){0};
    if (low == SCR_LOW_KEYS) { scr_describe_choice(v, part, c); return; }
    if (low == SCR_LOW_STORE) {
        int offered = v->store == SCR_STORE_EMPTY_PLACE || v->store == SCR_STORE_REPLACES;
        if (part > 1u) return;
        *c = (scr_cell_t){.kind = SCR_DRAWS_KEY, .x = (uint8_t)(part * 120u), .y = 194, .w = 120, .h = 46, .inset = 1, .key = 118, .face = SCR_FACE_TEXT, .align = 1, .ink = SCR_GROUND, .paper = SCR_INK};
        if (!offered && (part || (v->store != SCR_STORE_PLAYS && v->store != SCR_STORE_FULL))) { c->kind = SCR_DRAWS_TEXT; c->paper = SCR_GROUND; return; }
        if (part) c->paper = v->store == SCR_STORE_REPLACES ? SCR_RED : SCR_GREEN;
        scr_say(c->text, sizeof c->text, !part ? "DROP" : v->store == SCR_STORE_REPLACES ? "REPLACE" : "STORE");
        return;
    }
    if (low != SCR_LOW_CURVES || part > 5u) return;
    if (part > 1u) { scr_describe_fader(v, part - 2u, c); return; }
    int mix = v->held && v->page == PAGE_BIG;
    if (mix && part) return;
    *c = (scr_cell_t){.kind = part ? SCR_DRAWS_ENVELOPE : SCR_DRAWS_FILTER, .x = (uint8_t)(part * 80u), .y = 194, .w = mix ? 160 : 80, .h = 46, .ink = scr_side_ink(v), .second = SCR_SHADE};
    if (part) {
        for (uint32_t i = 0; i < 4u; i++) c->more[i] = (int16_t)(v->envelope[i] >> 7);
        c->at = v->held && v->touched >= F1 && v->touched <= F4 ? (int16_t)(v->touched - F1) : -1;
        return;
    }
    c->more[0] = (int16_t)((mix ? v->value[K4] : v->cutoff) >> 6);
    c->more[1] = (int16_t)((mix ? 2000 : v->resonance) >> 7);
    c->more[2] = !mix && v->side;
}

static void scr_describe(const screen_view_t *v, uint32_t cell, scr_cell_t *c)
{
    scr_cell_t other;
    if (cell < SCR_CELL_LOUD) scr_describe_loop(v, cell, c);
    else if (cell < SCR_CELL_PLACE) scr_describe_loud(v, cell - SCR_CELL_LOUD, c);
    else if (cell < SCR_CELL_BAR) scr_describe_place(v, cell - SCR_CELL_PLACE, c);
    else if (cell == SCR_CELL_BAR) scr_describe_bar(v, c);
    else if (cell == SCR_CELL_TEMPO) scr_describe_tempo(v, c);
    else if (cell == SCR_CELL_NAME) scr_describe_focus(v, c, &other);
    else if (cell == SCR_CELL_VALUE) scr_describe_focus(v, &other, c);
    else if (cell < SCR_CELL_ARC) scr_describe_label(v, cell - SCR_CELL_LABEL, c);
    else if (cell < SCR_CELL_STRIP) scr_describe_arc(v, cell - SCR_CELL_ARC, c);
    else if (cell == SCR_CELL_STRIP) scr_describe_strip(v, c);
    else if (cell == SCR_CELL_PANEL) scr_describe_panel(v, c);
    else scr_describe_bottom(v, cell - SCR_CELL_BOTTOM, c);
    if ((cell == SCR_CELL_NAME || cell == SCR_CELL_VALUE) && scr_top(v) == SCR_TOP_TAKE) *c = (scr_cell_t){0};
}

#include "draw.h"

typedef uint32_t __attribute__((may_alias)) scr_word_t;
static uint32_t scr_summed(uint32_t sum, const void *from, uint32_t words)
{
    for (const scr_word_t *word = from; words--; word++) { sum = (sum ^ *word) * 16777619u; sum ^= sum >> 15; }
    return sum;
}

static uint32_t scr_print(const scr_cell_t *c)
{
    uint32_t sum = scr_summed(2166136261u, c, sizeof *c / 4u);
    return sum ? sum : 1u;
}

static uint32_t scr_mixed_text(uint32_t sum, const char *text)
{
    while (text && *text) sum = (sum ^ (uint8_t)*text++) * 16777619u;
    return sum * 31u;
}

static uint32_t scr_seen(const screen_view_t *v)
{
    uint32_t beat = v->beat, blink = v->runs ? 0u : v->now_ms >> 8 & 1u;
    const char *const words[] = {v->sound, v->family, v->flags, v->state, v->chosen, v->notice, v->notice_small, v->notice_value, v->store_what, v->store_where};
    uint32_t sum = scr_summed(beat * 2u + blink, v->value, (uint32_t)(sizeof *v - __builtin_offsetof(screen_view_t, value)) / 4u);
    if (v->strip) sum = scr_summed(sum, v->strip, __builtin_offsetof(scr_strip_t, mark) / 4u);
    for (uint32_t i = 0; i < CONTROL_COUNT; i++) if (v->given[i]) sum = scr_mixed_text(sum, v->given[i]);
    for (uint32_t i = 0; i < sizeof words / sizeof words[0]; i++) if (words[i]) sum = scr_mixed_text(sum, words[i]);
    for (uint32_t i = 0; i < SCR_MODES && v->held; i++) sum = scr_mixed_text(sum, v->modes[i]);
    for (uint32_t i = 0; i < 3u && v->store; i++) sum = scr_mixed_text(scr_mixed_text(sum, v->store_now[i]), v->store_there[i]);
    return sum;
}

static void screen_start(screen_t *s)
{
    __builtin_memset(s, 0, sizeof *s);
    s->touched = s->top = s->low = s->current = SCR_NOBODY;
}

static uint32_t (*scr_columns(screen_t *s, uint32_t cell))[SCR_COLUMNS]
{
    if (cell == SCR_CELL_VALUE) return s->focus;
    switch (s->cell.kind) {
    case SCR_DRAWS_FILTER: return s->curve[0];
    case SCR_DRAWS_ENVELOPE: return s->curve[1];
    case SCR_DRAWS_PANEL: return s->panel;
    default: return 0;
    }
}

static int scr_only_changed(uint32_t *known, const scr_cell_t *c, uint32_t rows, screen_rect_t *out, uint16_t *pixels)
{
    uint32_t first = SCR_COLUMNS, last = 0;
    for (uint32_t k = 0; k * SCR_COLUMN < c->w; k++) {
        uint32_t sum = 2166136261u ^ (uint32_t)c->x << 8 ^ c->w, right = (k + 1u) * SCR_COLUMN < c->w ? (k + 1u) * SCR_COLUMN : c->w;
        for (uint32_t y = 0; y < rows; y++) for (uint32_t x = k * SCR_COLUMN; x < right; x++) sum = (sum ^ pixels[y * c->w + x]) * 16777619u;
        if (known[k] == sum) continue;
        known[k] = sum;
        if (first == SCR_COLUMNS) first = k;
        last = k;
    }
    if (first == SCR_COLUMNS) return 0;
    uint32_t from = first * SCR_COLUMN, to = (last + 1u) * SCR_COLUMN < c->w ? (last + 1u) * SCR_COLUMN : c->w, wide = to - from;
    if (wide < c->w) for (uint32_t y = 0; y < rows; y++) for (uint32_t x = 0; x < wide; x++) pixels[y * wide + x] = pixels[y * c->w + from + x];
    out->x = (uint8_t)(c->x + from);
    out->w = (uint8_t)wide;
    return 1;
}

static int scr_band(screen_t *s, screen_rect_t *out, uint16_t *pixels)
{
    const scr_cell_t *c = &s->cell;
    uint32_t cell = s->current, most = s->right - s->left > 120 ? SCR_BAND / 2 : SCR_BAND, top = s->above + s->band * most, rows = s->below - top < most ? s->below - top : most, band = s->band++;
    scr_canvas_t to = {pixels, s->left, (int16_t)top, (int16_t)(s->right - s->left), (int16_t)rows};
    if (top + rows >= s->below) s->current = SCR_NOBODY;
    scr_fill(&to, s->left, (int32_t)top, s->right - s->left, (int32_t)rows, c->kind == SCR_DRAWS_KEY || c->kind == SCR_DRAWS_BAR ? SCR_GROUND : c->paper);
    scr_draw(&to, c, s->strip);
    *out = (screen_rect_t){(uint8_t)(c->x + s->left), (uint8_t)(c->y + top), (uint8_t)(s->right - s->left), (uint8_t)rows};
    uint32_t (*known)[SCR_COLUMNS] = scr_columns(s, cell);
    return known ? scr_only_changed(known[band], c, rows, out, pixels) : 1;
}

static void scr_forget(uint32_t (*known)[SCR_COLUMNS], uint32_t bands)
{
    for (uint32_t i = 0; i < bands * SCR_COLUMNS; i++) known[i / SCR_COLUMNS][i % SCR_COLUMNS] = 0;
}

static void scr_reshape(screen_t *s, const screen_view_t *v, uint32_t cell)
{
    if (cell < SCR_CELL_BAR) {
        uint8_t y, h;
        scr_loop_row(v, 0, &y, &h);
        if (scr_bars(v)) h |= 128u;
        if (s->tall == h) return;
        s->tall = h;
        s->again = 1;
        for (uint32_t i = 0; i < SCR_CELL_BAR; i++) s->drawn[i] = 0;
    } else if (cell == SCR_CELL_NAME || cell == SCR_CELL_VALUE) {
        uint8_t edge = cell == SCR_CELL_NAME ? s->cell.w : s->cell.x;
        if (s->focus_left == edge) return;
        s->focus_left = edge;
        s->again = 1;
        scr_forget(s->focus, SCR_BANDS);
        s->drawn[SCR_CELL_NAME] = s->drawn[SCR_CELL_VALUE] = 0;
        s->next = SCR_CELL_NAME;
    } else if (cell >= SCR_CELL_LABEL && cell < SCR_CELL_ARC) {
        uint32_t row = (cell - SCR_CELL_LABEL) & 1u;
        if (s->edges[row] == s->cell.more[0]) return;
        s->edges[row] = s->cell.more[0];
        s->again = 1;
        for (uint32_t i = SCR_CELL_LABEL + row; i < SCR_CELL_ARC; i += 2u) s->drawn[i] = 0;
    }
}

static void scr_take(screen_t *s, const screen_view_t *v, uint32_t cell)
{
    scr_cell_t *c = &s->cell;
    scr_describe(v, cell, c);
    scr_reshape(s, v, cell);
    int across = c->kind == SCR_DRAWS_PLACE || c->kind == SCR_DRAWS_BAR || c->kind == SCR_DRAWS_STRIP, up = c->kind == SCR_DRAWS_FADER || c->kind == SCR_DRAWS_LOUD;
    int16_t at = c->at;
    if (across || up) c->at = 0;
    uint32_t print = scr_print(c), was = s->reached[cell];
    c->at = at;
    s->left = s->above = 0;
    s->right = c->w;
    s->below = c->h;
    if (print == s->drawn[cell]) {
        if (!(across || up) || was == (uint32_t)at) return;
        uint32_t low = was < (uint32_t)at ? was : (uint32_t)at, high = was < (uint32_t)at ? (uint32_t)at : was;
        if (across) {
            high += c->kind == SCR_DRAWS_STRIP ? 2u : 0u;
            s->left = (uint8_t)low;
            s->right = high < c->w ? (uint8_t)high : c->w;
            if (s->left >= s->right) { s->reached[cell] = (uint8_t)at; return; }
        } else { s->above = (uint8_t)(c->key - high); s->below = (uint8_t)(c->key - low); }
    }
    s->drawn[cell] = print;
    if (across || up) s->reached[cell] = (uint8_t)at;
    if (c->kind == SCR_DRAWS_NOTHING) return;
    s->strip = v->strip;
    s->current = (uint8_t)cell;
    s->band = 0;
}

static void scr_lay_out(screen_t *s, uint32_t top, uint32_t low)
{
    int strip_stays = top < SCR_TOP_HOLD && s->top < SCR_TOP_HOLD, only_low = top == s->top;
    if (s->current != SCR_NOBODY) { s->drawn[s->current] = 0; s->current = SCR_NOBODY; }
    for (uint32_t i = only_low ? SCR_CELL_STRIP : SCR_CELL_NAME; i < SCR_CELLS; i++) if (i != SCR_CELL_STRIP || !strip_stays) s->drawn[i] = 0;
    if (!only_low) scr_forget(s->focus, SCR_BANDS);
    scr_forget(s->curve[0], SCR_BANDS);
    scr_forget(s->curve[1], SCR_BANDS);
    scr_forget(s->panel, SCR_PANEL_BANDS);
    s->top = (uint8_t)top;
    s->low = (uint8_t)low;
    s->next = SCR_CELL_NAME;
}

static int screen_busy(const screen_t *s) { return s->clean < SCR_CELLS || s->current != SCR_NOBODY; }

static int screen_next(screen_t *s, const screen_view_t *v, screen_rect_t *out, uint16_t *pixels)
{
    uint32_t seen = scr_seen(v), top = scr_top(v), low = scr_low(v);
    if (seen != s->seen) { s->seen = seen; s->clean = 0; }
    if (!screen_busy(s)) return 0;
    if (top != s->top || low != s->low) scr_lay_out(s, top, low);
    if (v->touched != s->touched) { s->touched = v->touched; s->next = SCR_CELL_NAME; }
    while (s->current == SCR_NOBODY && s->clean < SCR_CELLS) {
        uint32_t cell = s->next;
        s->next = (uint8_t)((cell + 1u) % SCR_CELLS);
        s->again = 0;
        scr_take(s, v, cell);
        s->clean = s->again || s->current != SCR_NOBODY ? 0 : (uint8_t)(s->clean + 1u);
    }
    return s->current != SCR_NOBODY && scr_band(s, out, pixels);
}
