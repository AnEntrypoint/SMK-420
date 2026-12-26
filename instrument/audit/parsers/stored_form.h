/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
static void form_line(uint32_t pad, uint32_t bits, uint32_t kept, uint32_t key, uint32_t before, uint32_t live, uint32_t nodes)
{
    say_byte((pad + 1u) | bits);
    if (bits & STORED_KEPT) say_two(kept);
    say_two(kept_of_key(key)); say_two(before); say_two(live); say_number(nodes);
}
static void form_round(uint32_t span, uint32_t from, uint32_t at, uint32_t full) { say_number(span); say_two(from); say_two(at); say_byte(full); }
static void form_node(uint32_t by, int32_t rises) { say_number(by); say_number(rises < 0 ? (uint32_t)-rises << 1 | 1u : (uint32_t)rises << 1); }
static void form_loop(uint32_t pad, uint32_t content, uint32_t copied, uint32_t empty, uint32_t plays, uint32_t age) { say_byte(pad + 1u); say_two(content); say_two(copied); say_two(empty); say_byte(plays); say_two(age); }
static void form_note(uint32_t later, uint32_t length, uint32_t note, uint32_t velocity, uint32_t part) { say_number(later); say_number(length); say_byte(note); say_byte(velocity); say_byte(part); }
