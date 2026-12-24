/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

static const uint8_t STAGE_FIRST_ROW[STAGE_SCENES] = {[STAGE_TAKE] = 5, [STAGE_MOVED] = 5, [STAGE_NOTICE] = 8, [STAGE_TELLS] = 2};

static void stage_signs(const scr_canvas_t *to, const stage_item_t *i, const sign_t *s, uint16_t held, uint16_t plain)
{
    const sign_place_t at = {i->x, i->y, i->w, i->h};
    sign_draw(to, &at, s, held, plain, SCR_SHADE);
}

static void stage_text(const scr_canvas_t *to, const stage_item_t *i, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t style, uint32_t align, uint16_t ink)
{
    const scr_canvas_t moved = {to->pixels, (int16_t)(to->left - x), (int16_t)(to->top - y), to->w, to->h};
    const scr_cell_t cell = {.w = (uint8_t)w, .h = (uint8_t)h};
    scr_write_text(&moved, &cell, i->text, style, align, h / 2, 0, ink);
}

static scr_canvas_t stage_part(const scr_canvas_t *to, int32_t from, int32_t until)
{
    scr_canvas_t part = *to;
    if (from < to->top) from = to->top;
    if (until > to->top + to->h) until = to->top + to->h;
    if (until < from) until = from;
    part.pixels += (from - to->top) * to->w;
    part.top = (int16_t)from;
    part.h = (int16_t)(until - from);
    return part;
}

static __attribute__((noinline)) void stage_draw_pad(const scr_canvas_t *to, const stage_item_t *i, const uint8_t (*notes)[SCREEN_PARTS])
{
    int32_t letter = i->align, top = i->y + letter, foot = i->text[2] ? 22 : 0, room = i->h - letter - foot;
    if (!i->lit) { scr_fill(to, i->x, i->y + i->h - 3, i->w, 3, i->ink); return; }
    scr_fill(to, i->x, i->y, i->w, i->h, i->paper);
    stage_text(to, i, i->x, i->y, i->w, letter, letter < 24 ? SCR_FACE_TEXT : SCR_FACE_HERO, 1, i->style == PAD_STILL ? SCR_FAINT : SCR_INK);
    int32_t parts = i->paper == SCR_RED ? 0 : i->v, first = (to->top - top) * parts / room - 1, last = (to->top + to->h - top) * parts / room + 1;
    for (int32_t n = first < 0 ? 0 : first; n < parts && n <= last; n++) {
        int32_t loud = notes ? notes[i->sign][n] & 7 : n % 8 ? 0 : 5, from = top + n * room / parts, until = top + (n + 1) * room / parts, half = 1 + loud * (i->w / 2 - 2) / 7;
        if (!loud || from >= i->y + i->rest) continue;
        scr_fill(to, i->x + i->w / 2 - half, from, 2 * half, until - from > 3 ? until - from - 1 : until > from ? until - from : 1, i->ink);
    }
    for (int32_t bar = 1; bar < i->count; bar++) scr_fill(to, i->x, top + bar * room / i->count - 1, i->w, room / i->count > 10 ? 3 : 2, SCR_GROUND);
    if (foot) {
        stage_item_t bars = *i;
        bars.text[0] = i->text[2];
        bars.text[1] = i->text[3];
        bars.text[2] = 0;
        stage_text(to, &bars, i->x, i->y + i->h - foot, i->w, foot, SCR_FACE_TEXT, 1, i->style == PAD_STILL ? SCR_FAINT : SCR_INK);
    }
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

static void stage_words_level(const scr_canvas_t *to, const stage_item_t *i, int32_t foot, uint16_t ink)
{
    stage_item_t line = *i;
    char *gap = line.text;
    while (*gap && *gap != ' ') gap++;
    int two = *gap == ' ';
    *gap = 0;
    stage_text(to, &line, i->x, foot - (two ? 30 : 16), i->w, 16, SCR_FACE_LABEL, 1, ink);
    if (!two) return;
    scr_say(line.text, sizeof line.text, "");
    line.text[0] = 0;
    scr_say(line.text, sizeof line.text, i->text + (gap - line.text) + 1);
    stage_text(to, &line, i->x, foot - 16, i->w, 16, SCR_FACE_LABEL, 1, ink);
}

static __attribute__((noinline)) void stage_draw_key(const scr_canvas_t *to, const stage_item_t *i)
{
    uint16_t ink = i->lit ? SCR_GROUND : i->ink;
    int32_t top = i->count, room = i->h - top - 3, size = i->w - (i->style ? 3 : 6);
    sign_t s;
    scr_fill(to, i->x - 1, i->y, i->w + 2, i->h + (top == 1), SCR_GROUND);
    scr_rounded(to, i->x, i->y, i->w, i->h, i->paper, SCR_GROUND);
    if (i->style == 1u) { stage_words_level(to, i, i->y + i->h - 6, i->lit ? SCR_GROUND : SCR_INK); return; }
    if (i->style == 3u) {
        int32_t wide = i->w - 3, high = room - (i->text[0] ? 34 : 6) > wide ? wide : room - (i->text[0] ? 34 : 6);
        const sign_place_t above = {i->x + (i->w - wide) / 2, i->y + top + 3, wide, high};
        sign_of(i->sign, i->v, 300, &s);
        sign_draw(to, &above, &s, ink, i->lit ? SCR_GROUND : SCR_INK, scr_mixed(i->paper, ink, 8));
        if (i->text[0]) stage_words_level(to, i, i->y + i->h - 2, i->lit ? SCR_GROUND : SCR_INK);
        return;
    }
    int big = i->style == 4u && scr_wide_of(SCR_FACE_TEXT, i->text) <= i->w - 2;
    if (i->text[0]) { int32_t high = i->sign ? big ? 24 : 16 : room; stage_text(to, i, i->x, i->y + i->h - 3 - high, i->w, high, !big && (i->sign || i->style || i->text[2]) ? SCR_FACE_LABEL : SCR_FACE_TEXT, 1, i->lit ? SCR_GROUND : SCR_INK); room -= high + 2; }
    if (!i->sign) return;
    if (i->style == 4u) size = i->w - 4;
    const sign_place_t at = {i->x + (i->w - size) / 2, i->y + top + 3 + (room - 3 > size ? (room - 3 - size) / 2 : 0), size, size < room - 3 ? size : room - 3};
    const sign_place_t tall = {at.x, i->y + 8, size, room - 16 < size * 2 ? room - 16 : size * 2};
    sign_of(i->sign, i->v, 300, &s);
    sign_draw(to, i->style == 4u ? &tall : &at, &s, ink, i->lit ? SCR_GROUND : SCR_INK, scr_mixed(i->paper, ink, 8));
}

static __attribute__((noinline)) void stage_draw_patch(const scr_canvas_t *to, const stage_item_t *i)
{
    sign_t s;
    const sign_place_t at = {i->x + 2, i->y + 5, i->w - 4, i->text[0] ? i->h - 27 : i->h - 12};
    uint16_t paper = i->lit ? i->ink : stage_dim(i->ink, 6), ink = i->lit ? SCR_GROUND : SCR_INK;
    scr_rounded(to, i->x, i->y, i->w, i->h, paper, SCR_GROUND);
    sign_character(&s, i->v, i->rest, i->count * 4);
    sign_draw(to, &at, &s, i->lit ? SCR_GROUND : i->ink, ink, scr_mixed(paper, i->lit ? SCR_GROUND : i->ink, 9));
    if (i->text[0]) stage_words_level(to, i, i->y + i->h - 2, ink);
}

static __attribute__((noinline)) void stage_draw_back(const scr_canvas_t *to, const stage_item_t *i)
{
    int32_t now = 8 + i->v * 212 / SIGN_ONE, rest = 8 + i->rest * 212 / SIGN_ONE, middle = i->y + i->h / 2, low = now < rest ? now : rest, wide = now < rest ? rest - now : now - rest, high = i->h / 2 - 5;
    for (int32_t x = 0; x < wide; x++) {
        int32_t turn = x * 16 * 32 / (wide ? wide : 1) % 64, up = (turn < 32 ? turn : 64 - turn) * 2 * high / 32 - high;
        scr_fill(to, low + x, middle + up - 2, 2, 5, i->ink);
    }
    scr_fill(to, rest - 3, i->y, 6, i->h, SCR_INK);
    scr_rounded(to, now - 8, i->y + 1, 18, i->h - 2, i->ink, SCR_GROUND);
}

static __attribute__((noinline)) void stage_draw_item(const scr_canvas_t *to, const stage_item_t *i, const screen_extra_t *e, const uint8_t (*notes)[SCREEN_PARTS])
{
    sign_t s;
    switch (i->kind) {
    case ITEM_BOX: if (i->h > 8 && i->w > 8) scr_rounded(to, i->x, i->y, i->w, i->h, i->ink, SCR_GROUND); else scr_fill(to, i->x, i->y, i->w, i->h, i->ink); break;
    case ITEM_TEXT: stage_text(to, i, i->x, i->y, i->w, i->h, i->style, i->align, i->ink); break;
    case ITEM_SIGN:
        sign_of(i->sign, i->v, i->count ? i->count : 300, &s);
        stage_signs(to, i, &s, i->ink, SCR_INK);
        if (i->rest < 0) break;
        sign_ghost(i->sign, i->rest, 2 * SIGN_ONE / i->h, &s);
        stage_signs(to, i, &s, SCR_FAINT, SCR_FAINT);
        break;
    case ITEM_PAD: stage_draw_pad(to, i, notes); break;
    case ITEM_BEATS: stage_draw_beats(to, i); break;
    case ITEM_SHAPE:
        sign_volumes(&s, e->volumes[i->sign], 0);
        s.count--;
        stage_signs(to, i, &s, i->ink, SCR_INK);
        if (i->at >= 0) scr_fill(to, i->x + i->at, i->y, STAGE_MARK, i->h, SCR_INK);
        break;
    case ITEM_LANE:
        sign_move(e->lane, 0, e->lane_from, e->lane_written, &s);
        s.count--;
        stage_signs(to, i, &s, i->ink, SCR_INK);
        scr_fill(to, i->x + i->at, i->y, STAGE_MARK, i->h, SCR_INK);
        break;
    case ITEM_KNOBS:
        scr_fill(to, 0, i->y + 5, 240, 1, SCR_SHADE);
        for (int32_t k = 0; k < 8; k++) scr_rounded(to, k * 27 + 19, i->y, 11, 11, i->extra >> k & 1u ? SCR_SHADE : i->ink, SCR_GROUND);
        break;
    case ITEM_DASHES: for (int32_t k = 0; k < i->count; k++) scr_fill(to, k * 240 / i->count + 3, i->y, 240 / i->count - 6, i->h, k == i->sign ? SCR_INK : SCR_SHADE); break;
    case ITEM_FRAME: for (int32_t k = 0; k < i->count; k++) scr_outline(to, i->x + k, i->y + k, i->w - 2 * k, i->h - 2 * k, i->ink); break;
    case ITEM_PATCH: stage_draw_patch(to, i); break;
    case ITEM_BACK: stage_draw_back(to, i); break;
    case ITEM_KEYS: stage_draw_key(to, i); break;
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

static void stage_marks_item(screen_t *s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t kind)
{
    if (kind == ITEM_KEYS) { x--; w += 2; h++; }
    stage_marks(s, x, y, w, h);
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
            if (n < s->many) stage_marks_item(s, k->x, k->y, k->w, k->h, k->kind);
            if (n < s->items) stage_marks_item(s, i->x, i->y, i->w, i->h, i->kind);
        }
        *k = now;
    }
    s->many = s->items;
}

static void stage_follow(screen_t *s, const screen_view_t *v)
{
    uint32_t c = v->touched;
    if (c < CONTROL_COUNT) {
        s->touched = (uint8_t)c;
        s->last = (int16_t)stage_v(v->value[c]);
        s->home = (int16_t)stage_v(v->base[c]);
        s->returns = (uint8_t)stage_returns(s, v, c);
        s->glides = 0;
        return;
    }
    if (s->touched < CONTROL_COUNT) {
        s->touched = SCR_NOBODY;
        if (!s->returns || s->last == s->home) return;
        s->last = s->moved.v;
        s->home = s->moved.rest;
        s->left_ms = v->now_ms;
        s->glides = 1;
    }
    if (!s->glides) return;
    uint32_t step = 1u + (v->now_ms - s->left_ms) * STAGE_GLIDE_STEPS / STAGE_GLIDES_MS;
    s->glides = step > STAGE_GLIDE_STEPS ? 0u : (uint8_t)step;
}

static int screen_busy(const screen_t *s)
{
    uint32_t left = 0;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) left |= s->dirty[row];
    return left != 0;
}

static __attribute__((noinline)) void stage_build(screen_t *s, const screen_view_t *v)
{
    stage_follow(s, v);
    uint32_t scene = stage_scene(s, v);
    s->items = 0;
    switch (scene) {
    case STAGE_HOLD: stage_hold(s, v); break;
    case STAGE_LOOP: stage_loop(s, v); break;
    case STAGE_MOVED: stage_moved(s, v); break;
    case STAGE_DRUM: stage_drum(s, v); break;
    case STAGE_TELLS: stage_tells(s, v); break;
    case STAGE_WARNS: stage_warns(s, v); break;
    case STAGE_GLIDES: stage_glides(s); break;
    case STAGE_SHAPES: case STAGE_SHAPED: case STAGE_LIVE: stage_shapes(s, v, scene); break;
    case STAGE_STORE: stage_store(s, v); break;
    default: stage_rest(s, v, scene); break;
    }
    if (scene != s->scene || !screen_busy(s)) s->row = scene == STAGE_HOLD && v->page == PAGE_PATCH ? 6u : STAGE_FIRST_ROW[scene];
    s->scene = scene;
    stage_compare(s);
}

static uint32_t stage_seen(const screen_t *s, const screen_view_t *v)
{
    uint32_t sum = scr_seen(v);
    return s->glides ? sum + (v->now_ms >> 3) : sum;
}

static void screen_start(screen_t *s)
{
    __builtin_memset(s, 0, sizeof *s);
    s->scene = STAGE_SCENES;
    s->touched = SCR_NOBODY;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) s->dirty[row] = STAGE_FULL;
}

static __attribute__((noinline)) int stage_piece(screen_t *s, uint32_t row, screen_rect_t *out, uint16_t *pixels)
{
    uint32_t first = 0, last;
    while (!(s->dirty[row] >> first & 1u)) first++;
    for (last = first; last + 1u < STAGE_COLUMNS && last + 1u < first + STAGE_WIDE && s->dirty[row] >> (last + 1u) & 1u; last++);
    s->dirty[row] &= ~((STAGE_FULL >> (STAGE_COLUMNS - 1u - (last - first))) << first);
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
    uint32_t seen = stage_seen(s, v);
    if (seen != s->seen || s->scene == STAGE_SCENES) { s->seen = seen; stage_build(s, v); }
    for (uint32_t tries = 0; tries < STAGE_ROWS; tries++) {
        uint32_t row = s->row;
        if (s->dirty[row]) return stage_piece(s, row, out, pixels);
        s->row = (uint8_t)((row + 1u) % STAGE_ROWS);
    }
    return 0;
}
