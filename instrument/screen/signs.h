/* SPDX-License-Identifier: GPL-3.0-only OR MIT
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../sound/curves.h"
#include <stdint.h>

enum { SIGN_ONE = 1024, SIGN_MIDDLE = 512, SIGN_PIECES = 150, SIGN_BAR = 4096, SIGN_VOLUMES = 8, SIGN_LANE = 32 };
enum { SIGN_HELD, SIGN_PLAIN, SIGN_SHADE, SIGN_SOON, SIGN_INKS };
enum {
    SIGN_DARK, SIGN_LEVEL, SIGN_FILTER, SIGN_ECHO, SIGN_REVERB, SIGN_PITCH, SIGN_GATE, SIGN_DECAY, SIGN_WIDTH, SIGN_DRIVE,
    SIGN_REPEATS, SIGN_START, SIGN_LENGTH, SIGN_SPEED, SIGN_STOP, SIGN_RATE, SIGN_TONE, SIGN_COMB, SIGN_CRUSH, SIGN_WOBBLE,
    SIGN_CLOUD, SIGN_NOISE, SIGN_SCATTER, SIGN_SHIMMER, SIGN_PUMP, SIGN_PEAK, SIGN_TIME, SIGN_PAN, SIGN_OFFBEAT, SIGN_GALLOP, SIGN_TREMOLO, SIGN_SHORTEN, SIGN_SWELL, SIGN_DROPS,
    SIGN_FORM, SIGN_CHOICE, SIGN_SWING, SIGN_ACCENT, SIGN_ATTACK, SIGN_SUSTAIN, SIGN_RELEASE, SIGN_GLIDE, SIGN_LATCH, SIGN_TEMPO, SIGN_LIGHT, SIGN_QUANTISE, SIGN_STRUM, SIGN_DEPTH, SIGN_SUB, SIGN_BARS, SIGN_CROSS, SIGN_FETCH, SIGN_KEYS, SIGN_FAMILY, SIGN_KIT, SIGN_TYPE, SIGN_LOW_HIT, SIGN_SKIN, SIGN_WOOD, SIGN_METAL, SIGN_NOISE_HIT, SIGN_PSY, SIGN_PSYDUB, SIGN_ROOTS, SIGN_DEEP, SIGN_FLAT, SIGN_STRUCK, SIGN_PLACES, SIGN_POWER, SIGN_COMPUTER, SIGN_KINDS
};

typedef struct { int16_t left, right, low_left, high_left, low_right, high_right; uint8_t ink; } sign_piece_t;
typedef struct { uint32_t count; sign_piece_t piece[SIGN_PIECES]; } sign_t;

static int32_t sign_between(int32_t from, int32_t to, int32_t at, int32_t of) { return of ? from + (to - from) * at / of : to; }
static int32_t sign_kept(int32_t v, int32_t low, int32_t high) { return v < low ? low : v > high ? high : v; }

static void sign_slope(sign_t *s, uint32_t ink, int32_t left, int32_t right, int32_t low_left, int32_t high_left, int32_t low_right, int32_t high_right)
{
    int32_t wide = right - left, from = sign_kept(left, 0, SIGN_ONE), to = sign_kept(right, 0, SIGN_ONE);
    if (from >= to || s->count >= SIGN_PIECES) return;
    s->piece[s->count++] = (sign_piece_t){
        (int16_t)from, (int16_t)to,
        (int16_t)sign_between(low_left, low_right, from - left, wide), (int16_t)sign_between(high_left, high_right, from - left, wide),
        (int16_t)sign_between(low_left, low_right, to - left, wide), (int16_t)sign_between(high_left, high_right, to - left, wide), (uint8_t)ink};
}

static void sign_box(sign_t *s, uint32_t ink, int32_t left, int32_t right, int32_t low, int32_t high) { if (high > low) sign_slope(s, ink, left, right, low, high, low, high); }

static int32_t sign_wave(int32_t phase)
{
    int32_t half = phase & 511, high = half * (512 - half) / 64;
    return phase & 512 ? -high : high;
}

static int32_t sign_dice(int32_t n)
{
    int32_t far = (n * 389 + 71) % 1021;
    return (far * far % 1021 + n * 607) % 1021;
}

static void sign_curve(sign_t *s, uint32_t ink, int32_t thick, const int32_t *x, const int32_t *y, uint32_t points)
{
    for (uint32_t i = 1; i < points; i++) {
        int32_t up = y[i] - y[i - 1], rise = up < 0 ? -up : up, more = x[i] > x[i - 1] ? thick + rise * thick / (x[i] - x[i - 1]) / 3 : thick;
        if (more > thick * 3) more = thick * 3;
        sign_slope(s, ink, x[i - 1], x[i], y[i - 1] - more, y[i - 1] + more, y[i] - more, y[i] + more);
    }
}

static void sign_level(sign_t *s, int32_t v)
{
    sign_box(s, SIGN_PLAIN, 0, 110, 380, 644);
    sign_slope(s, SIGN_PLAIN, 110, 270, 380, 644, 180, 844);
    for (int32_t i = 0; i < 6; i++) {
        int32_t left = 350 + i * 114, high = 120 + i * 78, lit = sign_kept(v - i * SIGN_ONE / 6, 0, SIGN_ONE / 6) * 84 * 6 / SIGN_ONE;
        sign_box(s, SIGN_SHADE, left, left + 84, 512 - high, 512 + high);
        if (lit > 0) sign_box(s, SIGN_HELD, left, left + lit, 512 - high, 512 + high);
    }
}

static void sign_filter(sign_t *s, int32_t v)
{
    int32_t away = v < SIGN_MIDDLE ? SIGN_MIDDLE - v : v - SIGN_MIDDLE, edge = away > 24 ? 940 - away * 7 / 4 : 1300, high = 720, peak = away > 24 ? 940 : 720;
    const int32_t x[5] = {0, edge - 220, edge - 50, edge + 40, edge + 210}, y[5] = {high, high, peak, peak - 60, 0};
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, high);
    for (int32_t i = 1; i < 5; i++) {
        if (x[i] <= x[i - 1]) continue;
        if (v <= SIGN_MIDDLE) sign_slope(s, SIGN_HELD, x[i - 1], x[i], 0, y[i - 1], 0, y[i]);
        else sign_slope(s, SIGN_HELD, SIGN_ONE - x[i], SIGN_ONE - x[i - 1], 0, y[i], 0, y[i - 1]);
    }
}

static void sign_echo(sign_t *s, int32_t v, int32_t beat)
{
    int32_t high = v, most = SIGN_ONE;
    sign_box(s, SIGN_PLAIN, 20, 130, 0, SIGN_ONE);
    for (int32_t i = 1; i < 5; i++) {
        int32_t left = 20 + i * 218, falls = i == 1 ? 860 : 720;
        high = high * falls / SIGN_ONE;
        most = most * falls / SIGN_ONE;
        sign_box(s, SIGN_SHADE, left, left + 110, 0, most);
        sign_box(s, beat / 205 == i && v ? SIGN_PLAIN : SIGN_HELD, left, left + 110, 0, high);
    }
}

static void sign_reverb(sign_t *s, int32_t v)
{
    int32_t reach = v * 880 / SIGN_ONE;
    sign_box(s, SIGN_PLAIN, 20, 110, 40, 984);
    for (int32_t i = 0; i < 18; i++) {
        int32_t at = 26 + i * 49, left = 134 + i * 49, rest = reach > at ? (reach - at) * SIGN_ONE / reach : 0, high = 440 * rest / SIGN_ONE * (rest + SIGN_ONE) / 2048;
        int32_t all = (880 - at) * SIGN_ONE / 880, most = 440 * all / SIGN_ONE * (all + SIGN_ONE) / 2048;
        sign_box(s, SIGN_SHADE, left, left + 28, 512 - most, 512 + most);
        if (high > 12) sign_box(s, SIGN_HELD, left, left + 28, 512 - high, 512 + high);
    }
}

static void sign_pitch(sign_t *s, int32_t v)
{
    int32_t to = 90 + v * 844 / SIGN_ONE;
    for (int32_t i = 0; i < 5; i++) sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 82 + i * 211, 98 + i * 211);
    sign_box(s, SIGN_HELD, 470, 530, to < 512 ? to : 512, to < 512 ? 512 : to);
    sign_box(s, SIGN_PLAIN, 40, 500, 442, 582);
    sign_box(s, SIGN_HELD, 500, 984, to - 70, to + 70);
}

static void sign_decay(sign_t *s, int32_t v)
{
    int32_t reach = 120 + v * 860 / SIGN_ONE;
    sign_slope(s, SIGN_HELD, 0, 50, 0, 0, 0, 1000);
    for (int32_t i = 0; i < 8; i++) sign_slope(s, SIGN_HELD, 50 + reach * i / 8, 50 + reach * (i + 1) / 8, 0, 1000 * (8 - i) * (8 - i) / 64, 0, 1000 * (7 - i) * (7 - i) / 64);
}

static void sign_width(sign_t *s, int32_t v)
{
    for (int32_t line = 0; line < 14; line++) {
        int32_t out = line % 7 - 3, wide = line < 7 ? 490 : 20 + v * 470 / SIGN_ONE, away = out * wide / 3, reach = away < 0 ? -away : away, thick = reach ? 30 * 960 / reach : 0;
        uint32_t ink = line < 7 ? SIGN_SHADE : out ? SIGN_HELD : SIGN_PLAIN;
        if (reach < 40) { sign_box(s, ink, 490 + away, 534 + away, 40, 1000); continue; }
        for (int32_t part = 0; part < 4; part++) {
            int32_t near = reach * part / 4, far = reach * (part + 1) / 4, a = 40 + 960 * part / 4, b = 40 + 960 * (part + 1) / 4;
            int32_t low_a = sign_kept(a - thick, 0, SIGN_ONE), high_a = sign_kept(a + thick, 0, SIGN_ONE), low_b = sign_kept(b - thick, 0, SIGN_ONE), high_b = sign_kept(b + thick, 0, SIGN_ONE);
            if (away > 0) sign_slope(s, ink, 512 + near, 512 + far, low_a, high_a, low_b, high_b);
            else sign_slope(s, ink, 512 - far, 512 - near, low_b, high_b, low_a, high_a);
        }
    }
}

static void sign_pan(sign_t *s, int32_t v)
{
    int32_t at = 110 + v * 804 / SIGN_ONE;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 480, 544);
    sign_box(s, SIGN_SHADE, 488, 536, 300, 724);
    sign_box(s, SIGN_HELD, at < 512 ? at : 512, at < 512 ? 512 : at, 480, 544);
    sign_box(s, SIGN_HELD, at - 110, at + 110, 180, 844);
}

static void sign_drive(sign_t *s, int32_t v)
{
    int32_t x[33], y[33];
    for (int32_t i = 0; i < 33; i++) { x[i] = i * 32; y[i] = 512 + sign_kept(sign_wave(i * 48) * (SIGN_ONE + v * 7) / SIGN_ONE * 300 / SIGN_ONE, -300 - v * 180 / SIGN_ONE, 300 + v * 180 / SIGN_ONE); }
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 994, SIGN_ONE);
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 30);
    for (int32_t i = 1; i < 33; i++) sign_slope(s, SIGN_HELD, x[i - 1], x[i], y[i - 1] < 512 ? y[i - 1] : 512, y[i - 1] < 512 ? 512 : y[i - 1], y[i] < 512 ? y[i] : 512, y[i] < 512 ? 512 : y[i]);
}

static void sign_repeats(sign_t *s, int32_t v, int32_t beat)
{
    int32_t many = 1 << (v * 4 + SIGN_MIDDLE) / SIGN_ONE, step = SIGN_ONE / many, wide = step * 5 / 8;
    for (int32_t i = 0; i < many; i++) sign_box(s, beat / step == i ? SIGN_PLAIN : SIGN_HELD, i * step, i * step + (wide > 300 ? 300 : wide), 100, 924);
}

static void sign_sound(sign_t *s, int32_t from, int32_t to)
{
    static const int16_t HIGH[16] = {480, 430, 390, 300, 330, 260, 290, 210, 380, 340, 250, 270, 180, 200, 130, 90};
    for (int32_t i = 0; i < 16; i++) {
        int32_t left = i * 64 + 6, right = i * 64 + 52, low = sign_kept(from, left, right), high = sign_kept(to, left, right);
        sign_box(s, SIGN_SHADE, left, right, 512 - HIGH[i], 512 + HIGH[i]);
        if (high > low) sign_box(s, SIGN_HELD, low, high, 512 - HIGH[i], 512 + HIGH[i]);
    }
}

static void sign_length(sign_t *s, int32_t v)
{
    int32_t to = 60 + v * 920 / SIGN_ONE;
    for (int32_t i = 0; i < 9; i++) sign_box(s, SIGN_SHADE, i * 124, i * 124 + 28, i % 4 ? 250 : 100, i % 4 ? 774 : 924);
    sign_box(s, SIGN_HELD, 0, to, 380, 644);
    sign_box(s, SIGN_PLAIN, to, to + 44, 200, 824);
}

static void sign_speed(sign_t *s, int32_t v, int32_t beat)
{
    int32_t lit = 256 + v * 768 / SIGN_ONE, runs = beat * 4 / SIGN_ONE;
    for (int32_t i = 0; i < 4; i++) {
        int32_t left = i * 256;
        sign_slope(s, left >= lit ? SIGN_SHADE : runs == i ? SIGN_PLAIN : SIGN_HELD, left, left + 236, 100, 924, 502, 522);
    }
}

static void sign_stop(sign_t *s, int32_t v)
{
    int32_t at = 0, step = 112;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 480, 544);
    for (int32_t i = 0; i < 10 && at < 930; i++) {
        sign_box(s, SIGN_HELD, at, at + 50, 60, 964);
        at += step;
        step += v * (12 + i * 40) / SIGN_ONE;
    }
}

static void sign_rate(sign_t *s, int32_t v)
{
    int32_t x[65], y[65], turns = SIGN_ONE + v * 5;
    for (int32_t i = 0; i < 65; i++) { x[i] = i * 16; y[i] = 512 + sign_wave(i * turns / 64) * 400 / SIGN_ONE; }
    sign_curve(s, SIGN_HELD, 34, x, y, 65);
}

static void sign_tone(sign_t *s, int32_t v)
{
    for (int32_t i = 0; i < 8; i++) {
        int32_t high = sign_kept(500 + (v - SIGN_MIDDLE) * (i * 2 - 7) / 8, 60, 980);
        sign_box(s, SIGN_SHADE, i * 128 + 10, i * 128 + 118, 0, 500);
        sign_box(s, SIGN_HELD, i * 128 + 10, i * 128 + 118, 0, high);
    }
}

static void sign_comb(sign_t *s, int32_t v)
{
    int32_t away = v < SIGN_MIDDLE ? SIGN_MIDDLE - v : v - SIGN_MIDDLE, many = v <= SIGN_MIDDLE ? 3 : 6, step = SIGN_ONE / many, half = step / 4, deep = 860 - away * 820 / SIGN_MIDDLE;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 860);
    for (int32_t i = 0; i < many; i++) {
        int32_t left = i * step, notch = left + step / 2;
        sign_box(s, SIGN_HELD, left, notch - half, 0, 860);
        sign_slope(s, SIGN_SOON, notch - half, notch, 0, 860, 0, deep);
        sign_slope(s, SIGN_SOON, notch, notch + half, 0, deep, 0, 860);
        sign_slope(s, SIGN_HELD, notch - half, notch, 0, 860, 0, 40);
        sign_slope(s, SIGN_HELD, notch, notch + half, 0, 40, 0, 860);
        sign_box(s, SIGN_HELD, notch + half, left + step, 0, 860);
    }
}

static void sign_crush(sign_t *s, int32_t v)
{
    int32_t step = 32 + v * v / SIGN_ONE * 480 / SIGN_ONE;
    for (int32_t at = 0; at < SIGN_ONE; at += step) {
        int32_t high = 512 + sign_wave(sign_kept(at + step / 2, 0, SIGN_ONE - 1)) * 440 / SIGN_ONE;
        sign_box(s, SIGN_HELD, at, at + step, high < 512 ? high : 512, high < 512 ? 512 : high);
    }
}

static void sign_wobble(sign_t *s, int32_t v)
{
    int32_t x[41], y[41];
    for (int32_t i = 0; i < 41; i++) { x[i] = i * 1024 / 40; y[i] = 512 + (sign_wave(i * 41) + sign_wave(i * 97 + 200) * 3 / 4) * v / SIGN_ONE * 125 / SIGN_ONE; }
    for (int32_t line = -1; line < 2; line++) {
        for (int32_t i = 0; i < 41; i++) y[i] += line == -1 ? -240 : 240;
        for (int32_t i = 2; i < 41; i += 2) sign_slope(s, SIGN_HELD, x[i - 2], x[i], y[i - 2] - 45, y[i - 2] + 45, y[i] - 45, y[i] + 45);
    }
}

static void sign_cloud(sign_t *s, int32_t v)
{
    for (int32_t i = 0; i < 28; i++) {
        int32_t x = sign_dice(i * 3 + 1) * 900 / SIGN_ONE, y = sign_dice(i * 3 + 2) * 900 / SIGN_ONE, big = 60 + sign_dice(i * 3 + 3) / 16;
        sign_box(s, i * SIGN_ONE < v * 28 ? SIGN_HELD : SIGN_SHADE, x, x + big, y, y + big);
    }
}

static void sign_noise(sign_t *s, int32_t v)
{
    for (int32_t i = 0; i < 32; i++) {
        int32_t above = sign_dice(i + 40) * 480 / SIGN_ONE, below = sign_dice(i + 90) * 480 / SIGN_ONE, up = 12 + above * v / SIGN_ONE, down = 12 + below * v / SIGN_ONE;
        sign_box(s, SIGN_SHADE, i * 32, i * 32 + 24, 512 - below, 512 + above);
        sign_box(s, SIGN_HELD, i * 32, i * 32 + 24, 512 - down, 512 + up);
    }
}

static void sign_scatter(sign_t *s, int32_t v)
{
    static const int8_t GOES[8] = {4, -1, 3, -3, 2, -4, 1, -2};
    for (int32_t i = 0; i < 8; i++) {
        int32_t lift = GOES[i] * v * 90 / SIGN_ONE;
        sign_box(s, SIGN_SHADE, i * 128 + 8, i * 128 + 120, 452, 572);
        sign_box(s, SIGN_HELD, i * 128 + 8, i * 128 + 120, 452 + lift, 572 + lift);
    }
}

static void sign_shimmer(sign_t *s, int32_t v)
{
    sign_box(s, SIGN_PLAIN, 20, 110, 0, 260);
    for (int32_t i = 0; i < 12; i++) {
        int32_t left = 140 + i * 74, foot = i * 60, on = i * SIGN_ONE < v * 12;
        sign_box(s, on ? SIGN_HELD : SIGN_SHADE, left, left + 48, foot, foot + 260);
    }
}

static void sign_peak(sign_t *s, int32_t v)
{
    int32_t high = 420 + v * 580 / SIGN_ONE, wide = 300 - v * 190 / SIGN_ONE;
    sign_slope(s, SIGN_HELD, 0, 600 - wide, 0, 420, 0, 420);
    sign_slope(s, SIGN_HELD, 600 - wide, 600, 0, 420, 0, high);
    sign_slope(s, SIGN_HELD, 600, 600 + wide, 0, high, 0, 60);
    sign_slope(s, SIGN_HELD, 600 + wide, SIGN_ONE, 0, 60, 0, 0);
}

static const uint8_t SIGN_VOLUME[SIGN_VOLUMES] = {SIGN_PUMP, SIGN_GATE, SIGN_OFFBEAT, SIGN_GALLOP, SIGN_TREMOLO, SIGN_SHORTEN, SIGN_SWELL, SIGN_DROPS};

static int32_t sign_soft(int32_t x) { return x * x / SIGN_ONE * (3 * SIGN_ONE - 2 * x) / SIGN_ONE; }
static int32_t sign_round(int32_t turns)
{
    int32_t x = turns & (SIGN_ONE - 1);
    return SIGN_ONE - sign_soft(x < SIGN_MIDDLE ? 2 * x : 2 * SIGN_ONE - 2 * x);
}

static snd_spot_t sign_spot(int32_t at) { return snd_spot_of((uint32_t)at * 15u >> 4, 0.0f); }

static int32_t sign_volume_at(uint32_t kind, int32_t v, int32_t at)
{
    const snd_spot_t spot = sign_spot(at);
    for (uint32_t i = 0; i < SIGN_VOLUMES; i++) if (SIGN_VOLUME[i] == kind) return v ? (int32_t)(snd_curve(i, (float)v / SIGN_ONE, &spot, 0.0065f) * SIGN_ONE + 0.5f) : SIGN_ONE;
    return SIGN_ONE;
}

static int32_t sign_volumes_at(const int16_t v[SIGN_VOLUMES], int32_t at)
{
    const snd_spot_t spot = sign_spot(at);
    float x[SIGN_VOLUMES];
    uint32_t open = 0;
    for (uint32_t i = 0; i < SIGN_VOLUMES; i++) { x[i] = (float)v[i] / SIGN_ONE; open |= (uint32_t)(v[i] > 0) << i; }
    return (int32_t)(snd_curves(x, open, &spot, 0.0065f) * SIGN_ONE + 0.5f);
}

static void sign_volume(sign_t *s, uint32_t kind, int32_t v)
{
    int32_t wide = kind == SIGN_SWELL || kind == SIGN_DROPS ? 64 : kind == SIGN_SHORTEN ? 16 : 32, on = v >= 8, end = kind == SIGN_TREMOLO ? 358 : kind == SIGN_DROPS || kind == SIGN_SHORTEN ? 560 : SIGN_ONE;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 960);
    for (int32_t i = 0; i < 64; i++) {
        int32_t a = sign_volume_at(kind, on ? v : end, i * wide) * 960 / SIGN_ONE, b = sign_volume_at(kind, on ? v : end, i * wide + wide - 1) * 960 / SIGN_ONE, c = a, d = b;
        if (on && v < end && kind != SIGN_TREMOLO && kind != SIGN_GATE) { c = sign_volume_at(kind, end, i * wide) * 960 / SIGN_ONE; d = sign_volume_at(kind, end, i * wide + wide - 1) * 960 / SIGN_ONE; }
        if (a > c + 8 || b > d + 8) sign_slope(s, SIGN_SOON, i * 16, i * 16 + 16, 0, a, 0, b);
        sign_slope(s, on ? SIGN_HELD : SIGN_SOON, i * 16, i * 16 + 16, 0, a < c ? a : c, 0, b < d ? b : d);
    }
    for (int32_t i = 0; i < 16 && kind == SIGN_DROPS; i++) sign_box(s, SIGN_SOON, i * 64, i * 64 + 44, 0, 130);
}

static void sign_volumes(sign_t *s, const int16_t v[SIGN_VOLUMES], int32_t beat)
{
    s->count = 0;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 960);
    for (int32_t i = 0; i < 128; i++) sign_slope(s, SIGN_HELD, i * 8, i * 8 + 8, 0, sign_volumes_at(v, i * 32) * 960 / SIGN_ONE, 0, sign_volumes_at(v, i * 32 + 31) * 960 / SIGN_ONE);
    sign_box(s, SIGN_PLAIN, sign_kept(beat - 4, 0, 1016), sign_kept(beat - 4, 0, 1016) + 8, 0, SIGN_ONE);
}

static void sign_time(sign_t *s, int32_t v)
{
    int32_t to = 200 + v * 700 / SIGN_ONE;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 40);
    sign_box(s, SIGN_PLAIN, 0, 110, 0, 924);
    sign_box(s, SIGN_HELD, 110, to, 430, 490);
    sign_box(s, SIGN_HELD, to, to + 110, 0, 924);
}

static void sign_form(sign_t *s, int32_t v)
{
    int32_t form = v * 4, from = form / SIGN_ONE, part = form % SIGN_ONE, before = 0;
    for (int32_t i = 0; i <= 32; i++) {
        int32_t at = i * 64 & 1023, high[2];
        for (int32_t k = 0; k < 2; k++) {
            int32_t which = from + k;
            high[k] = which == 0 ? sign_wave(at) : which == 1 ? SIGN_ONE - at * 2 : which == 2 ? at * 2 - SIGN_ONE : which == 3 ? at < 512 ? 1000 : -1000 : sign_dice(at / 128 + 70) * 2 - SIGN_ONE;
        }
        int32_t y = 512 + (high[0] * (SIGN_ONE - part) + high[1] * part) / SIGN_ONE * 440 / SIGN_ONE;
        if (i) sign_slope(s, SIGN_HELD, i * 32 - 32, i * 32, before < 512 ? before : 512, before < 512 ? 512 : before, y < 512 ? y : 512, y < 512 ? 512 : y);
        before = y;
    }
}

static void sign_choice(sign_t *s, int32_t v, int32_t many)
{
    many = many < 2 ? 2 : many > 32 ? 32 : many;
    int32_t step = SIGN_ONE / many, on = (v * (many - 1) + SIGN_MIDDLE) / SIGN_ONE;
    for (int32_t i = 0; i < many; i++) sign_box(s, i == on ? SIGN_HELD : SIGN_SHADE, i * step + step / 8, i * step + step - step / 8, i == on ? 100 : 350, i == on ? 924 : 674);
}

static void sign_swing(sign_t *s, int32_t v)
{
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 50);
    for (int32_t i = 0; i < 2; i++) {
        int32_t late = i * 512 + 256 + v * 130 / SIGN_ONE;
        sign_box(s, SIGN_PLAIN, i * 512, i * 512 + 90, 0, 960);
        sign_box(s, SIGN_SHADE, i * 512 + 256, i * 512 + 346, 0, 600);
        sign_box(s, SIGN_HELD, late, late + 90, 0, 600);
    }
}

static void sign_accent(sign_t *s, int32_t v)
{
    for (int32_t i = 0; i < 8; i++) sign_box(s, i % 4 ? SIGN_HELD : SIGN_PLAIN, i * 128 + 14, i * 128 + 114, 0, i % 4 ? 960 - v * 700 / SIGN_ONE : 960);
}

static void sign_envelope(sign_t *s, uint32_t part, int32_t v)
{
    int32_t rise = part == SIGN_ATTACK ? 30 + v * 420 / SIGN_ONE : 120, held = part == SIGN_SUSTAIN ? 40 + v * 860 / SIGN_ONE : 560, fall = part == SIGN_RELEASE ? 30 + v * 420 / SIGN_ONE : 160, down = SIGN_ONE - fall;
    sign_slope(s, part == SIGN_ATTACK ? SIGN_HELD : SIGN_SOON, 0, rise, 0, 0, 0, 960);
    sign_slope(s, SIGN_SOON, rise, rise + 100, 0, 960, 0, held);
    sign_box(s, part == SIGN_SUSTAIN ? SIGN_HELD : SIGN_SOON, rise + 100, down, 0, held);
    sign_slope(s, part == SIGN_RELEASE ? SIGN_HELD : SIGN_SOON, down, SIGN_ONE, 0, held, 0, 0);
}

static void sign_glide(sign_t *s, int32_t v)
{
    if (v < SIGN_MIDDLE - 20) { for (int32_t i = 0; i < 3; i++) sign_box(s, SIGN_HELD, 0, SIGN_ONE, 120 + i * 300, 280 + i * 300); return; }
    int32_t bend = 40 + sign_kept(v - SIGN_MIDDLE, 0, SIGN_MIDDLE) * 700 / SIGN_MIDDLE, from = 512 - bend / 2, to = 512 + bend / 2;
    sign_box(s, SIGN_PLAIN, 0, from, 120, 280);
    sign_slope(s, SIGN_HELD, from, to, 120, 280, 744, 904);
    sign_box(s, SIGN_HELD, to, SIGN_ONE, 744, 904);
}

static void sign_latch(sign_t *s, int32_t v)
{
    int on = v >= SIGN_MIDDLE;
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 300, 724);
    sign_box(s, on ? SIGN_HELD : SIGN_SOON, on ? 480 : 40, on ? 984 : 544, 340, 684);
}

static void sign_tempo(sign_t *s, int32_t v)
{
    int32_t at = 840 - v * 500 / SIGN_ONE, lean = 420 + (at - 170) * 480 / 830;
    sign_slope(s, SIGN_SHADE, 130, 330, 0, 80, 0, 900);
    sign_box(s, SIGN_SHADE, 330, 510, 0, 900);
    sign_slope(s, SIGN_SHADE, 510, 710, 0, 900, 0, 80);
    sign_box(s, SIGN_HELD, 60, 780, 0, 130);
    sign_slope(s, SIGN_PLAIN, 420, 900, 120, 220, 950, SIGN_ONE);
    sign_box(s, SIGN_HELD, lean - 100, lean + 100, at - 90, at + 90);
}

static void sign_disc(sign_t *s, uint32_t ink, int32_t left, int32_t wide, int32_t middle, int32_t tall)
{
    static const int16_t HALF[13] = {0, 566, 763, 887, 965, 1010, 1024, 1010, 965, 887, 763, 566, 0};
    for (int32_t i = 0; i < 12; i++) {
        int32_t a = HALF[i] * tall / 2048, b = HALF[i + 1] * tall / 2048;
        sign_slope(s, ink, left + i * wide / 12, left + (i + 1) * wide / 12, middle - a, middle + a, middle - b, middle + b);
    }
}

static void sign_light(sign_t *s, int32_t v)
{
    int32_t ray = 30 + v * 190 / SIGN_ONE, slant = ray * 3 / 4;
    for (int32_t shade = 1; shade >= 0; shade--) {
        int32_t far = shade ? 220 : ray, over = shade ? 165 : slant;
        uint32_t ink = shade ? SIGN_SHADE : SIGN_HELD;
        sign_box(s, ink, 476, 548, 790, 790 + far);
        sign_box(s, ink, 476, 548, 234 - far, 234);
        sign_box(s, ink, 234 - far, 234, 476, 548);
        sign_box(s, ink, 790, 790 + far, 476, 548);
        sign_slope(s, ink, 710, 710 + over, 660, 760, 660 + over, 760 + over);
        sign_slope(s, ink, 710, 710 + over, 264, 364, 264 - over, 364 - over);
        sign_slope(s, ink, 314 - over, 314, 660 + over, 760 + over, 660, 760);
        sign_slope(s, ink, 314 - over, 314, 264 - over, 364 - over, 264, 364);
    }
    int32_t wide = 200 + v * 240 / SIGN_ONE;
    sign_disc(s, SIGN_SHADE, 292, 440, 512, 440);
    sign_disc(s, SIGN_HELD, 512 - wide / 2, wide, 512, wide);
    if (v > 700) sign_disc(s, SIGN_PLAIN, 392, 240, 512, 240);
}

static void sign_quantise(sign_t *s, int32_t v)
{
    static const int16_t AWAY[4] = {120, -110, 125, -115};
    for (int32_t i = 0; i < 4; i++) {
        int32_t line = 90 + i * 256, at = line + AWAY[i] * (SIGN_ONE - v) / SIGN_ONE;
        sign_box(s, SIGN_SHADE, line - 14, line + 14, 0, SIGN_ONE);
        sign_box(s, SIGN_HELD, at - 45, at + 45, 260, 764);
    }
}

static void sign_strum(sign_t *s, int32_t v)
{
    for (int32_t i = 0; i < 4; i++) { int32_t left = i * v * 200 / SIGN_ONE; sign_box(s, i ? SIGN_HELD : SIGN_PLAIN, left, SIGN_ONE, 60 + i * 240, 220 + i * 240); }
}

static void sign_depth(sign_t *s, int32_t v)
{
    for (int32_t line = 0; line < 2; line++) {
        int32_t before = 512, deep = line ? v : SIGN_ONE;
        for (int32_t i = 1; i <= 32; i++) {
            int32_t y = 512 + sign_wave(i * 64) * deep / SIGN_ONE * 440 / SIGN_ONE;
            sign_slope(s, line ? SIGN_HELD : SIGN_SHADE, i * 32 - 32, i * 32, before - 40, before + 40, y - 40, y + 40);
            before = y;
        }
    }
}

static void sign_sub(sign_t *s, int32_t v)
{
    static const int16_t GRAIN[12][2] = {{0, 20}, {120, 220}, {260, 60}, {370, 300}, {40, 380}, {190, 480}, {330, 520}, {60, 620}, {250, 700}, {390, 640}, {130, 780}, {330, 850}};
    int32_t deep = sign_kept(SIGN_MIDDLE - v, 0, SIGN_MIDDLE) * 2, rough = sign_kept(v - SIGN_MIDDLE, 0, SIGN_MIDDLE) * 2, at = v * 900 / SIGN_ONE;
    for (int32_t layer = 0; layer < 2; layer++) for (int32_t i = 0; i < 12; i++) {
        int32_t size = layer ? deep : SIGN_ONE, a = sign_wave(i * 512 / 12) * size / SIGN_ONE * 640 / SIGN_ONE, b = sign_wave((i + 1) * 512 / 12) * size / SIGN_ONE * 640 / SIGN_ONE;
        if (i == 11) b = 0;
        if (size) sign_slope(s, layer ? SIGN_HELD : SIGN_SHADE, i * 38, i * 38 + 38, 300, 300 + a, 300, 300 + b);
    }
    for (int32_t i = 0; i < 12; i++) sign_box(s, i * SIGN_ONE < rough * 12 ? SIGN_HELD : SIGN_SHADE, 540 + GRAIN[i][0], 604 + GRAIN[i][0], 300 + GRAIN[i][1] * 3 / 4, 364 + GRAIN[i][1] * 3 / 4);
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 80, 120);
    sign_box(s, SIGN_PLAIN, at, at + 124, 0, 200);
}

static void sign_bars(sign_t *s, int32_t v)
{
    int32_t many = 1 + (v * 15 + SIGN_MIDDLE) / SIGN_ONE;
    for (int32_t i = 0; i < 16; i++) sign_box(s, !i ? SIGN_PLAIN : i < many ? SIGN_HELD : SIGN_SHADE, i % 4 * 256 + 16, i % 4 * 256 + 240, 784 - i / 4 * 256, 1008 - i / 4 * 256);
}

static void sign_cross(sign_t *s, int32_t v)
{
    int32_t thick = 60 + v * 60 / SIGN_ONE;
    sign_slope(s, SIGN_HELD, 120, 904, 60, 60 + 2 * thick, 964 - 2 * thick, 964);
    sign_slope(s, SIGN_HELD, 120, 904, 964 - 2 * thick, 964, 60, 60 + 2 * thick);
}

static void sign_fetch(sign_t *s, int32_t v)
{
    int32_t foot = 560 - v * 380 / SIGN_ONE;
    sign_box(s, SIGN_PLAIN, 60, 964, 0, 90);
    sign_slope(s, SIGN_HELD, 200, 512, foot + 330, foot + 330, foot, foot + 330);
    sign_slope(s, SIGN_HELD, 512, 824, foot, foot + 330, foot + 330, foot + 330);
    sign_box(s, SIGN_HELD, 412, 612, foot + 330, SIGN_ONE);
}

static void sign_keyboard(sign_t *s, int32_t v)
{
    int32_t down = v * 5 / (SIGN_ONE + 1);
    for (int32_t i = 0; i < 5; i++) sign_box(s, i == down ? SIGN_HELD : SIGN_PLAIN, i * 206, i * 206 + 190, 0, 420);
    for (int32_t i = 0; i < 5; i++) sign_box(s, i == down ? SIGN_HELD : SIGN_PLAIN, i && i != 3 ? i * 206 + 60 : i * 206, i == 4 ? SIGN_ONE : i == 2 ? i * 206 + 190 : i * 206 + 130, 420, SIGN_ONE);
}

static int32_t sign_chosen(int32_t v, int32_t *many)
{
    *many = *many < 2 ? 2 : *many > 12 ? 12 : *many;
    return (v * (*many - 1) + SIGN_MIDDLE) / SIGN_ONE;
}

static void sign_family(sign_t *s, int32_t v, int32_t many)
{
    int32_t on = sign_chosen(v, &many), step = SIGN_ONE / many;
    for (int32_t i = 0; i < many; i++) sign_box(s, i == on ? SIGN_HELD : SIGN_SHADE, 0, i == on ? SIGN_ONE : 560, SIGN_ONE - (i + 1) * step + step / 6, SIGN_ONE - i * step - step / 6);
}

static void sign_kit(sign_t *s, int32_t v, int32_t many)
{
    int32_t on = sign_chosen(v, &many), step = SIGN_ONE / many;
    for (int32_t i = 0; i < many; i++) sign_slope(s, i == on ? SIGN_HELD : SIGN_SHADE, i * step, i * step + step * 9 / 10, 0, i == on ? SIGN_ONE : 520, 0, 40);
}

static void sign_type(sign_t *s, int32_t v)
{
    int32_t many = 9, type = sign_chosen(v, &many);
    static const int16_t SHAPE[9][9] = {{640, 640, 640, 640, 700, 520, 200, 40, 0}, {640, 640, 640, 660, 900, 420, 120, 20, 0}, {560, 600, 640, 640, 640, 420, 260, 140, 60}, {640, 640, 640, 640, 1000, 300, 60, 0, 0}, {0, 60, 240, 620, 960, 620, 240, 60, 0}, {0, 0, 60, 300, 1000, 640, 640, 640, 640}, {720, 720, 720, 560, 20, 560, 720, 720, 720}, {800, 60, 800, 60, 800, 60, 800, 60, 800}, {640, 900, 640, 300, 640, 900, 640, 300, 0}};
    for (int32_t i = 0; i < 8; i++) sign_slope(s, SIGN_HELD, i * 128, i * 128 + 128, 0, SHAPE[type][i], 0, SHAPE[type][i + 1]);
}


static void sign_hit(sign_t *s, uint32_t kind, int32_t v)
{
    static const int16_t GRAIN[14][2] = {{60, 300}, {180, 620}, {240, 220}, {330, 860}, {400, 480}, {470, 240}, {520, 700}, {600, 380}, {660, 900}, {720, 560}, {780, 260}, {850, 740}, {900, 440}, {300, 400}};
    switch (kind) {
    case SIGN_LOW_HIT: sign_disc(s, SIGN_HELD, 112, 800, 580, 800); sign_disc(s, SIGN_PLAIN, 392, 240, 580, 240); break;
    case SIGN_SKIN: sign_slope(s, SIGN_HELD, 160, 330, 740, 780, 180, 780); sign_box(s, SIGN_HELD, 330, 694, 180, 780); sign_slope(s, SIGN_HELD, 694, 864, 180, 780, 740, 780); sign_disc(s, SIGN_PLAIN, 130, 764, 800, 300); break;
    case SIGN_WOOD: sign_box(s, SIGN_HELD, 60, 964, 300, 860); sign_box(s, SIGN_SHADE, 180, 844, 420, 540); break;
    case SIGN_METAL: sign_slope(s, SIGN_HELD, 20, 512, 640, 700, 640, 900); sign_slope(s, SIGN_HELD, 512, 1004, 640, 900, 640, 700); sign_box(s, SIGN_PLAIN, 470, 554, 180, 640); break;
    default: for (uint32_t i = 0; i < 14u; i++) sign_box(s, i % 3u ? SIGN_HELD : SIGN_PLAIN, GRAIN[i][0], GRAIN[i][0] + 90, GRAIN[i][1] - 10, GRAIN[i][1] + 90); break;
    }
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 90);
    sign_box(s, SIGN_PLAIN, 0, 120 + v * 904 / SIGN_ONE, 0, 90);
}

static void sign_people(sign_t *s, uint32_t kind)
{
    switch (kind) {
    case SIGN_PSY: for (int32_t i = 0; i < 6; i++) sign_slope(s, i % 2 ? SIGN_PLAIN : SIGN_HELD, i * 171, i * 171 + 171, i % 2 ? 460 : 40, i % 2 ? 1000 : 300, i % 2 ? 40 : 460, i % 2 ? 300 : 1000); break;
    case SIGN_PSYDUB: for (int32_t i = 0; i < 4; i++) sign_disc(s, i ? SIGN_HELD : SIGN_PLAIN, 20 + i * 330 - i * i * 25, 380 - i * 95, 512, 900 - i * 230); break;
    case SIGN_ROOTS: sign_box(s, SIGN_HELD, 170, 854, 0, SIGN_ONE); sign_disc(s, SIGN_SHADE, 290, 444, 310, 480); sign_disc(s, SIGN_SHADE, 370, 284, 790, 300); break;
    default: for (int32_t i = 0; i < 16; i++) for (int32_t row = 0; row < 3; row++) { int32_t a = 200 + row * 290 + sign_wave(i * 64 + row * 256) / 9, b = 200 + row * 290 + sign_wave(i * 64 + 64 + row * 256) / 9; sign_slope(s, row == 1 ? SIGN_PLAIN : SIGN_HELD, i * 64, i * 64 + 64, a - 65, a + 65, b - 65, b + 65); } break;
    }
}

static void sign_struck(sign_t *s, int32_t v)
{
    int32_t by = (v - SIGN_MIDDLE) * 340 / SIGN_MIDDLE, to = 490 + by, tip = by < 0 ? -1 : 1;
    sign_box(s, SIGN_SHADE, 0, 420, 0, 620);
    sign_slope(s, SIGN_SHADE, 420, 560, 0, 620, 0, 0);
    if (by > 8) {
        sign_slope(s, SIGN_HELD, 420, 560, 620, 620, 0, 620);
        sign_box(s, SIGN_HELD, 560, to - 70 > 560 ? to - 70 : 560, 0, 620);
        sign_slope(s, SIGN_HELD, to - 70 > 560 ? to - 70 : 560, to + 70, 0, 620, 0, 0);
    }
    if (by < -8) {
        sign_slope(s, SIGN_HELD, to - 70, to + 70, 620, 620, 0, 620);
        if (to + 70 < 420) sign_box(s, SIGN_HELD, to + 70, 420, 0, 620);
        sign_slope(s, SIGN_HELD, to + 70 > 420 ? to + 70 : 420, 560, 0, to + 70 > 420 ? 620 - (to + 70 - 420) * 620 / 140 : 620, 0, 0);
    }
    if (by > -40 && by < 40) {
        sign_slope(s, SIGN_PLAIN, 300, 420, 820, 860, 730, 950);
        sign_box(s, SIGN_PLAIN, 420, 560, 815, 865);
        sign_slope(s, SIGN_PLAIN, 560, 680, 730, 950, 820, 860);
        return;
    }
    sign_box(s, SIGN_PLAIN, 470, 510, 700, 980);
    sign_box(s, SIGN_PLAIN, tip > 0 ? 510 : to, tip > 0 ? to : 470, 800, 880);
    if (tip > 0) sign_slope(s, SIGN_PLAIN, to, to + 150, 700, 980, 830, 850);
    else sign_slope(s, SIGN_PLAIN, to - 150, to, 830, 850, 700, 980);
}

static void sign_places(sign_t *s, int32_t v)
{
    int32_t many = 6, on = sign_chosen(v, &many);
    sign_box(s, SIGN_HELD, 30, 400, 690, 790);
    sign_box(s, SIGN_HELD, 30, 994, 260, 700);
    sign_box(s, SIGN_SHADE, 80, 944, 310, 610);
    sign_box(s, SIGN_PLAIN, 440, 584, 400, 820);
    sign_slope(s, SIGN_PLAIN, 280, 512, 800, 820, 800, SIGN_ONE);
    sign_slope(s, SIGN_PLAIN, 512, 744, 800, SIGN_ONE, 800, 820);
    for (int32_t i = 0; i < many; i++) sign_box(s, i == on ? SIGN_PLAIN : SIGN_SHADE, i * 172 + 12, i * 172 + 152, i == on ? 0 : 60, i == on ? 180 : 120);
}

static void sign_power(sign_t *s)
{
    for (int32_t i = 0; i < 24; i++) {
        int32_t across = i * 80 - 920, a = 0, b = 0;
        while ((a + 8) * (a + 8) + across * across <= 960 * 960) a += 8;
        while ((b + 8) * (b + 8) + across * across <= 660 * 660) b += 8;
        int32_t left = 32 + i * 40, outer = a * 460 / 920, inner = b * 460 / 920;
        sign_box(s, SIGN_HELD, left, left + 40, 470 - outer, 470 - inner);
        if (across < -330 || across > 330) sign_box(s, SIGN_HELD, left, left + 40, 470 + inner, 470 + outer);
    }
    sign_box(s, SIGN_PLAIN, 440, 584, 470, SIGN_ONE);
}

static void sign_computer(sign_t *s)
{
    sign_box(s, SIGN_HELD, 0, 400, 300, 960);
    sign_box(s, SIGN_SHADE, 36, 364, 380, 880);
    sign_box(s, SIGN_HELD, 160, 240, 160, 300);
    sign_box(s, SIGN_HELD, 80, 320, 80, 180);
    sign_box(s, SIGN_PLAIN, 440, 510, 560, 700);
    sign_slope(s, SIGN_PLAIN, 510, 600, 430, 830, 610, 650);
    sign_box(s, SIGN_HELD, 640, SIGN_ONE, 300, 960);
    for (int32_t i = 0; i < 5; i++) sign_box(s, SIGN_PLAIN, 660 + i * 70, 720 + i * 70, 330, 640);
    for (int32_t i = 0; i < 4; i++) sign_box(s, SIGN_SHADE, 700 + i * 70, 740 + i * 70, 470, 640);
}

static void sign_of(uint32_t kind, int32_t v, int32_t beat, sign_t *s)
{
    s->count = 0;
    v = sign_kept(v, 0, SIGN_ONE);
    beat &= 1023;
    switch (kind) {
    case SIGN_LEVEL: sign_level(s, v); break;
    case SIGN_FILTER: sign_filter(s, v); break;
    case SIGN_ECHO: sign_echo(s, v, beat); break;
    case SIGN_REVERB: sign_reverb(s, v); break;
    case SIGN_PITCH: sign_pitch(s, v); break;
    case SIGN_GATE: sign_volume(s, SIGN_GATE, v); break;
    case SIGN_DECAY: sign_decay(s, v); break;
    case SIGN_WIDTH: sign_width(s, v); break;
    case SIGN_DRIVE: sign_drive(s, v); break;
    case SIGN_REPEATS: sign_repeats(s, v, beat); break;
    case SIGN_START: sign_sound(s, v, SIGN_ONE); sign_box(s, SIGN_PLAIN, sign_kept(v, 0, 980), sign_kept(v, 0, 980) + 44, 0, SIGN_ONE); break;
    case SIGN_LENGTH: sign_length(s, v); break;
    case SIGN_SPEED: sign_speed(s, v, beat); break;
    case SIGN_STOP: sign_stop(s, v); break;
    case SIGN_RATE: sign_rate(s, v); break;
    case SIGN_TONE: sign_tone(s, v); break;
    case SIGN_COMB: sign_comb(s, v); break;
    case SIGN_CRUSH: sign_crush(s, v); break;
    case SIGN_WOBBLE: sign_wobble(s, v); break;
    case SIGN_CLOUD: sign_cloud(s, v); break;
    case SIGN_NOISE: sign_noise(s, v); break;
    case SIGN_SCATTER: sign_scatter(s, v); break;
    case SIGN_SHIMMER: sign_shimmer(s, v); break;
    case SIGN_PUMP: sign_volume(s, SIGN_PUMP, v); break;
    case SIGN_PEAK: sign_peak(s, v); break;
    case SIGN_TIME: sign_time(s, v); break;
    case SIGN_PAN: sign_pan(s, v); break;
    case SIGN_OFFBEAT: case SIGN_GALLOP: case SIGN_TREMOLO: case SIGN_SHORTEN: case SIGN_SWELL: case SIGN_DROPS: sign_volume(s, kind, v); break;
    case SIGN_FORM: sign_form(s, v); break;
    case SIGN_CHOICE: sign_choice(s, v, beat); break;
    case SIGN_SWING: sign_swing(s, v); break;
    case SIGN_ACCENT: sign_accent(s, v); break;
    case SIGN_ATTACK: case SIGN_SUSTAIN: case SIGN_RELEASE: sign_envelope(s, kind, v); break;
    case SIGN_GLIDE: sign_glide(s, v); break;
    case SIGN_LATCH: sign_latch(s, v); break;
    case SIGN_TEMPO: sign_tempo(s, v); break;
    case SIGN_LIGHT: sign_light(s, v); break;
    case SIGN_QUANTISE: sign_quantise(s, v); break;
    case SIGN_STRUM: sign_strum(s, v); break;
    case SIGN_DEPTH: sign_depth(s, v); break;
    case SIGN_SUB: sign_sub(s, v); break;
    case SIGN_BARS: sign_bars(s, v); break;
    case SIGN_CROSS: sign_cross(s, v); break;
    case SIGN_FETCH: sign_fetch(s, v); break;
    case SIGN_KEYS: sign_keyboard(s, v); break;
    case SIGN_FAMILY: sign_family(s, v, beat); break;
    case SIGN_KIT: sign_kit(s, v, beat); break;
    case SIGN_TYPE: sign_type(s, v); break;
    case SIGN_LOW_HIT: case SIGN_SKIN: case SIGN_WOOD: case SIGN_METAL: case SIGN_NOISE_HIT: sign_hit(s, kind, v); break;
    case SIGN_PSY: case SIGN_PSYDUB: case SIGN_ROOTS: case SIGN_DEEP: sign_people(s, kind); break;
    case SIGN_STRUCK: sign_struck(s, v); break;
    case SIGN_PLACES: sign_places(s, v); break;
    case SIGN_POWER: sign_power(s); break;
    case SIGN_COMPUTER: sign_computer(s); break;
    case SIGN_FLAT: for (int32_t i = 0; i < 32; i++) { int32_t a = 512 + sign_wave(i * 64) * 2 / 5, b = 512 + sign_wave(i * 64 + 64) * 2 / 5; sign_slope(s, SIGN_SOON, i * 32, i * 32 + 32, a - 24, a + 24, b - 24, b + 24); } sign_box(s, SIGN_PLAIN, 0, SIGN_ONE, 480, 544); break;
    default: break;
    }
}

enum { SIGN_BUTTONS = 18 };
static void sign_button(uint32_t button, sign_t *s)
{
    static const int16_t ROUND[4] = {150, 400, 624, 874};
    s->count = 0;
    switch (button) {
    case 0: sign_of(SIGN_CLOUD, SIGN_ONE, 0, s); break;
    case 1: sign_of(SIGN_PUMP, SIGN_ONE, 0, s); break;
    case 2: sign_slope(s, SIGN_HELD, 0, 500, 512, 512, 60, 964); sign_box(s, SIGN_HELD, 500, SIGN_ONE, 380, 644); break;
    case 3: sign_box(s, SIGN_HELD, 0, 524, 380, 644); sign_slope(s, SIGN_HELD, 524, SIGN_ONE, 60, 964, 512, 512); break;
    case 4: case 5:
        sign_box(s, SIGN_HELD, 0, button == 5 ? 400 : SIGN_ONE, 400, 624);
        if (button == 4) break;
        sign_box(s, SIGN_HELD, 400, 624, 0, SIGN_ONE);
        sign_box(s, SIGN_HELD, 624, SIGN_ONE, 400, 624);
        break;
    case 6: for (int32_t i = 0; i < 4; i++) sign_box(s, SIGN_HELD, i * 256, i * 256 + 256, i * 256, i * 256 + 200); break;
    case 7: for (int32_t i = 0; i < 4; i++) sign_box(s, SIGN_HELD, i * 270, i * 270 + 150, 0, SIGN_ONE); break;
    case 8:
        for (int32_t i = 0; i < 4; i++) sign_box(s, SIGN_HELD, i * 264, i * 264 + 232, 0, 420);
        for (int32_t i = 0; i < 4; i++) sign_box(s, SIGN_HELD, i ? i * 264 + 70 : 0, i < 3 ? i * 264 + 162 : SIGN_ONE, 420, SIGN_ONE);
        break;
    case 9: for (int32_t i = 0; i < 3; i++) sign_box(s, SIGN_HELD, 0, SIGN_ONE, i * 380, i * 380 + 260); break;
    case 10: sign_of(SIGN_TEMPO, 820, 0, s); break;
    case 11:
        sign_slope(s, SIGN_HELD, 0, 380, 512, 512, 100, 924);
        sign_box(s, SIGN_HELD, 380, 644, 400, 624);
        sign_slope(s, SIGN_HELD, 644, SIGN_ONE, 100, 924, 512, 512);
        break;
    case 12: sign_of(SIGN_FORM, 0, 0, s); break;
    case 13: sign_of(SIGN_SUSTAIN, 560, 0, s); break;
    case 14: sign_of(SIGN_ECHO, SIGN_ONE, 0, s); break;
    case 15: for (int32_t i = 0; i < 6; i++) sign_box(s, i < 3 ? SIGN_HELD : SIGN_SOON, i % 3 * 352, i % 3 * 352 + 300, 560 - i / 3 * 560, SIGN_ONE - i / 3 * 560); break;
    case 16: sign_slope(s, SIGN_HELD, 120, 960, 0, SIGN_ONE, 512, 512); break;
    case 17:
        sign_slope(s, SIGN_HELD, ROUND[0], ROUND[1], ROUND[1], ROUND[2], ROUND[0], ROUND[3]);
        sign_box(s, SIGN_HELD, ROUND[1], ROUND[2], ROUND[0], ROUND[3]);
        sign_slope(s, SIGN_HELD, ROUND[2], ROUND[3], ROUND[0], ROUND[3], ROUND[1], ROUND[2]);
        break;
    default: break;
    }
}

static void sign_character(sign_t *s, int32_t bright, int32_t lasts, int32_t moves)
{
    s->count = 0;
    int32_t before = 0, tall = 330 + bright * 640 / SIGN_ONE, end = 200 + lasts * 824 / SIGN_ONE, held = lasts > 700 ? 640 : 0;
    for (int32_t i = 0; i <= 24; i++) {
        int32_t at = i * SIGN_ONE / 24, left = at < end ? (end - at) * SIGN_ONE / end : 0, level = i ? held + (SIGN_ONE - held) * left / SIGN_ONE * left / SIGN_ONE : SIGN_ONE;
        level = at < end || held ? level * tall / SIGN_ONE : 0;
        level += sign_wave(at * 4) * moves / SIGN_ONE * level / SIGN_ONE / 3;
        level = sign_kept(level, 0, SIGN_ONE);
        if (i) sign_slope(s, bright > 680 ? SIGN_PLAIN : bright > 340 ? SIGN_HELD : SIGN_SOON, at - SIGN_ONE / 24, at, 0, before, 0, level);
        before = level;
    }
    sign_box(s, SIGN_SHADE, 0, SIGN_ONE, 0, 40);
}

static void sign_ghost(uint32_t kind, int32_t v, int32_t thin, sign_t *s)
{
    uint32_t kept = 0, marker = kind == SIGN_START || kind == SIGN_LENGTH;
    sign_of(kind, v, 0, s);
    for (uint32_t i = 0; i < s->count; i++) {
        sign_piece_t p = s->piece[i];
        if (p.ink != (marker ? SIGN_PLAIN : SIGN_HELD)) continue;
        if (kind == SIGN_WIDTH) { p.high_left = (int16_t)(p.low_left + thin * 2); p.high_right = (int16_t)(p.low_right + thin * 2); }
        else if (!marker) { p.low_left = (int16_t)(p.high_left - thin); p.low_right = (int16_t)(p.high_right - thin); }
        p.ink = SIGN_HELD;
        s->piece[kept++] = p;
    }
    s->count = kept;
    if (kind != SIGN_LEVEL) return;
    int32_t step = v * 6 / SIGN_ONE, at = v >= SIGN_ONE ? SIGN_ONE - 10 : 350 + step * 114 + (v - step * SIGN_ONE / 6) * 84 * 6 / SIGN_ONE;
    s->count = 0;
    sign_box(s, SIGN_HELD, at - thin, at + thin, 0, SIGN_ONE);
}

static void sign_move(const int16_t value[SIGN_LANE], int32_t place, int32_t from, int32_t written, sign_t *s)
{
    s->count = 0;
    for (int32_t i = 0; i < SIGN_LANE; i++) {
        int32_t here = value[i], next = value[(i + 1) % SIGN_LANE], since = (i - from) & (SIGN_LANE - 1);
        if (i == SIGN_LANE - 1) next = here;
        sign_slope(s, written < SIGN_LANE && since >= written ? SIGN_SHADE : SIGN_HELD, i * 32, i * 32 + 32, 0, 24 + here * 1000 / SIGN_ONE, 0, 24 + next * 1000 / SIGN_ONE);
    }
    sign_box(s, SIGN_PLAIN, sign_kept(place - 10, 0, 1004), sign_kept(place - 10, 0, 1004) + 20, 0, SIGN_ONE);
}
