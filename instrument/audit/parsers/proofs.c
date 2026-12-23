/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "../../controls/loops.h"
#include "../../controls/out.h"
#include "../../controls/beat.h"
#include "../../controls/play.h"
#define SMO_TX_DONE() 1
#define SMO_TX_PUT(b) ((void)(b))
#define SMO_PUBLISH() ((void)0)
#include "../../../firmware/src/smk_midi_out.h"
uint32_t any_u32(void);
uint8_t any_u8(void);
int32_t any_i32(void);

void proof_shift(void)
{
    static loops_t l;
    loop_t p = {0};
    note_t n = {0};
    l.top = any_u32();
    p.origin = any_u32();
    n.at = (uint16_t)any_u32();
    n.part = any_u8();
    p.quantise = any_u8();
    p.swing = any_u8();
    __CPROVER_assume(n.at < LONGEST && (p.quantise <= 128 || p.quantise == NATURAL) && p.swing <= 120);
    int32_t by = loop_shift(&l, &p, &n);
    __CPROVER_assert(by >= -EARLIEST && by <= LATEST, "a note moves no further than the player looks");
}

void proof_length(void)
{
    uint32_t ticks = any_u32(), length = whole_length(ticks, any_u8() & 1);
    __CPROVER_assert(length >= SHORTEST && length <= LONGEST && length % SHORTEST == 0, "a length that can be");
}

void proof_ring(void)
{
    uint32_t w = any_u32(), used = any_u32(), packet = any_u32(), keep = any_u32() % 64u;
    __CPROVER_assume(used <= SMO_RING);
    smo.w = w;
    smo.r = w - used;
    uint8_t was = smo.ring[any_u8()];
    (void)was;
    uint32_t oldest = used ? smo.ring[smo.r % SMO_RING] : 0u;
    int sent = smo_send(packet, keep);
    uint32_t now = smo.w - smo.r;
    __CPROVER_assert(now <= SMO_RING, "never more than it holds");
    __CPROVER_assert(sent ? now > used && now <= used + 3u : now == used, "whole or not at all");
    __CPROVER_assert(!used || smo.ring[smo.r % SMO_RING] == oldest, "the oldest byte stays");
}

static uint32_t pulses;
static void pulse(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; pulses += byte == 0xF8; }
void proof_pulse(void)
{
    out_t o = {0};
    uint32_t top = any_u32(), since = any_u32(), length = any_u32();
    __CPROVER_assume(since < 0x40000000u && length <= 40u);
    o.send = pulse;
    o.top = top;
    pulses = 0;
    out_run(&o, top + since, top + since + length);
    uint32_t want = (since + length + 39u) / 40u - (since + 39u) / 40u;
    __CPROVER_assert(pulses == want, "each pulse once, also over the turn of the clock");
}

void proof_apart(void)
{
    int32_t ticks = any_i32(), a = beat_apart(ticks);
    __CPROVER_assert(a >= -BAR_TICKS / 2 && a < BAR_TICKS / 2, "at most half a bar");
    __CPROVER_assert(((int64_t)ticks - a) % BAR_TICKS == 0, "whole bars away");
}

void proof_scale(void)
{
    uint32_t scale = any_u8() % SCALES, root = any_u8() % 12u, note = any_u8() & 127u, fits = scale_fit(scale, root, note);
    __CPROVER_assert(fits <= note && note - fits <= 4u, "down by a third at most");
    __CPROVER_assert(!fits || (SCALE_NOTES[scale] >> (fits + 12u - root) % 12u & 1u), "in the scale");
}

void proof_chord(void)
{
    uint8_t out[CHORD_NOTES];
    uint32_t n = chord_notes(any_u8() % CHORDS, any_u8() % 5u, any_u8() & 1u, any_u8() & 127u, out);
    __CPROVER_assert(n && n <= CHORD_NOTES, "notes");
    for (uint32_t i = 0; i < n; i++) __CPROVER_assert(out[i] < 128u, "a note that can be");
}
