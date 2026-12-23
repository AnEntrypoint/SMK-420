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
