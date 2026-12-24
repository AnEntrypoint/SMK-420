/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

static const uint8_t STAGE_FIRST_ROW[STAGE_SCENES] = {[STAGE_TAKE] = 3};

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

static void stage_draw_pad(const scr_canvas_t *to, const stage_item_t *i)
{
    int32_t edge = i->y + i->h - i->at, line = i->h < 60 ? 24 : 34;
    uint32_t face = i->h < 60 ? SCR_FACE_TEXT : SCR_FACE_HERO;
    if (!i->lit) { scr_fill(to, i->x, i->y + i->h - 3, i->w, 3, i->ink); return; }
    const scr_canvas_t over = stage_part(to, i->y, edge), under = stage_part(to, edge, i->y + i->h);
    scr_fill(to, i->x, i->y, i->w, i->h, i->paper);
    scr_fill(to, i->x, edge, i->w, i->at, i->ink);
    for (int32_t bar = 1; bar < i->count; bar++) scr_fill(to, i->x, i->y + i->h - bar * i->h / i->count - 1, i->w, 2, SCR_GROUND);
    if (over.h > 0) stage_text(&over, i, i->x, i->y, i->w, line, face, 1, SCR_INK);
    if (under.h > 0) stage_text(&under, i, i->x, i->y, i->w, line, face, 1, i->ink == SCR_RED ? SCR_INK : SCR_GROUND);
}

static void stage_draw_beats(const scr_canvas_t *to, const stage_item_t *i)
{
    for (int32_t beat = 0; beat < 4; beat++) {
        int32_t left = beat * i->w / 4, wide = (beat + 1) * i->w / 4 - 3 - left, done = i->at - left;
        scr_fill(to, i->x + left, i->y, wide, i->h, SCR_SHADE);
        if (done > 0) scr_fill(to, i->x + left, i->y, done < wide ? done : wide, i->h, beat ? i->ink : i->paper);
    }
}

static void stage_text_up(const scr_canvas_t *to, const char *words, int32_t x, int32_t y, int32_t room, uint16_t ink)
{
    const scr_face_t *f = &SCR_FACES[SCR_STYLE[SCR_FACE_LABEL].face];
    int32_t pen = 8, foot = x + 9, letters = 0, over = scr_wide_of(SCR_FACE_LABEL, words) - room;
    while (words[letters]) letters++;
    int32_t closer = over > 0 && letters > 1 ? (over * 16 + letters - 2) / (letters - 1) : 0;
    for (const char *text = words; *text; text++) {
        const scr_glyph_t *glyph = scr_glyph(f, *text);
        if (!glyph) continue;
        for (int32_t down = 0; down < glyph->h; down++) for (int32_t along = 0; along < glyph->w; along++)
            scr_dot(to, foot + glyph->up + down, y - (pen >> 4) - glyph->left - along, ink, scr_cover(f->dots + glyph->from, glyph, along, down, 1));
        pen += glyph->advance - closer;
    }
}

static void stage_words_up(const scr_canvas_t *to, const stage_item_t *i, int32_t room, uint16_t ink)
{
    char first[16];
    uint32_t n = 0;
    for (; n < 15u && i->text[n] && i->text[n] != ' '; n++) first[n] = i->text[n];
    first[n] = 0;
    int two = i->text[n] == ' ', middle = i->x + i->w / 2, foot = i->y + i->h - 2;
    stage_text_up(to, first, two ? middle - 10 : middle - 4, foot, room, ink);
    if (two) stage_text_up(to, i->text + n + 1, middle + 2, foot, room, ink);
}

static void stage_draw_key(const scr_canvas_t *to, const stage_item_t *i)
{
    uint16_t ink = i->lit ? SCR_GROUND : i->ink;
    int32_t top = i->count, room = i->h - top - 3, size = i->w - (i->style ? 3 : 6);
    sign_t s;
    scr_fill(to, i->x - 1, i->y, i->w + 2, i->h + (top == 1), SCR_GROUND);
    scr_rounded(to, i->x, i->y, i->w, i->h, i->paper, SCR_GROUND);
    if (i->style == 1u) { stage_text_up(to, i->text, i->x + (i->w - 9) / 2, i->y + i->h - 2, i->h, i->lit ? SCR_GROUND : SCR_INK); return; }
    if (i->style == 3u) {
        int32_t wide = i->w > 28 ? 22 : 19;
        const sign_place_t above = {i->x + (i->w - wide) / 2, i->y + top + 2, wide, 15};
        sign_of(i->sign, i->v, 300, &s);
        sign_draw(to, &above, &s, ink, i->lit ? SCR_GROUND : SCR_INK, scr_mixed(i->paper, ink, 8));
        stage_words_up(to, i, STAGE_DRUM_WORD, i->lit ? SCR_GROUND : SCR_INK);
        return;
    }
    if (i->text[0]) { int32_t high = i->sign ? 16 : room; stage_text(to, i, i->x, i->y + i->h - 3 - high, i->w, high, i->sign || i->style || i->text[2] ? SCR_FACE_LABEL : SCR_FACE_TEXT, 1, i->lit ? SCR_GROUND : SCR_INK); room -= 18; }
    if (!i->sign) return;
    const sign_place_t at = {i->x + (i->w - size) / 2, i->y + top + 3 + (room - 3 > size ? (room - 3 - size) / 2 : 0), size, size < room - 3 ? size : room - 3};
    sign_of(i->sign, i->v, 300, &s);
    sign_draw(to, &at, &s, ink, i->lit ? SCR_GROUND : SCR_INK, scr_mixed(i->paper, ink, 8));
}

static void stage_draw_rate(const scr_canvas_t *to, const stage_item_t *i)
{
    int32_t from = i->y + (i->style ? 6 : i->h / 2 + 6), room = i->h / (i->style ? 1 : 2) - 12, each = i->count ? room * 16 / i->count : 0;
    scr_fill(to, i->x - 1, i->y, i->w + 2, i->h, SCR_GROUND);
    scr_rounded(to, i->x, i->y, i->w, i->h, i->lit ? i->ink : stage_dim(i->ink, i->style ? 13 : 7), SCR_GROUND);
    for (int32_t n = 0; n < i->count; n++) scr_fill(to, i->x + 6, from + n * each / 16, i->w - 12, each / 32 > 1 ? each / 32 : 1, i->lit ? SCR_GROUND : i->ink);
}

static void stage_draw_patch(const scr_canvas_t *to, const stage_item_t *i)
{
    sign_t s;
    const sign_place_t at = {i->x + 3, i->y + 3, i->w - 6, 14};
    uint16_t paper = i->lit ? i->ink : stage_dim(i->ink, 6), ink = i->lit ? SCR_GROUND : SCR_INK;
    scr_rounded(to, i->x, i->y, i->w, i->h, paper, SCR_GROUND);
    sign_character(&s, i->v, i->rest, i->count * 4);
    sign_draw(to, &at, &s, i->lit ? SCR_GROUND : i->ink, ink, scr_mixed(paper, i->lit ? SCR_GROUND : i->ink, 9));
    stage_words_up(to, i, STAGE_PATCH_WORD, ink);
}

static void stage_draw_back(const scr_canvas_t *to, const stage_item_t *i)
{
    int32_t now = 4 + i->v * 222 / SIGN_ONE, rest = 4 + i->rest * 222 / SIGN_ONE, low = now < rest ? now : rest, high = now < rest ? rest : now, middle = i->y + i->h / 2, way = now < rest ? 1 : -1;
    scr_fill(to, i->x, middle - 1, i->w, 2, SCR_SHADE);
    for (int32_t at = low + 18; at < high - 4; at += 16) for (int32_t k = 0; k < 7; k++) { int32_t tip = at + way * (3 - k); scr_fill(to, tip, middle - k, 3, 1, SCR_FAINT); scr_fill(to, tip, middle + k, 3, 1, SCR_FAINT); }
    scr_fill(to, rest, i->y, 5, i->h, SCR_FAINT);
    scr_fill(to, now, i->y, 10, i->h, i->ink);
}

static void stage_draw_item(const scr_canvas_t *to, const stage_item_t *i, const screen_extra_t *e)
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
    case ITEM_PAD: stage_draw_pad(to, i); break;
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
    case ITEM_RATE: stage_draw_rate(to, i); break;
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

static void stage_compare(screen_t *s)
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
            if (low != high && i->kind == ITEM_PAD) stage_marks(s, i->x, i->y + i->h - high, i->w, high - low);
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

static void stage_build(screen_t *s, const screen_view_t *v)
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
    case STAGE_GLIDES: stage_glides(s); break;
    case STAGE_SHAPES: case STAGE_SHAPED: case STAGE_LIVE: stage_shapes(s, v, scene); break;
    case STAGE_STORE: stage_store(s, v); break;
    default: stage_rest(s, v, scene); break;
    }
    if (scene != s->scene) { s->scene = scene; s->row = STAGE_FIRST_ROW[scene]; }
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

static int screen_busy(const screen_t *s)
{
    uint32_t left = 0;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) left |= s->dirty[row];
    return left != 0;
}

static int stage_piece(screen_t *s, uint32_t row, screen_rect_t *out, uint16_t *pixels)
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
        stage_draw_item(&to, i, s->extra);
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
    uint32_t seen = stage_seen(s, v);
    if (seen != s->seen || s->scene == STAGE_SCENES) { s->seen = seen; stage_build(s, v); }
    for (uint32_t tries = 0; tries < STAGE_ROWS; tries++) {
        uint32_t row = s->row;
        if (s->dirty[row]) return stage_piece(s, row, out, pixels);
        s->row = (uint8_t)((row + 1u) % STAGE_ROWS);
    }
    return 0;
}
