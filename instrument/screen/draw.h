/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

typedef struct { uint16_t *pixels; int16_t left, top, w, h; } canvas_t;

static uint16_t mixed(uint16_t under, uint16_t over, uint32_t of32)
{
    uint32_t a = (under | (uint32_t)under << 16) & 0x07E0F81Fu, b = (over | (uint32_t)over << 16) & 0x07E0F81Fu;
    a = (a + ((b - a) * of32 >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(a | a >> 16);
}

static void dot(const canvas_t *to, int32_t x, int32_t y, uint16_t ink, uint32_t of32)
{
    x -= to->left;
    y -= to->top;
    if (x < 0 || y < 0 || x >= to->w || y >= to->h || !of32) return;
    uint16_t *p = to->pixels + y * to->w + x;
    if (of32 < 32u) ink = mixed((uint16_t)(*p >> 8 | *p << 8), ink, of32);
    *p = (uint16_t)(ink >> 8 | ink << 8);
}

static void fill(const canvas_t *to, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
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

static void outline(const canvas_t *to, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    fill(to, x, y, w, 1, ink);
    fill(to, x, y + h - 1, w, 1, ink);
    fill(to, x, y, 1, h, ink);
    fill(to, x + w - 1, y, 1, h, ink);
}

static void rounded(const canvas_t *to, int32_t left, int32_t top, int32_t w, int32_t h, uint16_t ink, uint16_t under)
{
    static const uint8_t COVER[4][4] = {{0, 4, 18, 28}, {4, 26, 32, 32}, {18, 32, 32, 32}, {28, 32, 32, 32}};
    fill(to, left, top, w, h, ink);
    for (int32_t y = 0; y < 4; y++) for (int32_t x = 0; x < 4; x++) {
        uint32_t gone = 32u - COVER[y][x];
        dot(to, left + x, top + y, under, gone);
        dot(to, left + w - 1 - x, top + y, under, gone);
        dot(to, left + x, top + h - 1 - y, under, gone);
        dot(to, left + w - 1 - x, top + h - 1 - y, under, gone);
    }
}

static const face_t *fitting(uint32_t face, const char *text, int32_t room)
{
    while (face && wide_of(&FACES[face], text) > room) face--;
    return &FACES[face];
}

static void write_text(const canvas_t *to, const cell_t *c, const char *text, uint32_t face, uint32_t align, int32_t middle, int32_t inset, uint16_t ink)
{
    static const uint8_t COVER[4] = {0, 13, 23, 32};
    const face_t *f = fitting(face, text, c->w - 2 * inset);
    int32_t wide = wide_of(f, text), foot = middle + f->capital / 2;
    int32_t pen = (align == 0 ? inset : align == 1 ? (c->key ? c->inset + (c->key - wide) / 2 : (c->w - wide) / 2) : c->w - inset - wide) * 16 + 8;
    for (; *text; text++) {
        uint8_t code = (uint8_t)*text;
        if (code >= 'a' && code > f->last) code -= 32;
        if (code < f->first || code > f->last) continue;
        const glyph_t *g = &f->glyphs[code - f->first];
        const uint8_t *dots = f->dots + g->from;
        for (uint32_t i = 0; i < (uint32_t)g->w * g->h; i++)
            dot(to, (pen >> 4) + g->left + (int32_t)(i % g->w), foot + g->up + (int32_t)(i / g->w), ink, COVER[dots[i >> 2] >> (i & 3u) * 2u & 3u]);
        pen += g->advance;
    }
}

static uint32_t root_of(uint32_t square)
{
    uint32_t root = 0, bit = 1u << 30;
    while (bit > square) bit >>= 2;
    for (; bit; bit >>= 2) {
        if (square >= root + bit) { square -= root + bit; root = (root >> 1) + bit; }
        else root >>= 1;
    }
    return root;
}

static int32_t turn_of(int32_t x, int32_t y)
{
    int32_t across = x < 0 ? -x : x, down = y < 0 ? -y : y, small = across < down ? across : down, large = across < down ? down : across;
    int32_t ratio = large ? small * 1024 / large : 0, eighth = ratio * (1024 + (1024 - ratio) * 356 / 1024) / 4096;
    int32_t turn = across > down ? 512 - eighth : eighth;
    if (y > 0) turn = 1024 - turn;
    return x < 0 ? -turn : turn;
}

static void draw_arc(const canvas_t *to, const cell_t *c)
{
    int32_t end = (c->at - 64) * 12, begin = c->align == FROM_MIDDLE ? 0 : c->align == FROM_RIGHT ? 768 : -768;
    int32_t low = begin < end ? begin : end, high = begin < end ? end : begin, outer = 14 * 16, inner = outer - (c->lit ? 112 : 72);
    if (c->at < 0) return;
    for (int32_t y = 0; y < c->h; y++) for (int32_t x = 0; x < c->w; x++) {
        int32_t across = x * 16 + 8 - c->w * 8, down = y * 16 + 8 - 14 * 16, away = (int32_t)root_of((uint32_t)(across * across + down * down));
        int32_t edge = outer - away < away - inner ? outer - away : away - inner, turn = turn_of(across, down);
        if (edge <= -8 || turn < -776 || turn > 776) continue;
        uint16_t ink = turn > end - 56 && turn < end + 56 ? INK : turn >= low && turn <= high ? c->ink : SHADE;
        dot(to, x, y, ink, edge >= 8 ? 32u : (uint32_t)(edge + 8) * 2u);
    }
}

static void draw_loop(const canvas_t *to, const cell_t *c)
{
    int32_t full = c->more[0];
    if (c->more[1]) {
        fill(to, 0, 0, c->w, c->h, GROUND);
        outline(to, 0, 0, c->w, c->h, c->lit ? INK : SHADE);
        return;
    }
    fill(to, 0, c->h - full, c->at, full, c->ink);
    if (c->lit) { outline(to, 0, 0, c->w, c->h, INK); outline(to, 1, 1, c->w - 2, c->h - 2, INK); }
}

static void draw_bar(const canvas_t *to, const cell_t *c)
{
    fill(to, 0, 0, c->w, c->h, GROUND);
    for (int32_t beat = 0; beat < 4; beat++) {
        int32_t left = beat * c->w / 4, right = (beat + 1) * c->w / 4 - 3;
        fill(to, left, 7, right - left, 10, c->paper);
        if (c->at > left) fill(to, left, 7, (c->at < right ? c->at : right) - left, 10, c->ink);
    }
}

static int32_t decibels_of(uint32_t square_q16)
{
    int32_t high = 31;
    while (high && !(square_q16 >> high)) high--;
    uint32_t part = high >= 8 ? square_q16 >> (high - 8) & 255u : square_q16 << (8 - high) & 255u;
    return ((high - 16) * 256 + (int32_t)part) * 3 / 256;
}

static int32_t filter_gain(int32_t octaves_q8, int32_t resonance, int high)
{
    if (high) octaves_q8 = -octaves_q8;
    if (octaves_q8 < -1280) return 0;
    if (octaves_q8 > 768) octaves_q8 = 768;
    int64_t square = octaves_q8 < 0 ? (int64_t)doubled(65536u, (uint32_t)(octaves_q8 + 1408) * 32u) >> 11 : (int64_t)doubled(65536u, (uint32_t)octaves_q8 * 32u);
    int64_t away = 65536 - square, damping = 85000 - resonance * 600, sum = (away * away >> 16) + (square * (damping * damping >> 16) >> 16);
    return -decibels_of(sum < 16 ? 16u : sum > 0xFFFFFFFF ? 0xFFFFFFFFu : (uint32_t)sum);
}

static void trace(const canvas_t *to, const cell_t *c, int32_t x, int32_t *before, int32_t y, int32_t thick, uint16_t ink)
{
    int32_t from = x && *before < y ? *before : y, until = x && *before > y ? *before : y;
    fill(to, x, y, 1, c->h - 2 - y, c->second);
    fill(to, x, from, 1, until - from + thick, ink);
    *before = y;
}

static void draw_filter(const canvas_t *to, const cell_t *c)
{
    int32_t before = 0, from_centre = c->more[0] - 128;
    for (int32_t x = 0; x < c->w; x++) {
        int32_t octave = x * 2560 / c->w, gain = 0;
        if (c->more[2]) gain = filter_gain(octave - c->more[0] * 10, c->more[1], 0);
        else if (from_centre < -3) gain = filter_gain(octave - 740 - (128 + from_centre) * 14, c->more[1], 0);
        else if (from_centre > 3) gain = filter_gain(octave - from_centre * 16, c->more[1], 1);
        int32_t y = 24 - gain * 12 / 10;
        trace(to, c, x, &before, y < 4 ? 4 : y > c->h - 5 ? c->h - 5 : y, 2, c->ink);
    }
}

static void draw_envelope(const canvas_t *to, const cell_t *c)
{
    int32_t base = c->h - 5, top = 5, attack = 2 + c->more[0] * 28 / 127, decay = 3 + c->more[1] * 28 / 127, release = 3 + c->more[3] * 28 / 127;
    int32_t level = base - c->more[2] * (base - top) / 127, before = base;
    int32_t x[5] = {0, attack, attack + decay, c->w - release, c->w}, y[5] = {base, top, level, level, base};
    for (int32_t part = 0; part < 4; part++) for (int32_t at = x[part]; at < x[part + 1]; at++)
        trace(to, c, at, &before, y[part] + (y[part + 1] - y[part]) * (at - x[part]) / (x[part + 1] - x[part]), c->at == part ? 5 : 2, c->at == part ? INK : c->ink);
}

static void draw_cell(const canvas_t *to, const cell_t *c)
{
    switch (c->kind) {
    case KIND_LOOP: draw_loop(to, c); break;
    case KIND_BAR: draw_bar(to, c); break;
    case KIND_TEXT: write_text(to, c, c->text, c->face, c->align, c->h / 2, 0, c->ink); break;
    case KIND_TWO_TEXTS:
        if (c->align) {
            write_text(to, c, c->small, FACE_TEXT, 0, c->h / 2, 6, c->ink);
            write_text(to, c, c->text, c->face, 2, c->h / 2, 6, c->ink);
        } else {
            write_text(to, c, c->text, c->face, 0, c->small[0] ? 12 : c->h / 2, 0, c->ink);
            write_text(to, c, c->small, FACE_LABEL, 0, 33, 0, c->second);
        }
        break;
    case KIND_ARC: draw_arc(to, c); break;
    case KIND_KEY:
        rounded(to, c->inset, c->h > 30 ? 6 : 1, c->key, c->h > 30 ? 42 : 25, c->paper, GROUND);
        write_text(to, c, c->text, c->face, 1, c->h / 2, 0, c->ink);
        break;
    case KIND_FADER:
        fill(to, 5, 4, 10, 48, c->second);
        fill(to, 5, 52 - c->at, 10, c->at, c->ink);
        if (c->more[0] >= 0) fill(to, 1, 50 - c->more[0], 18, 2, INK);
        break;
    case KIND_FILTER: draw_filter(to, c); break;
    case KIND_ENVELOPE: draw_envelope(to, c); break;
    case KIND_PROGRESS:
        fill(to, 0, 8, c->w, 28, SHADE);
        fill(to, 0, 8, c->w * c->at / 100, 28, c->ink);
        break;
    default: break;
    }
}
