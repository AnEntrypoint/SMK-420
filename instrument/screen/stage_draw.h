/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

static void stage_text(const scr_canvas_t *to, const stage_item_t *i)
{
    const scr_canvas_t moved = {to->pixels, (int16_t)(to->left - i->x), (int16_t)(to->top - i->y), to->w, to->h};
    scr_write_text(&moved, i->w - (i->align == 2 ? 2 : 0), i->text, i->style, i->align, i->h / 2 + (i->h == STAGE_LINE - 1), i->ink);
}

static __attribute__((noinline)) void stage_draw_pad(const scr_canvas_t *to, const stage_item_t *i, const uint8_t (*notes)[SCREEN_PARTS])
{
    int32_t room = i->h;
    if (!i->lit) { scr_fill(to, i->x, i->y + i->h - 3, i->w, 3, i->ink); return; }
    scr_fill(to, i->x, i->y, i->w, i->h, i->paper);
    int32_t parts = i->paper == SCR_RED ? 0 : i->v, first = (to->top - i->y) * parts / room - 1, last = (to->top + to->h - i->y) * parts / room + 1;
    for (int32_t n = first < 0 ? 0 : first; n < parts && n <= last; n++) {
        int32_t loud = notes ? notes[i->sign][n] & 7 : n % 8 ? 0 : 5, from = i->y + n * room / parts, until = i->y + (n + 1) * room / parts, half = 1 + loud * (i->w / 2 - 2) / 7;
        if (!loud || from >= i->y + i->rest) continue;
        scr_fill(to, i->x + i->w / 2 - half, from, 2 * half, until - from > 3 ? until - from - 1 : until > from ? until - from : 1, i->ink);
    }
    for (int32_t bar = 1; bar < i->count; bar++) scr_fill(to, i->x, i->y + bar * room / i->count - 1, i->w, 2, SCR_GROUND);
    if (i->style == PAD_TAKES) return;
    scr_fill(to, i->x, i->y + i->at - 2, i->w, 6, SCR_GROUND);
    scr_fill(to, i->x, i->y + i->at - 1, i->w, 4, i->style == PAD_STILL ? SCR_FAINT : SCR_GREEN);
}

static __attribute__((noinline)) void stage_draw_beats(const scr_canvas_t *to, const stage_item_t *i)
{
    for (int32_t beat = 0; beat < 4; beat++) {
        int32_t left = beat * i->w / 4, wide = (beat + 1) * i->w / 4 - 3 - left, done = i->at - left;
        scr_fill(to, i->x + left, i->y, wide, i->h, SCR_SHADE);
        if (done > 0) scr_fill(to, i->x + left, i->y, done < wide ? done : wide, i->h, beat ? i->ink : i->paper);
    }
}

static __attribute__((noinline)) void stage_draw_back(const scr_canvas_t *to, const stage_item_t *i)
{
    int32_t now = 9 + i->v * 221 / STAGE_ONE, rest = i->rest < 0 ? now : 9 + i->rest * 221 / STAGE_ONE, middle = i->y + i->h / 2, low = now < rest ? now : rest, wide = now < rest ? rest - now : now - rest;
    scr_fill(to, i->x, middle - 2, i->w, 4, SCR_SHADE);
    if (i->count) scr_fill(to, i->lit, middle - 8, i->count - i->lit, 16, STAGE_SWEET);
    if (wide) { scr_fill(to, low, middle - 3, wide, 6, i->ink); scr_fill(to, rest - 3, i->y, 6, i->h, SCR_INK); }
    scr_rounded(to, now - 9, i->y + 1, 18, i->h - 2, i->ink, SCR_GROUND);
}

static __attribute__((noinline)) void stage_draw_lane(const scr_canvas_t *to, const stage_item_t *i, const screen_extra_t *e)
{
    for (int32_t n = 0; n < SCREEN_LANE; n++) {
        int32_t since = (n - e->lane_from) & (SCREEN_LANE - 1), high = 2 + e->lane[n] * (i->h - 2) / STAGE_ONE, wide = i->w / SCREEN_LANE;
        if (high > i->h) high = i->h;
        scr_fill(to, i->x + n * wide, i->y + i->h - high, wide - 1, high, e->lane_written < SCREEN_LANE && since >= e->lane_written ? SCR_SHADE : i->ink);
    }
    scr_fill(to, i->x + i->at, i->y, STAGE_MARK, i->h, SCR_INK);
}

static __attribute__((noinline)) void stage_draw_item(const scr_canvas_t *to, const stage_item_t *i, const screen_extra_t *e, const uint8_t (*notes)[SCREEN_PARTS])
{
    switch (i->kind) {
    case ITEM_BOX: if (i->h > 8 && i->w > 8 && !i->lit) scr_rounded(to, i->x, i->y, i->w, i->h, i->ink, SCR_GROUND); else scr_fill(to, i->x, i->y, i->w, i->h, i->ink); break;
    case ITEM_TEXT: stage_text(to, i); break;
    case ITEM_PAD: stage_draw_pad(to, i, notes); break;
    case ITEM_BEATS: stage_draw_beats(to, i); break;
    case ITEM_LANE: stage_draw_lane(to, i, e); break;
    case ITEM_BACK: stage_draw_back(to, i); break;
    default: break;
    }
}

static void stage_marks(screen_t *s, int32_t x, int32_t y, int32_t w, int32_t h)
{
    int32_t right = x + w > 240 ? 240 : x + w, below = y + h > 240 ? 240 : y + h;
    if (x < 0) x = 0;
    if (right <= x || below <= y) return;
    uint32_t first = (uint32_t)x / STAGE_COLUMN, last = (uint32_t)(right - 1) / STAGE_COLUMN, columns = (STAGE_FULL >> (STAGE_COLUMNS - 1u - (last - first))) << first;
    for (uint32_t row = (uint32_t)y / STAGE_BAND; row <= (uint32_t)(below - 1) / STAGE_BAND; row++) s->dirty[row] |= columns;
}

static __attribute__((noinline)) void stage_compare(screen_t *s)
{
    uint32_t most = s->items > s->many ? s->items : s->many;
    for (uint32_t n = 0; n < most; n++) {
        stage_known_t *k = &s->known[n], now = {0};
        const stage_item_t *i = &s->item[n];
        if (n < s->items) {
            stage_item_t still = *i;
            still.at = 0;
            now = (stage_known_t){scr_summed(2166136261u, &still, sizeof still / 4u), i->at, i->x, i->y, i->w, i->h, i->kind};
        }
        if (n < s->many && n < s->items && now.print == k->print) {
            int32_t low = now.at < k->at ? now.at : k->at, high = now.at < k->at ? k->at : now.at;
            if (low != high && i->kind == ITEM_PAD) { stage_marks(s, i->x, i->y + (low < 2 ? 0 : low - 2), i->w, 6); stage_marks(s, i->x, i->y + (high < 2 ? 0 : high - 2), i->w, 6); }
            else if (low != high && i->kind == ITEM_BEATS) stage_marks(s, i->x + low, i->y, high - low, i->h);
            else if (low != high) { stage_marks(s, i->x + low, i->y, STAGE_MARK, i->h); stage_marks(s, i->x + high, i->y, STAGE_MARK, i->h); }
        } else {
            if (n < s->many) stage_marks(s, k->x, k->y, k->w, k->h);
            if (n < s->items) stage_marks(s, i->x, i->y, i->w, i->h);
        }
        *k = now;
    }
    s->many = s->items;
}

static int screen_busy(const screen_t *s)
{
    uint32_t left = 0;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) left |= s->dirty[row];
    return left != 0;
}

static __attribute__((noinline)) void stage_build(screen_t *s, const screen_view_t *v)
{
    uint32_t scene = stage_scene(s, v);
    s->items = 0;
    switch (scene) {
    case STAGE_HOLD: stage_hold(s, v); break;
    case STAGE_LOOP: stage_loop(s, v); break;
    case STAGE_MOVED: stage_moved(s, v); break;
    case STAGE_DRUM: stage_drum(s, v); break;
    case STAGE_TELLS: stage_tells(s, v); break;
    case STAGE_WARNS: stage_warns(s, v); break;
    case STAGE_UNDO: stage_undo(s, stage_keeps(v)); break;
    case STAGE_KEPT: stage_kept(s, v); break;
    case STAGE_SHAPED: case STAGE_LIVE: stage_shaped(s, v, scene); break;
    case STAGE_STORE: stage_store(s, v); break;
    case STAGE_ERASE: stage_erase(s, v); break;
    case STAGE_TAKE: stage_take(s, v); break;
    default: stage_rest(s, v, scene); break;
    }
    if (scene != s->scene || !screen_busy(s)) s->row = 0;
    s->scene = scene;
    stage_compare(s);
}

static void screen_start(screen_t *s)
{
    __builtin_memset(s, 0, sizeof *s);
    s->scene = STAGE_SCENES;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) s->dirty[row] = STAGE_FULL;
}

static __attribute__((noinline)) int stage_piece(screen_t *s, uint32_t row, screen_rect_t *out, uint16_t *pixels)
{
    uint32_t first = 0, last;
    while (!(s->dirty[row] >> first & 1u)) first++;
    for (last = first; last + 1u < STAGE_COLUMNS && last + 1u < first + STAGE_WIDE && s->dirty[row] >> (last + 1u) & 1u; last++);
    const scr_canvas_t to = {pixels, (int16_t)(first * STAGE_COLUMN), (int16_t)(row * STAGE_BAND), (int16_t)((last - first + 1u) * STAGE_COLUMN), STAGE_BAND};
    __builtin_memset(pixels, 0, (uint32_t)to.w * STAGE_BAND * sizeof *pixels);
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *i = &s->item[n];
        if (i->x > to.left + to.w || i->x + i->w < to.left || i->y >= to.top + to.h || i->y + i->h < to.top) continue;
        stage_draw_item(&to, i, s->extra, s->notes);
    }
    uint32_t from = STAGE_COLUMNS, until = 0;
    for (uint32_t c = first; c <= last; c++) {
        uint32_t sum = 2166136261u;
        const uint16_t *line = pixels + (c - first) * STAGE_COLUMN;
        for (uint32_t y = 0; y < STAGE_BAND; y++, line += to.w) sum = scr_summed(sum, line, STAGE_COLUMN / 2u);
        if (!sum) sum = 1u;
        if (sum == s->glass[row][c]) continue;
        s->glass[row][c] = sum;
        if (from == STAGE_COLUMNS) from = c;
        until = c + 1u;
    }
    s->dirty[row] &= ~((STAGE_FULL >> (STAGE_COLUMNS - 1u - (last - first))) << first);
    if (from == STAGE_COLUMNS) return 0;
    uint32_t wide = (until - from) * STAGE_COLUMN, inset = (from - first) * STAGE_COLUMN;
    if (wide < (uint32_t)to.w) for (uint32_t y = 0; y < STAGE_BAND; y++) for (uint32_t x = 0; x < wide; x++) pixels[y * wide + x] = pixels[y * (uint32_t)to.w + inset + x];
    *out = (screen_rect_t){(uint8_t)(from * STAGE_COLUMN), (uint8_t)(row * STAGE_BAND), (uint8_t)wide, STAGE_BAND};
    return 1;
}

static int screen_next(screen_t *s, const screen_view_t *v, screen_rect_t *out, uint16_t *pixels)
{
    s->extra = v->extra;
    s->notes = v->notes;
    uint32_t seen = scr_seen(v);
    if (seen != s->seen || s->scene == STAGE_SCENES) { s->seen = seen; stage_build(s, v); }
    for (uint32_t tries = 0; tries < STAGE_ROWS; tries++) {
        uint32_t row = s->row;
        if (s->dirty[row]) return stage_piece(s, row, out, pixels);
        s->row = (uint8_t)((row + 1u) % STAGE_ROWS);
    }
    return 0;
}
