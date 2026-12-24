/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "read.h"
#include "picture.h"

enum { SIDE = 240, MANY = SIDE * SIDE };
static uint16_t whole[MANY], cut[MANY], before[MANY];
static unsigned long checks, bad;

static void expect(int right, const char *what, int32_t a, int32_t b)
{
    checks++;
    if (!right && ++bad <= 40) printf("%s: %d, %d\n", what, a, b);
}

static uint32_t dice(uint32_t sides) { static uint32_t seed = 11; seed = seed * 1103515245u + 12345u; return (seed >> 16) % sides; }
static uint16_t dot(const uint16_t *of, int32_t x, int32_t y) { uint16_t wire = of[y * SIDE + x]; return (uint16_t)(wire << 8 | wire >> 8); }
static void paint(uint16_t *of, uint16_t ink) { for (uint32_t i = 0; i < MANY; i++) of[i] = (uint16_t)(ink << 8 | ink >> 8); }

static void mixes(void)
{
    for (uint32_t n = 0; n < 4000; n++) {
        uint16_t under = (uint16_t)dice(65536), over = (uint16_t)dice(65536), of32 = (uint16_t)dice(33), got = scr_mixed(under, over, of32);
        const uint32_t shift[3] = {11, 5, 0}, most[3] = {31, 63, 31};
        for (uint32_t c = 0; c < 3; c++) {
            int32_t from = (int32_t)(under >> shift[c] & most[c]), to = (int32_t)(over >> shift[c] & most[c]), is = (int32_t)(got >> shift[c] & most[c]), wanted = from * 32 + (to - from) * (int32_t)of32;
            expect(is * 32 - wanted < 40 && wanted - is * 32 < 40, "two colours mixed", is, wanted / 32);
        }
    }
}

typedef struct { uint32_t what; int32_t x, y, w, h; uint16_t ink; uint32_t style, align; const char *text; } task_t;

static void draws(const scr_canvas_t *to, const task_t *j)
{
    if (j->what == 0) scr_fill(to, j->x, j->y, j->w, j->h, j->ink);
    else if (j->what == 1) scr_outline(to, j->x, j->y, j->w, j->h, j->ink);
    else if (j->what == 2) scr_rounded(to, j->x, j->y, j->w, j->h, j->ink, SCR_GROUND);
    else {
        const scr_canvas_t moved = {to->pixels, (int16_t)(to->left - j->x), (int16_t)(to->top - j->y), to->w, to->h};
        scr_write_text(&moved, j->w, j->text, j->style, j->align, j->h / 2, j->ink);
    }
}

static task_t some_task(void)
{
    static const char *const TEXTS[] = {"ROUND", "1/8.", "+12", "x0.5", "MC-420 SYNTH", "W", "10.0k", "-100"};
    return (task_t){dice(4), (int32_t)dice(220) - 10, (int32_t)dice(220) - 10, 10 + (int32_t)dice(150), 10 + (int32_t)dice(90), (uint16_t)(dice(65535) + 1u), dice(6), dice(3), TEXTS[dice(8)]};
}

static void pieces_make_the_whole(void)
{
    static uint16_t piece[MANY];
    for (uint32_t n = 0; n < 300; n++) {
        task_t j = some_task();
        uint16_t paper = (uint16_t)dice(65536);
        paint(whole, paper);
        paint(cut, paper);
        const scr_canvas_t all = {whole, 0, 0, SIDE, SIDE};
        draws(&all, &j);
        int32_t wide = 7 + (int32_t)dice(114), high = 5 + (int32_t)dice(40), unlike = 0;
        for (int32_t top = 0; top < SIDE; top += high) for (int32_t left = 0; left < SIDE; left += wide) {
            int32_t w = left + wide > SIDE ? SIDE - left : wide, h = top + high > SIDE ? SIDE - top : high;
            for (int32_t i = 0; i < w * h; i++) piece[i] = (uint16_t)(paper << 8 | paper >> 8);
            piece[w * h] = 0x1234;
            const scr_canvas_t part = {piece, (int16_t)left, (int16_t)top, (int16_t)w, (int16_t)h};
            draws(&part, &j);
            expect(piece[w * h] == 0x1234, "nothing is drawn behind a piece", w, h);
            for (int32_t y = 0; y < h; y++) for (int32_t x = 0; x < w; x++) cut[(top + y) * SIDE + left + x] = piece[y * w + x];
        }
        for (uint32_t i = 0; i < MANY; i++) unlike += whole[i] != cut[i];
        expect(!unlike, "a picture drawn in pieces is the picture", (int32_t)j.what, unlike);
    }
}

static void boxes(void)
{
    for (uint32_t n = 0; n < 200; n++) {
        task_t j = some_task();
        const scr_canvas_t all = {whole, 0, 0, SIDE, SIDE};
        if (j.what > 1) continue;
        for (uint32_t i = 0; i < MANY; i++) whole[i] = before[i] = (uint16_t)dice(65536);
        draws(&all, &j);
        for (int32_t y = 0; y < SIDE; y++) for (int32_t x = 0; x < SIDE; x++) {
            int in = x >= j.x && x < j.x + j.w && y >= j.y && y < j.y + j.h, edge = x == j.x || x == j.x + j.w - 1 || y == j.y || y == j.y + j.h - 1;
            expect(dot(whole, x, y) == (in && (!j.what || edge) ? j.ink : dot(before, x, y)), "a box covers its own dots and no others", x - j.x, y - j.y);
        }
    }
}

static int32_t light(int32_t x, int32_t y) { return dot(whole, x, y) >> 5 & 63; }

static void corners(void)
{
    const scr_canvas_t all = {whole, 0, 0, SIDE, SIDE};
    paint(whole, 0);
    scr_rounded(&all, 20, 30, 40, 24, SCR_INK, SCR_GROUND);
    int32_t full = SCR_INK >> 5 & 63;
    for (int32_t y = 0; y < 24; y++) for (int32_t x = 0; x < 40; x++) {
        int32_t is = light(20 + x, 30 + y), from_x = x < 20 ? x : 39 - x, from_y = y < 12 ? y : 23 - y;
        expect(is == light(59 - x, 30 + y) && is == light(20 + x, 53 - y), "the four corners are alike", x, y);
        if (from_x > 3 || from_y > 3) { expect(is == full, "only the corners are round", x, y); continue; }
        int32_t away_x = 7 - 2 * from_x, away_y = 7 - 2 * from_y, far = away_x * away_x + away_y * away_y;
        if (far > 81) expect(is <= full / 5, "outside the round corner", x, y);
        if (far < 49) expect(is >= full * 3 / 4, "inside the round corner", x, y);
        if (from_x == from_y && from_x) expect(is >= light(20 + from_x - 1, 30 + from_y - 1), "a corner grows inwards", x, y);
        if (from_x) expect(is >= light(20 + from_x - 1, 30 + from_y), "a row grows inwards", x, y);
    }
}

static void covers(void)
{
    static const uint8_t DOTS[4] = {0xE4, 0, 0, 0};
    const scr_glyph_t four = {.w = 4, .h = 1};
    uint32_t last = 0;
    for (int32_t x = 0; x < 4; x++) { uint32_t is = scr_cover(DOTS, &four, x, 0, 1); expect(x ? is > last : !is, "more ink covers more", x, (int32_t)is); last = is; }
    expect(last == 32, "full ink covers all", (int32_t)last, 32);
    for (int32_t x = -1; x < 5; x++) for (int32_t y = -1; y < 2; y++) if (x < 0 || x > 3 || y) expect(!scr_glyph_dot(DOTS, &four, x, y), "no ink outside a letter", x, y);
    for (uint32_t style = 0; style < 6u; style++) {
        const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
        int32_t times = SCR_STYLE[style].times;
        for (uint32_t c = f->first; c <= f->last; c++) {
            const scr_glyph_t *g = &f->glyphs[c - f->first];
            for (int32_t y = 0; times > 1 && y < g->h; y++) for (int32_t x = 0; x < g->w; x++) {
                uint32_t ink = scr_glyph_dot(f->dots + g->from, g, x, y), sum = 0;
                int alike = 1;
                for (int32_t down = -1; down < 2; down++) for (int32_t over = -1; over < 2; over++) alike &= scr_glyph_dot(f->dots + g->from, g, x + over, y + down) == ink;
                for (int32_t i = 0; i < times * times; i++) sum += scr_cover(f->dots + g->from, g, x * times + i % times, y * times + i / times, times);
                if (alike && ink == 3u) expect(sum == 32u * (uint32_t)(times * times), "the middle of a large letter is full", (int32_t)c, x);
                if (alike && !ink) expect(!sum, "the empty middle of a large letter is empty", (int32_t)c, x);
            }
        }
    }
}

typedef struct { int32_t left, right, top, below, ink; } extent_t;
static extent_t extent(void)
{
    extent_t e = {SIDE, -1, SIDE, -1, 0};
    for (int32_t y = 0; y < SIDE; y++) for (int32_t x = 0; x < SIDE; x++) {
        int32_t is = light(x, y);
        e.ink += is;
        if (is < 20) continue;
        if (x < e.left) e.left = x;
        if (x > e.right) e.right = x;
        if (y < e.top) e.top = y;
        if (y > e.below) e.below = y;
    }
    return e;
}

static void texts(void)
{
    const scr_canvas_t all = {whole, 0, 0, SIDE, SIDE};
    for (uint32_t style = 0; style < 6u; style++) {
        const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
        const char *word = style < 4u ? "HOH" : "808", *letter = style < 4u ? "H" : "8", *pair = style < 4u ? "HH" : "88";
        int32_t times = SCR_STYLE[style].times, wide = scr_wide_of(style, word), high = f->capital * times, side[3];
        for (uint32_t align = 0; align < 3u; align++) {
            paint(whole, 0);
            scr_write_text(&all, 236, word, style, align, 120, SCR_INK);
            extent_t e = extent();
            side[align] = e.left;
            expect(e.right - e.left + 1 <= wide + times && e.right - e.left + 1 >= wide - 5 * times, "a word is as wide as it says", (int32_t)style, e.right - e.left + 1);
            expect(e.below - e.top + 1 >= high - times && e.below - e.top + 1 <= high + 3 * times, "a word is as high as its face", (int32_t)style, e.below - e.top + 1);
            expect(abs(e.top + e.below - 239) <= 3 * times, "a word stands in the middle of its line", (int32_t)style, e.top + e.below);
            if (align == 0) expect(e.left >= 0 && e.left <= 3 * times, "a word at the left", (int32_t)style, e.left);
            if (align == 1) expect(abs(e.left + e.right - 235) <= 2 * times + 1, "a word in the middle", (int32_t)style, e.left + e.right);
            if (align == 2) expect(e.right <= 236 && e.right >= 235 - 3 * times, "a word at the right", (int32_t)style, e.right);
            expect(dot(whole, e.left + (e.right - e.left) / 2, 1) == 0, "nothing above a word", (int32_t)style, 0);
        }
        expect(side[0] < side[1] && side[1] < side[2], "left, middle, right", side[0], side[2]);
        paint(whole, 0);
        scr_write_text(&all, 236, letter, style, 0, 120, SCR_INK);
        int32_t one = extent().ink;
        paint(whole, 0);
        scr_write_text(&all, 236, pair, style, 0, 120, SCR_INK);
        expect(abs(extent().ink - 2 * one) <= 2 * one / 25, "two letters have twice the ink of one", one, extent().ink);
    }
    paint(whole, 0);
    scr_write_text(&all, 60, "MC-420 SYNTH", 3, 0, 120, SCR_INK);
    paint(cut, 0);
    const scr_canvas_t other = {cut, 0, 0, SIDE, SIDE};
    scr_write_text(&other, 60, "MC-420 SYNTH", 0, 0, 120, SCR_INK);
    expect(!memcmp(whole, cut, sizeof whole), "a word too long for its place gets the smallest face", 0, 0);
    int32_t just = scr_wide_of(3, "TEN");
    paint(whole, 0);
    paint(cut, 0);
    scr_write_text(&all, just, "TEN", 3, 0, 120, SCR_INK);
    scr_write_text(&other, 236, "TEN", 3, 0, 120, SCR_INK);
    expect(!memcmp(whole, cut, sizeof whole), "a word that just fits keeps its face", just, 0);
}

static void the_file(void)
{
    static const struct { uint16_t ink; uint8_t red, green, blue; } COLOURS[] = {{0xFFFF, 255, 255, 255}, {0xF800, 255, 0, 0}, {0x07E0, 0, 255, 0}, {0x001F, 0, 0, 255}, {0x8410, 131, 129, 131}, {0, 0, 0, 0}};
    char path[512], head[16] = "";
    uint8_t of[3];
    for (uint32_t i = 0; i < MANY; i++) { uint16_t ink = COLOURS[i % 6u].ink; dots[i] = (uint16_t)(ink << 8 | ink >> 8); }
    picture("colours");
    snprintf(path, sizeof path, "%s/%02u-colours.ppm", folder, pictures);
    FILE *f = fopen(path, "rb");
    if (!f) { expect(0, "the picture's file is there", 0, 0); return; }
    expect(fread(head, 1, 15, f) == 15 && !memcmp(head, "P6 240 240 255\n", 15), "the picture's file begins as it should", 0, 0);
    for (uint32_t i = 0; i < MANY; i++) expect(fread(of, 1, 3, f) == 3 && of[0] == COLOURS[i % 6u].red && of[1] == COLOURS[i % 6u].green && of[2] == COLOURS[i % 6u].blue, "a colour in the file", (int32_t)(i % 6u), of[0]);
    expect(fgetc(f) == EOF, "the file ends with the picture", 0, 0);
    fclose(f);
}

int main(int count, char **words)
{
    folder = count > 1 ? words[1] : ".";
    mixes();
    pieces_make_the_whole();
    boxes();
    corners();
    covers();
    texts();
    the_file();
    printf("%lu looks at boxes, corners, letters and files, %lu wrong\n", checks, bad);
    return bad != 0;
}
