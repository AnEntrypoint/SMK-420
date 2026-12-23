/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "screen.h"
#include "draw.h"
#include "sign_draw.h"
#if __has_include("../sound/shapes.h")
#include "../sound/shapes.h"
#endif

static const char *const NAME[SIGN_KINDS] = {"dark", "level", "filter", "echo", "reverb", "pitch", "gate", "decay", "width", "drive", "repeats", "start", "length", "speed", "stop", "rate", "tone", "comb", "crush", "wobble", "cloud", "noise", "scatter", "shimmer", "pump", "peak", "time", "pan", "offbeat", "gallop", "tremolo", "shorten", "swell", "drops", "form", "choice", "swing", "accent", "attack", "sustain", "release", "glide", "latch", "tempo", "light", "quantise", "strum", "depth", "sub", "bars", "cross", "fetch", "keys", "family", "kit", "type"};
static const int32_t RESTS[SIGN_KINDS] = {[SIGN_FILTER] = 512, [SIGN_PITCH] = 512, [SIGN_COMB] = 512, [SIGN_TONE] = 512, [SIGN_PAN] = 512, [SIGN_LENGTH] = 1024, [SIGN_DECAY] = 1024, [SIGN_LEVEL] = 768, [SIGN_GLIDE] = 512, [SIGN_SUB] = 512, [SIGN_ATTACK] = 100, [SIGN_RELEASE] = 256};
static uint16_t dots[240 * 240];

static void picture(const char *folder, const char *name, uint32_t w, uint32_t h)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (uint32_t i = 0; i < w * h; i++) {
        uint32_t c = (uint32_t)(dots[i] >> 8 | (dots[i] & 255u) << 8);
        fputc((int)((c >> 11) * 255u / 31u), f);
        fputc((int)((c >> 5 & 63u) * 255u / 63u), f);
        fputc((int)((c & 31u) * 255u / 31u), f);
    }
    fclose(f);
}

static void draws(uint32_t kind, int32_t v, int32_t beat, int32_t ghost, uint32_t big)
{
    sign_t s;
    const scr_canvas_t to = {dots, 0, 0, (int16_t)big, (int16_t)big};
    const sign_place_t at = {(int32_t)big / 12, (int32_t)big / 12, (int32_t)big * 10 / 12, (int32_t)big * 10 / 12};
    memset(dots, 0, sizeof dots);
    sign_of(kind, v, beat, &s);
    sign_draw(&to, &at, &s, SCR_SIDE_INK[0], SCR_INK, SCR_SHADE);
    if (ghost >= 0) { sign_ghost(kind, ghost, 2 * SIGN_ONE / at.h, &s); sign_draw(&to, &at, &s, SCR_FAINT, SCR_FAINT, SCR_FAINT); }
}

static uint32_t apart(const uint16_t *a, const uint16_t *b, uint32_t many)
{
    uint32_t other = 0;
    for (uint32_t i = 0; i < many; i++) other += a[i] != b[i];
    return other;
}

int main(int count, char **words)
{
    static uint16_t seen[SIGN_KINDS][3][3600];
    const char *folder = count > 1 ? words[1] : ".";
    uint32_t bad = 0, most = 0;
    char name[64];
    if (count > 2) {
        for (uint32_t kind = 1; kind < SIGN_KINDS; kind++) for (int32_t v = 0; v <= SIGN_ONE; v += 256) {
            sign_t s;
            sign_of(kind, v, 300, &s);
            for (uint32_t i = 0; i < s.count; i++) { const sign_piece_t *p = &s.piece[i]; printf("%s %d %d %d %d %d %d %d %u\n", NAME[kind], v, p->left, p->right, p->low_left, p->high_left, p->low_right, p->high_right, p->ink); }
        }
        return 0;
    }
    for (uint32_t kind = 1; kind < SIGN_KINDS; kind++) {
        for (uint32_t i = 0; i < 3; i++) {
            int32_t v = i == 0 ? RESTS[kind] : i == 1 ? kind == SIGN_FILTER || kind == SIGN_PITCH || kind == SIGN_COMB || kind == SIGN_TONE || kind == SIGN_PAN || kind == SIGN_GLIDE || kind == SIGN_SUB ? 200 : 512 : kind == SIGN_LENGTH || kind == SIGN_DECAY ? 128 : kind == SIGN_DROPS ? 760 : 1000;
            draws(kind, v, kind == SIGN_CHOICE || kind == SIGN_FAMILY || kind == SIGN_KIT ? 6 : 0, -1, 60);
            memcpy(seen[kind][i], dots, sizeof seen[kind][i]);
            snprintf(name, sizeof name, "%02u-%s-%u", kind, NAME[kind], i);
            picture(folder, name, 60, 60);
            draws(kind, v, kind == SIGN_CHOICE || kind == SIGN_FAMILY || kind == SIGN_KIT ? 6 : 0, -1, 200);
            snprintf(name, sizeof name, "big-%02u-%s-%u", kind, NAME[kind], i);
            picture(folder, name, 200, 200);
        }
        draws(kind, 420, 0, RESTS[kind], 60);
        snprintf(name, sizeof name, "%02u-%s-3", kind, NAME[kind]);
        picture(folder, name, 60, 60);
        for (int32_t v = -100; v < 1200; v += 7) {
            sign_t s;
            sign_of(kind, v, v * 5, &s);
            if (s.count > most) most = s.count;
            if (!s.count || s.count >= SIGN_PIECES) { bad++; printf("%s at %d has %u pieces\n", NAME[kind], v, s.count); }
            for (uint32_t i = 0; i < s.count; i++) if (s.piece[i].left < 0 || s.piece[i].right > SIGN_ONE || s.piece[i].high_left > 1100 || s.piece[i].low_left < -80 || s.piece[i].high_right > 1100 || s.piece[i].low_right < -80) { bad++; printf("%s at %d leaves its square\n", NAME[kind], v); break; }
        }
        for (uint32_t i = 1; i < 3; i++) if ((kind < SIGN_CROSS || kind > SIGN_KEYS) && apart(seen[kind][0], seen[kind][i], 3600) < 150) { bad++; printf("%s hardly changes\n", NAME[kind]); }
    }
    for (uint32_t kind = 1; kind < SIGN_KINDS; kind++) {
        static uint16_t before[120 * 120];
        if (kind == SIGN_CHOICE || kind == SIGN_LATCH || kind == SIGN_REPEATS || kind == SIGN_SPEED || kind == SIGN_BARS || kind >= SIGN_CROSS) continue;
        for (int32_t v = 0; v <= SIGN_ONE; v += 102) {
            draws(kind, v, 0, -1, 120);
            uint32_t moved = v ? apart(before, dots, 120 * 120) : 999u;
            if (moved < (kind == SIGN_SHORTEN ? 40u : 60u) && !(kind == SIGN_GLIDE && v < SIGN_MIDDLE) && !(kind == SIGN_DROPS && v < 256)) { bad++; printf("%s stands still before %d: %u dots\n", NAME[kind], v, moved); }
            memcpy(before, dots, sizeof before);
        }
    }
#ifdef SND_RATE
    for (uint32_t k = 0; k < SND_SHAPES; k++) {
        int32_t furthest = 0;
        for (int32_t v = 0; v <= SIGN_ONE; v += 32) for (int32_t at = 0; at < SIGN_BAR; at += 5) {
            float x[SND_SHAPES] = {0};
            x[k] = (float)v / SIGN_ONE;
            uint32_t whole = (uint32_t)at * SND_SHAPE_BAR / SIGN_BAR;
            int32_t heard = v ? (int32_t)(snd_shape_raw(x, 1u << k, whole, (float)at * SND_SHAPE_BAR / SIGN_BAR - (float)whole) * SIGN_ONE) : SIGN_ONE, away = heard - sign_volume_at(SIGN_VOLUME[k], v, at);
            if (away < 0) away = -away;
            if (away > furthest) furthest = away;
        }
        if (furthest > 24) { bad++; printf("%s is drawn %d of 1024 off what is heard\n", NAME[SIGN_VOLUME[k]], furthest); }
    }
#endif
    for (uint32_t a = 0; a < SIGN_BUTTONS; a++) {
        sign_t s;
        const scr_canvas_t to = {dots, 0, 0, 60, 60};
        const sign_place_t at = {5, 5, 50, 50};
        memset(dots, 0, sizeof dots);
        sign_button(a, &s);
        sign_draw(&to, &at, &s, SCR_SIDE_INK[0], SCR_INK, SCR_SHADE);
        snprintf(name, sizeof name, "button-%02u", a);
        picture(folder, name, 60, 60);
    }
    for (uint32_t a = 1; a < SIGN_KINDS; a++) for (uint32_t b = a + 1; b < SIGN_KINDS; b++) for (uint32_t i = 0; i < 9; i++) {
        uint32_t other = apart(seen[a][i / 3], seen[b][i % 3], 3600);
        if (other < 200) { bad++; printf("%s %u and %s %u look alike: %u dots\n", NAME[a], i / 3, NAME[b], i % 3, other); }
    }
    printf("%u pictures, at most %u pieces of %u, %u wrong\n", SIGN_KINDS - 1u, most, (unsigned)SIGN_PIECES, bad);
    return bad != 0;
}
