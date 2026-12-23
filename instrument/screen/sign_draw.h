/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "signs.h"

typedef struct { int32_t x, y, w, h; } sign_place_t;

static uint16_t sign_faded(uint16_t ink, uint32_t of32) { return scr_mixed(0, ink, of32); }

static void sign_draw_piece(const scr_canvas_t *to, const sign_place_t *at, const sign_piece_t *p, uint16_t ink)
{
    int32_t left = (p->left * at->w + SIGN_MIDDLE) / SIGN_ONE, right = (p->right * at->w + SIGN_MIDDLE) / SIGN_ONE, wide = p->right - p->left;
    if (right <= left) right = left + 1;
    for (int32_t x = left; x < right; x++) {
        if (at->x + x < to->left || at->x + x >= to->left + to->w) continue;
        int32_t along = sign_kept((x * 2 + 1) * SIGN_MIDDLE / at->w - p->left, 0, wide);
        int32_t low = p->low_left + (p->low_right - p->low_left) * along / wide, high = p->high_left + (p->high_right - p->high_left) * along / wide;
        int32_t top = (SIGN_ONE - high) * at->h * 16 / SIGN_ONE, foot = (SIGN_ONE - low) * at->h * 16 / SIGN_ONE;
        if (foot - top < 16) foot = top + 16;
        for (int32_t y = top >> 4; y <= (foot - 1) >> 4; y++) {
            int32_t above = y * 16 > top ? y * 16 : top, below = y * 16 + 16 < foot ? y * 16 + 16 : foot;
            if (below > above) scr_dot(to, at->x + x, at->y + y, ink, (uint32_t)(below - above) * 2u);
        }
    }
}

static void sign_draw(const scr_canvas_t *to, const sign_place_t *at, const sign_t *s, uint16_t held, uint16_t plain, uint16_t shade)
{
    for (uint32_t i = 0; i < s->count; i++) sign_draw_piece(to, at, &s->piece[i], s->piece[i].ink == SIGN_HELD ? held : s->piece[i].ink == SIGN_PLAIN ? plain : s->piece[i].ink == SIGN_SOON ? scr_mixed(shade, held, 18) : shade);
}
