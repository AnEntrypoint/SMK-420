/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>

enum { PULSE_TICKS = 40, PORT_JACK = 1, PORT_USB = 2, PORT_RADIO = 4, TAKE_OVER_MS = 30000 };
typedef void (*out_byte_t)(void *self, uint32_t ports, uint32_t tick, uint8_t byte);

typedef struct {
    out_byte_t send;
    void *self;
    uint32_t top, start_at, lost_at;
    uint8_t far_port, linked, far_clocks, held_back, runs, starts, hears;
} out_t;

static void out_start(out_t *o, out_byte_t send, void *self, uint32_t now) { *o = (out_t){.send = send, .self = self, .top = now, .far_port = PORT_RADIO}; }
static uint32_t out_aside(const out_t *o) { return (PORT_USB | PORT_RADIO) & ~(o->linked ? (uint32_t)o->far_port : 0u); }

static uint32_t out_ports(const out_t *o) { return (out_aside(o) & ~(uint32_t)o->hears) | (o->held_back || (o->linked && o->far_clocks) ? 0u : PORT_JACK); }

static void out_link(out_t *o, int linked, int far_clocks, uint32_t now_ms)
{
    if (o->linked && !linked && o->far_clocks) { o->held_back = 1; o->lost_at = now_ms; }
    if (linked) o->held_back = 0;
    o->linked = linked != 0;
    if (linked) o->far_clocks = far_clocks != 0;
}

static void out_play_pressed(out_t *o, uint32_t now_ms) { if (o->held_back && !o->linked && now_ms - o->lost_at >= TAKE_OVER_MS) o->held_back = 0; }

static void out_first_loop(out_t *o, uint32_t tick)
{
    if (o->runs) return;
    o->runs = 1;
    o->starts = 1;
    o->start_at = o->top = tick;
}

static void out_stop(out_t *o, uint32_t now)
{
    if (o->runs && !o->starts) o->send(o->self, out_ports(o), now, 0xFC);
    o->runs = o->starts = 0;
}

static void out_run(out_t *o, uint32_t from, uint32_t to)
{
    if (!o->starts && (int32_t)(from - o->top) >= 1 << 20) o->top += (from - o->top) / PULSE_TICKS * PULSE_TICKS;
    if (o->starts && (int32_t)(o->start_at - from) < 0) o->start_at = o->top = from;
    uint32_t past = (from - o->top) % PULSE_TICKS;
    if ((int32_t)(from - o->top) < 0) past = (PULSE_TICKS - (o->top - from) % PULSE_TICKS) % PULSE_TICKS;
    for (uint32_t t = from + (PULSE_TICKS - past) % PULSE_TICKS; (int32_t)(t - to) < 0; t += PULSE_TICKS) {
        if (o->starts && t == o->start_at) { o->starts = 0; o->send(o->self, out_ports(o), t, 0xFA); }
        o->send(o->self, out_ports(o), t, 0xF8);
    }
}
