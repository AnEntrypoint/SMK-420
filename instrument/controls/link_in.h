/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"
#include "beat.h"

enum { LINK_IN_PULSES = 32, LINK_IN_LEAST = 24, LINK_IN_LOOK = 2205, LINK_IN_STALE = 88235, LINK_IN_GONE = 22058, LINK_IN_ASK_HOLD = 88235 };
enum { LINK_IN_NOTHING, LINK_IN_SESSION, LINK_IN_MIDI_CLOCK };

struct link_view { uint8_t valid; uint16_t peers; uint32_t micros_per_beat; int64_t beat_ubeats; uint64_t at_us; };

typedef struct { uint32_t at[LINK_IN_PULSES], count, last, position, next, song, bpm; uint8_t port, anchored, set; } link_clock_t;

typedef struct {
    struct link_view view, handed;
    uint64_t view_us, handed_us;
    uint32_t view_frames, handed_frames, taken, looked, asked, asked_over, asked_at, session, bpm, want, given;
    volatile uint32_t frames, ready, wants;
    uint8_t views, on;
    link_clock_t clock;
} follow_t;

static uint32_t link_in_bpm(uint32_t micros_per_beat) { return micros_per_beat ? (uint32_t)long_divided(60000000000ull + micros_per_beat / 2u, micros_per_beat) : 0u; }
static uint32_t link_in_micros(uint32_t frames) { return frames * 68u / 3u; }

static int64_t link_in_beat(const struct link_view *v, uint64_t now_us)
{
    int64_t since = (int64_t)(now_us - v->at_us);
    int64_t gone = (int64_t)long_divided((uint64_t)(since < 0 ? -since : since) * 1000000u, v->micros_per_beat);
    return v->beat_ubeats + (since < 0 ? -gone : gone);
}

static uint32_t link_in_mod(int64_t beat, uint32_t by)
{
    uint64_t size = (uint64_t)(beat < 0 ? -beat : beat);
    uint32_t rest = (uint32_t)(size - long_divided(size, by) * by);
    return beat < 0 && rest ? by - rest : rest;
}

static void link_in_view(follow_t *f, const struct link_view *v, uint64_t now_us)
{
    f->ready++;
    __asm__ volatile("" ::: "memory");
    f->handed = *v;
    f->handed_us = now_us;
    f->handed_frames = f->frames;
    __asm__ volatile("" ::: "memory");
    f->ready++;
}

static void link_in_takes(follow_t *f)
{
    uint32_t ready = f->ready;
    if (ready == f->taken || ready & 1u) return;
    __asm__ volatile("" ::: "memory");
    struct link_view v = f->handed;
    uint64_t us = f->handed_us;
    uint32_t frames = f->handed_frames;
    __asm__ volatile("" ::: "memory");
    if (f->ready != ready) return;
    f->view = v;
    f->view_us = us;
    f->view_frames = frames;
    f->taken = ready;
    if (v.valid) f->views = 1;
}

static void link_in_asks(follow_t *f, uint32_t bpm)
{
    f->want = (uint32_t)long_divided(60000000000ull + bpm / 2u, bpm);
    __asm__ volatile("" ::: "memory");
    f->wants++;
}

static uint32_t link_in_tempo_request(follow_t *f)
{
    uint32_t wants = f->wants;
    if (wants == f->given) return 0;
    __asm__ volatile("" ::: "memory");
    uint32_t want = f->want;
    f->given = wants;
    return want;
}

static void link_in_midi(follow_t *f, uint32_t port, uint32_t status, uint32_t one, uint32_t two)
{
    link_clock_t *c = &f->clock;
    int alive = c->count && f->frames - c->last < LINK_IN_GONE;
    if (alive && port != c->port) return;
    if (status == 0xF2u) { c->song = ((one & 127u) | (two & 127u) << 7) * 6u; return; }
    if (status == 0xFAu) { c->next = 0; c->set = 1; return; }
    if (status == 0xFBu) { c->next = c->song; c->set = 1; return; }
    if (status == 0xFCu) { if (c->anchored) c->song = c->position + 1u; return; }
    if (status != 0xF8u) return;
    if (!alive) { c->count = c->bpm = 0; c->anchored = 0; c->port = (uint8_t)port; }
    if (c->set) { c->position = c->next; c->set = 0; c->anchored = 1; }
    else c->position++;
    c->last = f->frames;
    c->at[c->count % LINK_IN_PULSES] = c->last;
    c->count++;
}

static uint32_t link_in_clock_bpm(link_clock_t *c)
{
    if (c->count < LINK_IN_LEAST) return 0;
    uint32_t over = c->count - 1u < LINK_IN_PULSES - 1u ? c->count - 1u : LINK_IN_PULSES - 1u;
    uint32_t micros = (c->last - c->at[(c->count - 1u - over) % LINK_IN_PULSES]) * (24u * 68u) / (over * 3u);
    uint32_t bpm = (link_in_bpm(micros) + 50u) / 100u * 100u;
    if (bpm && (c->count <= LINK_IN_PULSES || (bpm > c->bpm ? bpm - c->bpm : c->bpm - bpm) > c->bpm / 500u)) c->bpm = bpm;
    return c->bpm;
}

static int link_in_within(uint32_t bpm) { return bpm >= BPM_LOWEST && bpm <= BPM_HIGHEST; }

static uint32_t link_in_source(follow_t *f, uint32_t own_pulse, uint32_t *bpm, int64_t *beat)
{
    uint32_t age = f->frames - f->view_frames;
    if (f->view.valid && f->view.peers && age < LINK_IN_STALE && link_in_within(*bpm = link_in_bpm(f->view.micros_per_beat))) {
        *beat = link_in_beat(&f->view, f->view_us + link_in_micros(age));
        return LINK_IN_SESSION;
    }
    link_clock_t *c = &f->clock;
    uint32_t since = f->frames - c->last;
    if (!c->count || since >= LINK_IN_GONE || !link_in_within(*bpm = link_in_clock_bpm(c))) return LINK_IN_NOTHING;
    if (!c->anchored) { c->position = own_pulse; c->anchored = 2; }
    uint32_t micros_per_beat = (uint32_t)long_divided(60000000000ull + *bpm / 2u, *bpm);
    struct link_view v = {1, 1, micros_per_beat, (int64_t)long_divided((uint64_t)c->position * 1000000u, 24), 0};
    *beat = link_in_beat(&v, link_in_micros(since));
    return LINK_IN_MIDI_CLOCK;
}
