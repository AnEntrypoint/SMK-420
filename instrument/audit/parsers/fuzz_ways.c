/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "../../controls/heard.h"
#include "../../controls/ways.h"
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "WAYS: %s, line %d\n", what, __LINE__); abort(); } } while (0)
enum { OUTS = 3, QUEUE = 85, CHANNELS = 4, SOURCES = 3, RING = 64 };
static const uint32_t ROOM[OUTS] = {85, 64, 5};
typedef struct { uint32_t packet[QUEUE], r, w, most; int up; uint8_t sounds[CHANNELS][128]; } line_out_t;
static line_out_t out[OUTS];
static way_t book[OUTS];
static uint8_t pressed[CHANNELS][128];

static int ready(void *self) { return ((line_out_t *)self)->up; }
static uint32_t room(void *self) { line_out_t *q = self; return q->most - (q->w - q->r); }
typedef __typeof__(((way_out_t *)0)->put((void *)0, 0u)) put_t;
static put_t put(void *self, uint32_t packet)
{
    line_out_t *q = self;
    MUST("only on a link that is there", q->up);
    MUST("never into a full queue", q->w - q->r < q->most);
    q->packet[q->w++ % QUEUE] = packet;
    return __builtin_choose_expr(__builtin_types_compatible_p(put_t, int), 1, (void)0);
}
static way_out_t way_to(uint32_t n) { return (way_out_t){ready, room, put, &out[n]}; }

static void far_end_reads(line_out_t *q, uint32_t most)
{
    for (; most && q->r != q->w; most--) {
        uint32_t p = q->packet[q->r++ % QUEUE], kind = p >> 12 & 15u, c = p >> 8 & 15u, note = p >> 16 & 127u, value = p >> 24;
        MUST("a whole message", (p & 15u) == kind && c < CHANNELS && !(p >> 16 & 0x8080u));
        if (kind == 9u) q->sounds[c][note] = value != 0;
        else if (kind == 8u) q->sounds[c][note] = 0;
        else if (kind == 11u && note == ALL_NOTES_OFF) memset(q->sounds[c], 0, sizeof q->sounds[c]);
    }
}
static void counts_right(uint32_t n)
{
    uint32_t holds = 0, owes = 0;
    for (uint32_t c = 0; c < WAY_CHANNELS; c++) for (uint32_t k = 0; k < WAY_WORDS; k++) { holds += (uint32_t)__builtin_popcount(book[n].held[c][k]); owes += (uint32_t)__builtin_popcount(book[n].owed[c][k]); }
    MUST("the book counts what it holds and owes", holds == book[n].holds && owes == book[n].owes);
}
static int room_for_ends(uint32_t n) { return out[n].up && !book[n].silence && room(&out[n]) >= (uint32_t)book[n].holds + book[n].owes; }
static void block(void) { for (uint32_t n = 0; n < OUTS; n++) { way_out_t o = way_to(n); way_pays(&book[n], &o); counts_right(n); } }
static void sends(uint32_t packet)
{
    for (uint32_t n = 0; n < OUTS; n++) {
        way_out_t o = way_to(n);
        int had = room_for_ends(n), silences = (packet & 15u) == 11u && (packet >> 16 & 127u) == ALL_NOTES_OFF;
        way_sends(&book[n], &o, packet);
        counts_right(n);
        MUST("room is kept for the end of every note", !had || silences || room_for_ends(n));
    }
}

static void settles(void)
{
    for (uint32_t n = 0; n < OUTS; n++) out[n].up = 1;
    for (uint32_t turn = 0; turn < 400; turn++) { block(); for (uint32_t n = 0; n < OUTS; n++) far_end_reads(&out[n], 5); }
    for (uint32_t n = 0; n < OUTS; n++) {
        uint32_t holds = 0;
        MUST("the queue runs empty", out[n].r == out[n].w && !book[n].owes && !book[n].silence);
        for (uint32_t c = 0; c < CHANNELS; c++) for (uint32_t k = 0; k < 128u; k++) {
            uint32_t kept = book[n].held[c][k / 32u] >> k % 32u & 1u;
            holds += kept;
            MUST("nothing sounds that nobody holds", !out[n].sounds[c][k] || pressed[c][k]);
            MUST("the book knows what sounds", kept == out[n].sounds[c][k]);
        }
        MUST("the book counts right", holds == book[n].holds);
    }
}

static void ways(const uint8_t *d, size_t size)
{
    memset(out, 0, sizeof out);
    memset(book, 0, sizeof book);
    memset(pressed, 0, sizeof pressed);
    for (uint32_t n = 0; n < OUTS; n++) { out[n].up = 1; out[n].most = ROOM[n]; }
    for (size_t i = 0; i + 2 < size; i += 3) {
        uint32_t c = d[i + 1] % CHANNELS, note = d[i + 1] >> 2 | (d[i] & 1u) << 6, value = d[i + 2] & 127u, which = d[i + 1] % OUTS;
        switch (d[i] >> 1 & 15u) {
        case 0: case 1: case 2: case 3: case 4: value = value ? value : 1u; pressed[c][note] = 1; sends(voice_packet(9, c, note, value)); break;
        case 5: case 6: case 7: pressed[c][note] = 0; sends(voice_packet(d[i] & 32u ? 8 : 9, c, note, 0)); break;
        case 8: memset(pressed[c], 0, sizeof pressed[c]); sends(voice_packet(11, c, ALL_NOTES_OFF, 0)); break;
        case 9: sends(voice_packet(14, c, note, value)); break;
        case 10: sends(voice_packet(11, c, 1, value)); break;
        case 11: if (out[which].up) { far_end_reads(&out[which], value); out[which].r = out[which].w; out[which].up = 0; block(); } else out[which].up = 1; break;
        case 12: case 13: far_end_reads(&out[which], value % 16u); break;
        case 14: block(); break;
        case 15: if (value < 8u) settles(); break;
        }
    }
    settles();
    memset(pressed, 0, sizeof pressed);
    for (uint32_t c = 0; c < CHANNELS; c++) for (uint32_t k = 0; k < 128u; k++) { sends(voice_packet(8, c, k, 0)); if (k % 8u == 0) for (uint32_t n = 0; n < OUTS; n++) far_end_reads(&out[n], 2); }
    settles();
}

typedef struct { uint32_t source, part, note, velocity; } struck_t;
static heard_t heard;
static struck_t ring[RING];
static uint8_t sounding[HEARD_PARTS][128], holding[SOURCES + 1][HEARD_PARTS][128], reached[SOURCES + 1][HEARD_PARTS][128];
static uint32_t written, taken;
static void ends(void *self, uint32_t part, uint32_t note)
{
    const uint32_t *gone = self;
    MUST("a part and a note that can be", part < HEARD_PARTS && note < 128u);
    for (uint32_t s = 1; s <= SOURCES; s++) MUST("a note another link holds goes on", s == *gone || !reached[s][part][note]);
    sounding[part][note] = 0;
}
static void takes(uint32_t most)
{
    for (; most && taken != written; most--) {
        struck_t s = ring[taken % RING];
        uint32_t at = taken++;
        if (heard_stale(&heard, s.source, at)) continue;
        heard_note(&heard, s.source, s.part, s.note, s.velocity);
        sounding[s.part][s.note] = reached[s.source][s.part][s.note] = s.velocity != 0;
    }
}
static void nobody_forgotten(void)
{
    takes(RING);
    for (uint32_t p = 0; p < HEARD_PARTS; p++) for (uint32_t n = 0; n < 128u; n++) {
        uint32_t held = 0;
        for (uint32_t s = 1; s <= SOURCES; s++) held |= holding[s][p][n];
        MUST("nothing sounds that nobody holds any more", !sounding[p][n] || held);
    }
}
static void lost(uint32_t source) { memset(holding[source], 0, sizeof holding[source]); heard_lost(&heard, source, written, ends, &source); memset(reached[source], 0, sizeof reached[source]); }

static void links(const uint8_t *d, size_t size)
{
    memset(&heard, 0, sizeof heard);
    memset(sounding, 0, sizeof sounding);
    memset(holding, 0, sizeof holding);
    memset(reached, 0, sizeof reached);
    written = taken = d[0] & 2u ? 0xFFFFFFE0u : 0u;
    for (size_t i = 1; i + 1 < size; i += 2) {
        uint32_t source = 1u + (d[i] >> 4) % SOURCES, part = d[i] >> 2 & 3u, note = d[i + 1] & 127u, velocity = d[i + 1] & 128u ? 100u : 0u;
        switch (d[i] & 3u) {
        case 0: case 1:
            if (written - taken == RING) takes(1);
            ring[written++ % RING] = (struck_t){source, part, note, velocity};
            holding[source][part][note] = velocity != 0;
            break;
        case 2: takes(note % 9u); break;
        case 3: if (note < 40u) lost(source); else if (note < 60u) nobody_forgotten(); break;
        }
    }
    nobody_forgotten();
    for (uint32_t s = 1; s <= SOURCES; s++) { lost(s); nobody_forgotten(); }
    for (uint32_t p = 0; p < HEARD_PARTS; p++) for (uint32_t n = 0; n < 128u; n++) MUST("all links gone is silence", !sounding[p][n]);
}

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t size)
{
    if (size < 4) return 0;
    if (d[0] & 1u) links(d, size); else ways(d + 1, size - 1);
    return 0;
}
