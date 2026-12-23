/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static uint16_t dots[240 * 240];
static uint32_t pictures;
static const char *folder;

static void picture(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%02u-%s.ppm", folder, ++pictures, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6 240 240 255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint32_t c = (uint32_t)(dots[i] >> 8 | (dots[i] & 255u) << 8);
        fputc((int)((c >> 11) * 255u / 31u), f);
        fputc((int)((c >> 5 & 63u) * 255u / 63u), f);
        fputc((int)((c & 31u) * 255u / 31u), f);
    }
    fclose(f);
}
