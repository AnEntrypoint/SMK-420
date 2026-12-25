/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "stage.h"
#include <stdio.h>
#include <string.h>

enum { READ_SIDE = 240, READ_DOTS = READ_SIDE * READ_SIDE, READ_PADS = 16, READ_ROOM = 20 };
enum { READ_NO_LOOP, READ_TAKES, READ_RUNS, READ_STILL, READ_ERASES, READ_STATES };
static const char *const READ_STATE[READ_STATES] = {"none", "takes", "runs", "still", "erases"};
static const char *const READ_SCENE[STAGE_SCENES + 1] = {"rest", "take", "hold", "loop", "moved", "glides", "volumes", "volumes of a loop", "volumes live", "store", "erase", "notice", "drum", "tells", "warns", "nothing"};
static const char *const READ_SIGN[] = {
    "dark", "level", "filter", "echo", "reverb", "pitch", "gate", "decay", "width", "drive", "repeats", "start", "length", "speed", "stop", "rate", "tone", "comb", "crush", "wobble",
    "cloud", "noise", "scatter", "shimmer", "pump", "peak", "time", "pan", "offbeat", "gallop", "tremolo", "shorten", "swell", "drops",
    "form", "choice", "swing", "accent", "attack", "sustain", "release", "glide", "latch", "tempo", "light", "quantise", "strum", "depth", "sub", "bars", "cross", "fetch", "keys", "family", "kit", "type",
    "low hit", "skin", "wood", "metal", "noise hit", "psy", "psydub", "roots", "deep", "flat", "struck", "places", "power", "computer"};
_Static_assert(sizeof READ_SIGN / sizeof *READ_SIGN == SIGN_KINDS, "every picture has a name");

typedef struct { uint8_t there, state, letter, bars; int16_t line; } read_pad_t;

static uint16_t read_dot(const uint16_t *glass, int32_t x, int32_t y)
{
    uint16_t wire = glass[y * READ_SIDE + x];
    return (uint16_t)((wire & 255u) * 256u + wire / 256u);
}

static int32_t read_apart(uint16_t a, uint16_t b)
{
    int32_t red = (a / 2048 - b / 2048) * 8, green = (a / 32 % 64 - b / 32 % 64) * 4, blue = (a % 32 - b % 32) * 8;
    return (red < 0 ? -red : red) + (green < 0 ? -green : green) + (blue < 0 ? -blue : blue);
}

static uint32_t read_again(const screen_t *s, const uint16_t *glass, int32_t *x, int32_t *y)
{
    static uint16_t piece[SCR_PIXELS];
    static screen_t copy;
    uint32_t unlike = 0;
    copy = *s;
    memset(copy.glass, 0, sizeof copy.glass);
    for (uint32_t row = 0; row < STAGE_ROWS; row++) {
        copy.dirty[row] = STAGE_FULL;
        while (copy.dirty[row]) {
            screen_rect_t r;
            if (!stage_piece(&copy, row, &r, piece)) continue;
            for (int32_t n = 0; n < r.w * r.h; n++) {
                int32_t at_x = r.x + n % r.w, at_y = r.y + n / r.w;
                if (piece[n] == glass[at_y * READ_SIDE + at_x]) continue;
                if (!unlike++) { *x = at_x; *y = at_y; }
            }
        }
    }
    return unlike;
}

static int read_travels(const screen_t *s, const uint16_t *glass, uint32_t row, uint32_t column)
{
    uint16_t piece[STAGE_BAND][STAGE_COLUMN];
    for (uint32_t y = 0; y < STAGE_BAND; y++) for (uint32_t x = 0; x < STAGE_COLUMN; x++)
        piece[y][x] = glass[(row * STAGE_BAND + y) * READ_SIDE + column * STAGE_COLUMN + x];
    uint32_t sum = 2166136261u;
    for (uint32_t y = 0; y < STAGE_BAND; y++) sum = scr_summed(sum, piece[y], STAGE_COLUMN / 2u);
    return (sum ? sum : 1u) != s->glass[row][column];
}

static uint32_t read_wire(const screen_t *s, const uint16_t *glass)
{
    uint32_t on_wire = 0;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) for (uint32_t column = 0; column < STAGE_COLUMNS; column++) on_wire += (uint32_t)read_travels(s, glass, row, column);
    return on_wire;
}

typedef struct { uint8_t ink[READ_SIDE][READ_SIDE]; int32_t w, h; } read_area_t;
typedef struct { uint64_t of[4]; } read_column_t;

static void read_empties(read_area_t *a, int32_t x, int32_t y)
{
    static int16_t open[READ_DOTS + 4][2];
    int32_t many = 0;
    if (!a->ink[y][x]) return;
    a->ink[y][x] = 0;
    open[many][0] = (int16_t)x;
    open[many++][1] = (int16_t)y;
    while (many) {
        static const int8_t STEP[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        x = open[--many][0];
        y = open[many][1];
        for (uint32_t n = 0; n < 4u; n++) {
            int32_t to_x = x + STEP[n][0], to_y = y + STEP[n][1];
            if (to_x < 0 || to_y < 0 || to_x >= a->w || to_y >= a->h || !a->ink[to_y][to_x]) continue;
            a->ink[to_y][to_x] = 0;
            open[many][0] = (int16_t)to_x;
            open[many++][1] = (int16_t)to_y;
        }
    }
}

static int read_area(read_area_t *a, const uint16_t *glass, const stage_item_t *i)
{
    uint16_t paper = 0;
    uint32_t most = 0, inked = 0;
    static uint8_t seen[65536];
    memset(seen, 0, sizeof seen);
    a->w = i->x + i->w > READ_SIDE ? READ_SIDE - i->x : i->w;
    a->h = i->y + i->h > READ_SIDE ? READ_SIDE - i->y : i->h;
    for (int32_t y = 0; y < a->h; y++) for (int32_t x = 0; x < a->w; x++) {
        uint16_t c = read_dot(glass, i->x + x, i->y + y);
        if (c == i->ink || seen[c] == 255u) continue;
        if (++seen[c] > most) { most = seen[c]; paper = c; }
    }
    for (int32_t y = 0; y < a->h; y++) for (int32_t x = 0; x < a->w; x++) {
        uint16_t c = read_dot(glass, i->x + x, i->y + y);
        a->ink[y][x] = read_apart(c, i->ink) < read_apart(c, paper);
    }
    for (uint32_t n = 0; n < 4u && a->w && a->h; n++) read_empties(a, n & 1u ? a->w - 1 : 0, n & 2u ? a->h - 1 : 0);
    for (int32_t y = 0; y < a->h; y++) for (int32_t x = 0; x < a->w; x++) inked += a->ink[y][x];
    return inked != 0;
}

static int read_glyph(const scr_face_t *f, const scr_glyph_t *g, int32_t x, int32_t y, int32_t times)
{
    if (x < 0 || y < 0 || x >= g->w * times || y >= g->h * times) return 0;
    int32_t dot = y / times * g->w + x / times;
    return f->dots[g->from + dot / 4] / (dot % 4 == 0 ? 1 : dot % 4 == 1 ? 4 : dot % 4 == 2 ? 16 : 64) % 4 >= 2;
}

enum { READ_PENS = (READ_SIDE + 80) * 16, READ_NEVER = 1 << 20 };

static read_column_t read_columns[READ_SIDE];

static int32_t read_unlike(const read_area_t *a, const scr_face_t *f, uint32_t code, int32_t pen, int32_t foot, int32_t times)
{
    const scr_glyph_t *g = &f->glyphs[code - f->first];
    int32_t from = pen >> 4, until = (pen + g->advance * times) >> 4, left = from + g->left * times, top = foot + g->up * times, unlike = 0;
    for (int32_t x = from; x < until; x++) {
        read_column_t is = {{0}};
        if (x >= 0 && x < a->w) is = read_columns[x];
        if (x >= left && x < left + g->w * times) for (int32_t y = 0; y < g->h * times; y++) {
            if (!read_glyph(f, g, x - left, y, times)) continue;
            if (top + y < 0 || top + y >= a->h) { unlike++; continue; }
            is.of[(top + y) / 64] ^= (uint64_t)1 << (top + y) % 64;
        }
        for (uint32_t n = 0; n < 4u; n++) unlike += __builtin_popcountll(is.of[n]);
    }
    return code == ' ' ? unlike : unlike + 2 * times * times;
}

static int32_t read_line(const read_area_t *a, uint32_t style, int32_t foot, int32_t most, char *said)
{
    static int32_t cost[READ_PENS], known[READ_SIDE + 80][96];
    static uint16_t came[READ_PENS];
    static uint8_t letter[READ_PENS];
    enum { SHIFT = 40 };
    const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
    int32_t times = SCR_STYLE[style].times, first = a->w, last = -1, best = most, end = -1;
    for (int32_t y = 0; y < a->h; y++) for (int32_t x = 0; x < a->w; x++) if (a->ink[y][x]) { if (x < first) first = x; if (x > last) last = x; }
    for (int32_t n = 0; n < READ_PENS; n++) cost[n] = READ_NEVER;
    memset(known, 255, sizeof known);
    for (int32_t x = first - 4 * times; x <= first; x++) { cost[(x + SHIFT) * 16 + 8] = 0; came[(x + SHIFT) * 16 + 8] = 0; }
    for (int32_t at = 0; at < READ_PENS; at++) {
        if (cost[at] >= best) continue;
        int32_t pen = at - SHIFT * 16;
        if (at / 16 - SHIFT > last) { best = cost[at]; end = at; continue; }
        for (uint32_t code = f->first; code <= f->last; code++) {
            const scr_glyph_t *g = &f->glyphs[code - f->first];
            int32_t next = at + g->advance * times;
            if ((!g->w && code != ' ') || !g->advance || next >= READ_PENS) continue;
            int32_t *one = &known[at / 16][code - f->first];
            if (*one < 0 || at % 16 + g->advance * times % 16 >= 16) {
                int32_t now = read_unlike(a, f, code, pen, foot, times);
                if (at % 16 + g->advance * times % 16 < 16) *one = now;
                if (cost[at] + now < cost[next]) { cost[next] = cost[at] + now; came[next] = (uint16_t)at; letter[next] = (uint8_t)code; }
            } else if (cost[at] + *one < cost[next]) { cost[next] = cost[at] + *one; came[next] = (uint16_t)at; letter[next] = (uint8_t)code; }
        }
    }
    if (end < 0) return READ_NEVER;
    char back[READ_ROOM * 2];
    uint32_t many = 0, out = 0;
    for (int32_t at = end; came[at] && many < sizeof back; at = came[at]) back[many++] = (char)letter[at];
    while (many && back[many - 1u] == ' ') many--;
    uint32_t tail = 0;
    while (tail < many && back[tail] == ' ') tail++;
    if (many - tail >= READ_ROOM) return READ_NEVER;
    while (many > tail) said[out++] = back[--many];
    said[out] = 0;
    return best;
}

static int read_word_new(const uint16_t *glass, const stage_item_t *i, char said[READ_ROOM])
{
    static read_area_t a;
    int32_t top = -1, foot = 0, inked = 0, best;
    said[0] = 0;
    if (!read_area(&a, glass, i)) return 0;
    for (int32_t y = 0; y < a.h; y++) for (int32_t x = 0; x < a.w; x++) if (a.ink[y][x]) { if (top < 0) top = y; foot = y + 1; inked++; }
    memset(read_columns, 0, sizeof read_columns);
    for (int32_t y = 0; y < a.h; y++) for (int32_t x = 0; x < a.w; x++) if (a.ink[y][x]) read_columns[x].of[y / 64] |= (uint64_t)1 << y % 64;
    best = inked / 3 + 1;
    for (uint32_t style = 0; style < 6u; style++) {
        int32_t times = SCR_STYLE[style].times, high = SCR_FACES[SCR_STYLE[style].face].capital * times, tall = foot - top - high;
        if (tall > 4 * times) continue;
        for (int32_t at = foot - 3 * times; at <= foot + times || at <= top + high + times; at++) {
            char line[READ_ROOM];
            int32_t unlike = read_line(&a, style, at, best, line);
            if (unlike < best) { best = unlike; memcpy(said, line, sizeof line); }
        }
    }
    return best <= inked / 3;
}

static int read_word(const uint16_t *glass, const stage_item_t *i, char said[READ_ROOM])
{
    static struct { uint64_t sum; int found; char said[READ_ROOM]; } known[4096];
    uint64_t sum = (uint64_t)i->ink * 65536u + i->w * 256u + i->h + 1u;
    for (int32_t y = i->y; y < i->y + i->h && y < READ_SIDE; y++) for (int32_t x = i->x; x < i->x + i->w && x < READ_SIDE; x++) sum = (sum ^ glass[y * READ_SIDE + x]) * 1099511628211u;
    uint32_t at = (uint32_t)(sum >> 40) % 4096u;
    if (known[at].sum != sum) {
        known[at].sum = sum;
        known[at].found = read_word_new(glass, i, known[at].said);
    }
    memcpy(said, known[at].said, READ_ROOM);
    return known[at].found;
}

static void read_wanted(const char *text, char wanted[READ_ROOM])
{
    uint32_t many = 0;
    for (; *text && many + 1u < READ_ROOM; text++) {
        char c = *text >= 'a' && *text <= 'z' ? (char)(*text - 32) : *text;
        if (c >= 32 && c <= 90) wanted[many++] = c;
    }
    while (many && wanted[many - 1u] == ' ') many--;
    wanted[many] = 0;
}

static void read_plain(char to[READ_ROOM], const char *from)
{
    uint32_t many = 0;
    for (; *from && many + 1u < READ_ROOM; from++) {
        char c = *from >= 'a' && *from <= 'z' ? (char)(*from - 32) : *from;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ') to[many++] = c;
    }
    while (many && to[many - 1u] == ' ') many--;
    to[many] = 0;
}

static read_pad_t read_pad(const uint16_t *glass, const stage_item_t *i)
{
    read_pad_t p = {.there = 1, .line = -1};
    uint16_t paper = read_dot(glass, i->x + 1, i->y + 1);
    int32_t green = 0, faint = 0, inked = 0;
    for (int32_t y = 0; y < i->h; y++) {
        int32_t is_green = 0, is_faint = 0, is_other = 0;
        for (int32_t x = 0; x < i->w; x++) {
            uint16_t c = read_dot(glass, i->x + x, i->y + y);
            is_green += c == SCR_GREEN;
            is_faint += c == SCR_FAINT;
            is_other += c != paper;
        }
        inked += is_other && y < i->h - 3;
        if (is_green != i->w && is_faint != i->w) continue;
        if (p.line < 0) p.line = (int16_t)y;
        green += is_green == i->w;
        faint += is_faint == i->w;
    }
    p.state = paper == SCR_RED ? READ_TAKES : green ? READ_RUNS : faint ? READ_STILL : inked ? READ_ERASES : READ_NO_LOOP;
    if (p.state == READ_NO_LOOP) return p;
    char said[READ_ROOM] = "";
    stage_item_t letter = *i;
    letter.h = i->align;
    letter.ink = p.state == READ_STILL ? SCR_FAINT : SCR_INK;
    if (p.line >= 0 && p.line < letter.h) letter.h = (uint8_t)(p.line - 1);
    if (read_word(glass, &letter, said)) p.letter = (uint8_t)said[0];
    if (i->h < 120) return p;
    letter.h = 22;
    letter.y = (uint8_t)(i->y + i->h - 22);
    if (read_word(glass, &letter, said)) for (const char *c = said; *c >= '0' && *c <= '9'; c++) p.bars = (uint8_t)(p.bars * 10 + *c - '0');
    return p;
}

static int read_lit(const uint16_t *glass, const stage_item_t *i) { return read_dot(glass, i->x + 1, i->y + i->h - 6) == i->ink || read_dot(glass, i->x + i->w - 2, i->y + i->h - 6) == i->ink; }

static void read_tell_text(FILE *to, const char *text)
{
    fputc('"', to);
    for (; *text; text++) { if (*text == '"' || *text == '\\') fputc('\\', to); if ((uint8_t)*text >= 32u) fputc(*text, to); }
    fputc('"', to);
}

static void read_tell_open(FILE *to, uint32_t ms, const screen_t *s, const uint16_t *glass)
{
    int32_t x = 0, y = 0;
    uint32_t unlike = read_again(s, glass, &x, &y);
    const char *comma = "";
    fprintf(to, "{\"ms\":%u,\"scene\":\"%s\",\"done\":%s,\"unlike\":%u", ms, READ_SCENE[s->scene], screen_busy(s) ? "false" : "true", unlike);
    if (unlike) fprintf(to, ",\"first\":[%d,%d]", x, y);
    fprintf(to, ",\"words\":[");
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *i = &s->item[n];
        char said[READ_ROOM];
        if (i->kind != ITEM_TEXT || !i->text[0]) continue;
        fprintf(to, "%s{\"at\":[%u,%u,%u,%u],\"says\":", comma, i->x, i->y, i->w, i->h);
        read_tell_text(to, read_word(glass, i, said) ? said : "");
        fprintf(to, ",\"means\":");
        read_tell_text(to, i->text);
        fprintf(to, ",\"ink\":%u}", i->ink);
        comma = ",";
    }
    fprintf(to, "],\"loops\":[");
    comma = "";
    for (uint32_t n = 0, nth = 0; n < s->items; n++) {
        const stage_item_t *i = &s->item[n];
        if (i->kind != ITEM_PAD) continue;
        nth++;
        read_pad_t p = read_pad(glass, i);
        if (p.state == READ_NO_LOOP) continue;
        fprintf(to, "%s{\"pad\":%u,\"is\":\"%s\",\"letter\":\"%c\",\"bars\":%u,\"line\":%d,\"of\":%d}", comma, nth, READ_STATE[p.state], p.letter ? p.letter : ' ', p.bars, p.line < 0 ? -1 : p.line + 1 - i->align, i->h - i->align - (i->h >= 120 && p.bars ? 24 : 2));
        comma = ",";
    }
    fprintf(to, "],\"pictures\":[");
    comma = "";
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *i = &s->item[n];
        if (i->kind != ITEM_SIGN) continue;
        fprintf(to, "%s{\"is\":\"%s\",\"at\":[%u,%u,%u,%u],\"value\":%d,\"rests\":%d}", comma, READ_SIGN[i->sign % SIGN_KINDS], i->x, i->y, i->w, i->h, i->v, i->rest);
        comma = ",";
    }
    fprintf(to, "],\"keys\":[");
    comma = "";
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *i = &s->item[n];
        if (i->kind != ITEM_KEYS && i->kind != ITEM_PATCH) continue;
        fprintf(to, "%s{\"at\":[%u,%u],\"is\":\"%s\",\"says\":", comma, i->x, i->y, i->kind == ITEM_PATCH ? "sound" : READ_SIGN[i->sign % SIGN_KINDS]);
        read_tell_text(to, i->text);
        fprintf(to, ",\"lit\":%s}", i->lit ? "true" : "false");
        comma = ",";
    }
    fprintf(to, "]");
    for (uint32_t n = 0; n < s->items; n++) if (s->item[n].kind == ITEM_BEATS) fprintf(to, ",\"beat\":%d", s->item[n].at);
    for (uint32_t n = 0; n < s->items; n++) if (s->item[n].kind == ITEM_LANE) {
        fprintf(to, ",\"move\":{\"at\":%d,\"from\":%u,\"written\":%u,\"curve\":[", s->item[n].at, s->extra->lane_from, s->extra->lane_written);
        for (uint32_t k = 0; k < SCREEN_LANE; k++) fprintf(to, "%s%d", k ? "," : "", s->extra->lane[k]);
        fprintf(to, "]}");
    }
    fprintf(to, "}");
}

static void read_tell(FILE *to, uint32_t ms, const screen_t *s, const uint16_t *glass) { read_tell_open(to, ms, s, glass); fputc('\n', to); }
