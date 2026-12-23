/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "live.h"
#include "shown.h"

void target_start(screen_t *s) { screen_start(s); }
int target_next(screen_t *s, const screen_view_t *v, screen_rect_t *out, uint16_t *pixels) { return screen_next(s, v, out, pixels); }
uint32_t target_strip(scr_strip_t *s, const loops_t *l, uint32_t pad, uint32_t now) { return scr_strip_loop(s, l, pad, now); }
void target_outline(scr_strip_t *s, const uint8_t *part, uint32_t length, uint32_t state) { scr_strip_outline(s, part, length, state); }
void target_level(uint8_t *part, const loops_t *l, uint32_t pad) { scr_outline_loop(part, l, pad); }
uint32_t target_heard(scr_levels_t *s, const uint8_t *part, uint32_t since, uint32_t length) { return scr_level_turn(s, 0, scr_level(part, since, length, 127)); }
void target_loops(screen_live_t *s, const loops_t *l, uint32_t now, uint32_t ms, uint32_t picked, const uint8_t *volume, screen_view_t *v) { screen_loops(s, l, now, ms, picked, volume, v); }
void target_controls(screen_live_t *s, const controls_t *c, uint32_t ms, screen_view_t *v) { screen_controls(s, c, ms, v); }
void target_shown(const screen_view_t *v, screen_shown_t *shown) { screen_shown(v, shown); }
