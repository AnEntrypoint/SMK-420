/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "faces.h"
#include "pages.h"

enum { LOOP_EMPTY, LOOP_RECORDS, LOOP_FINISHES, LOOP_PLAYS, LOOP_MUTED, LOOP_WAITS };
enum { LINK_NONE, LINK_THERE, LINK_LOST };
enum { NOBODY = 255, LOW_KEY_TOUCHED = 12, FULL_VALUE = 16383, BEAT = 64, BAR = 4 * BEAT };
enum { STORE_CLOSED, STORE_OPENING, STORE_EMPTY_PLACE, STORE_REPLACES, STORE_PLAYS, STORE_WRITES, STORE_DONE, STORE_FAILED };

typedef struct { uint32_t start; uint16_t length; uint8_t state, level; } loop_view_t;

typedef struct {
    uint32_t beat, now_ms;
    int32_t value[12], place[4], cutoff, resonance, envelope[4];
    loop_view_t loop[16];
    const char *sound, *family, *given, *notice, *flags, *store_what, *store_where;
    uint16_t tempo, choices;
    uint8_t runs, link, keys_to, drums_low, take, picked, page, held, touched, touched_now, erases, progress, store, smk_loops, one_way, station;
    uint8_t missing;
} screen_view_t;

enum {
    CELL_LOOP = 0, CELL_BAR = 16, CELL_TEMPO, CELL_FOCUS_NAME, CELL_FOCUS_VALUE, CELL_LABEL, CELL_ARC = CELL_LABEL + 8,
    CELL_BOTTOM = CELL_ARC + 8, CELL_COUNT = CELL_BOTTOM + 12
};
enum {
    KIND_NOTHING, KIND_LOOP, KIND_BAR, KIND_TEXT, KIND_TWO_TEXTS, KIND_ARC, KIND_KEY, KIND_FADER, KIND_FILTER, KIND_ENVELOPE, KIND_PROGRESS
};
enum { FACE_LABEL, FACE_TEXT, FACE_VALUE, FACE_HERO };
enum { FROM_LEFT, FROM_MIDDLE, FROM_RIGHT };

typedef struct {
    uint8_t kind, x, y, w, h, face, align, lit, inset, key;
    uint16_t ink, paper, second;
    int16_t at, more[5];
    char text[16], small[16];
} cell_t;

enum { BAND = 24, SCREEN_PIXELS = 240 * BAND, COLUMN = 8, MOST_COLUMNS = 30, MOST_BANDS = 3 };
typedef struct { uint8_t x, y, w, h; } screen_rect_t;
typedef struct {
    uint32_t drawn[CELL_COUNT], focus[MOST_BANDS][MOST_COLUMNS], curve[2][MOST_BANDS][MOST_COLUMNS];
    cell_t cell;
    uint8_t reached[CELL_BAR + 1], next, touched, page, current, band, from, to, focus_left;
} screen_t;

#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))

#define INK RGB(243, 238, 248)
#define GROUND 0
#define SHADE RGB(44, 41, 56)
#define FAINT RGB(120, 114, 140)
#define RED RGB(255, 40, 48)
#define DARK_RED RGB(110, 12, 20)
#define GREEN RGB(40, 220, 90)
#define DARK_GREEN RGB(10, 78, 34)
#define YELLOW RGB(255, 205, 40)
#define DARK_YELLOW RGB(84, 66, 8)
static const uint16_t SIDE_INK[3] = {RGB(255, 168, 56), RGB(84, 164, 255), RGB(64, 220, 190)};

static void say(char *to, uint32_t room, const char *from)
{
    uint32_t i = 0;
    while (to[i]) i++;
    while (from && *from && i + 1u < room) to[i++] = *from++;
    to[i] = 0;
}

static void say_number(char *to, uint32_t room, int32_t number)
{
    char digits[12];
    uint32_t i = sizeof digits - 1u, size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    digits[i] = 0;
    do digits[--i] = (char)('0' + size % 10u); while (size /= 10u);
    if (number < 0) digits[--i] = '-';
    say(to, room, digits + i);
}

static void say_tenths(char *to, uint32_t room, int32_t tenths)
{
    if (tenths < 0) { say(to, room, "-"); tenths = -tenths; }
    say_number(to, room, tenths / 10);
    say(to, room, ".");
    say_number(to, room, tenths % 10);
}

static uint32_t doubled(uint32_t from, uint32_t octaves_q12)
{
    uint32_t part = octaves_q12 & 4095u, curve = 4096u + part - (part * (4096u - part) >> 12) * 1409u / 4096u;
    uint64_t whole = (uint64_t)from << (octaves_q12 >> 12);
    return (uint32_t)(whole * curve >> 12);
}

static const char *step_of(const char *const *names, uint32_t count, int32_t value)
{
    uint32_t step = (uint32_t)value * count / (FULL_VALUE + 1u);
    return names[step < count ? step : count - 1u];
}

static void say_hertz(char *to, uint32_t room, uint32_t tenths)
{
    if (tenths >= 10000u) { say_tenths(to, room, (int32_t)((tenths + 500u) / 1000u)); say(to, room, "k"); }
    else say_number(to, room, (int32_t)((tenths + 5u) / 10u));
}

static void say_milliseconds(char *to, uint32_t room, uint32_t microseconds)
{
    if (microseconds >= 1000000u) { say_tenths(to, room, (int32_t)((microseconds + 50000u) / 100000u)); say(to, room, "s"); }
    else if (microseconds >= 10000u) say_number(to, room, (int32_t)((microseconds + 500u) / 1000u));
    else say_tenths(to, room, (int32_t)((microseconds + 50u) / 100u));
}

static int32_t from_middle(int32_t value)
{
    int32_t away = value - 8192, dead = 246, span = 8191 - dead;
    int32_t past = away > dead ? away - dead : away < -dead ? away + dead : 0;
    int32_t percent = (past * 200 / span + (past < 0 ? -1 : 1)) / 2;
    return past ? percent ? percent : past < 0 ? -1 : 1 : 0;
}

static void say_signed(char *to, uint32_t room, int32_t number)
{
    if (number > 0) say(to, room, "+");
    say_number(to, room, number);
}

static void say_value(char *to, uint32_t room, uint32_t shows, int32_t value, const char *given)
{
    static const char *const BEATS[13] = {"1/64", "1/32", "1/16T", "1/32.", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/4.", "1/2"};
    static const char *const RATES[8] = {"OFF", "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32"};
    static const char *const SPEEDS[5] = {"x1/4", "x1/2", "x1", "x2", "x4"};
    static const char *const LENGTHS[6] = {"1/2", "1", "2", "4", "8", "16"};
    int32_t percent = (value * 200 / FULL_VALUE + 1) / 2, middle = from_middle(value);
    to[0] = 0;
    switch (shows) {
    case SHOWS_PERCENT: say_number(to, room, percent); break;
    case SHOWS_FEEDBACK: say_number(to, room, percent * 11 / 10); break;
    case SHOWS_TWO_WAY: case SHOWS_GATE_PUMP: case SHOWS_PHASER_FLANGER: case SHOWS_SUB_NOISE:
        if (shows == SHOWS_TWO_WAY) say_signed(to, room, middle);
        else say_number(to, room, middle < 0 ? -middle : middle);
        break;
    case SHOWS_GLIDE:
        if (middle <= 0) say(to, room, "POLY");
        else { say_number(to, room, middle * 5); }
        break;
    case SHOWS_BEATS: say(to, room, step_of(BEATS, 13, value)); break;
    case SHOWS_RATE: say(to, room, step_of(RATES, 8, value)); break;
    case SHOWS_SPEED: say(to, room, step_of(SPEEDS, 5, value)); break;
    case SHOWS_BARS: say(to, room, step_of(LENGTHS, 6, value)); break;
    case SHOWS_FILTER:
        if (!middle) say(to, room, "OPEN");
        else if (middle < 0) say_hertz(to, room, doubled(1500u, (uint32_t)(100 + middle) * 291u));
        else say_hertz(to, room, doubled(200u, (uint32_t)middle * 337u));
        break;
    case SHOWS_LOW_CUT:
        if (!percent) say(to, room, "OPEN");
        else say_hertz(to, room, doubled(200u, (uint32_t)value * 5u / 2u));
        break;
    case SHOWS_HIGH_CUT:
        if (percent >= 100) say(to, room, "OPEN");
        else say_hertz(to, room, doubled(200u, (uint32_t)value * 5u / 2u));
        break;
    case SHOWS_SEMITONES: say_signed(to, room, ((value * 24 + FULL_VALUE / 2) / FULL_VALUE) - 12); break;
    case SHOWS_LEVEL:
        if (value < 164) say(to, room, "OFF");
        else if (value >= 12288) say_signed(to, room, (value - 12288) * 6 / 4095);
        else say_number(to, room, -(12288 - value) * 60 / 12124);
        break;
    case SHOWS_SCALED_TIME:
        say(to, room, "x");
        { uint32_t tenths = doubled(12500u, (uint32_t)value * 3u / 2u) / 10000u; if (tenths >= 95u) say_number(to, room, (int32_t)((tenths + 5u) / 10u)); else say_tenths(to, room, (int32_t)tenths); }
        break;
    case SHOWS_TEMPO: say_tenths(to, room, 400 + value * 2000 / FULL_VALUE); break;
    case SHOWS_SECONDS: say_milliseconds(to, room, doubled(300000u, (uint32_t)value * 5u / 3u)); break;
    case SHOWS_ATTACK: say_milliseconds(to, room, doubled(1000u, (uint32_t)value * 3u)); break;
    case SHOWS_DECAY: say_milliseconds(to, room, doubled(5000u, (uint32_t)value * 11u / 4u)); break;
    case SHOWS_MILLISECONDS: say_number(to, room, value * 120 / FULL_VALUE); break;
    case SHOWS_SWING: say_number(to, room, 50 + value * 25 / FULL_VALUE); break;
    case SHOWS_OCTAVES: say_number(to, room, 1 + value * 4 / (FULL_VALUE + 1)); break;
    case SHOWS_ON: say(to, room, value > 8192 ? "ON" : "OFF"); break;
    case SHOWS_GIVEN: say(to, room, given ? given : ""); break;
    default: break;
    }
    if (given && *given && shows != SHOWS_GIVEN) { to[0] = 0; say(to, room, given); }
}

static const char *unit_of(uint32_t shows, int32_t value)
{
    int32_t middle = from_middle(value);
    switch (shows) {
    case SHOWS_PERCENT: case SHOWS_SWING: case SHOWS_FEEDBACK: return "%";
    case SHOWS_LEVEL: return "dB";
    case SHOWS_FILTER: return middle < 0 ? "LOW-PASS" : middle > 0 ? "HIGH-PASS" : "";
    case SHOWS_LOW_CUT: case SHOWS_HIGH_CUT: return "Hz";
    case SHOWS_SEMITONES: return "SEMITONES";
    case SHOWS_TEMPO: return "BPM";
    case SHOWS_BEATS: case SHOWS_RATE: return "BEAT";
    case SHOWS_BARS: return "BARS";
    case SHOWS_GATE_PUMP: return middle < 0 ? "GATE" : middle > 0 ? "PUMP" : "OFF";
    case SHOWS_PHASER_FLANGER: return middle < 0 ? "PHASER" : middle > 0 ? "FLANGER" : "OFF";
    case SHOWS_SUB_NOISE: return middle < 0 ? "SUB" : middle > 0 ? "NOISE" : "OFF";
    case SHOWS_GLIDE: return middle > 0 ? "ms MONO" : "";
    case SHOWS_ATTACK: case SHOWS_DECAY: case SHOWS_SECONDS: case SHOWS_MILLISECONDS: return "TIME";
    default: return "";
    }
}

static uint32_t origin_of(uint32_t shows)
{
    switch (shows) {
    case SHOWS_TWO_WAY: case SHOWS_FILTER: case SHOWS_SEMITONES: case SHOWS_GATE_PUMP: case SHOWS_PHASER_FLANGER:
    case SHOWS_SUB_NOISE: case SHOWS_GLIDE: case SHOWS_SCALED_TIME: return FROM_MIDDLE;
    case SHOWS_HIGH_CUT: return FROM_RIGHT;
    default: return FROM_LEFT;
    }
}

static void say_name(char *to, uint32_t room, const char *name, int whole)
{
    uint32_t i = 0;
    for (; name && *name && i + 1u < room; name++) {
        if (*name != '|') to[i++] = *name;
        else if (!whole) break;
    }
    to[i] = 0;
}

static int32_t wide_of(const face_t *f, const char *text)
{
    int32_t wide = 0;
    for (; *text; text++) {
        uint8_t code = (uint8_t)*text;
        if (code >= 'a' && code > f->last) code -= 32;
        wide += code < f->first || code > f->last ? 0 : f->glyphs[code - f->first].advance;
    }
    return (wide + 8) >> 4;
}

static int blink(const screen_view_t *v) { return v->runs ? !(v->beat >> 5 & 1u) : !(v->now_ms >> 8 & 1u); }

static const page_t *page_of(const screen_view_t *v) { return &PAGES[v->page < PAGE_COUNT ? v->page : PAGE_FIXED]; }

static uint32_t colour_side(const screen_view_t *v)
{
    if (v->page == PAGE_SEQ) return SIDE_SMK;
    if (v->page == PAGE_KNOB_BANK) return v->link == LINK_THERE ? SIDE_MC420 : SIDE_SMK;
    return v->keys_to == SIDE_MC420 ? SIDE_MC420 : SIDE_SMK;
}

static void describe_loop(const screen_view_t *v, uint32_t pad, cell_t *c)
{
    const loop_view_t *l = &v->loop[pad];
    int on = blink(v);
    *c = (cell_t){.kind = KIND_LOOP, .x = (uint8_t)(pad % 8u * 30u), .y = (uint8_t)(pad / 8u * 25u), .w = 28, .h = 23, .paper = SHADE, .ink = SHADE};
    c->more[0] = (int16_t)(l->state == LOOP_EMPTY ? 0 : v->page == PAGE_FADER_BANK ? 2 + l->level * 21 / 127 : 23);
    c->lit = v->picked == pad;
    if (l->state == LOOP_EMPTY) { c->more[1] = 1; return; }
    if (l->length && l->state != LOOP_RECORDS && l->state != LOOP_FINISHES)
        c->at = (int16_t)((v->beat - l->start) % l->length * 28u / l->length);
    else c->at = 28;
    switch (l->state) {
    case LOOP_RECORDS: c->ink = on ? RED : DARK_RED; c->paper = DARK_RED; c->more[0] = 23; break;
    case LOOP_FINISHES: c->ink = on ? GREEN : DARK_GREEN; c->paper = DARK_GREEN; c->more[0] = 23; break;
    case LOOP_MUTED: c->ink = YELLOW; c->paper = DARK_YELLOW; break;
    case LOOP_WAITS: c->ink = on ? GREEN : DARK_YELLOW; c->paper = on ? DARK_GREEN : DARK_YELLOW; break;
    default: c->ink = GREEN; c->paper = DARK_GREEN; break;
    }
    if (v->erases == pad) { c->ink = RED; c->paper = SHADE; c->at = (int16_t)(v->progress * 28 / 100); c->more[0] = 23; }
}

static void describe_bar(const screen_view_t *v, cell_t *c)
{
    *c = (cell_t){.kind = KIND_BAR, .y = 50, .w = 156, .h = 24, .ink = v->runs ? INK : FAINT, .paper = SHADE};
    c->at = (int16_t)(v->beat % BAR * 156u / BAR);
    if (v->take == NOBODY) return;
    uint32_t taken = v->beat - v->loop[v->take].start;
    c->paper = RED;
    c->kind = KIND_TWO_TEXTS;
    c->ink = INK;
    c->face = FACE_VALUE;
    c->align = 2;
    c->at = 0;
    say(c->small, sizeof c->small, "REC ");
    say_number(c->small, sizeof c->small, v->take + 1);
    say_number(c->text, sizeof c->text, (int32_t)(taken / BAR) + 1);
    say(c->text, sizeof c->text, ".");
    say_number(c->text, sizeof c->text, (int32_t)(taken % BAR / BEAT) + 1);
}

static void describe_tempo(const screen_view_t *v, cell_t *c)
{
    *c = (cell_t){.kind = KIND_TEXT, .x = 156, .y = 50, .w = 84, .h = 24, .ink = v->link == LINK_LOST ? RED : INK, .paper = GROUND, .face = FACE_TEXT, .align = 2};
    if (v->link == LINK_LOST) say(c->text, sizeof c->text, "NO LINK");
    else say_tenths(c->text, sizeof c->text, v->tempo);
}

static const control_name_t *control_of(const screen_view_t *v, uint32_t control)
{
    const page_t *page = page_of(v);
    return control < 8u ? &page->knob[control] : &(v->page == PAGE_SOUND && !v->held ? &PAGES[PAGE_FIXED] : page)->fader[control - 8u];
}

static void describe_focus(const screen_view_t *v, cell_t *name, cell_t *value)
{
    uint16_t side = SIDE_INK[colour_side(v)];
    *name = (cell_t){.kind = KIND_TWO_TEXTS, .y = 142, .w = 104, .h = 44, .ink = INK, .second = FAINT, .paper = GROUND, .face = FACE_TEXT};
    *value = (cell_t){.kind = KIND_TEXT, .x = 104, .y = 142, .w = 136, .h = 44, .ink = side, .paper = GROUND, .face = FACE_HERO, .align = 2};
    if (v->store) {
        static const char *const DOING[8] = {"", "STORE", "STORE", "STORE", "PLAY FIRST", "WRITING", "STORED", "NOT STORED"};
        say(name->text, sizeof name->text, DOING[v->store & 7u]);
        say(name->small, sizeof name->small, v->store == STORE_FAILED ? "OLD ONE SAFE" : v->store == STORE_PLAYS ? "STOPS SOUND" : v->store_what);
        value->face = FACE_VALUE;
        value->ink = v->store == STORE_REPLACES || v->store >= STORE_FAILED ? RED : INK;
        if (v->store == STORE_OPENING) { value->kind = KIND_PROGRESS; value->at = v->progress; }
        else say(value->text, sizeof value->text, v->store_where);
        return;
    }
    if (v->erases != NOBODY) {
        say(name->text, sizeof name->text, v->erases < 16 ? "ERASE " : "CLEAR ALL");
        if (v->erases < 16) say_number(name->text, sizeof name->text, v->erases + 1);
        say(name->small, sizeof name->small, "LET GO: KEEP");
        *value = (cell_t){.kind = KIND_PROGRESS, .x = 104, .y = 142, .w = 136, .h = 44, .ink = RED, .paper = GROUND, .at = v->progress};
        return;
    }
    if (v->notice) {
        name->w = 60;
        value->x = 60; value->w = 180;
        value->ink = INK;
        say(value->text, sizeof value->text, v->notice);
        return;
    }
    if (v->touched != NOBODY && v->touched >= LOW_KEY_TOUCHED) {
        say(name->text, sizeof name->text, page_of(v)->title);
        say(value->text, sizeof value->text, v->given ? v->given : page_of(v)->low[v->touched - LOW_KEY_TOUCHED]);
        return;
    }
    if (v->touched != NOBODY && control_of(v, v->touched)->name) {
        const control_name_t *control = control_of(v, v->touched);
        say_name(name->text, sizeof name->text, control->name, 1);
        say(name->small, sizeof name->small, unit_of(control->shows, v->value[v->touched]));
        say_value(value->text, sizeof value->text, control->shows, v->value[v->touched], v->given);
        return;
    }
    if (v->held && v->page != PAGE_PATCH && v->page != PAGE_PATCH_MC420) {
        name->w = 60;
        value->x = 60; value->w = 180;
        say(value->text, sizeof value->text, page_of(v)->title);
        return;
    }
    say(name->text, sizeof name->text, v->family);
    say(name->small, sizeof name->small, v->flags);
    say(value->text, sizeof value->text, v->sound);
}

static void describe_label(const screen_view_t *v, uint32_t knob, cell_t *c)
{
    static const uint8_t FROM[8] = {0, 14, 52, 76, 106, 136, 164, 188}, WIDE[8] = {52, 62, 54, 60, 58, 52, 62, 52};
    const control_name_t *control = &page_of(v)->knob[knob];
    int touched = v->touched == knob, nothing = v->missing >> knob & 1u;
    *c = (cell_t){.kind = KIND_TEXT, .x = FROM[knob], .y = (uint8_t)(knob & 1u ? 122 : 78), .w = WIDE[knob], .h = 17, .paper = GROUND, .face = FACE_LABEL};
    c->ink = touched ? INK : v->held ? SIDE_INK[colour_side(v)] : FAINT;
    c->align = knob == 0 ? 0 : knob == 7 ? 2 : 1;
    if (control->name && !nothing) {
        say_name(c->text, sizeof c->text, control->name, 1);
        if (wide_of(&FACES[FACE_LABEL], c->text) > c->w) say_name(c->text, sizeof c->text, control->name, 0);
    }
}

static void describe_arc(const screen_view_t *v, uint32_t knob, cell_t *c)
{
    const control_name_t *control = &page_of(v)->knob[knob];
    *c = (cell_t){.kind = KIND_ARC, .x = (uint8_t)(knob * 30u + 1u), .y = 97, .w = 28, .h = 24, .ink = SIDE_INK[colour_side(v)], .paper = GROUND};
    c->align = (uint8_t)origin_of(control->shows);
    c->lit = v->touched == knob;
    c->at = control->name && !(v->missing >> knob & 1u) ? (int16_t)((v->value[knob] * 128 + FULL_VALUE / 2) / FULL_VALUE) : -1;
}

static int shows_curves(const screen_view_t *v)
{
    return (v->station || v->page == PAGE_SOUND) && (!v->held || v->page == PAGE_SOUND) && (!v->held || (v->touched != NOBODY && v->touched < LOW_KEY_TOUCHED));
}

static void describe_choice(const screen_view_t *v, uint32_t key, cell_t *c)
{
    static const uint8_t FROM[12] = {0, 0, 35, 51, 69, 103, 103, 137, 153, 171, 187, 205}, UNTIL[12] = {35, 51, 69, 103, 103, 137, 153, 171, 187, 205, 240, 240};
    static const uint8_t LEFT[12] = {1, 18, 35, 52, 69, 103, 120, 137, 154, 171, 188, 205};
    int black = 0x54A >> key & 1;
    *c = (cell_t){.kind = KIND_KEY, .x = FROM[key], .y = (uint8_t)(black ? 186 : 213), .w = (uint8_t)(UNTIL[key] - FROM[key]), .h = 27, .face = FACE_LABEL, .align = 1};
    c->inset = (uint8_t)(LEFT[key] - FROM[key]);
    c->key = 33;
    c->lit = v->choices >> key & 1u;
    c->paper = c->lit ? SIDE_INK[colour_side(v)] : black ? SHADE : RGB(205, 200, 214);
    c->ink = c->lit || !black ? GROUND : INK;
    say(c->text, sizeof c->text, page_of(v)->low[key]);
}

static void describe_bottom(const screen_view_t *v, uint32_t part, cell_t *c)
{
    static const char *const TARGET[3] = {"SMK", "MC-420", "KO"};
    *c = (cell_t){0};
    if (!v->store && v->held && !shows_curves(v) && page_of(v)->low[0]) { describe_choice(v, part, c); return; }
    if (part && !v->store && !shows_curves(v)) {
        if (part > 4u) return;
        uint32_t fader = part - 1u;
        *c = (cell_t){.kind = KIND_FADER, .x = (uint8_t)(160u + fader * 20u), .y = 186, .w = 20, .h = 54, .paper = GROUND, .ink = v->touched == 8u + fader ? INK : SIDE_INK[colour_side(v)], .second = SHADE};
        c->at = (int16_t)(v->value[8u + fader] * 48 / FULL_VALUE);
        c->more[0] = (int16_t)(v->place[fader] < 0 ? -1 : v->place[fader] * 46 / FULL_VALUE);
        return;
    }
    if (part > 1u) return;
    *c = (cell_t){.kind = KIND_KEY, .x = (uint8_t)(part * 120u), .y = 186, .w = 120, .h = 54, .inset = 1, .key = 118, .face = FACE_TEXT, .align = 1, .ink = GROUND, .paper = INK};
    if (v->store) {
        int offered = v->store >= STORE_EMPTY_PLACE && v->store <= STORE_PLAYS;
        if (!offered || (part && v->store == STORE_PLAYS)) { c->kind = KIND_TEXT; c->paper = GROUND; return; }
        if (part) c->paper = v->store == STORE_REPLACES ? RED : GREEN;
        say(c->text, sizeof c->text, !part ? "DROP" : v->store == STORE_REPLACES ? "REPLACE" : "STORE");
        return;
    }
    if (shows_curves(v)) {
        c->kind = part ? KIND_ENVELOPE : KIND_FILTER;
        c->paper = GROUND;
        c->ink = SIDE_INK[colour_side(v)];
        c->second = SHADE;
        if (part) {
            for (uint32_t i = 0; i < 4u; i++) c->more[i] = (int16_t)(v->envelope[i] >> 7);
            c->at = v->held && v->touched >= 8u && v->touched < 12u ? (int16_t)(v->touched - 8) : -1;
        } else { c->more[0] = (int16_t)(v->cutoff >> 6); c->more[1] = (int16_t)(v->resonance >> 7); c->more[2] = v->one_way; }
        return;
    }
    c->w = 160;
    c->key = 156;
    c->paper = SIDE_INK[v->keys_to];
    if (v->smk_loops) say(c->text, sizeof c->text, "SMK LOOPS");
    else if (v->keys_to == SIDE_KO) say(c->text, sizeof c->text, v->drums_low ? "DRUMS > KO" : "KEYS > KO");
    else { c->face = FACE_VALUE; say(c->text, sizeof c->text, TARGET[v->keys_to]); }
}

static void describe(const screen_view_t *v, uint32_t cell, cell_t *c)
{
    cell_t other;
    if (cell < CELL_BAR) describe_loop(v, cell, c);
    else if (cell == CELL_BAR) describe_bar(v, c);
    else if (cell == CELL_TEMPO) describe_tempo(v, c);
    else if (cell == CELL_FOCUS_NAME) describe_focus(v, c, &other);
    else if (cell == CELL_FOCUS_VALUE) describe_focus(v, &other, c);
    else if (cell < CELL_ARC) describe_label(v, cell - CELL_LABEL, c);
    else if (cell < CELL_BOTTOM) describe_arc(v, cell - CELL_ARC, c);
    else describe_bottom(v, cell - CELL_BOTTOM, c);
}

#include "draw.h"

static uint32_t fingerprint(const cell_t *c)
{
    const uint8_t *byte = (const uint8_t *)c;
    uint32_t sum = 2166136261u;
    for (uint32_t i = 0; i < sizeof *c; i++) sum = (sum ^ byte[i]) * 16777619u;
    return sum ? sum : 1u;
}

static void screen_start(screen_t *s)
{
    *s = (screen_t){.touched = NOBODY, .page = NOBODY, .current = NOBODY};
}

static uint32_t bottom_layout(const screen_view_t *v)
{
    return v->store ? v->store == STORE_PLAYS ? 5u : v->store == STORE_EMPTY_PLACE || v->store == STORE_REPLACES ? 4u : 6u : shows_curves(v) ? 3u : v->held && page_of(v)->low[0] ? 2u : 1u;
}

static uint32_t (*columns_of(screen_t *s, uint32_t cell))[MOST_COLUMNS]
{
    if (cell == CELL_FOCUS_VALUE) return s->focus;
    return s->cell.kind == KIND_FILTER ? s->curve[0] : s->cell.kind == KIND_ENVELOPE ? s->curve[1] : 0;
}

static int only_changed(uint32_t *known, const cell_t *c, uint32_t rows, screen_rect_t *out, uint16_t *pixels)
{
    uint32_t first = MOST_COLUMNS, last = 0;
    for (uint32_t k = 0; k * COLUMN < c->w; k++) {
        uint32_t sum = 2166136261u ^ (uint32_t)c->x << 8 ^ c->w, right = (k + 1u) * COLUMN < c->w ? (k + 1u) * COLUMN : c->w;
        for (uint32_t y = 0; y < rows; y++) for (uint32_t x = k * COLUMN; x < right; x++) sum = (sum ^ pixels[y * c->w + x]) * 16777619u;
        if (known[k] == sum) continue;
        known[k] = sum;
        if (first == MOST_COLUMNS) first = k;
        last = k;
    }
    if (first == MOST_COLUMNS) return 0;
    uint32_t from = first * COLUMN, to = (last + 1u) * COLUMN < c->w ? (last + 1u) * COLUMN : c->w, wide = to - from;
    if (wide < c->w) for (uint32_t y = 0; y < rows; y++) for (uint32_t x = 0; x < wide; x++) pixels[y * wide + x] = pixels[y * c->w + from + x];
    out->x = (uint8_t)(c->x + from);
    out->w = (uint8_t)wide;
    return 1;
}

static int screen_band(screen_t *s, screen_rect_t *out, uint16_t *pixels)
{
    const cell_t *c = &s->cell;
    uint32_t cell = s->current, top = s->band * BAND, rows = c->h - top < BAND ? c->h - top : BAND, band = s->band++;
    canvas_t to = {pixels, s->from, (int16_t)top, (int16_t)(s->to - s->from), (int16_t)rows};
    if (top + rows >= c->h) s->current = NOBODY;
    fill(&to, s->from, (int32_t)top, s->to - s->from, (int32_t)rows, c->kind == KIND_KEY ? GROUND : c->paper);
    draw_cell(&to, c);
    *out = (screen_rect_t){(uint8_t)(c->x + s->from), (uint8_t)(c->y + top), (uint8_t)(s->to - s->from), (uint8_t)rows};
    uint32_t (*known)[MOST_COLUMNS] = columns_of(s, cell);
    return known ? only_changed(known[band], c, rows, out, pixels) : 1;
}

static int screen_take(screen_t *s, const screen_view_t *v, uint32_t cell)
{
    cell_t *c = &s->cell;
    describe(v, cell, c);
    int moves = c->kind == KIND_LOOP || c->kind == KIND_BAR;
    int16_t at = c->at;
    if (moves) c->at = 0;
    uint32_t print = fingerprint(c);
    c->at = at;
    s->from = 0;
    s->to = c->w;
    if (print == s->drawn[cell]) {
        if (!moves || s->reached[cell] == at) return 0;
        if (at > s->reached[cell]) { s->from = s->reached[cell]; s->to = (uint8_t)at; }
    }
    s->drawn[cell] = print;
    if (cell <= CELL_BAR) s->reached[cell] = (uint8_t)at;
    if (c->kind == KIND_NOTHING) return 0;
    if (cell == CELL_FOCUS_VALUE && s->focus_left != c->x) {
        for (uint32_t i = 0; i < MOST_BANDS * MOST_COLUMNS; i++) s->focus[i / MOST_COLUMNS][i % MOST_COLUMNS] = 0;
        s->focus_left = c->x;
        s->drawn[CELL_FOCUS_NAME] = 0;
        s->next = CELL_FOCUS_NAME;
    }
    s->current = (uint8_t)cell;
    s->band = 0;
    return 1;
}

static int screen_next(screen_t *s, const screen_view_t *v, screen_rect_t *out, uint16_t *pixels)
{
    uint32_t layout = bottom_layout(v);
    if (layout != s->page) {
        if (s->current != NOBODY) { s->drawn[s->current] = 0; s->current = NOBODY; }
        for (uint32_t i = CELL_BOTTOM; i < CELL_COUNT; i++) s->drawn[i] = 0;
        for (uint32_t i = 0; i < 2u * MOST_BANDS * MOST_COLUMNS; i++) s->curve[i / MOST_COLUMNS / MOST_BANDS][i / MOST_COLUMNS % MOST_BANDS][i % MOST_COLUMNS] = 0;
        s->page = (uint8_t)layout;
        s->next = CELL_FOCUS_NAME;
    }
    if (v->touched != s->touched) { s->touched = v->touched; s->next = CELL_FOCUS_NAME; }
    for (uint32_t tries = 0; tries <= CELL_COUNT; tries++) {
        while (s->current != NOBODY) if (screen_band(s, out, pixels)) return 1;
        uint32_t cell = s->next;
        s->next = (uint8_t)((cell + 1u) % CELL_COUNT);
        screen_take(s, v, cell);
    }
    return 0;
}
