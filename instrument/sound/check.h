/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86intrin.h>
#include "fast.h"

enum { LONGEST = 44100 * 12 };
static float heard_left[LONGEST] __attribute__((unused)), heard_right[LONGEST] __attribute__((unused));
static unsigned long checks, failures;

#define CHECK(true_when, ...) do { checks++; if (!(true_when) && ++failures <= 30) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int finish(const char *name)
{
    printf("%s: %lu checks, %lu failures\n", name, checks, failures);
    return failures != 0;
}

static double peak_of(const float *x, uint32_t n)
{
    double most = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (!isfinite(x[i])) return INFINITY;
        if (fabs((double)x[i]) > most) most = fabs((double)x[i]);
    }
    return most;
}

static double jolt_of(const float *x, uint32_t n)
{
    double most = 0;
    for (uint32_t i = 4; i < n; i++) {
        double d = fabs((double)x[i] - 4.0 * (double)x[i - 1] + 6.0 * (double)x[i - 2] - 4.0 * (double)x[i - 3] + (double)x[i - 4]);
        if (d > most) most = d;
    }
    return most;
}

static double rms_of(const float *x, uint32_t n)
{
    double sum = 0;
    for (uint32_t i = 0; i < n; i++) sum += (double)x[i] * (double)x[i];
    return sqrt(sum / n);
}

static double decibels(double x) { return 20.0 * log10(x + 1e-12); }

static void weighted(const float *in, double *out, uint32_t n)
{
    double k = tan(M_PI * 1681.974450955533 / 44100.0), q = 0.7071752369554196, high = pow(10.0, 3.999843853973347 / 20.0);
    double band = pow(high, 0.4996667741545416), a0 = 1.0 + k / q + k * k;
    double b[3] = {(high + band * k / q + k * k) / a0, 2.0 * (k * k - high) / a0, (high - band * k / q + k * k) / a0};
    double a[2] = {2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0};
    double k2 = tan(M_PI * 38.13547087602444 / 44100.0), q2 = 0.5003270373238773, c0 = 1.0 + k2 / q2 + k2 * k2;
    double c[2] = {2.0 * (k2 * k2 - 1.0) / c0, (1.0 - k2 / q2 + k2 * k2) / c0};
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = (double)in[i], y = b[0] * x + b[1] * x1 + b[2] * x2 - a[0] * y1 - a[1] * y2;
        double z = y - 2.0 * y1 + y2 - c[0] * z1 - c[1] * z2;
        x2 = x1; x1 = x; y2 = y1; y1 = y; z2 = z1; z1 = z;
        out[i] = z;
    }
}

static double momentary(const float *left, const float *right, uint32_t n)
{
    static double l[LONGEST], r[LONGEST];
    weighted(left, l, n);
    weighted(right, r, n);
    double sum = 0, most = 1e-20;
    uint32_t window = 17640;
    for (uint32_t i = 0; i < n; i++) {
        sum += l[i] * l[i] + r[i] * r[i];
        if (i >= window) sum -= l[i - window] * l[i - window] + r[i - window] * r[i - window];
        if (sum / window > most) most = sum / window;
    }
    return -0.691 + 10.0 * log10(most);
}

static void save_wave(const char *folder, const char *name, const float *left, const float *right, uint32_t n)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.wav", folder, name);
    for (char *c = path + strlen(folder) + 1; *c; c++) if (*c == ' ') *c = '-';
    FILE *file = fopen(path, "wb");
    if (!file) return;
    uint32_t head[11] = {0x46464952u, 36u + n * 4u, 0x45564157u, 0x20746D66u, 16u, 0x00020001u, 44100u, 176400u, 0x00100004u, 0x61746164u, n * 4u};
    fwrite(head, 4, 11, file);
    for (uint32_t i = 0; i < n; i++) {
        int16_t pair[2] = {(int16_t)lrintf(32767.0f * snd_clamp(left[i], -1.0f, 1.0f)), (int16_t)lrintf(32767.0f * snd_clamp(right[i], -1.0f, 1.0f))};
        fwrite(pair, 2, 2, file);
    }
    fclose(file);
}

#define COST(name, code) do { \
    unsigned long long least = ~0ull, all = 0; \
    for (int round_ = 0; round_ < 4000; round_++) { \
        unsigned long long from = __rdtsc(); \
        code; \
        unsigned long long took = __rdtsc() - from; \
        if (took < least) least = took; \
        all += took; \
    } \
    printf("cost %-34s least %6llu mean %6llu host cycles per 32 frames\n", name, least, all / 4000); \
} while (0)
