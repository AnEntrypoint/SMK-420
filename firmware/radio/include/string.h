/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stddef.h>
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
int memcmp(const void *a, const void *b, unsigned n);
