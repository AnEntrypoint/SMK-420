/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

enum { PART_END, PART_NOW, PART_MOMENT, PART_LOOPS, PART_LINES, PART_SOUND, PART_KIT, PART_TEMPO, PART_PHRASE };
enum { STORE_HOLD_MS = 1000, STORE_LEFT_MS = 10000, STORE_TOLD_MS = 1000, STORE_FAILED_MS = 2500, STORE_KNOB_STEP = CLICK_EDGES * TURN_FAST, NOTES_A_BLOCK = 24, NODES_A_BLOCK = 48, LOOP_OLDEST = 4095 };
static const uint8_t STORES[] = {HOLDS_SET, HOLDS_LOOPS, HOLDS_SOUND, HOLDS_KIT, HOLDS_START, HOLDS_NOTHING};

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
static int key_stored(uint32_t key)
{
    uint32_t job = key % JOB_ROOM;
    if (key >= KEY_DRUMS) return key < KEY_LOOPS;
    return job && job < J_IN_SET && job != J_FAMILY && job != J_SOUND && job != J_KIT && job != J_ENERGY && (JOB[job].scope == PER_SOUND || key < JOB_ROOM);
}
static uint32_t kept_of_key(uint32_t key) { uint32_t job = key % JOB_ROOM; return key < KEY_DRUMS && job < J_COUNT ? key - job + KEPT_OF_JOB[job] : key; }
static uint32_t key_of_kept(uint32_t kept) { uint32_t job = kept % JOB_ROOM; return kept < KEY_DRUMS && job < KEPT_COUNT ? kept - job + JOB_OF_KEPT[job] : kept; }
static int16_t *set_at(set_t *s, uint32_t key) { return key < KEY_DRUMS ? &s->value[key / JOB_ROOM][key % JOB_ROOM] : &s->drum[(key - KEY_DRUMS) / CONTROL_COUNT][(key - KEY_DRUMS) % CONTROL_COUNT]; }

static void put_words(writer_t *w, const set_t *s, const set_t *plain, uint32_t from, uint32_t to)
{
    uint32_t next = from;
    for (uint32_t kept = from; kept < to; kept++) {
        uint32_t key = key_of_kept(kept);
        if (!key_stored(key) || *set_at((set_t *)(uintptr_t)s, key) == *set_at((set_t *)(uintptr_t)plain, key)) continue;
        put_number(w, kept - next + 1u);
        put_two(w, (uint32_t)*set_at((set_t *)(uintptr_t)s, key));
        next = kept + 1u;
    }
    put_number(w, 0);
}

static void take_words(reader_t *r, set_t *s, uint32_t from, uint32_t to)
{
    for (uint32_t next = from, skip; !r->over && (skip = take_number(r)) != 0u && skip <= to - next;) {
        uint32_t kept = next + skip - 1u, key = key_of_kept(kept);
        int32_t value = value_fit((int16_t)take_two(r));
        if (key_stored(key)) *set_at(s, key) = (int16_t)value;
        next = kept + 1u;
    }
}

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

static void put_choice(writer_t *w, const set_t *s)
{
    choice_t37 c = set_choice(s);
    put_two(w, c.kit);
    for (uint32_t n = 0; n < SOUND_DRUMS; n++) put_two(w, c.sound[n]);
}

static uint32_t take_choice(reader_t *r, choice_t37 *c)
{
    uint32_t lost = 0;
    c->kit = (uint16_t)kit_or_first(take_two(r), &lost);
    for (uint32_t n = 0; n < SOUND_DRUMS; n++) c->sound[n] = (uint16_t)sound_or_first(n, take_two(r), &lost);
    return lost;
}

static void set_plain(set_t *plain, const set_t *of)
{
    choice_t37 c = set_choice(of);
    set_chosen(plain, &c);
}

static void put_set(writer_t *w, const set_t *s, set_t *plain)
{
    set_plain(plain, s);
    int touched = memcmp(s, plain, SET_TELLS) != 0;
    put_choice(w, s);
    writer_byte(w, (uint32_t)touched);
    if (!touched) return;
    put_words(w, s, plain, 0, KEY_LOOPS);
    put_two(w, s->playing);
    for (uint32_t n = 0; n < LEVELS; n++) writer_byte(w, s->level[n]);
    for (uint32_t n = 0; n < SOUND_COUNT; n++) { writer_byte(w, s->chord[n]); writer_byte(w, s->moves[n]); writer_byte(w, s->wave[n]); }
    const uint8_t rest[7] = {s->arps, s->chords, s->repeats, s->scales, s->root, s->sound, s->used};
    for (uint32_t n = 0; n < sizeof rest; n++) writer_byte(w, rest[n]);
    put_sung(w, s);
}

static uint32_t take_set(reader_t *r, set_t *s)
{
    choice_t37 c;
    uint32_t lost = take_choice(r, &c), n;
    set_chosen(s, &c);
    if (!reader_byte(r)) return lost;
    take_words(r, s, 0, KEY_LOOPS);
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
    s->used = (uint8_t)reader_byte(r) & 1u;
    take_sung(r, s);
    return lost;
}

static int32_t speed_value(int32_t speed) { return place_value(J_LOOP_SPEED, (uint32_t)(speed < -2 ? 0 : speed > 2 ? 4 : speed + 2)); }

static void put_loops(writer_t *w, const instrument_t *i)
{
    static const loop_t PLAIN = LOOP_PLAIN;
    const loops_t *l = &i->loops;
    writer_byte(w, l->any_beat);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t now = loop_unheld(l->loop[pad]);
        loop_t kept = loop_unheld(loop_wanted(l, pad));
        const loop_t *p = &kept;
        kept.origin = now.origin;
        kept.state = now.state;
        if (!loop_full(p) || p->chain == NO_CHAIN || !p->copied) continue;
        uint32_t period = loop_ticks(p, loop_period(p)), ahead = (p->origin - l->top) % period, at = 0;
        if ((int32_t)(p->origin - l->top) < 0) ahead = (period - (l->top - p->origin) % period) % period;
        writer_byte(w, pad + 1u);
        put_two(w, p->content);
        put_two(w, p->copied);
        put_two(w, p->room);
        writer_byte(w, p->state == LOOP_PLAYING);
        put_two(w, (uint16_t)(l->step - p->born) > LOOP_OLDEST ? (uint32_t)LOOP_OLDEST : (uint16_t)(l->step - p->born));
        for (uint32_t own = 0; own < OWN_COUNT; own++) {
            int32_t value = p->own[own];
            for (const line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && e->key == own_key(pad, own)) value = e->before;
            if (own == OWN_SPEED) value = speed_value(p->speed);
            if (value == PLAIN.own[own] || (own == OWN_SPEED && !p->speed)) continue;
            writer_byte(w, own + 1u);
            put_two(w, (uint32_t)value);
        }
        writer_byte(w, 0);
        put_number(w, ahead);
        uint32_t inside = 0;
        for (uint32_t n = l->chain[p->chain].head; n != NO_NOTE && inside < l->chain[p->chain].count && l->note[n].at < p->content; n = l->note[n].next) inside++;
        put_number(w, inside);
        for (uint32_t n = l->chain[p->chain].head; inside; n = l->note[n].next, inside--) {
            const note_t *e = &l->note[n];
            put_number(w, e->at - at);
            put_number(w, e->length);
            writer_byte(w, e->note | (e->by_hand & BY_GATE ? GATED : 0u));
            writer_byte(w, e->velocity);
            writer_byte(w, e->part);
            at = e->at;
        }
    }
    writer_byte(w, 0);
}

enum { STORED_KEPT = 32, STORED_ASLEEP = 64 };

static void put_line(writer_t *w, const lines_t *l, const line_t *e)
{
    int32_t value = 0;
    uint32_t n = e->head, at = 0, span = e->span ? e->span : 1u;
    put_number(w, span);
    put_two(w, e->from);
    put_two(w, e->at);
    writer_byte(w, e->full);
    for (uint32_t left = e->nodes; left; left--) {
        const node_t here = l->node[n % LINE_NODES];
        int32_t by = here.value - value;
        put_number(w, (here.at + span - at) % span);
        put_number(w, by < 0 ? (uint32_t)-by << 1 | 1u : (uint32_t)by << 1);
        value = here.value;
        at = here.at;
        n = here.next;
    }
}

static void put_lines(writer_t *w, const instrument_t *i, int moments)
{
    const lines_t *l = &i->lines;
    for (const line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        uint32_t kept = moments && line_kept(e) && loop_full(&i->loops.loop[e->pad]) && i->loops.loop[e->pad].born == e->loop_born ? e->kept : 0u;
        if (e->taking || (e->state != LINE_ON && !(e->state == LINE_ASLEEP && kept))) continue;
        writer_byte(w, (e->pad + 1u) | (kept ? STORED_KEPT : 0u) | (e->state == LINE_ASLEEP ? STORED_ASLEEP : 0u));
        if (kept) put_two(w, kept);
        put_two(w, kept_of_key(e->key));
        put_two(w, (uint32_t)e->before);
        put_two(w, (uint32_t)e->live);
        put_number(w, e->nodes);
        if (!e->nodes) continue;
        put_line(w, l, e);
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
        writer_byte(w, s);
        put_two(w, (uint32_t)i->now.value[s][J_SOUND]);
        set_plain(&i->coming, &i->now);
        put_words(w, &i->now, &i->coming, s * JOB_ROOM, (s + 1u) * JOB_ROOM);
        writer_byte(w, i->now.moves[s]);
        writer_byte(w, i->now.wave[s]);
        writer_byte(w, i->now.chord[s]);
    }
    if (holds == HOLDS_KIT) {
        writer_byte(w, PART_KIT);
        put_two(w, (uint32_t)i->now.value[0][J_KIT]);
        set_plain(&i->coming, &i->now);
        put_words(w, &i->now, &i->coming, KEY_DRUMS, KEY_LOOPS);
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
        put_loops(w, i);
        writer_byte(w, PART_LINES);
        put_lines(w, i, holds == HOLDS_SET);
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

static int store_offers(const instrument_t *i) { return i->store.state == STORE_OPEN && !something_sounds(i) && i->bring.state == BRING_NONE && (STORES[i->store.what] == HOLDS_NOTHING ? i->places.place[i->store.place].holds != 0 && i->store.place : i->store.place || STORES[i->store.what] == HOLDS_START); }

static void store_looks(instrument_t *i)
{
    uint32_t empties = STORES[i->store.what] == HOLDS_NOTHING;
    i->store.place = 0;
    for (uint32_t p = PLACE_LAST; p && STORES[i->store.what] != HOLDS_START; p--) if ((i->places.place[p].holds != 0) == empties) i->store.place = (uint8_t)p;
}

static int store_empties(const instrument_t *i) { return STORES[i->store.what] == HOLDS_NOTHING || (STORES[i->store.what] == HOLDS_START && i->store.place); }

static void store_closes(instrument_t *i) { i->store.state = STORE_CLOSED; i->store.both_ms = i->store.empties_ms = 0; i->revision++; }

SND_RARE static void store_opens(instrument_t *i)
{
    i->store.state = STORE_OPEN;
    i->store.what = i->store.full = i->store.wants = i->store.frees = 0;
    i->store.weighed = i->revision;
    store_looks(i);
    i->store.touched_ms = i->ms;
    i->revision++;
}

static void store_goes(instrument_t *i) { levels_out(i, &i->now); i->store.state = STORE_WRITES; i->revision++; }

SND_RARE static int store_button(instrument_t *i, uint32_t button, int down)
{
    if (button == OCTAVE_UP && !down) i->store.empties_ms = 0;
    if (i->store.state != STORE_OPEN || (button != OCTAVE_DOWN && button != OCTAVE_UP) || !down) return 0;
    if (button == OCTAVE_DOWN) { store_closes(i); says(i, SAYS_DROPPED, NOBODY); return 1; }
    if (mc_side(i) && mc_there(i)) { link_tap(&i->link, MC, MC_SAVE); store_closes(i); return 1; }
    if (store_offers(i) && store_empties(i)) { i->store.empties_ms = i->ms ? i->ms : 1u; i->revision++; }
    else if (store_offers(i)) store_goes(i);
    i->store.touched_ms = i->ms;
    return 1;
}

SND_RARE static int store_knob(instrument_t *i, uint32_t knob, int32_t by)
{
    if (i->store.state != STORE_OPEN || (knob != K1 && knob != K8)) return 0;
    i->store.empties_ms = 0;
    i->store.touched_ms = i->ms;
    int32_t steps = clicks_of(i, knob, J_COUNT, by);
    if (!steps) return 1;
    if (by < 0) steps = -steps;
    uint32_t was = STORES[i->store.what];
    int start = was == HOLDS_START;
    uint8_t *there = knob == K1 ? &i->store.what : &i->store.place;
    int32_t lowest = knob == K1 || start || !i->store.place ? 0 : 1, most = knob == K1 ? (int32_t)sizeof STORES - 1 : start ? 1 : PLACE_LAST, to = *there + steps;
    *there = (uint8_t)(to < lowest ? lowest : to > most ? most : to);
    uint32_t is = STORES[i->store.what];
    if (knob == K1 && (start != (is == HOLDS_START) || (was == HOLDS_NOTHING) != (is == HOLDS_NOTHING))) store_looks(i);
    i->revision++;
    return 1;
}

SND_RARE static void store_waits(instrument_t *i)
{
    store_t *s = &i->store;
    if (s->empties_ms && !store_offers(i)) s->empties_ms = 0;
    if (s->empties_ms && i->ms - s->empties_ms >= STORE_HOLD_MS) { s->empties_ms = 0; store_goes(i); return; }
    if ((s->state == STORE_DONE || s->state == STORE_FAILED) && !s->told) { s->told = 1; s->touched_ms = i->ms; }
    if (s->state == STORE_OPEN && i->ms - s->touched_ms >= STORE_LEFT_MS) { store_closes(i); says(i, SAYS_DROPPED, NOBODY); }
    if ((s->state == STORE_DONE && i->ms - s->touched_ms >= STORE_TOLD_MS) || (s->state == STORE_FAILED && i->ms - s->touched_ms >= STORE_FAILED_MS)) store_closes(i);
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
    store_waits(i);
}

static void store_tells(const instrument_t *i, uint8_t tells[4])
{
    uint32_t tempo = i->beat.bpm / 100u;
    tells[0] = 0;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) tells[0] = (uint8_t)(tells[0] + loop_full(&i->loops.loop[p]));
    if (STORES[i->store.what] == HOLDS_SOUND) { tells[0] = i->now.sound; }
    uint32_t number = STORES[i->store.what] == HOLDS_SOUND ? (uint32_t)i->now.value[i->now.sound][J_SOUND] : (uint32_t)i->now.value[0][J_KIT];
    tells[1] = (uint8_t)snd_base_of(number);
    tells[2] = (uint8_t)tempo;
    tells[3] = (uint8_t)(tempo >> 8 | snd_version_of(number) << 4);
}

static void store_weighs(instrument_t *i, writer_t *w)
{
    uint32_t holds = STORES[i->store.what], place = holds == HOLDS_START ? (uint32_t)PLACE_START : i->store.place;
    if (i->store.state != STORE_OPEN || i->bring.state != BRING_NONE) return;
    uint32_t revision = *(volatile uint32_t *)&i->revision;
    if (something_sounds(i) || i->store.weighed == revision) return;
    __asm__ volatile("" ::: "memory");
    int nothing = store_empties(i);
    uint32_t wants = nothing ? 0u : places_want(&i->places, w, place, store_says, i);
    uint32_t kept = nothing ? 0u : wants - w->parts;
    i->store.wants = nothing ? 0 : w->parts;
    i->store.frees = (uint8_t)(nothing || w->frees < kept ? 0u : w->frees - kept);
    i->store.weighed = revision;
    i->store.full = i->store.wants > i->store.frees;
}

static void store_writes(instrument_t *i, const flash_t *f, writer_t *w)
{
    uint32_t holds = STORES[i->store.what], place = holds == HOLDS_START ? (uint32_t)PLACE_START : i->store.place;
    uint8_t tells[4];
    store_tells(i, tells);
    uint32_t done = !f ? PUT_FAILED : holds == HOLDS_NOTHING ? places_empty(&i->places, f, place) : holds == HOLDS_START && i->store.place ? places_empty(&i->places, f, PLACE_START) : places_put(&i->places, f, w, place, holds, tells, store_says, i);
    i->store.full = done == PUT_FULL;
    i->store.told = 0;
    __asm__ volatile("" ::: "memory");
    i->store.state = done == PUT_DONE ? STORE_DONE : STORE_FAILED;
}

SND_RARE static void bring_asks(instrument_t *i, uint32_t place)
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
    i->bring.lost = 0;
    for (uint32_t part; !r->over && (part = reader_byte(r)) != PART_END;) {
        if (part == PART_TEMPO) i->bring.bpm = take_number(r);
        else if (part == PART_NOW) { i->bring.lost |= (uint8_t)take_set(r, &i->coming); memset(i->aside, 0, sizeof i->aside); memset(&i->phrase_aside, 0, sizeof i->phrase_aside); }
        else if (part == PART_MOMENT) { uint32_t m = reader_byte(r); if (m >= MOMENTS) break; i->bring.lost |= (uint8_t)take_set(r, &i->aside[m]); }
        else if (part == PART_SOUND) {
            uint32_t kind = reader_byte(r) % SOUND_DRUMS, lost = 0;
            i->bring.kind = (uint8_t)kind;
            set_make(&i->coming, 0);
            for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) i->coming.value[0][j] = i->coming.value[kind][j];
            i->coming.value[0][J_SOUND] = (int16_t)sound_or_first(kind, take_two(r), &lost);
            i->bring.lost |= (uint8_t)lost;
            set_inside(&i->coming, 0);
            take_words(r, &i->coming, 0, JOB_ROOM);
            uint32_t moves = reader_byte(r), wave = reader_byte(r);
            i->coming.moves[0] = (uint8_t)(moves > SND_MOVED ? SND_MOVED : moves);
            i->coming.wave[0] = (uint8_t)(wave > SND_WAVES ? SND_WAVES : wave);
            i->coming.chord[0] = (uint8_t)(reader_byte(r) % CHORDS);
        } else if (part == PART_KIT) {
            uint32_t lost = 0;
            choice_t37 c = set_choice(&i->moment[0]);
            c.kit = (uint16_t)kit_or_first(take_two(r), &lost);
            i->bring.lost |= (uint8_t)lost;
            set_chosen(&i->coming, &c);
            take_words(r, &i->coming, KEY_DRUMS, KEY_LOOPS);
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
            *p = LOOP_NEW;
            p->content = (uint16_t)take_two(r);
            p->copied = (uint16_t)take_two(r);
            p->room = (uint16_t)take_two(r);
            p->state = reader_byte(r) ? LOOP_PLAYING : LOOP_MUTED;
            p->born = (uint16_t)take_two(r);
            for (uint32_t own; !r->over && (own = reader_byte(r)) != 0u;) { int32_t value = value_fit((int16_t)take_two(r)); if (own <= OWN_COUNT) p->own[own - 1u] = (int16_t)value; }
            p->speed = (int8_t)((int32_t)job_place(J_LOOP_SPEED, p->own[OWN_SPEED]) - 2);
            p->origin = take_number(r);
            b->notes = (uint16_t)take_number(r);
            b->tail = NO_NOTE;
            b->at = 0;
            if (p->content < SHORTEST || p->content > LONGEST || p->copied < SHORTEST || p->copied > LONGEST || p->room > LONGEST || b->notes > NOTE_COUNT || r->over) return -1;
            if ((uint32_t)p->copied + p->room > LONGEST) p->room = (uint16_t)(LONGEST - p->copied);
            for (uint32_t own = 0; own < OWN_COUNT; own++) loop_derives(p, own);
            uint32_t chain = chain_new(l);
            if (chain == NO_CHAIN) return -1;
            p->chain = (uint8_t)chain;
            b->pads |= (uint16_t)(1u << b->pad);
            continue;
        }
        b->at += take_number(r);
        uint32_t length = take_number(r), note = reader_byte(r), velocity = reader_byte(r), part = reader_byte(r);
        if (r->over) return -1;
        b->notes--;
        if (b->at >= p->content || length >= OPEN || part > KO_PART) continue;
        uint32_t n = note_new(l);
        if (n == NO_NOTE) return -1;
        l->note[n] = (note_t){(uint16_t)b->at, (uint16_t)(length ? length : 1u), NO_NOTE, (uint8_t)(note & 127u), (uint8_t)(velocity & 127u ? velocity & 127u : 1u), (uint8_t)part, (uint8_t)(note & GATED && part == DRUM_PART ? BY_GATE : 0)};
        if (b->tail == NO_NOTE) l->chain[p->chain].head = (uint16_t)n;
        else l->note[b->tail].next = (uint16_t)n;
        l->chain[p->chain].count++;
        l->chain[p->chain].parts |= (uint8_t)(1u << (part & 7u));
        b->tail = (uint16_t)n;
    }
    return 0;
}

static int bring_line(instrument_t *i)
{
    reader_t *r = &i->bring.reader;
    uint32_t first = reader_byte(r), pad = first & 31u, kept = first & STORED_KEPT ? take_two(r) : 0u, key = key_of_kept(take_two(r)), span = 0;
    if (!pad || r->over) return 0;
    line_t come = {.key = (uint16_t)key, .born = i->swapped_step, .pad = (uint8_t)(pad - 1u), .state = LINE_COMING};
    come.before = (int16_t)value_fit((int16_t)take_two(r));
    come.live = come.out = (int16_t)value_fit((int16_t)take_two(r));
    come.kept = (uint16_t)((kept & ((1u << MOMENTS) - 1u)) | (kept && first & STORED_ASLEEP ? KEPT_ASLEEP : 0u));
    uint32_t nodes = take_number(r), right = key_known(key) && pad <= LOOP_COUNT && (kept || !(first & STORED_ASLEEP)) && !(of_loop(key) && (key - KEY_LOOPS) / OWN_ROOM != pad - 1u) && (!nodes || key_repeats(key));
    if (nodes) { span = take_number(r); come.span = (uint16_t)span; come.from = (uint16_t)take_two(r); come.at = (uint16_t)take_two(r); come.full = reader_byte(r) & 1u; }
    if (r->over || nodes > LINE_NODES) return 0;
    if (nodes && (span > LONGEST || span < SHORTEST || nodes > come.span || come.at >= come.span || come.from >= come.span)) right = 0;
    i->bring.line = 0;
    i->bring.nodes = (uint16_t)nodes;
    line_t *slot = right ? lines_slot(&i->lines) : 0;
    if (!slot) return 1;
    come.steps = JOB[job_of_key(key)].places != 0;
    *slot = come;
    slot->head = slot->tail = slot->base = slot->reads = NO_NODE;
    i->bring.line = (uint8_t)(slot - i->lines.line);
    i->bring.nodes = (uint16_t)nodes;
    i->bring.at = 0;
    i->bring.value = 0;
    return 1;
}

static void line_arrives(instrument_t *i, line_t *e)
{
    lines_t *l = &i->lines;
    int asleep = (e->kept & KEPT_ASLEEP) != 0;
    for (const line_t *o = l->line; asleep && o < l->line + LINE_COUNT; o++) if (o != e && o->key == e->key && (o->state == LINE_ON || o->state == LINE_ASLEEP) && line_kept(o) && o->kept & e->kept) e->kept &= (uint16_t)~(o->kept & ~KEPT_ASLEEP);
    if ((!asleep && lines_find(l, e->key)) || !loop_full(&i->loops.loop[e->pad])) { line_drop(l, e); return; }
    e->kept &= (uint16_t)~KEPT_ASLEEP;
    e->loop_born = i->loops.loop[e->pad].born;
    if (asleep) { line_sleeps(e, e->born); return; }
    if (i->bring.holds == HOLDS_LOOPS && e->key < KEY_LOOPS) e->before = (int16_t)value_at(i, e->key);
    e->state = LINE_ON;
    if (!line_runs(e)) value_to(i, e->key, e->live);
}

static void bring_lines(instrument_t *i)
{
    reader_t *r = &i->bring.reader;
    bring_t *b = &i->bring;
    lines_t *l = &i->lines;
    for (uint32_t left = NODES_A_BLOCK; left; left--) {
        if (b->line == NOBODY) {
            if (!bring_line(i)) { lines_stop_coming(i); return; }
            if (!b->nodes) { if (l->line[b->line].state == LINE_COMING) line_arrives(i, &l->line[b->line]); b->line = NOBODY; }
            continue;
        }
        line_t *e = &l->line[b->line];
        uint32_t by_place = take_number(r), by = take_number(r);
        int32_t value = value_fit(by > 2u * VALUE_TOP + 1u ? 0 : b->value + (by & 1u ? -(int32_t)(by >> 1) : (int32_t)(by >> 1)));
        int there = e->state == LINE_COMING, first = there && !line_runs(e);
        if (r->over || by_place >= LONGEST) { lines_stop_coming(i); return; }
        b->at = first ? 0u : b->at + by_place;
        if (there && by_place < e->span && b->at <= e->span + (first ? 0u : line_since(e, e->from, l->node[e->head].at)) && !line_adds(l, e, first ? by_place : (l->node[e->tail].at + by_place) % e->span, value)) { line_drop(l, e); there = 0; }
        b->value = (int16_t)value;
        if (--b->nodes) continue;
        if (there) { e->base = NO_NODE; line_arrives(i, e); }
        b->line = NOBODY;
    }
}

static void lines_aside(instrument_t *i, int brings)
{
    for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) {
        if (e->state != LINE_ASLEEP && e->state != LINE_ON) continue;
        if (brings == ((e->kept & KEPT_ASIDE) != 0)) line_drop(&i->lines, e);
        else e->kept ^= KEPT_ASIDE;
    }
}

static void moments_swap(instrument_t *i) { for (uint32_t m = 0; m < MOMENTS; m++) sets_change_places(&i->moment[m], &i->aside[m]); }

static loop_t bring_placed(const instrument_t *i, uint32_t pad, uint32_t now)
{
    loop_t p = i->bring.loop[pad];
    uint32_t period = loop_ticks(&p, loop_period(&p)), from = i->loops.top + p.origin % period;
    p.origin = now - ((int32_t)(now - from) >= 0 ? (now - from) % period : (period - (from - now) % period) % period);
    return p;
}

static void bring_places(instrument_t *i, uint32_t n)
{
    bring_t *b = &i->bring;
    uint32_t now = instrument_tick(i);
    if (n < MOMENTS && b->holds == HOLDS_SET) sets_change_places(&i->moment[n], &i->aside[n]);
    if (!(b->pads >> n & 1u)) return;
    loop_t p = bring_placed(i, n, now);
    b->before[n] = cursor_before(&i->loops, &p, now);
}

SND_RARE static void bring_loops_in(instrument_t *i)
{
    loops_t *l = &i->loops;
    uint32_t now = instrument_tick(i);
    int silent = !plays(i);
    loops_overdub_end(l, now);
    loops_throw(l, now);
    l->step++;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        if (loop_full(&l->loop[pad])) back_keep(l, pad, 0);
        else if (i->bring.pads >> pad & 1u) { l->loop[pad] = LOOP_NEW; back_keep(l, pad, 0); }
        if (!(i->bring.pads >> pad & 1u)) { loop_empty(l, pad, now); continue; }
        loop_t p = bring_placed(i, pad, now);
        p.born = (uint16_t)(l->step - (p.born > LOOP_OLDEST ? (uint32_t)LOOP_OLDEST : p.born));
        loop_put(l, pad, p, now);
        l->cursor[pad] = i->bring.before[pad];
        chain_drop(l, p.chain);
    }
    i->bring.pads = 0;
    if (silent) l->stopped = 1;
}

SND_RARE static void bring_run(instrument_t *i)
{
    bring_t *b = &i->bring;
    if (b->state == BRING_LINES) { bring_lines(i); return; }
    if (b->state == BRING_READY) {
        i->revision++;
        if (b->holds == HOLDS_SOUND || b->holds == HOLDS_KIT) {
            choice_keeps(i);
            if (b->holds == HOLDS_KIT) {
                set_kit_to(&i->now, (uint32_t)i->coming.value[0][J_KIT]);
                i->now.value[0][J_GATE_PUMP] = (int16_t)set_base(&i->now, 0, J_GATE_PUMP);
                memcpy(i->now.drum, i->coming.drum, sizeof i->now.drum);
                memcpy(i->now.sung, i->coming.sung, sizeof i->now.sung);
                memcpy(i->now.sung_note, i->coming.sung_note, sizeof i->now.sung_note);
                lines_rest_anew(i, KEY_DRUMS, KEY_LOOPS, 0);
            } else {
                uint32_t s = b->kind;
                for (uint32_t j = 0; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) i->now.value[s][j] = i->coming.value[0][j];
                i->now.moves[s] = i->coming.moves[0];
                i->now.wave[s] = i->coming.wave[0];
                i->now.chord[s] = i->coming.chord[0];
                i->now.sound = i->route.sound = (uint8_t)s;
                lines_rest_anew(i, s * JOB_ROOM, (s + 1u) * JOB_ROOM, 0);
            }
            instrument_everything(i);
            b->state = BRING_NONE;
            says(i, b->lost ? SAYS_SOUND_GONE : SAYS_LOADED, b->place);
            return;
        }
        b->pads = b->notes = 0;
        b->line = NOBODY;
        i->bring.any_beat = (uint8_t)reader_byte(&b->reader);
        b->state = BRING_LOOPS;
        return;
    }
    if (b->state == BRING_LOOPS) {
        int built = bring_builds(i);
        i->revision++;
        if (!built) return;
        if (built < 0) { bring_drops(i); b->state = BRING_NONE; says(i, SAYS_FULL, NOBODY); return; }
        b->at = 0;
        b->state = BRING_PLACES;
        return;
    }
    if (b->state != BRING_PLACES) return;
    if (b->at < LOOP_COUNT) { bring_places(i, b->at++); return; }
    i->revision++;
    bring_loops_in(i);
    i->loops.any_beat = b->any_beat & 1u;
    lines_leave(i, i->loops.step, KEY_LOOPS);
    for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON) line_sleeps(e, i->loops.step);
    loops_settle(i, i->loops.step, 0, 0);
    levels_out(i, &i->now);
    lines_aside(i, 1);
    if (b->holds == HOLDS_SET) {
        int16_t light = i->now.value[0][J_LIGHT], output = i->now.value[0][J_OUTPUT], page = i->now.value[0][J_FAMILY];
        i->was = i->now;
        i->now = i->coming;
        i->now.value[0][J_LIGHT] = light;
        i->now.value[0][J_OUTPUT] = output;
        i->now.value[0][J_FAMILY] = page;
        phrases_swap(i);
        macros_aside(i);
        i->route.sound = i->now.sound;
        instrument_everything(i);
    } else i->was = i->now;
    if (b->bpm && !i->beat.follows) tempo_set(i, b->bpm);
    i->swapped = b->holds == HOLDS_SET ? SWAPPED_ALL : SWAPPED_LOOPS;
    i->swapped_step = i->loops.step;
    b->state = reader_byte(&b->reader) == PART_LINES ? BRING_LINES : BRING_NONE;
    says(i, b->lost ? SAYS_SOUND_GONE : SAYS_LOADED, b->place);
}
