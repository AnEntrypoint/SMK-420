/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
typedef struct { uint16_t *pixels; int16_t left, top, w, h; } scr_canvas_t;

static uint16_t scr_mixed(uint16_t under, uint16_t over, uint32_t of32)
{
    uint32_t a = (under | (uint32_t)under << 16) & 0x07E0F81Fu, b = (over | (uint32_t)over << 16) & 0x07E0F81Fu;
    a = (a + ((b - a) * of32 >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(a | a >> 16);
}

static void scr_dot(const scr_canvas_t *to, int32_t x, int32_t y, uint16_t ink, uint32_t of32)
{
    x -= to->left;
    y -= to->top;
    if (x < 0 || y < 0 || x >= to->w || y >= to->h || !of32) return;
    uint16_t *p = to->pixels + y * to->w + x;
    if (of32 < 32u) ink = scr_mixed((uint16_t)(*p >> 8 | *p << 8), ink, of32);
    *p = (uint16_t)(ink >> 8 | ink << 8);
}

static void scr_fill(const scr_canvas_t *to, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    int32_t right = x + w - to->left, down = y + h - to->top;
    uint16_t wire = (uint16_t)(ink >> 8 | ink << 8);
    x -= to->left;
    y -= to->top;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (right > to->w) right = to->w;
    if (down > to->h) down = to->h;
    for (; y < down; y++) for (int32_t i = x; i < right; i++) to->pixels[y * to->w + i] = wire;
}

static void scr_outline(const scr_canvas_t *to, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    scr_fill(to, x, y, w, 1, ink);
    scr_fill(to, x, y + h - 1, w, 1, ink);
    scr_fill(to, x, y, 1, h, ink);
    scr_fill(to, x + w - 1, y, 1, h, ink);
}

static void scr_rounded(const scr_canvas_t *to, int32_t left, int32_t top, int32_t w, int32_t h, uint16_t ink, uint16_t under)
{
    static const uint8_t COVER[4][4] = {{0, 4, 18, 28}, {4, 26, 32, 32}, {18, 32, 32, 32}, {28, 32, 32, 32}};
    scr_fill(to, left, top, w, h, ink);
    for (int32_t y = 0; y < 4; y++) for (int32_t x = 0; x < 4; x++) {
        uint32_t gone = 32u - COVER[y][x];
        scr_dot(to, left + x, top + y, under, gone);
        scr_dot(to, left + w - 1 - x, top + y, under, gone);
        scr_dot(to, left + x, top + h - 1 - y, under, gone);
        scr_dot(to, left + w - 1 - x, top + h - 1 - y, under, gone);
    }
}

static uint32_t scr_glyph_dot(const uint8_t *dots, const scr_glyph_t *g, int32_t x, int32_t y)
{
    if (x < 0 || y < 0 || x >= g->w || y >= g->h) return 0;
    uint32_t i = (uint32_t)(y * g->w + x);
    return dots[i >> 2] >> (i & 3u) * 2u & 3u;
}

static uint32_t scr_cover(const uint8_t *dots, const scr_glyph_t *g, int32_t x, int32_t y, int32_t times)
{
    static const uint8_t COVER[4] = {0, 13, 23, 32};
    if (times == 1) return COVER[scr_glyph_dot(dots, g, x, y)];
    int32_t part = 2 * times, from_x = 2 * x + 1 - times + part, from_y = 2 * y + 1 - times + part, left = from_x / part - 1, up = from_y / part - 1;
    int32_t over = from_x % part, under = from_y % part, full = 3 * part * part;
    int32_t sum = (int32_t)scr_glyph_dot(dots, g, left, up) * (part - over) * (part - under) + (int32_t)scr_glyph_dot(dots, g, left + 1, up) * over * (part - under)
        + (int32_t)scr_glyph_dot(dots, g, left, up + 1) * (part - over) * under + (int32_t)scr_glyph_dot(dots, g, left + 1, up + 1) * over * under;
    int32_t cover = 16 + (2 * sum - full) * 16 * times / full;
    return cover < 0 ? 0u : cover > 32 ? 32u : (uint32_t)cover;
}

static void scr_write_text(const scr_canvas_t *to, const scr_cell_t *c, const char *text, uint32_t style, uint32_t align, int32_t middle, int32_t inset, uint16_t ink)
{
    while (style && scr_wide_of(style, text) > c->w - 2 * inset) style--;
    const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
    int32_t times = SCR_STYLE[style].times, soft = times > 1, wide = scr_wide_of(style, text), foot = middle + f->capital * times / 2;
    int32_t pen = (align == 0 ? inset : align == 1 ? (c->key ? c->inset + (c->key - wide) / 2 : (c->w - wide) / 2) : c->w - inset - wide) * 16 + 8;
    for (; *text; text++) {
        const scr_glyph_t *g = scr_glyph(f, *text);
        if (!g) continue;
        int32_t left = (pen >> 4) + g->left * times, top = foot + g->up * times;
        int32_t x_from = to->left - left > -soft ? to->left - left : -soft, x_to = to->left + to->w - left < g->w * times + soft ? to->left + to->w - left : g->w * times + soft;
        int32_t y_from = to->top - top > -soft ? to->top - top : -soft, y_to = to->top + to->h - top < g->h * times + soft ? to->top + to->h - top : g->h * times + soft;
        for (int32_t y = y_from; y < y_to; y++) for (int32_t x = x_from; x < x_to; x++)
            scr_dot(to, left + x, top + y, ink, scr_cover(f->dots + g->from, g, x, y, times));
        pen += g->advance * times;
    }
}

static uint32_t scr_root_of(uint32_t square)
{
    uint32_t root = 0, bit = 1u << 30;
    while (bit > square) bit >>= 2;
    for (; bit; bit >>= 2) {
        if (square >= root + bit) { square -= root + bit; root = (root >> 1) + bit; }
        else root >>= 1;
    }
    return root;
}

static int32_t scr_turn_of(int32_t x, int32_t y)
{
    int32_t across = x < 0 ? -x : x, down = y < 0 ? -y : y, small = across < down ? across : down, large = across < down ? down : across;
    int32_t ratio = large ? small * 1024 / large : 0, eighth = ratio * (1024 + (1024 - ratio) * 356 / 1024) / 4096;
    int32_t turn = across > down ? 512 - eighth : eighth;
    if (y > 0) turn = 1024 - turn;
    return x < 0 ? -turn : turn;
}

static void scr_draw_arc(const scr_canvas_t *to, const scr_cell_t *c)
{
    int32_t end = (c->at - 64) * 12, begin = c->align == FROM_MIDDLE ? 0 : c->align == FROM_RIGHT ? 768 : -768, base = (c->more[0] - 64) * 12;
    int32_t low = begin < end ? begin : end, high = begin < end ? end : begin, outer = 14 * 16, inner = outer - (c->lit ? 112 : 72);
    if (c->at < 0) return;
    for (int32_t y = 0; y < c->h; y++) for (int32_t x = 0; x < c->w; x++) {
        int32_t across = x * 16 + 8 - c->w * 8, down = y * 16 + 8 - 16 * 16, away = (int32_t)scr_root_of((uint32_t)(across * across + down * down));
        if (c->more[1] && away < 72) scr_dot(to, x, y, SCR_INK, away < 56 ? 32u : (uint32_t)(72 - away) * 2u);
        int32_t edge = outer - away < away - inner ? outer - away : away - inner, turn = scr_turn_of(across, down);
        if (edge <= -8 || turn < -776 || turn > 776) continue;
        int at = turn > end - 56 && turn < end + 56, home = c->more[0] >= 0 && turn > base - 40 && turn < base + 40;
        uint16_t ink = at ? SCR_INK : home ? SCR_YELLOW : turn >= low && turn <= high ? c->ink : SCR_SHADE;
        scr_dot(to, x, y, ink, edge >= 8 ? 32u : (uint32_t)(edge + 8) * 2u);
    }
}

static void scr_draw_loop(const scr_canvas_t *to, const scr_cell_t *c)
{
    if (c->more[0]) scr_rounded(to, c->w / 2 - 6, c->h / 2 - 6, 12, 12, SCR_RED, c->paper);
    scr_write_text(to, c, c->text, c->face, 1, c->h / 2, 0, c->ink);
    if (c->lit) { scr_outline(to, 0, 0, c->w, c->h, SCR_INK); scr_outline(to, 1, 1, c->w - 2, c->h - 2, SCR_INK); }
}

static void scr_draw_loud(const scr_canvas_t *to, const scr_cell_t *c)
{
    if (!c->lit) return;
    scr_fill(to, 1, 0, 5, c->h, SCR_SHADE);
    scr_fill(to, 1, c->key - c->at, 5, c->at, c->ink);
    for (int32_t step = 0; step < 4; step++) scr_fill(to, 1, step * c->h / 4, 5, 1, SCR_GROUND);
}

static void scr_draw_place(const scr_canvas_t *to, const scr_cell_t *c)
{
    if (!c->lit) return;
    scr_fill(to, 0, 1, 28, 5, c->second);
    scr_fill(to, 0, 1, c->at, 5, c->ink);
}

static void scr_draw_bar(const scr_canvas_t *to, const scr_cell_t *c)
{
    for (int32_t beat = 0; beat < 4; beat++) {
        int32_t left = beat * c->w / 4, right = (beat + 1) * c->w / 4 - 3;
        scr_fill(to, left, 4, right - left, 12, c->paper);
        if (c->at > left) scr_fill(to, left, 4, (c->at < right ? c->at : right) - left, 12, beat ? c->ink : c->second);
    }
}

static void scr_draw_strip(const scr_canvas_t *to, const scr_cell_t *c, const scr_strip_t *strip)
{
    if (!strip || !strip->count) return;
    for (int32_t bar = 1; bar < c->more[1]; bar++) scr_fill(to, bar * 240 / c->more[1], 0, 1, c->h, SCR_SHADE);
    for (uint32_t i = 0; i < strip->count && i < SCR_MARKS; i++) {
        const scr_mark_t *m = &strip->mark[i];
        int32_t y = m->y + (c->h - 40) / 2, passed = c->at - m->x < m->w ? c->at - m->x : m->w;
        scr_fill(to, m->x, y, m->w, m->h, c->second == SCR_DARK_RED ? SCR_RED : c->ink);
        if (passed > 0) scr_fill(to, m->x, y, passed, m->h, SCR_INK);
    }
    scr_fill(to, c->at, 0, 2, c->h, SCR_INK);
}

static void scr_draw_panel(const scr_canvas_t *to, const scr_cell_t *c)
{
    if (c->h < 100) {
        scr_write_text(to, c, c->small, SCR_FACE_VALUE, 0, c->h / 2, 10, c->ink);
        scr_write_text(to, c, c->text, SCR_FACE_GIANT, 2, c->h / 2, 10, c->ink);
        return;
    }
    char length[16] = "";
    int32_t whole = c->more[0] % SCR_BAR ? SCR_BEAT : SCR_BAR, count = c->more[0] / whole;
    scr_write_text(to, c, c->small, SCR_FACE_VALUE, 0, 17, 10, c->ink);
    if (count) {
        scr_say(length, sizeof length, "= ");
        scr_say_number(length, sizeof length, count);
        scr_say(length, sizeof length, whole == SCR_BAR ? count > 1 ? " BARS" : " BAR" : count > 1 ? " BEATS" : " BEAT");
        scr_write_text(to, c, length, SCR_FACE_VALUE, 2, 17, 10, c->ink);
    }
    scr_write_text(to, c, c->text, SCR_FACE_HUGE, 1, 72, 4, c->ink);
}

static int32_t scr_decibels_of(uint32_t square_q16)
{
    int32_t high = 31;
    while (high && !(square_q16 >> high)) high--;
    uint32_t part = high >= 8 ? square_q16 >> (high - 8) & 255u : square_q16 << (8 - high) & 255u;
    return ((high - 16) * 256 + (int32_t)part) * 3 / 256;
}

static int32_t scr_filter_gain(int32_t octaves_q8, int32_t resonance, int high)
{
    if (high) octaves_q8 = -octaves_q8;
    if (octaves_q8 < -1280) return 0;
    if (octaves_q8 > 768) octaves_q8 = 768;
    int64_t square = octaves_q8 < 0 ? (int64_t)scr_doubled(65536u, (uint32_t)(octaves_q8 + 1408) * 32u) >> 11 : (int64_t)scr_doubled(65536u, (uint32_t)octaves_q8 * 32u);
    int64_t away = 65536 - square, damping = 85000 - resonance * 600, sum = (away * away >> 16) + (square * (damping * damping >> 16) >> 16);
    return -scr_decibels_of(sum < 16 ? 16u : sum > 0xFFFFFFFF ? 0xFFFFFFFFu : (uint32_t)sum);
}

static void scr_trace(const scr_canvas_t *to, const scr_cell_t *c, int32_t x, int32_t *before, int32_t y, int32_t thick, uint16_t ink)
{
    int32_t from = x && *before < y ? *before : y, until = x && *before > y ? *before : y;
    scr_fill(to, x, y, 1, c->h - 2 - y, c->second);
    scr_fill(to, x, from, 1, until - from + thick, ink);
    *before = y;
}

static void scr_draw_filter(const scr_canvas_t *to, const scr_cell_t *c)
{
    int32_t before = 0, from_centre = c->more[0] - 128;
    for (int32_t x = 0; x < c->w; x++) {
        int32_t octave = x * 2560 / c->w, gain = 0;
        if (c->more[2]) gain = scr_filter_gain(octave - c->more[0] * 10, c->more[1], 0);
        else if (from_centre < -3) gain = scr_filter_gain(octave - 740 - (128 + from_centre) * 14, c->more[1], 0);
        else if (from_centre > 3) gain = scr_filter_gain(octave - from_centre * 16, c->more[1], 1);
        int32_t y = 24 - gain * 12 / 10;
        scr_trace(to, c, x, &before, y < 4 ? 4 : y > c->h - 5 ? c->h - 5 : y, 2, c->ink);
    }
}

static void scr_draw_envelope(const scr_canvas_t *to, const scr_cell_t *c)
{
    int32_t base = c->h - 5, top = 5, attack = 2 + c->more[0] * 28 / 127, decay = 3 + c->more[1] * 28 / 127, release = 3 + c->more[3] * 28 / 127;
    int32_t level = base - c->more[2] * (base - top) / 127, before = base;
    int32_t x[5] = {0, attack, attack + decay, c->w - release, c->w}, y[5] = {base, top, level, level, base};
    for (int32_t part = 0; part < 4; part++) for (int32_t at = x[part]; at < x[part + 1]; at++)
        scr_trace(to, c, at, &before, y[part] + (y[part + 1] - y[part]) * (at - x[part]) / (x[part + 1] - x[part]), c->at == part ? 5 : 2, c->at == part ? SCR_INK : c->ink);
}

static void scr_draw(const scr_canvas_t *to, const scr_cell_t *c, const scr_strip_t *strip)
{
    switch (c->kind) {
    case SCR_DRAWS_LOOP: scr_draw_loop(to, c); break;
    case SCR_DRAWS_LOUD: scr_draw_loud(to, c); break;
    case SCR_DRAWS_PLACE: scr_draw_place(to, c); break;
    case SCR_DRAWS_BAR: scr_draw_bar(to, c); break;
    case SCR_DRAWS_TEXT: scr_write_text(to, c, c->text, c->face, c->align, c->h / 2, 0, c->ink); break;
    case SCR_DRAWS_TEXTS:
        if (c->align) {
            scr_write_text(to, c, c->small, SCR_FACE_TEXT, 0, c->h / 2, 6, c->ink);
            scr_write_text(to, c, c->text, c->face, 2, c->h / 2, 6, c->ink);
        } else {
            scr_write_text(to, c, c->text, c->face, 0, c->small[0] ? 12 : c->h / 2, 0, c->ink);
            scr_write_text(to, c, c->small, SCR_FACE_LABEL, 0, 32, 0, c->second);
        }
        break;
    case SCR_DRAWS_ARC: scr_draw_arc(to, c); break;
    case SCR_DRAWS_KEY:
        scr_rounded(to, c->inset, 1, c->key, c->h - 2, c->paper, SCR_GROUND);
        scr_write_text(to, c, c->text, c->face, 1, c->h / 2, 0, c->ink);
        break;
    case SCR_DRAWS_FADER:
        scr_fill(to, 5, SCR_FADER_FOOT - 42, 12, 42, c->second);
        scr_fill(to, 5, SCR_FADER_FOOT - c->at, 12, c->at, c->ink);
        scr_fill(to, 3, SCR_FADER_FOOT - c->more[0] - (c->more[0] < 41), 16, c->lit ? 3 : 2, SCR_INK);
        for (int32_t y = -5; c->more[1] && y < 5; y++) for (int32_t x = -5; x < 5; x++) {
            int32_t away = (int32_t)scr_root_of((uint32_t)((x * 16 + 8) * (x * 16 + 8) + (y * 16 + 8) * (y * 16 + 8)));
            if (away < 72) scr_dot(to, 11 + x, c->more[1] + y, SCR_INK, away < 56 ? 32u : (uint32_t)(72 - away) * 2u);
        }
        break;
    case SCR_DRAWS_FILTER: scr_draw_filter(to, c); break;
    case SCR_DRAWS_ENVELOPE: scr_draw_envelope(to, c); break;
    case SCR_DRAWS_PROGRESS:
        scr_fill(to, 0, 6, c->w, 28, SCR_SHADE);
        scr_fill(to, 0, 6, c->w * c->at / 100, 28, c->ink);
        break;
    case SCR_DRAWS_STRIP: scr_draw_strip(to, c, strip); break;
    case SCR_DRAWS_PANEL: scr_draw_panel(to, c); break;
    default: break;
    }
}
