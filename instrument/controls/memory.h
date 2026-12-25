/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#ifndef SND_RARE
#define SND_RARE
#endif
static uint64_t long_divided(uint64_t value, uint32_t by)
{
    uint32_t rest = 0;
    for (uint32_t n = 0; n < 64u; n++) {
        rest = rest << 1 | (uint32_t)(value >> 63);
        value <<= 1;
        if (rest >= by) { rest -= by; value |= 1u; }
    }
    return value;
}
#ifdef INSTRUMENT_ON_KEYBOARD
void *memset(void *to, int value, unsigned bytes);
void *memcpy(void *to, const void *from, unsigned bytes);
int memcmp(const void *a, const void *b, unsigned bytes);
static void *memmove(void *to, const void *from, unsigned bytes)
{
    uint8_t *d = to;
    const uint8_t *s = from;
    typedef uint32_t __attribute__((may_alias)) word_t;
    if (d <= s) {
        if (!(((uintptr_t)d | (uintptr_t)s) & 3u)) for (; bytes >= 4u; bytes -= 4u, d += 4, s += 4) *(word_t *)d = *(const word_t *)s;
        while (bytes--) *d++ = *s++;
    } else while (bytes--) d[bytes] = s[bytes];
    return to;
}
#else
#include <string.h>
#endif
