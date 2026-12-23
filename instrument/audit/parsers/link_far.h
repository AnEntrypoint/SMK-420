/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../controls/instrument.h"
#include "../../controls/lights.h"
#include "../../screen/player.h"
#include "../../screen/far.h"
#include "../../screen/shown.h"
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "LINK: %s, line %d\n", what, __LINE__); abort(); } } while (0)
#ifndef PAST_LOST
#define PAST_LOST 0
#endif
enum { MOST_A_BLOCK = LINK_FRAMES * LINK_PORTS, LONG_TURN = 8 };

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400], ko[128], status, data[2], have, far_holds[LINK_PORTS][17][128], frame[16], up, stalled, told[LINK_PORTS];
static int16_t room[SND_REVERB_WORDS];
static float left[SND_BLOCK], right[SND_BLOCK];
static uint32_t frames, ms, turns, framed, frame_port, most_frames, far_talks, announced_ms;
static screen_live_t live;
static screen_far_t shown;
static screen_view_t view;
static writer_t writer;

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)ports; (void)tick;
    if (byte >= 0xF8u) return;
    if (byte & 0x80u) { status = byte; have = 0; return; }
    data[have++] = byte;
    if (have < 2u) return;
    have = 0;
    if ((status & 0xF0u) == 0x90u && data[1]) ko[data[0]] = 1;
    else if ((status & 0xE0u) == 0x80u) ko[data[0]] = 0;
    else if ((status & 0xF0u) == 0xB0u && data[0] == 123u) memset(ko, 0, sizeof ko);
}

static void far_reads(uint32_t port, uint32_t packet)
{
    uint32_t kind = packet & 15u, first = packet >> 8 & 255u, channel = (first & 15u) + 1u, one = packet >> 16 & 255u, two = packet >> 24;
    if (kind >= 4u && kind <= 7u) {
        MUST("one frame at a time", !framed || frame_port == port);
        frame_port = port;
        for (uint32_t n = 0; n < (kind == 4u ? 3u : kind - 4u); n++) { MUST("a frame has eleven bytes", framed < 11u); frame[framed++] = (uint8_t)(packet >> (8u + 8u * n)); }
        if (kind == 4u) return;
        MUST("a whole frame", framed == 11u && frame[0] == 0xF0 && frame[1] == 0x7D && frame[2] == 0x4D && frame[3] == 0x34 && frame[4] == 1 && frame[10] == 0xF7);
        for (uint32_t n = 1; n < 10u; n++) MUST("seven bits in a frame", frame[n] < 128u);
        framed = 0;
        return;
    }
    MUST("nothing inside a frame", !framed);
    MUST("a whole message", kind == first >> 4 && first >= 0x80u && first < 0xF0u && one < 128u && two < 128u);
    if (getenv("AUDIT_TALKS") && (kind == 9u || kind == 8u)) fprintf(stderr, "%u ms port %u channel %u note %u %s\n", ms, port, channel, one, kind == 9u && two ? "on" : "off");
    if (PAST_LOST && in.link.port != port) return;
    if (kind == 9u || kind == 8u) far_holds[port][channel][one] = kind == 9u && two;
}

static void link_carries(void)
{
    link_t *l = &in.link;
    MUST("the queue keeps its size", l->w - l->r <= LINK_QUEUE);
    for (; l->r != l->w; l->r++) {
        uint32_t port = l->to[l->r % LINK_QUEUE];
        MUST("a port that can be", port < LINK_PORTS);
        if (!(up >> port & 1u)) { if (frame_port == port) framed = 0; continue; }
        if (stalled >> port & 1u) return;
        far_reads(port, l->packet[l->r % LINK_QUEUE]);
    }
}

static void bytes_to(uint32_t port, const uint8_t *b, uint32_t n) { for (; n; n--) link_in_byte(&in.link_in[port], *b++); }
static uint32_t frame_of(uint8_t to[48], uint32_t type, const uint8_t *body, uint32_t count)
{
    const uint8_t head[6] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, (uint8_t)(type & 127u)};
    memcpy(to, head, sizeof head);
    for (uint32_t n = 0; n < count; n++) to[6u + n] = body[n] & 127u;
    to[6u + count] = 0xF7;
    return count + 7u;
}
static void tells(uint32_t port, uint32_t type, const uint8_t *body, uint32_t count)
{
    uint8_t whole[48];
    if (type == FAR_BYE) memset(far_holds[port], 0, sizeof far_holds[port]);
    bytes_to(port, whole, frame_of(whole, type, body, count));
}
static void announces(uint32_t port, uint32_t session) { const uint8_t b[5] = {0, (uint8_t)(session & 127u), (uint8_t)(session >> 7), (uint8_t)in.far.frames, 0}; tells(port, FAR_ANNOUNCE, b, 5); }

static void screen_looks(void)
{
    screen_shown_t words;
    screen_player(&live, &in, in.ms, &view);
    screen_far(&shown, &in.far, view.held ? controls_hold(&in.controls) : NO_HOLD, in.ms, &view);
    screen_shown(&view, &words);
}

static void turn(uint32_t blocks)
{
    uint8_t before[LINK_PORTS];
    static uint32_t last_port;
    if (!turns) last_port = LINK_NOWHERE;
    uint32_t heard = 0, was = last_port;
    if (far_talks && ms - announced_ms >= 1000u) { announced_ms = ms; if (in.link.port < LINK_PORTS && up >> in.link.port & 1u) announces(in.link.port, 1); }
    for (uint32_t p = 0; p < LINK_PORTS; p++) { before[p] = in.link_in[p].r; in.link.room[p] = stalled >> p & 1u ? 0u : 64u; if (!(up >> p & 1u)) memset(far_holds[p], 0, sizeof far_holds[p]); }
    in.link.up = up;
    frames += blocks * SND_BLOCK;
    ms = (uint32_t)((uint64_t)frames * 17u / 750u);
    instrument_run(&in, ms, blocks * SND_BLOCK);
    for (uint32_t p = 0; p < LINK_PORTS; p++) heard += (uint8_t)(in.link_in[p].r - before[p]);
    if (heard > most_frames) most_frames = heard;
    if (getenv("AUDIT_TALKS") && was != in.link.port) fprintf(stderr, "%u ms link was %u, is %u\n", ms, was, in.link.port);
    MUST("a block reads no more than the queues hold", heard <= MOST_A_BLOCK);
    MUST("a link that is there has a port that is up", !in.far.there || (in.link.port < LINK_PORTS && up >> in.link.port & 1u));
    MUST("a link that says nothing for three seconds is gone", !in.far.there || in.ms - in.far.heard_ms < FAR_SILENCE_MS);
    MUST("no port without a link", in.far.there || in.link.port == LINK_NOWHERE);
    if (PAST_LOST && was < LINK_PORTS && in.link.port != was) for (uint32_t n = in.link.r; n != in.link.w; n++) { uint32_t *p = &in.link.packet[n % LINK_QUEUE]; if (in.link.to[n % LINK_QUEUE] == was && (*p & 15u) == 9u) *p = (*p & 0x00FF0F00u) | 0x8008u; }
    link_carries();
    if (PAST_LOST && was < LINK_PORTS && in.link.port != was) memset(far_holds[was], 0, sizeof far_holds[was]);
    last_port = in.link.port;
    if (in.store.state == STORE_WRITES) store_writes(&in, 0, &writer);
    if (turns % 8u == 0u) screen_looks();
    if (turns++ % 64u == 0u) { snd_rig_block(&rig, left, right, SND_BLOCK); for (uint32_t k = 0; k < SND_BLOCK; k++) MUST("sound is a number", isfinite(left[k]) && isfinite(right[k])); }
}
static void wait(uint32_t how_long) { for (uint32_t until = ms + how_long; (int32_t)(ms - until) < 0;) turn(LONG_TURN); }

static void power_on(void)
{
    memset(&rig, 0, sizeof rig);
    memset(&live, 0, sizeof live);
    memset(&shown, 0, sizeof shown);
    memset(&view, 0, sizeof view);
    memset(ko, 0, sizeof ko);
    memset(far_holds, 0, sizeof far_holds);
    frames = ms = turns = framed = have = up = stalled = far_talks = announced_ms = 0;
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
}
