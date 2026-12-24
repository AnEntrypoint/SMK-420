/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "fast.h"

static inline float snd_root(float x)
{
    if (x < 1e-20f) return 0.0f;
    snd_bits_t b = {.f = x};
    b.u = (b.u >> 1) + 0x1FBD1DF5u;
    b.f = 0.5f * (b.f + x / b.f);
    return 0.5f * (b.f + x / b.f);
}
