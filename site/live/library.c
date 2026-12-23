/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <string.h>

void *memset(void *to, int value, size_t count) { __asm__("local.get %0\nlocal.get %1\nlocal.get %2\nmemory.fill 0" :: "r"(to), "r"(value), "r"(count) : "memory"); return to; }
void *memmove(void *to, const void *from, size_t count) { __asm__("local.get %0\nlocal.get %1\nlocal.get %2\nmemory.copy 0, 0" :: "r"(to), "r"(from), "r"(count) : "memory"); return to; }
void *memcpy(void *to, const void *from, size_t count) { return memmove(to, from, count); }
int memcmp(const void *a, const void *b, size_t count)
{
    const unsigned char *x = a, *y = b;
    for (size_t i = 0; i < count; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
int strncmp(const char *a, const char *b, size_t count) { while (count && *a && *a == *b) { a++; b++; count--; } return count ? (unsigned char)*a - (unsigned char)*b : 0; }
size_t strlen(const char *text) { size_t n = 0; while (text[n]) n++; return n; }
