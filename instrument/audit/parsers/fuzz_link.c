/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "link_far.h"
#ifndef GLIDES
#define GLIDES 0
#endif
static const uint8_t *at, *end;
static uint32_t next(void) { return at < end ? *at++ : 0u; }
static instrument_t in_ready;
static snd_rig_t rig_ready;
static uint32_t frames_ready;

static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); turn(4); instrument_pad(&in, pad, 0); turn(4); }
static void begins(void)
{
    static int known;
    power_on();
    if (!known) {
        for (uint32_t pad = 0; pad < 2u; pad++) {
            tap_pad(pad);
            for (uint32_t n = 0; n < 4u; n++) { instrument_key(&in, 18 + n, 100); wait(100); instrument_key(&in, 18 + n, 0); wait(150); }
            tap_pad(pad);
        }
        MUST("loops play", plays(&in));
        in_ready = in;
        rig_ready = rig;
        frames_ready = frames;
        known = 1;
    }
    in = in_ready;
    rig = rig_ready;
    frames = frames_ready;
    ms = (uint32_t)((uint64_t)frames * 17u / 750u);
    memset(ko, 0, sizeof ko);
}

static void hears_exactly(uint32_t port, uint32_t type, const uint8_t *body, uint32_t count)
{
    uint8_t whole[48];
    uint32_t n = frame_of(whole, type, body, count);
    uint8_t *exact = malloc(n);
    memcpy(exact, whole, n);
    if ((type & 127u) == FAR_BYE) memset(far_holds[port], 0, sizeof far_holds[port]);
    uint32_t was = in.link.port;
    mc_hears(&in, port, exact, n);
    free(exact);
    if (in.link.port < LINK_PORTS && !(up >> in.link.port & 1u)) mc_ends(&in);
    if (was != in.link.port) turn(1);
}

static void beats_far(uint32_t port, uint32_t bpm, uint32_t place) { const uint8_t b[7] = {bpm & 127u, bpm >> 7 & 127u, bpm >> 14 & 127u, place & 127u, place >> 7 & 127u, place >> 14 & 127u, 0}; tells(port, FROM_FAR, b, 7); }
static uint32_t some_type(uint32_t b) { return b < 224u ? 0x0Fu + b % 0x14u : b < 232u ? (uint32_t)FAR_ANNOUNCE : b < 240u ? 0x23u : b & 127u; }

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t size)
{
    uint8_t keys[KEY_COUNT] = {0}, pads[PAD_COUNT] = {0}, buttons[BUTTON_COUNT] = {0};
    begins();
    at = d;
    end = d + size;
    uint32_t start = next();
    up = start & 7u;
    if (start & 8u) { up |= 1u; turn(1); announces(0, 1); turn(1); far_talks = start >> 4 & 1u; if (start & 32u) { wait(DEAD_MS + 50u); } if (start & 64u) { instrument_button(&in, BT, 1); turn(1); instrument_button(&in, BT, 0); } }
    if (start & 128u) { beats_far(0, 120000, start * 37u); turn(2); }
    for (uint32_t steps = 0; at < end && steps < 500u; steps++) {
        uint32_t op = next(), port = op >> 4 & 3u, what = next();
        port = port == 3u && in.link.port < LINK_PORTS ? in.link.port : port % LINK_PORTS;
        uint8_t body[32] = {0};
        if (GLIDES && ((op & 15u) == 4u || (op & 15u) == 5u)) {
            uint32_t was = buttons[PARA];
            if (!was) { instrument_button(&in, PARA, 1); turn(1); }
            for (uint32_t k = 0; k < CONTROL_KNOBS; k++) if (what_at(&in, PARA, k).kind == WHAT_VALUE && what_at(&in, PARA, k).job == J_GLIDE) instrument_turn(&in, k, (what & 128u ? 1 : -1) * (int32_t)(what & 127u) * 130);
            turn(1);
            if (!was) instrument_button(&in, PARA, 0);
        } else switch (op & 15u) {
        case 0: for (uint32_t n = what % 48u; n; n--) link_in_byte(&in.link_in[port], next()); break;
        case 1: case 2: {
            uint32_t count = next() % 33u;
            for (uint32_t n = 0; n < count; n++) body[n] = (uint8_t)next();
            if ((op & 15u) == 1u) tells(port, some_type(what), body, count); else if (up >> port & 1u) hears_exactly(port, some_type(what), body, count);
            break;
        }
        case 3: announces(port, 1u + what % 4u); break;
        case 4: up ^= (uint8_t)(1u << port); break;
        case 5: stalled ^= (uint8_t)(1u << port); break;
        case 6: case 7: { uint32_t k = what % KEY_COUNT; keys[k] ^= 1u; instrument_key(&in, k, keys[k] ? 100 : 0); break; }
        case 8: { uint32_t p = what % PAD_COUNT; pads[p] ^= 1u; instrument_pad(&in, p, pads[p] ? 100 : 0); break; }
        case 9: { uint32_t b = what % BUTTON_COUNT; buttons[b] ^= 1u; instrument_button(&in, b, buttons[b]); break; }
        case 10: instrument_turn(&in, what % CONTROL_KNOBS, (int32_t)(what >> 3) * 100 - 1600); break;
        case 11: instrument_fader(&in, what % CONTROL_FADERS, next() * 4u); break;
        case 12: if (what & 1u) instrument_pedal(&in, what >> 1 & 1u); else if (what & 2u) instrument_bend(&in, (int32_t)next() * 64); else instrument_wheel(&in, (int32_t)next() * 64); break;
        case 13: {
            static const uint8_t BY[8][2] = {{GLOBE, LOW_GS}, {GLOBE, LOW_AS}, {GLOBE, LOW_G}, {PATCH, LOW_B}, {PATCH, LOW_AS}, {GLOBE, LOW_E}, {GLOBE, LOW_F}, {GLOBE, LOW_G}};
            const uint8_t *by = BY[what >> 1 & 7u];
            if (what >= 128u && what < 192u) { uint32_t b = next() % BUTTON_COUNT, k = next() % KEY_COUNT, blocks = 1u + (what & 63u); if (!keys[k] && !buttons[b]) { keys[k] = buttons[b] = 1; instrument_key(&in, k, 100); turn(blocks); instrument_button(&in, b, 1); turn(blocks); if (what & 1u) { keys[k] = 0; instrument_key(&in, k, 0); } } break; }
            if (what < 192u) { far_talks = what & 1u; break; }
            if (what & 1u) { beats_far(port, 40000u + next() * 784u, next() * 257u); break; }
            if (!buttons[by[0]]) { buttons[by[0]] = 1; instrument_button(&in, by[0], 1); wait(HOLD_MS + 20u); }
            keys[by[1]] ^= 1u;
            instrument_key(&in, by[1], keys[by[1]] ? 100 : 0);
            if (what & 16u) { buttons[by[0]] = 0; instrument_button(&in, by[0], 0); }
            break;
        }
        case 14: wait(what * 4u); break;
        case 15: { uint32_t reach = 1u + what % 8u; for (uint32_t n = 0; n < reach * 8u; n++) tells(n % LINK_PORTS, some_type(what), body, 5u + what % 28u); break; }
        }
        if (getenv("AUDIT_TALKS")) {
            fprintf(stderr, "%u ms op %u port %u what %u, held %x depth %u hold %u, there %d side %d undo %u:", ms, op & 15u, port, what, in.controls.held, in.controls.depth, controls_hold(&in.controls), in.far.there, mc_side(&in), in.link.undo_down);
            for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) if (rig.part[s].voices[v].gate) fprintf(stderr, " part %u voice %u key %u source %u mono %u;", s, v, rig.part[s].voices[v].key, rig.part[s].voices[v].source, rig.part[s].patch.mono);
            fputc('\n', stderr);
        }
        turn(1);
    }
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons[b]) { instrument_button(&in, b, 0); turn(1); }
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (keys[k]) { instrument_key(&in, k, 0); turn(1); }
    for (uint32_t p = 0; p < PAD_COUNT; p++) if (pads[p]) { instrument_pad(&in, p, 0); turn(1); }
    instrument_pedal(&in, 0);
    stalled = 0;
    far_talks = 1;
    for (uint32_t n = 0; n < LINE_COUNT; n++) line_drop(&in.lines, &in.lines.line[n]);
    in.now.value[0][J_ROLL] = in.now.value[0][J_REPEAT_LATCH] = 0;
    in.now.arps = in.now.repeats = 0;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_ARP_LATCH] = 0; arps_set(&in, s); }
    repeat_set(&in);
    everything_quiet(&in, instrument_tick(&in));
    if (in.loops.take != NO_PAD) (void)take_ends(&in);
    loops_stop(&in.loops, instrument_tick(&in));
    wait(4500);
    MUST("no loop note is left", !in.loops.soundings);
    for (uint32_t n = 0; n < 128u; n++) MUST("no note is left on the KO line", !ko[n]);
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) {
        const snd_voice_t *e = &rig.part[s].voices[v];
        if (e->gate && getenv("AUDIT_TALKS")) fprintf(stderr, "left: part %u voice %u key %u source %u mono %u keys %u\n", s, v, e->key, e->source, rig.part[s].patch.mono, rig.part[s].held);
        if (PAST_LOST && e->gate && e->source == SND_LOOPS) return 0;
        MUST("no voice is left held", !e->gate);
    }
    if (PAST_LOST && in.link.lost) return 0;
    for (uint32_t p = 0; p < LINK_PORTS; p++) for (uint32_t c = 0; c < 17u; c++) for (uint32_t n = 0; n < 128u; n++) if (far_holds[p][c][n] && !(PAST_LOST && c == MC && n == MC_REC)) { fprintf(stderr, "LINK: a note is left on the MC-420, port %u channel %u note %u, %u lost\n", p, c, n, in.link.lost); abort(); }
    return 0;
}
