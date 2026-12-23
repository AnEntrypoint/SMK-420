/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "strip.h"
#include "shown.h"

void target_start(screen_t *s) { screen_start(s); }
int target_next(screen_t *s, const screen_view_t *v, screen_rect_t *out, uint16_t *pixels) { return screen_next(s, v, out, pixels); }
uint32_t target_strip(scr_strip_t *s, const loops_t *l, uint32_t pad, uint32_t now) { return scr_strip_loop(s, l, pad, now); }
void target_outline(scr_strip_t *s, const uint8_t *part, uint32_t bars, uint32_t state) { scr_strip_outline(s, part, bars, state); }
void target_shown(const screen_view_t *v, screen_shown_t *shown) { screen_shown(v, shown); }
