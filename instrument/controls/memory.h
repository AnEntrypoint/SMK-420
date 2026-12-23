/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#ifdef INSTRUMENT_ON_KEYBOARD
void *memset(void *to, int value, unsigned bytes);
void *memcpy(void *to, const void *from, unsigned bytes);
static void *memmove(void *to, const void *from, unsigned bytes)
{
    uint8_t *d = to;
    const uint8_t *s = from;
    if (d <= s) while (bytes--) *d++ = *s++;
    else while (bytes--) d[bytes] = s[bytes];
    return to;
}
#else
#include <string.h>
#endif
