/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

enum { PART_END, PART_NOW, PART_MOMENT, PART_LOOPS, PART_LINES, PART_SOUND, PART_KIT, PART_TEMPO, PART_PHRASE };
enum { STORE_HOLD_MS = 1000, STORE_LEFT_MS = 10000, STORE_TOLD_MS = 1000, STORE_FAILED_MS = 2500, STORE_KNOB_STEP = 512, NOTES_A_BLOCK = 24, CHUNKS_A_BLOCK = 4, SET_WORDS = SOUND_COUNT * J_COUNT + KIT_DRUMS * CONTROL_COUNT, SET_UNTOUCHED = 128 };
_Static_assert((int)STYLES <= (int)SET_UNTOUCHED, "a style leaves room for the mark of an untouched set");
static const uint8_t STORES[] = {HOLDS_SET, HOLDS_LOOPS, HOLDS_SOUND, HOLDS_KIT, HOLDS_START};

static void put_two(writer_t *w, uint32_t v) { writer_byte(w, v & 255u); writer_byte(w, v >> 8 & 255u); }
static void put_number(writer_t *w, uint32_t v) { while (v > 127u) { writer_byte(w, (v & 127u) | 128u); v >>= 7; } writer_byte(w, v); }
static uint32_t take_two(reader_t *r) { uint32_t low = reader_byte(r); return low | reader_byte(r) << 8; }
static uint32_t take_number(reader_t *r)
{
    uint32_t v = 0;
    for (uint32_t shift = 0; shift < 32u; shift += 7u) { uint32_t b = reader_byte(r); v |= (b & 127u) << shift; if (!(b & 128u)) break; }
    return v;
}
static int32_t value_fit(int32_t v) { return v < 0 ? 0 : v > VALUE_TOP ? VALUE_TOP : v; }
static int16_t *set_word(set_t *s, uint32_t n) { return n < SOUND_COUNT * J_COUNT ? &s->value[n / J_COUNT][n % J_COUNT] : &s->drum[(n - SOUND_COUNT * J_COUNT) / CONTROL_COUNT][(n - SOUND_COUNT * J_COUNT) % CONTROL_COUNT]; }

static void put_sung(writer_t *w, const set_t *s)
{
    for (uint32_t d = 0; d < KIT_DRUMS; d++) if (s->sung[d]) { writer_byte(w, d + 1u); writer_byte(w, s->sung[d]); writer_byte(w, s->sung_note[d]); }
    writer_byte(w, 0);
}

static void take_sung(reader_t *r, set_t *s)
{
    memset(s->sung, 0, sizeof s->sung);
    memset(s->sung_note, 0, sizeof s->sung_note);
    for (uint32_t d; !r->over && (d = reader_byte(r)) != 0u && d <= KIT_DRUMS;) {
        uint32_t sound = reader_byte(r), note = reader_byte(r);
        s->sung[d - 1u] = (uint8_t)(sound > SOUND_DRUMS ? 0u : sound);
        s->sung_note[d - 1u] = (uint8_t)(note & 127u);
    }
}

static void put_phrase(writer_t *w, const phrase_t *p)
{
    writer_byte(w, PART_PHRASE);
    writer_byte(w, p->sound);
    writer_byte(w, p->count);
    for (uint32_t n = 0; n < p->count; n++) { put_two(w, p->note[n].at); put_two(w, p->note[n].length); writer_byte(w, p->note[n].note); writer_byte(w, p->note[n].velocity); }
}

static int take_phrase(reader_t *r, phrase_t *p)
{
    uint32_t count;
    memset(p, 0, sizeof *p);
    p->sound = (uint8_t)(reader_byte(r) % SOUND_DRUMS);
    count = reader_byte(r);
    if (count > PHRASE_NOTES) return 0;
    for (uint32_t n = 0; n < count; n++) { uint32_t at = take_two(r), length = take_two(r), note = reader_byte(r) & 127u, velocity = reader_byte(r) & 127u; (void)phrase_add(p, at, length, note, velocity); }
    return 1;
}

static void put_set(writer_t *w, set_t *s, set_t *plain)
{
    uint32_t style = set_style(s), skipped = 0;
    set_make(plain, style);
    int untouched = !memcmp(s, plain, sizeof *s);
    writer_byte(w, untouched ? style | SET_UNTOUCHED : style);
    if (untouched) return;
    for (uint32_t n = 0; n < SET_WORDS; n++) {
        if (*set_word(s, n) == *set_word(plain, n)) { skipped++; continue; }
        put_number(w, skipped + 1u);
        put_two(w, (uint32_t)*set_word(s, n));
        skipped = 0;
    }
    put_number(w, 0);
    put_two(w, s->playing);
    for (uint32_t n = 0; n < LEVELS; n++) writer_byte(w, s->level[n]);
    for (uint32_t n = 0; n < SOUND_COUNT; n++) { writer_byte(w, s->chord[n]); writer_byte(w, s->moves[n]); writer_byte(w, s->wave[n]); }
    const uint8_t rest[8] = {s->arps, s->chords, s->repeats, s->scales, s->root, s->sound, s->gate_mode, s->used};
    for (uint32_t n = 0; n < sizeof rest; n++) writer_byte(w, rest[n]);
    put_sung(w, s);
}

static void take_set(reader_t *r, set_t *s)
{
    uint32_t said = reader_byte(r), style = said & (SET_UNTOUCHED - 1u), n = 0, skip;
    set_make(s, style < STYLES ? style : 0u);
    if (said & SET_UNTOUCHED) return;
    while (!r->over && (skip = take_number(r)) != 0u && skip <= SET_WORDS - n) { n += skip; *set_word(s, n - 1u) = (int16_t)value_fit((int16_t)take_two(r)); }
    s->playing = (uint16_t)take_two(r);
    for (n = 0; n < LEVELS; n++) { uint32_t level = reader_byte(r); s->level[n] = (uint8_t)(level > 127u ? 127u : level); }
    for (n = 0; n < SOUND_COUNT; n++) {
        uint32_t chord = reader_byte(r), moves = reader_byte(r), wave = reader_byte(r);
        s->chord[n] = (uint8_t)(chord % CHORDS);
        s->moves[n] = (uint8_t)(moves > SND_MOVED ? SND_MOVED : moves);
        s->wave[n] = (uint8_t)(wave > SND_WAVES ? SND_WAVES : wave);
    }
    s->arps = (uint8_t)reader_byte(r);
    s->chords = (uint8_t)reader_byte(r);
    s->repeats = (uint8_t)reader_byte(r) & 1u;
    s->scales = (uint8_t)reader_byte(r) & 1u;
    s->root = (uint8_t)(reader_byte(r) % 12u);
    s->sound = (uint8_t)(reader_byte(r) % SOUND_DRUMS);
    s->gate_mode = (uint8_t)(reader_byte(r) % GATE_MODES);
    s->used = (uint8_t)reader_byte(r) & 1u;
    take_sung(r, s);
}

static void put_loops(writer_t *w, const loops_t *l)
{
    writer_byte(w, l->any_beat);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t kept = loop_unheld(l->loop[pad]), *p = &kept;
        if (!loop_full(p) || p->chain == NO_CHAIN) continue;
        uint32_t period = loop_ticks(p, loop_period(p)), ahead = (p->origin - l->top) % period, at = 0;
        if ((int32_t)(p->origin - l->top) < 0) ahead = (period - (l->top - p->origin) % period) % period;
        writer_byte(w, pad + 1u);
        put_two(w, p->content);
        put_two(w, p->copied);
        put_two(w, p->room);
        put_two(w, p->note_length);
        writer_byte(w, p->state == LOOP_PLAYING);
        writer_byte(w, p->quantise);
        writer_byte(w, p->swing);
        writer_byte(w, (uint8_t)p->speed);
        writer_byte(w, (uint8_t)p->transpose);
        put_number(w, ahead);
        put_number(w, l->chain[p->chain].count);
        for (uint32_t n = l->chain[p->chain].head; n != NO_NOTE; n = l->note[n].next) {
            const note_t *e = &l->note[n];
            put_number(w, e->at - at);
            put_number(w, e->length);
            writer_byte(w, e->note);
            writer_byte(w, e->velocity);
            writer_byte(w, e->part);
            at = e->at;
        }
    }
    writer_byte(w, 0);
}

static void put_lines(writer_t *w, const lines_t *l)
{
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &l->line[n];
        if (!line_on(e)) continue;
        writer_byte(w, e->bars);
        writer_byte(w, e->key);
        put_two(w, (uint32_t)e->last);
        for (uint32_t bar = 0; bar < e->bars; bar++) {
            const chunk_t *c = e->chunk[bar] == NO_CHUNK ? 0 : &l->chunk[e->chunk[bar]];
            writer_byte(w, c != 0);
            if (!c) continue;
            for (uint32_t b = 0; b < 8u; b++) writer_byte(w, (uint32_t)(c->recorded >> (8u * b)) & 255u);
            for (uint32_t b = 0; b < POINTS_A_BAR; b++) if (c->recorded >> b & 1u) writer_byte(w, c->value[b]);
        }
    }
    writer_byte(w, 0);
}

static void put_tempo(writer_t *w, const instrument_t *i) { writer_byte(w, PART_TEMPO); put_number(w, i->beat.bpm); }

static void store_says(void *self, writer_t *w)
{
    instrument_t *i = self;
    uint32_t holds = STORES[i->store.what], s = i->now.sound;
    if (holds == HOLDS_SOUND) {
        writer_byte(w, PART_SOUND);
        for (uint32_t j = 0; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) put_two(w, (uint32_t)i->now.value[s][j]);
        writer_byte(w, i->now.moves[s]);
        writer_byte(w, i->now.wave[s]);
        writer_byte(w, i->now.chord[s]);
    }
    if (holds == HOLDS_KIT) {
        writer_byte(w, PART_KIT);
        put_two(w, (uint32_t)i->now.value[0][J_KIT]);
        for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) put_two(w, (uint32_t)i->now.drum[d][c]);
        put_sung(w, &i->now);
    }
    if (holds == HOLDS_SET || holds == HOLDS_START) {
        put_tempo(w, i);
        writer_byte(w, PART_NOW);
        put_set(w, &i->now, &i->coming);
    }
    if (holds == HOLDS_SET) for (uint32_t m = 0; m < MOMENTS; m++) if (i->moment[m].used) { writer_byte(w, PART_MOMENT); writer_byte(w, m); put_set(w, &i->moment[m], &i->coming); }
    if (holds == HOLDS_SET && i->phrase.count) put_phrase(w, &i->phrase);
    if (holds == HOLDS_SET || holds == HOLDS_LOOPS) {
        if (holds == HOLDS_LOOPS) put_tempo(w, i);
        writer_byte(w, PART_LOOPS);
        put_loops(w, &i->loops);
        writer_byte(w, PART_LINES);
        put_lines(w, &i->lines);
    }
    writer_byte(w, PART_END);
}

static int untouched_for(const instrument_t *i, uint32_t ms)
{
    uint32_t keys = 0;
    for (uint32_t k = 0; k < KEY_COUNT; k++) keys |= i->key[k].count;
    return !keys && !i->pads && !i->choices && !i->controls.held && i->ms - i->touched_ms >= ms;
}

static int something_sounds(const instrument_t *i)
{
    uint32_t held = 0;
    for (uint32_t k = 0; k < KEY_COUNT; k++) held |= i->key[k].count;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) held |= i->arp[s].on && i->arp[s].sounding;
    return i->outside || i->sustain || phrase_sounds(i->phrases) || (i->drum_ms && i->ms - i->drum_ms < DRUM_RINGS_MS) || plays(i) || i->loops.take != NO_PAD || i->out.runs || held || i->again_on;
}

static int store_offers(const instrument_t *i) { return i->store.state == STORE_OPEN && !something_sounds(i) && i->bring.state == BRING_NONE && (i->store.place || STORES[i->store.what] == HOLDS_START); }

static void store_closes(instrument_t *i) { i->store.state = STORE_CLOSED; i->store.both_ms = 0; i->revision++; }

static void store_opens(instrument_t *i)
{
    i->store.state = STORE_OPEN;
    i->store.what = i->store.place = 0;
    i->store.turned[0] = i->store.turned[1] = 0;
    for (uint32_t p = PLACE_LAST; p; p--) if (!i->places.place[p].holds) i->store.place = (uint8_t)p;
    i->store.touched_ms = i->ms;
    i->revision++;
}

static int store_button(instrument_t *i, uint32_t button, int down)
{
    if (i->store.state != STORE_OPEN || (button != OCTAVE_DOWN && button != OCTAVE_UP) || !down) return 0;
    if (button == OCTAVE_DOWN) { store_closes(i); says(i, SAYS_DROPPED, NOBODY); return 1; }
    if (mc_side(i) && mc_there(i)) { link_tap(&i->link, MC, MC_SAVE); store_closes(i); return 1; }
    if (store_offers(i)) { i->store.state = STORE_WRITES; i->revision++; }
    i->store.touched_ms = i->ms;
    return 1;
}

static int store_knob(instrument_t *i, uint32_t knob, int32_t by)
{
    if (i->store.state != STORE_OPEN || (knob != K1 && knob != K8)) return 0;
    int32_t *turned = &i->store.turned[knob == K8];
    *turned += by;
    i->store.touched_ms = i->ms;
    int32_t steps = *turned / STORE_KNOB_STEP;
    if (!steps) return 1;
    *turned -= steps * STORE_KNOB_STEP;
    int start = STORES[i->store.what] == HOLDS_START;
    uint8_t *there = knob == K1 ? &i->store.what : &i->store.place;
    int32_t lowest = knob == K1 || start || !i->store.place ? 0 : 1, most = knob == K1 ? (int32_t)sizeof STORES - 1 : start ? 1 : PLACE_LAST, to = *there + steps;
    *there = (uint8_t)(to < lowest ? lowest : to > most ? most : to);
    int starts = STORES[i->store.what] == HOLDS_START;
    if (knob == K1 && starts != start) {
        i->store.place = 0;
        for (uint32_t p = PLACE_LAST; p && !starts; p--) if (!i->places.place[p].holds) i->store.place = (uint8_t)p;
    }
    i->revision++;
    return 1;
}

static void store_run(instrument_t *i)
{
    store_t *s = &i->store;
    uint32_t both = 1u << OCTAVE_DOWN | 1u << OCTAVE_UP;
    if (s->state == STORE_CLOSED) {
        if ((i->controls.held & both) != both || i->controls.depth != 2u) { s->both_ms = 0; return; }
        if (!s->both_ms) s->both_ms = i->ms ? i->ms : 1u;
        if (i->ms - s->both_ms >= STORE_HOLD_MS) store_opens(i);
        return;
    }
    if ((s->state == STORE_DONE || s->state == STORE_FAILED) && !s->told) { s->told = 1; s->touched_ms = i->ms; }
    if (s->state == STORE_OPEN && i->ms - s->touched_ms >= STORE_LEFT_MS) { store_closes(i); says(i, SAYS_DROPPED, NOBODY); }
    if ((s->state == STORE_DONE && i->ms - s->touched_ms >= STORE_TOLD_MS) || (s->state == STORE_FAILED && i->ms - s->touched_ms >= STORE_FAILED_MS)) store_closes(i);
}

static void store_tells(const instrument_t *i, uint8_t tells[4])
{
    uint32_t tempo = i->beat.bpm / 100u;
    tells[0] = 0;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) tells[0] = (uint8_t)(tells[0] + loop_full(&i->loops.loop[p]));
    tells[1] = (uint8_t)set_style(&i->now);
    tells[2] = (uint8_t)tempo;
    tells[3] = (uint8_t)(tempo >> 8);
}

static void store_writes(instrument_t *i, const flash_t *f, writer_t *w)
{
    uint32_t holds = STORES[i->store.what], place = holds == HOLDS_START ? (uint32_t)PLACE_START : i->store.place;
    uint8_t tells[4];
    store_tells(i, tells);
    uint32_t done = !f ? PUT_FAILED : holds == HOLDS_START && i->store.place ? places_empty(&i->places, f, PLACE_START) : places_put(&i->places, f, w, place, holds, tells, store_says, i);
    i->store.full = done == PUT_FULL;
    i->store.told = 0;
    __asm__ volatile("" ::: "memory");
    i->store.state = done == PUT_DONE ? STORE_DONE : STORE_FAILED;
}

static void bring_asks(instrument_t *i, uint32_t place)
{
    if (i->bring.state != BRING_NONE || place > PLACE_LAST || !i->places.place[place].holds) { says(i, SAYS_NOT_THERE, NOBODY); return; }
    i->bring.place = (uint8_t)place;
    i->bring.holds = i->places.place[place].holds;
    if (i->swapped == SWAPPED_ALL || i->swapped == SWAPPED_PHRASE) i->swapped = 0;
    __asm__ volatile("" ::: "memory");
    i->bring.state = BRING_ASKED;
}

static void bring_reads(instrument_t *i, const flash_t *f)
{
    reader_t *r = &i->bring.reader;
    reader_start(r, f, &i->places.place[i->bring.place]);
    i->bring.bpm = 0;
    for (uint32_t part; !r->over && (part = reader_byte(r)) != PART_END;) {
        if (part == PART_TEMPO) i->bring.bpm = take_number(r);
        else if (part == PART_NOW) { take_set(r, &i->coming); memset(i->aside, 0, sizeof i->aside); memset(&i->phrase_aside, 0, sizeof i->phrase_aside); }
        else if (part == PART_MOMENT) { uint32_t m = reader_byte(r); if (m >= MOMENTS) break; take_set(r, &i->aside[m]); }
        else if (part == PART_SOUND) {
            for (uint32_t j = 0; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) i->coming.value[0][j] = (int16_t)value_fit((int16_t)take_two(r));
            uint32_t moves = reader_byte(r), wave = reader_byte(r);
            i->coming.moves[0] = (uint8_t)(moves > SND_MOVED ? SND_MOVED : moves);
            i->coming.wave[0] = (uint8_t)(wave > SND_WAVES ? SND_WAVES : wave);
            i->coming.chord[0] = (uint8_t)(reader_byte(r) % CHORDS);
        } else if (part == PART_KIT) {
            i->coming.value[0][J_KIT] = (int16_t)value_fit((int16_t)take_two(r));
            for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) i->coming.drum[d][c] = (int16_t)value_fit((int16_t)take_two(r));
            take_sung(r, &i->coming);
        } else if (part == PART_PHRASE) { if (!take_phrase(r, &i->phrase_aside)) break; }
        else break;
    }
    if (i->bring.bpm && (i->bring.bpm < BPM_LOWEST || i->bring.bpm > BPM_HIGHEST)) i->bring.bpm = 0;
    __asm__ volatile("" ::: "memory");
    i->bring.state = BRING_READY;
}

typedef struct { uint8_t *bytes; uint32_t count; } raw_t;
static void raw_says(void *self, writer_t *w) { const raw_t *r = self; for (uint32_t n = 0; n < r->count; n++) writer_byte(w, r->bytes[n]); }

static int raw_reads(const places_t *p, const flash_t *f, uint32_t place, uint32_t holds, raw_t to)
{
    reader_t r;
    if (p->place[place].holds != holds || p->place[place].parts != 1u || p->place[place].length[0] != to.count) return 0;
    reader_start(&r, f, &p->place[place]);
    for (uint32_t n = 0; n < to.count; n++) to.bytes[n] = (uint8_t)reader_byte(&r);
    return !r.over;
}

static void start_brings(instrument_t *i, const flash_t *f)
{
    if (i->places.place[PLACE_START].holds != HOLDS_START) return;
    i->bring.place = PLACE_START;
    bring_reads(i, f);
    i->bring.state = BRING_NONE;
    i->now = i->coming;
    if (i->bring.bpm) beat_tempo(&i->beat, i->bring.bpm);
    i->route.sound = i->now.sound;
    instrument_everything(i);
    tempo_apply(i);
}

static void bring_drops(instrument_t *i)
{
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (i->bring.pads >> pad & 1u) chain_drop(&i->loops, i->bring.loop[pad].chain);
    i->bring.pads = 0;
}

static int bring_builds(instrument_t *i)
{
    bring_t *b = &i->bring;
    reader_t *r = &b->reader;
    loops_t *l = &i->loops;
    for (uint32_t left = NOTES_A_BLOCK; left; left--) {
        loop_t *p = &b->loop[b->pad];
        if (!b->notes) {
            uint32_t pad = reader_byte(r);
            if (!pad) return 1;
            if (--pad >= LOOP_COUNT || b->pads >> pad & 1u) return -1;
            b->pad = (uint8_t)pad;
            p = &b->loop[pad];
            *p = (loop_t){.content = (uint16_t)take_two(r), .chain = NO_CHAIN};
            p->copied = (uint16_t)take_two(r);
            p->room = (uint16_t)take_two(r);
            p->note_length = (uint16_t)take_two(r);
            p->state = reader_byte(r) ? LOOP_PLAYING : LOOP_MUTED;
            p->quantise = (uint8_t)reader_byte(r);
            p->swing = (uint8_t)reader_byte(r);
            p->speed = (int8_t)reader_byte(r);
            p->transpose = (int8_t)reader_byte(r);
            p->origin = take_number(r);
            b->notes = (uint16_t)take_number(r);
            b->tail = NO_NOTE;
            b->at = 0;
            if (p->content < SHORTEST || p->content > LONGEST || p->copied < SHORTEST || p->copied > LONGEST || p->swing > 120u || p->room > LONGEST || p->speed < -2 || p->speed > 2 || p->transpose < -24 || p->transpose > 24 || b->notes > NOTE_COUNT || r->over) return -1;
            uint32_t chain = chain_new(l);
            if (chain == NO_CHAIN) return -1;
            p->chain = (uint8_t)chain;
            b->pads |= (uint16_t)(1u << b->pad);
            continue;
        }
        b->at += take_number(r);
        uint32_t length = take_number(r), note = reader_byte(r), velocity = reader_byte(r), part = reader_byte(r), n = note_new(l);
        if (n == NO_NOTE) return -1;
        l->note[n] = (note_t){(uint16_t)b->at, (uint16_t)(length ? length : 1u), NO_NOTE, (uint8_t)(note & 127u), (uint8_t)(velocity & 127u ? velocity & 127u : 1u), (uint8_t)part, 0};
        if (b->tail == NO_NOTE) l->chain[p->chain].head = (uint16_t)n;
        else l->note[b->tail].next = (uint16_t)n;
        l->chain[p->chain].count++;
        b->tail = (uint16_t)n;
        b->notes--;
        if (b->at >= p->content || length >= OPEN || part > KO_PART || r->over) return -1;
    }
    return 0;
}

static void bring_lines(instrument_t *i)
{
    reader_t *r = &i->bring.reader;
    bring_t *b = &i->bring;
    lines_t *l = &i->lines;
    for (uint32_t left = CHUNKS_A_BLOCK; left; left--) {
        if (!b->bars) {
            uint32_t bars = reader_byte(r);
            line_t *slot = lines_slot(l);
            if (!bars || bars > LINE_BARS || (bars & (bars - 1u)) || !slot || r->over) { b->state = BRING_NONE; return; }
            uint32_t key = reader_byte(r);
            int32_t last = value_fit((int16_t)take_two(r));
            if (key >= (uint32_t)i->caught * SOUND_COUNT) { b->state = BRING_NONE; return; }
            *slot = (line_t){.key = (uint8_t)key, .bars = (uint8_t)bars, .age = LINE_COMING, .moved = POINTS_A_BAR, .last = last, .live = last, .first = last};
            memset(slot->chunk, NO_CHUNK, sizeof slot->chunk);
            b->line = (uint8_t)(slot - l->line);
            b->bars = (uint8_t)bars;
        }
        line_t *e = &l->line[b->line];
        uint32_t bar = (uint32_t)e->bars - b->bars--, comes = e->bars && e->age == LINE_COMING;
        if (reader_byte(r)) {
            uint32_t c = comes ? lines_chunk(l) : (uint32_t)NO_CHUNK;
            uint64_t recorded = 0;
            if (comes && c == NO_CHUNK) { lines_stop_coming(i); return; }
            for (uint32_t n = 0; n < 8u; n++) recorded |= (uint64_t)reader_byte(r) << (8u * n);
            if (comes) { e->chunk[bar] = (uint8_t)c; l->chunk[c].recorded = recorded; }
            for (uint32_t n = 0; n < POINTS_A_BAR; n++) if (recorded >> n & 1u) { uint8_t value = (uint8_t)reader_byte(r); if (comes) l->chunk[c].value[n] = value; }
        }
        if (b->bars || !comes) continue;
        if (lines_find(l, e->key)) line_drop(l, e);
        else e->age = i->swapped == SWAPPED_ALL || i->swapped == SWAPPED_LOOPS ? LINE_NEW : LINE_KEPT;
    }
}

static void moments_swap(instrument_t *i)
{
    uint8_t *a = (uint8_t *)i->moment, *b = (uint8_t *)i->aside, was[60];
    for (uint32_t n = 0, piece = sizeof was; n < sizeof i->moment; n += piece) {
        if (piece > sizeof i->moment - n) piece = sizeof i->moment - n;
        memcpy(was, a + n, piece);
        memcpy(a + n, b + n, piece);
        memcpy(b + n, was, piece);
    }
}

static void bring_loops_in(instrument_t *i)
{
    loops_t *l = &i->loops;
    uint32_t now = instrument_tick(i);
    int silent = !plays(i);
    if (i->half_double) speed_all(i, 0);
    loops_overdub_end(l, now);
    loops_throw(l, now);
    l->step++;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        if (loop_full(&l->loop[pad])) back_keep(l, pad, 0);
        else if (i->bring.pads >> pad & 1u) { l->loop[pad] = (loop_t){.chain = NO_CHAIN, .quantise = NATURAL, .note_length = LENGTH_ONE}; back_keep(l, pad, 0); }
        if (!(i->bring.pads >> pad & 1u)) { loop_empty(l, pad, now); continue; }
        loop_t p = i->bring.loop[pad];
        uint32_t period = loop_ticks(&p, loop_period(&p)), from = l->top + p.origin % period;
        p.origin = now - ((int32_t)(now - from) >= 0 ? (now - from) % period : (period - (from - now) % period) % period);
        loop_put(l, pad, p, now);
        chain_drop(l, p.chain);
    }
    i->bring.pads = 0;
    if (silent) l->stopped = 1;
}

static void bring_run(instrument_t *i)
{
    bring_t *b = &i->bring;
    if (b->state == BRING_LINES) { bring_lines(i); return; }
    if (b->state == BRING_READY) {
        i->revision++;
        if (b->holds == HOLDS_SOUND || b->holds == HOLDS_KIT) {
            swap_keep(i);
            if (b->holds == HOLDS_KIT) {
                i->now.value[0][J_KIT] = i->coming.value[0][J_KIT];
                memcpy(i->now.drum, i->coming.drum, sizeof i->now.drum);
                memcpy(i->now.sung, i->coming.sung, sizeof i->now.sung);
                memcpy(i->now.sung_note, i->coming.sung_note, sizeof i->now.sung_note);
            } else {
                uint32_t s = i->now.sound;
                for (uint32_t j = 0; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) i->now.value[s][j] = i->coming.value[0][j];
                i->now.moves[s] = i->coming.moves[0];
                i->now.wave[s] = i->coming.wave[0];
                i->now.chord[s] = i->coming.chord[0];
            }
            instrument_everything(i);
            b->state = BRING_NONE;
            says(i, SAYS_LOADED, b->place);
            return;
        }
        b->pads = b->notes = b->bars = 0;
        i->bring.any_beat = (uint8_t)reader_byte(&b->reader);
        b->state = BRING_LOOPS;
        return;
    }
    if (b->state != BRING_LOOPS) return;
    int built = bring_builds(i);
    i->revision++;
    if (!built) return;
    if (built < 0) { bring_drops(i); b->state = BRING_NONE; says(i, SAYS_FULL, NOBODY); return; }
    bring_loops_in(i);
    i->loops.any_beat = b->any_beat & 1u;
    lines_keep(&i->lines);
    lines_rest(&i->lines);
    if (b->holds == HOLDS_SET) {
        int16_t light = i->now.value[0][J_LIGHT], output = i->now.value[0][J_OUTPUT];
        i->was = i->now;
        i->now = i->coming;
        i->now.value[0][J_LIGHT] = light;
        i->now.value[0][J_OUTPUT] = output;
        moments_swap(i);
        phrases_swap(i);
        i->route.sound = i->now.sound;
        instrument_everything(i);
    } else i->was = i->now;
    if (b->bpm && !i->beat.follows) tempo_set(i, b->bpm);
    i->swapped = b->holds == HOLDS_SET ? SWAPPED_ALL : SWAPPED_LOOPS;
    i->swapped_step = i->loops.step;
    b->state = reader_byte(&b->reader) == PART_LINES ? BRING_LINES : BRING_NONE;
    says(i, SAYS_LOADED, b->place);
}
