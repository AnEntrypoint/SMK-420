/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "signs.h"

typedef struct { int32_t x, y, w, h; } sign_place_t;

static void sign_draw_piece(const scr_canvas_t *to, const sign_place_t *at, const sign_piece_t *p, uint16_t ink)
{
    int32_t left = (p->left * at->w + SIGN_MIDDLE) / SIGN_ONE, right = (p->right * at->w + SIGN_MIDDLE) / SIGN_ONE, wide = p->right - p->left, flat = p->low_left == p->low_right && p->high_left == p->high_right;
    int32_t low = p->low_left, high = p->high_left, first = to->left - at->x, last = first + to->w, above = (to->top - at->y) * 16, below = above + to->h * 16;
    uint16_t wire = (uint16_t)(ink >> 8 | ink << 8);
    if (right <= left) right = left + 1;
    if (left < first) left = first;
    if (right > last) right = last;
    for (int32_t x = left; x < right; x++) {
        if (!flat) {
            int32_t along = sign_kept((x * 2 + 1) * SIGN_MIDDLE / at->w - p->left, 0, wide);
            low = p->low_left + (p->low_right - p->low_left) * along / wide;
            high = p->high_left + (p->high_right - p->high_left) * along / wide;
        }
        int32_t top = (SIGN_ONE - high) * at->h / 64, foot = (SIGN_ONE - low) * at->h / 64;
        if (foot - top < 16) foot = top + 16;
        if (top < above) top = above;
        if (foot > below) foot = below;
        if (foot <= top) continue;
        int32_t y = top >> 4, end = foot >> 4, over = top & 15, under = foot & 15;
        if (y == end) { scr_dot(to, at->x + x, at->y + y, ink, (uint32_t)(foot - top) * 2u); continue; }
        if (over) scr_dot(to, at->x + x, at->y + y++, ink, (uint32_t)(16 - over) * 2u);
        uint16_t *pixel = to->pixels + (at->y + y - to->top) * to->w + (at->x + x - to->left);
        for (; y < end; y++, pixel += to->w) *pixel = wire;
        if (under) scr_dot(to, at->x + x, at->y + end, ink, (uint32_t)under * 2u);
    }
}

static void sign_draw(const scr_canvas_t *to, const sign_place_t *at, const sign_t *s, uint16_t held, uint16_t plain, uint16_t shade)
{
    for (uint32_t i = 0; i < s->count; i++) sign_draw_piece(to, at, &s->piece[i], s->piece[i].ink == SIGN_HELD ? held : s->piece[i].ink == SIGN_PLAIN ? plain : s->piece[i].ink == SIGN_SOON ? scr_mixed(shade, held, 18) : shade);
}
