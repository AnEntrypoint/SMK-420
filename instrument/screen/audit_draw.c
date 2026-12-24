#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "read.h"

static void must(int right, const char *what, int32_t a, int32_t b)
{
    if (right) return;
    printf("%s: %d, %d\n", what, a, b);
    exit(1);
}

static uint32_t dice(uint32_t sides) { static uint32_t seed = 7; seed = seed * 1103515245u + 12345u; return (seed >> 16) % sides; }
static int32_t among(int32_t low, int32_t high) { return low + (int32_t)dice((uint32_t)(high - low + 1)); }
static uint16_t turned(uint16_t ink) { return (uint16_t)((ink & 255u) * 256u + ink / 256u); }

static uint16_t blend(uint16_t under, uint16_t over, uint32_t of32)
{
    uint32_t red = ((under >> 11) * (32u - of32) + (over >> 11) * of32) / 32u;
    uint32_t green = ((under >> 5 & 63u) * (32u - of32) + (over >> 5 & 63u) * of32) / 32u;
    uint32_t blue = ((under & 31u) * (32u - of32) + (over & 31u) * of32) / 32u;
    return (uint16_t)(red << 11 | green << 5 | blue);
}

enum { WIDE = 512, HIGH = 224, LEFT = -64, TOP = -64 };
static uint16_t expected[WIDE * HIGH], drawn[WIDE * HIGH], paper[WIDE * HIGH];

static void fresh(void)
{
    for (uint32_t i = 0; i < WIDE * HIGH; i++) paper[i] = (uint16_t)dice(65536);
    memcpy(expected, paper, sizeof paper);
    memcpy(drawn, paper, sizeof paper);
}

static void expect_dot(int32_t x, int32_t y, uint16_t ink, uint32_t of32)
{
    if (x < LEFT || y < TOP || x >= LEFT + WIDE || y >= TOP + HIGH || !of32) return;
    uint16_t *p = &expected[(y - TOP) * WIDE + x - LEFT];
    *p = turned(blend(turned(*p), ink, of32));
}

typedef struct { scr_canvas_t canvas; uint16_t *pixels; } window_t;

static window_t window(int32_t left, int32_t top, int32_t w, int32_t h)
{
    uint16_t *pixels = malloc((size_t)(w * h) * sizeof *pixels);
    must(pixels != 0, "no memory", w, h);
    for (int32_t y = 0; y < h; y++) for (int32_t x = 0; x < w; x++) pixels[y * w + x] = paper[(top + y - TOP) * WIDE + left + x - LEFT];
    return (window_t){{pixels, (int16_t)left, (int16_t)top, (int16_t)w, (int16_t)h}, pixels};
}

static void check(window_t v, const char *what, int32_t which)
{
    for (int32_t y = 0; y < v.canvas.h; y++) for (int32_t x = 0; x < v.canvas.w; x++)
        must(v.pixels[y * v.canvas.w + x] == expected[(v.canvas.top + y - TOP) * WIDE + v.canvas.left + x - LEFT], what, which, (v.canvas.top + y) * 1000 + v.canvas.left + x);
    free(v.pixels);
}

static const scr_canvas_t WHOLE = {drawn, LEFT, TOP, WIDE, HIGH};

static void check_whole(const char *what, int32_t which)
{
    for (int32_t i = 0; i < WIDE * HIGH; i++) must(drawn[i] == expected[i], what, which, i);
}

static void mixes(void)
{
    for (uint32_t n = 0; n < 20000; n++) {
        uint16_t under = (uint16_t)dice(65536), over = (uint16_t)dice(65536);
        uint32_t of32 = dice(33);
        must(scr_mixed(under, over, of32) == blend(under, over, of32), "a mix is between its two colours by so many parts of 32", under, over);
    }
}

static void one_dot(void)
{
    fresh();
    for (uint32_t n = 0; n < 600; n++) {
        int32_t left = among(-20, 20), top = among(-20, 20), w = among(1, 9), h = among(1, 7);
        window_t v = window(left, top, w, h);
        memcpy(expected, paper, sizeof paper);
        for (uint32_t k = 0; k < 30; k++) {
            int32_t x = among(left - 2, left + w + 1), y = among(top - 2, top + h + 1);
            uint16_t ink = (uint16_t)dice(65536);
            uint32_t of32 = dice(33);
            scr_dot(&v.canvas, x, y, ink, of32);
            if (x >= left && y >= top && x < left + w && y < top + h) expect_dot(x, y, ink, of32);
        }
        check(v, "a dot lands on its own place with its own strength", (int32_t)n);
    }
    for (int32_t y = -1; y <= 3; y++) for (int32_t x = -1; x <= 4; x++) {
        memcpy(expected, paper, sizeof paper);
        window_t v = window(5, 6, 4, 3);
        scr_dot(&v.canvas, 5 + x, 6 + y, 0x1234, 32);
        if (x >= 0 && y >= 0 && x < 4 && y < 3) expect_dot(5 + x, 6 + y, 0x1234, 32);
        check(v, "the edges of a canvas", x * 100 + y);
    }
}

static void expect_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    for (int32_t j = 0; j < h; j++) for (int32_t i = 0; i < w; i++) expect_dot(x + i, y + j, ink, 32);
}

static void boxes(void)
{
    fresh();
    for (uint32_t n = 0; n < 1500; n++) {
        int32_t left = among(-10, 30), top = among(-10, 30), w = among(1, 20), h = among(1, 16);
        int32_t x = among(left - 12, left + w + 2), y = among(top - 12, top + h + 2), wide = among(1, 24), high = among(1, 20);
        uint16_t ink = (uint16_t)dice(65536);
        uint32_t hollow = dice(2);
        window_t v = window(left, top, w, h);
        memcpy(expected, paper, sizeof paper);
        if (!hollow) { scr_fill(&v.canvas, x, y, wide, high, ink); expect_box(x, y, wide, high, ink); }
        else {
            scr_outline(&v.canvas, x, y, wide, high, ink);
            expect_box(x, y, wide, 1, ink);
            expect_box(x, y + high - 1, wide, 1, ink);
            expect_box(x, y, 1, high, ink);
            expect_box(x + wide - 1, y, 1, high, ink);
        }
        check(v, hollow ? "an outline is the rim of its box" : "a fill covers its box and no more", (int32_t)n);
    }
}

static void corners(void)
{
    enum { AT_X = 9, AT_Y = 11, W = 20, H = 15 };
    const uint16_t ink = 0xFFFF, under = 0;
    fresh();
    scr_rounded(&WHOLE, AT_X, AT_Y, W, H, ink, under);
    uint32_t light[4][4];
    for (int32_t y = 0; y < H; y++) for (int32_t x = 0; x < W; x++) {
        int32_t i = x < W / 2 ? x : W - 1 - x, j = y < H / 2 ? y : H - 1 - y;
        uint16_t is = turned(drawn[(AT_Y + y - TOP) * WIDE + AT_X + x - LEFT]);
        if (i > 3 || j > 3) { must(is == ink, "a rounded box is full away from its corners", x, y); continue; }
        uint32_t green = is >> 5 & 63u;
        if (x == i && y == j) light[j][i] = green;
        must(green == light[j][i], "the four corners are mirrors", x, y);
    }
    for (int32_t y = 0; y < 4; y++) for (int32_t x = 0; x < 4; x++) {
        must(light[y][x] == light[x][y], "a corner is the same across its diagonal", x, y);
        if ((4 - x) * (4 - x) + (4 - y) * (4 - y) <= 16) must(light[y][x] == 63u, "a dot wholly inside the circle is full", x, y);
    }
    must(!light[0][0], "the very corner is outside the circle", (int32_t)light[0][0], 0);
    must(light[0][1] > 0 && light[0][1] < light[0][2] && light[0][2] < light[0][3] && light[0][3] < 63u, "the top row grows inwards", (int32_t)light[0][1], (int32_t)light[0][3]);
    must(light[1][0] < light[1][1] && light[1][1] < light[1][2], "the second row grows inwards", (int32_t)light[1][0], (int32_t)light[1][2]);
    for (int32_t y = 0; y < HIGH; y++) for (int32_t x = 0; x < WIDE; x++) {
        int in = x + LEFT >= AT_X && x + LEFT < AT_X + W && y + TOP >= AT_Y && y + TOP < AT_Y + H;
        if (!in) must(drawn[y * WIDE + x] == paper[y * WIDE + x], "nothing outside a rounded box", x, y);
    }
}

static void glyph_dots(void)
{
    enum { W = 7, H = 5, BYTES = (W * H + 3) / 4 };
    const scr_glyph_t g = {.w = W, .h = H};
    for (uint32_t n = 0; n < 200; n++) {
        uint8_t *dots = malloc(BYTES);
        must(dots != 0, "no memory", BYTES, 0);
        for (uint32_t i = 0; i < BYTES; i++) dots[i] = (uint8_t)dice(256);
        for (int32_t y = -2; y < H + 2; y++) for (int32_t x = -2; x < W + 2; x++) {
            uint32_t want = 0;
            if (x >= 0 && y >= 0 && x < W && y < H) { int32_t at = y * W + x; want = (uint32_t)dots[at / 4] >> 2 * (at % 4) & 3u; }
            must(scr_glyph_dot(dots, &g, x, y) == want, "a letter is read two bits a dot, row by row", x, y);
        }
        free(dots);
    }
}

static int32_t ink_at(uint32_t dots, int32_t x, int32_t y) { return x < 0 || y < 0 || x > 1 || y > 1 ? 0 : (int32_t)(dots >> 2 * (y * 2 + x) & 3u); }
static int32_t cell_of(int32_t at, int32_t size) { return at >= 0 ? at / size : -((size - 1 - at) / size); }

static void covers(void)
{
    const scr_glyph_t g = {.w = 2, .h = 2};
    for (uint32_t n = 0; n < 256; n++) {
        const uint8_t dots[1] = {(uint8_t)n};
        for (int32_t times = 2; times <= 4; times += 2) for (int32_t y = -2; y < 2 * times + 2; y++) for (int32_t x = -2; x < 2 * times + 2; x++) {
            int32_t part = 2 * times, far_x = 2 * x + 1 - times, far_y = 2 * y + 1 - times, left = cell_of(far_x, part), up = cell_of(far_y, part);
            int32_t over = far_x - left * part, down = far_y - up * part, full = 3 * part * part, sum = 0;
            for (int32_t j = 0; j < 2; j++) for (int32_t i = 0; i < 2; i++) sum += ink_at(n, left + i, up + j) * (i ? over : part - over) * (j ? down : part - down);
            int32_t exact = 16 * full + (2 * sum - full) * 16 * times, got = (int32_t)scr_cover(dots, &g, x, y, times);
            int32_t held = exact < 0 ? 0 : exact > 32 * full ? 32 * full : exact;
            must(got >= 0 && got <= 32 && got * full - held < full && held - got * full < full, "a large letter is its dots smoothed, then sharpened", (int32_t)n * 100 + times, y * 100 + x);
        }
        for (int32_t x = 0; x < 2; x++) for (int32_t y = 0; y < 2; y++) {
            uint32_t ink = (uint32_t)ink_at(n, x, y), got = scr_cover(dots, &g, x, y, 1);
            must(ink == 0 ? got == 0 : ink == 3 ? got == 32 : got > 0 && got < 32, "a small letter covers as its ink", (int32_t)n, (int32_t)got);
        }
    }
}

static void expect_text(int32_t room, const char *text, uint32_t style, uint32_t align, int32_t middle, uint16_t ink)
{
    while (style && scr_wide_of(style, text) > room) style--;
    const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
    int32_t times = SCR_STYLE[style].times, wide = scr_wide_of(style, text);
    int32_t start = align == 0 ? 0 : align == 1 ? (room - wide) / 2 : room - wide;
    int32_t pen = start * 16 + 8;
    for (; *text; text++) {
        const scr_glyph_t *g = scr_glyph(f, *text);
        if (!g) continue;
        int32_t left = cell_of(pen, 16) + g->left * times, top = middle + f->capital * times / 2 + g->up * times;
        for (int32_t y = -3; y < g->h * times + 3; y++) for (int32_t x = -3; x < g->w * times + 3; x++)
            expect_dot(left + x, top + y, ink, scr_cover(f->dots + g->from, g, x, y, times));
        pen += g->advance * times;
    }
}

static void spelled(int32_t room, const char *text, uint32_t style, uint32_t align, uint32_t windows)
{
    uint16_t ink = (uint16_t)dice(65536);
    int32_t middle = among(20, 40);
    memcpy(expected, paper, sizeof paper);
    memcpy(drawn, paper, sizeof paper);
    expect_text(room, text, style, align, middle, ink);
    scr_write_text(&WHOLE, room, text, style, align, middle, ink);
    check_whole("a word stands where its letters say", (int32_t)style * 10 + (int32_t)align);
    for (uint32_t n = 0; n < windows; n++) {
        window_t v = window(among(-8, 90), among(middle - 30, middle + 20), among(1, 40), among(1, 30));
        scr_write_text(&v.canvas, room, text, style, align, middle, ink);
        check(v, "a part of a word is that part of the whole", (int32_t)style * 10 + (int32_t)align);
    }
}

static void words(void)
{
    fresh();
    for (uint32_t style = 0; style < 6u; style++) {
        const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
        for (uint32_t c = f->first; c <= f->last; c++) {
            char few[4] = {(char)c, (char)c, (char)c, 0};
            spelled(300, few, style, dice(3), 4);
        }
    }
    for (uint32_t c = SCR_FACES[0].first; c <= SCR_FACES[0].last; c++) {
        char row[9];
        memset(row, (int)c, 8);
        row[8] = 0;
        spelled(300, row, 0, 0, 0);
    }
    static const char *const TEXTS[] = {"ROUND", "1/8.", "+12", "x0.5", "MC-420 SYNTH", "W~W", "{a}", "10.0k"};
    for (uint32_t i = 0; i < sizeof TEXTS / sizeof *TEXTS; i++) for (uint32_t style = 0; style < 6u; style++) for (uint32_t align = 0; align < 3u; align++) {
        int32_t wide = scr_wide_of(style, TEXTS[i]);
        spelled(wide, TEXTS[i], style, align, 6);
        spelled(wide - 1, TEXTS[i], style, align, 6);
        spelled(wide + 1 + (int32_t)dice(20), TEXTS[i], style, align, 20);
    }
}

static void expect_piece(int32_t at_x, int32_t at_y, int32_t w, int32_t h, const sign_piece_t *p, uint16_t ink)
{
    int32_t left = (p->left * w + 512) / 1024, right = (p->right * w + 512) / 1024, wide = p->right - p->left;
    if (right <= left) right = left + 1;
    for (int32_t x = left; x < right; x++) {
        int32_t low = p->low_left, high = p->high_left;
        if (p->low_left != p->low_right || p->high_left != p->high_right) {
            int32_t along = (2 * x + 1) * 512 / w - p->left;
            along = along < 0 ? 0 : along > wide ? wide : along;
            low += (p->low_right - p->low_left) * along / wide;
            high += (p->high_right - p->high_left) * along / wide;
        }
        int32_t top = (1024 - high) * h / 64, foot = (1024 - low) * h / 64;
        if (foot - top < 16) foot = top + 16;
        for (int32_t y = -40; y < h + 40; y++) {
            int32_t from = top > y * 16 ? top : y * 16, until = foot < y * 16 + 16 ? foot : y * 16 + 16;
            if (until > from) expect_dot(at_x + x, at_y + y, ink, (uint32_t)(until - from) * 2u);
        }
    }
}

static void pieces(void)
{
    fresh();
    for (uint32_t n = 0; n < 6000; n++) {
        int32_t w = among(1, 48), h = among(1, 48), at_x = among(0, 40), at_y = among(0, 40);
        sign_piece_t p = {0};
        int32_t a = among(0, 1024), b = dice(5) ? among(0, 1024) : a + among(0, 8);
        if (b > 1024) b = 1024;
        p.left = (int16_t)(a < b ? a : b);
        p.right = (int16_t)(a < b ? b : a);
        p.low_left = (int16_t)among(-80, 1100);
        p.high_left = (int16_t)(dice(3) ? among(-80, 1100) : p.low_left + among(0, 40));
        p.low_right = p.low_left;
        p.high_right = p.high_left;
        if (p.right > p.left && dice(3)) {
            if (dice(3)) p.low_right = (int16_t)among(-80, 1100);
            if (dice(3)) p.high_right = (int16_t)among(-80, 1100);
        }
        const sign_place_t at = {at_x, at_y, w, h};
        uint16_t ink = (uint16_t)dice(65536);
        memcpy(expected, paper, sizeof paper);
        expect_piece(at_x, at_y, w, h, &p, ink);
        window_t v = dice(4) ? window(among(at_x - 6, at_x + w), among(at_y - 8, at_y + h), among(1, 50), among(1, 50)) : window(at_x - 8, at_y - 12, w + 16, h + 24);
        sign_draw_piece(&v.canvas, &at, &p, ink);
        check(v, "a piece of a picture is its shape, smooth at top and foot", (int32_t)n);
    }
}

static void inks(void)
{
    const uint16_t held = 0xFFFF, plain = 0xF800, shade = 0x2104;
    static sign_t s;
    for (uint32_t i = 0; i < 5; i++) s.piece[i] = (sign_piece_t){(int16_t)(i * 200), (int16_t)(i * 200 + 100), 0, 1024, 0, 1024, (uint8_t)(i < 4 ? i : SIGN_HELD)};
    s.count = 4;
    const sign_place_t at = {0, 0, 128, 8};
    fresh();
    sign_draw(&WHOLE, &at, &s, held, plain, shade);
    uint16_t of[5];
    for (uint32_t i = 0; i < 5; i++) of[i] = turned(drawn[(4 - TOP) * WIDE + (int32_t)(i * 200 + 50) * 128 / 1024 - LEFT]);
    must(of[SIGN_HELD] == held && of[SIGN_PLAIN] == plain && of[SIGN_SHADE] == shade, "each ink has its colour", of[SIGN_HELD], of[SIGN_SHADE]);
    uint16_t soon = of[SIGN_SOON];
    must((soon >> 11) > (shade >> 11) && (soon >> 11) < (held >> 11) && (soon >> 5 & 63) > (shade >> 5 & 63) && (soon >> 5 & 63) < (held >> 5 & 63) && (soon & 31) > (shade & 31) && (soon & 31) < (held & 31), "what comes soon is between shade and held", soon, shade);
    must(drawn[(4 - TOP) * WIDE + 106 - LEFT] == paper[(4 - TOP) * WIDE + 106 - LEFT], "only the pieces counted are drawn", of[4], 0);
}

int main(void)
{
    mixes();
    one_dot();
    boxes();
    corners();
    glyph_dots();
    covers();
    words();
    pieces();
    inks();
    return 0;
}
