/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../controls/instrument.h"
#include "store_stub.h"
#include "lines_sound.h"
#if __has_include("../../controls/phrase.h")
#define PHRASES 1
#else
#define PHRASES 0
#endif
#ifndef PAST
#define PAST ""
#endif
#ifndef HANDS
#define HANDS 0
#endif
#ifndef HOLDING
#define HOLDING 0
#endif
#ifndef MOVING
#define MOVING 0
#endif
#ifndef WHOLE
#define WHOLE 0
#endif
#ifndef ONE_FIELD
#define ONE_FIELD 0
#endif
#ifndef LEGAL
#define LEGAL 0
#endif
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "STORE: %s, line %d\n", what, __LINE__); abort(); } } while (0)
#define KNOWN(letter, what, ok) do { if (!(ok) && !WHOLE) { if (looks_past(letter)) { set_aside = 1; return; } fprintf(stderr, "STORE: [%c] %s, line %d\n", letter, what, __LINE__); abort(); } } while (0)
#define KNOWN0(letter, what, ok) do { if (!(ok) && !WHOLE) { if (looks_past(letter)) return 0; fprintf(stderr, "STORE: [%c] %s, line %d\n", letter, what, __LINE__); abort(); } } while (0)
static uint32_t fields, field_at, field_to, field_in_moves;
static int32_t field_by;
static uint32_t field(uint32_t v) { return ONE_FIELD && fields++ == field_at ? field_by ? v + (uint32_t)field_by : field_to : v; }
#define say_byte(v) (say_byte)(field(v))
#define say_two(v) (say_two)(field(v))
#define say_number(v) (say_number)(field(v))
#include "stored_form.h"
enum { PLACE = 1, HELD_KEY = 25, SMALL = 32, LARGE = 512, MOST_NOTES = 1400, MOST_TURNS = 12000, SHORTEST_SHARE = 32, LONGEST_SHARE = 2048, SWING_MOST = 120, QUANTISE_MOST = 128 };

static instrument_t in, in_playing;
static snd_rig_t rig, rig_playing;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static float left[SND_BLOCK], right[SND_BLOCK];
static uint32_t frames, turns, playing_frames;
static uint8_t ko[128], status, data[2], have;
static const uint8_t *from_fuzzer, *fuzzer_end;

static int set_aside;
static uint8_t buttons[BUTTON_COUNT], keys[KEY_COUNT], pads[PAD_COUNT];
static int looks_past(int letter) { const char *past = getenv("STORE_PAST"); return strchr(PAST, letter) || past && strchr(past, letter); }

static uint32_t next(void) { return from_fuzzer < fuzzer_end ? *from_fuzzer++ : 0u; }
static uint32_t next_two(void) { uint32_t low = next(); return low | next() << 8; }

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)ports; (void)tick;
    if (byte >= 0xF8u) return;
    if (byte & 0x80u) { MUST("a message is whole", !have); status = byte; return; }
    data[have++] = byte;
    if (have < 2u) return;
    have = 0;
    if ((status & 0xF0u) == 0x90u && data[1]) ko[data[0]] = 1;
    else if ((status & 0xE0u) == 0x80u) ko[data[0]] = 0;
    else if ((status & 0xF0u) == 0xB0u && data[0] == 123u) memset(ko, 0, sizeof ko);
}

static void lines_right(int free_too)
{
    if (WHOLE) return;
    const char *wrong = lines_are_sound(&in.lines, free_too);
    if (wrong && getenv("AUDIT_TALKS")) for (uint32_t n = 0; n < LINE_COUNT; n++) if (in.lines.line[n].state != LINE_FREE) line_talks(&in.lines, &in.lines.line[n]);
    if (wrong) { fprintf(stderr, "STORE: %s\n", wrong); abort(); }
}

static void turn(uint32_t n)
{
#if HANDS
    static writer_t writer;
    in.link.up = 1;
    in.link.room[0] = 64;
    in.link.r = in.link.w;
    if (in.store.state == STORE_WRITES) store_writes(&in, HOLDING ? &STUB_FLASH : 0, &writer);
#endif
    frames += n;
    instrument_run(&in, (uint32_t)((uint64_t)frames * 17u / 750u), n);
    if (in.bring.state == BRING_ASKED) bring_reads(&in, &STUB_FLASH);
    lines_right(0);
    if (turns++ % 32u) return;
    snd_rig_block(&rig, left, right, SND_BLOCK);
    for (uint32_t k = 0; k < SND_BLOCK; k++) MUST("sound is a number", isfinite(left[k]) && isfinite(right[k]));
}
static void ticks(uint32_t n)
{
    uint32_t until = instrument_tick(&in) + n;
    for (uint32_t most = MOST_TURNS; (int32_t)(instrument_tick(&in) - until) < 0; most--) { MUST("time goes on", most); turn(LARGE); }
}

static void one_take(uint32_t pad, uint32_t key)
{
    instrument_pad(&in, pad, 100);
    ticks(40);
    instrument_pad(&in, pad, 0);
    for (uint32_t n = 0; n < 4u; n++) { instrument_key(&in, key + n, 100); ticks(300); instrument_key(&in, key + n, 0); ticks(660); }
    instrument_pad(&in, pad, 100);
    ticks(40);
    instrument_pad(&in, pad, 0);
}

#if MOVING
static void sixteen(void)
{
    loops_t *l = &in.loops;
    for (uint32_t pad = 3; pad < LOOP_COUNT; pad++) {
        uint32_t length = (uint32_t)SHORTEST << (pad - 3u) % 9u, from = instrument_tick(&in) - length;
        MUST("sixteen loops", loops_record(l, pad, from, 0));
        for (uint32_t n = 0; n < 4u; n++) (void)chain_add(l, l->loop[pad].chain, (note_t){(uint16_t)(length / 4u * n), 60, 0, (uint8_t)(pad % 5u == DRUM_PART ? n : 40u + pad + n), 100, (uint8_t)(pad % 5u), 0});
        MUST("a loop of its length", loops_finish(l, from + length, 0) == length);
    }
    ticks(480);
}
#endif
static void start_playing(void)
{
    static int up;
    if (!up) {
        snd_rig_start(&rig, tape, sizeof tape, room);
        instrument_begin(&in, &rig, sent, 0);
        one_take(0, 20);
        one_take(1, 0);
        in.route.out = 1;
        one_take(2, 0);
        MUST("three loops play", loop_sounds(&in.loops.loop[0]) && loop_sounds(&in.loops.loop[1]) && loop_sounds(&in.loops.loop[2]));
        instrument_key(&in, HELD_KEY, 100);
#if MOVING
        sixteen();
#endif
        in_playing = in;
        rig_playing = rig;
        playing_frames = frames;
        up = 1;
    }
    in = in_playing;
    rig = rig_playing;
    frames = playing_frames;
    turns = have = 0;
    memset(ko, 0, sizeof ko);
    for (uint32_t s = 0; s < in.loops.soundings; s++) if (in.loops.sounding[s].part == KO_PART) ko[in.loops.sounding[s].note] = 1;
}

static uint32_t sum_of(uint32_t sum, uint32_t v) { return (sum ^ v) * 16777619u; }
static uint32_t wanted_sum[LOOP_COUNT], kind_said, shorter, say_sung_too, said_sound;
#if PHRASES
static phrase_t wanted_phrase;
static uint8_t wanted_sung[KIT_DRUMS], wanted_sung_note[KIT_DRUMS];

static void phrase_right(const phrase_t *p)
{
    MUST("a phrase that can be", p->count <= PHRASE_NOTES && p->sound < SOUND_DRUMS);
    for (uint32_t n = 0; n < p->count; n++) MUST("a note of a phrase that can be", p->note[n].note < 128u && p->note[n].velocity < 128u && p->note[n].length);
}
static void sung_right(const set_t *s) { for (uint32_t d = 0; d < KIT_DRUMS; d++) MUST("a sound for a drum that can be", s->sung[d] <= SOUND_DRUMS && s->sung_note[d] < 128u); }
static int phrase_same(const phrase_t *a, const phrase_t *b)
{
    if (a->count != b->count || (a->count && a->sound != b->sound)) return 0;
    for (uint32_t n = 0; n < a->count; n++) if (a->note[n].at != b->note[n].at || a->note[n].length != b->note[n].length || a->note[n].note != b->note[n].note || a->note[n].velocity != b->note[n].velocity) return 0;
    return 1;
}
#endif

static void in_range(void)
{
    const loops_t *l = &in.loops;
    uint32_t notes = 0, spare = 0, owners[CHAIN_COUNT] = {0};
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &l->loop[pad];
        if (p->chain != NO_CHAIN) { MUST("chain", p->chain < CHAIN_COUNT); owners[p->chain]++; }
        if (!loop_full(p)) continue;
        MUST("length of a loop", p->content >= SHORTEST && p->content <= LONGEST && p->copied && p->copied <= LONGEST);
        KNOWN('r', "a round fits in sixteen bars", loop_period(p) <= LONGEST);
        KNOWN('f', "speed", p->speed >= (in.half_double ? -3 : -2) && p->speed <= (in.half_double ? 3 : 2));
        MUST("transpose",  p->transpose >= -24 && p->transpose <= 24);
        KNOWN('q', "quantise", p->quantise <= QUANTISE_MOST || p->quantise == NATURAL);
        KNOWN('s', "swing", p->swing <= SWING_MOST);
        KNOWN('l', "note length", p->note_length >= SHORTEST_SHARE && p->note_length <= LONGEST_SHARE);
    }
    for (uint32_t b = 0; b < l->backs; b++) if (l->back[b].loop.chain != NO_CHAIN) owners[l->back[b].loop.chain]++;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (in.bring.state != BRING_NONE && in.bring.pads >> pad & 1u) owners[in.bring.loop[pad].chain]++;
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) {
        MUST("no chain is lost", l->chain[c].owners == owners[c]);
        if (!owners[c]) continue;
        uint32_t n = 0, last = 0;
        for (uint32_t k = l->chain[c].head; k != NO_NOTE; k = l->note[k].next, n++) {
            MUST("a chain ends", k < NOTE_COUNT && n < NOTE_COUNT);
            const note_t *e = &l->note[k];
            KNOWN('o', "notes in order", e->at >= last);
            KNOWN('z', "a note has a length", e->length);
            MUST("a note that can be", e->note < 128u && e->velocity && e->velocity < 128u && e->part <= KO_PART);
            last = e->at;
        }
        MUST("count of notes", n == l->chain[c].count);
        notes += n;
    }
    for (uint32_t k = l->free; k != NO_NOTE; k = l->note[k].next) MUST("the free notes end", ++spare <= NOTE_COUNT);
    MUST("no note is lost", spare + notes == NOTE_COUNT && l->notes_used == notes);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&l->loop[pad])) for (uint32_t k = l->chain[l->loop[pad].chain].head; k != NO_NOTE; k = l->note[k].next) KNOWN('N', "a note lies inside its loop", l->note[k].at < l->loop[pad].content);
    lines_right(1);
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &in.lines.line[n];
        if ((e->state != LINE_ON && !(e->state == LINE_ASLEEP && line_kept(e))) || e->taking) continue;
        if (getenv("AUDIT_TALKS") && !line_can_be_read(&in.lines, e)) line_talks(&in.lines, e);
        KNOWN('m', "a move that is stored is one the reader takes", line_can_be_read(&in.lines, e));
        if (e->state == LINE_ON) MUST("a move belongs to a loop that is there", loop_full(&l->loop[e->pad]));
    }
    for (uint32_t key = 0; key < KEY_LOOPS; key++) if (key_stored(key)) KNOWN('i', "a value that can be", *set_at(&in.now, key) >= 0 && *set_at(&in.now, key) <= VALUE_TOP);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) for (uint32_t own = 0; own < OWN_COUNT; own++) KNOWN('i', "a value of a loop that can be", l->loop[pad].own[own] >= 0 && l->loop[pad].own[own] <= VALUE_TOP);
#if PHRASES
    phrase_right(&in.phrase);
    phrase_right(&in.phrase_aside);
    sung_right(&in.now);
    sung_right(&in.was);
    for (uint32_t m = 0; m < MOMENTS; m++) { sung_right(&in.moment[m]); sung_right(&in.aside[m]); }
#endif
    MUST("a sound that can be", in.now.sound < SOUND_DRUMS && in.now.root < 12u);
}

static uint32_t some_two(void)
{
    static const uint16_t EDGE[] = {0, 1, 239, 240, 241, 3840, 4096, 61440, 61441, 65534, 65535};
    uint32_t which = next();
    return which < sizeof EDGE / sizeof *EDGE ? EDGE[which] : next_two();
}

#if PHRASES
static void say_sung(int now)
{
    if (say_sung_too) for (uint32_t n = 1u + next() % 6u; n; n--) {
        uint32_t d = LEGAL ? next() % KIT_DRUMS : next() % (KIT_DRUMS + 3u), sound = LEGAL ? 1u + next() % SOUND_DRUMS : next() % 8u, note = LEGAL ? next() & 127u : next();
        say_byte(d + 1u); say_byte(sound); say_byte(note);
        if (LEGAL && now) { wanted_sung[d] = (uint8_t)sound; wanted_sung_note[d] = (uint8_t)note; }
    }
    say_byte(0);
}
static void say_phrase(void)
{
    uint32_t many = next(), count = many < 200u ? 1u + many % 9u : many < 240u ? PHRASE_NOTES : LEGAL ? 1u : many, at = 0, sound = next();
    sound = sound & 1u ? said_sound : LEGAL ? (sound >> 1) % SOUND_DRUMS : sound >> 1;
    say_byte(PART_PHRASE); say_byte(sound); say_byte(count);
    memset(&wanted_phrase, 0, sizeof wanted_phrase);
    wanted_phrase.sound = (uint8_t)sound;
    for (uint32_t n = 0; n < count; n++) {
        uint32_t a = next(), length = n < 9u ? next_two() : 60u, note = n < 9u ? next() : 60u + n % 12u, velocity = n < 9u ? next() : 100u;
        at = LEGAL ? at + a * 4u : a < 200u ? at + a * 4u : next_two();
        if (LEGAL) { length = length ? length : 1u; note &= 127u; velocity = 1u + velocity % 127u; (void)phrase_add(&wanted_phrase, at, length, note, velocity); }
        say_two(at); say_two(length); say_byte(note); say_byte(velocity);
    }
}
#else
static void say_sung(int now) { (void)now; }
#endif

static void say_words(uint32_t from, uint32_t to)
{
    uint32_t left_words = to - from;
    for (uint32_t n = next() % 12u; n && left_words; n--) {
        uint32_t skip = 1u + next() % (left_words < 90u ? left_words : 90u);
        say_number(LEGAL || next() < 250u ? skip : next_two());
        say_two(LEGAL ? next_two() % (VALUE_TOP + 1u) : next_two());
        left_words -= skip;
    }
    say_number(0);
}
static void say_choice_of_sound(uint32_t kind)
{
    uint32_t n = next() % SND_SOUNDS;
    if (!LEGAL && next() >= 200u) { say_two(next_two()); return; }
    while (SND_SOUND[n].patch.kind != kind) n = (n + 1u) % SND_SOUNDS;
    say_two(SND_SOUND[n].number);
}
static void say_choice_of_kit(void) { say_two(LEGAL || next() < 200u ? SND_KIT_NUMBER[next() % SND_KITS] : next_two()); }

static void say_set(int now)
{
    say_choice_of_kit();
    for (uint32_t n = 0; n < SOUND_DRUMS; n++) say_choice_of_sound(n);
    uint32_t touched = next() % 8u;
    if (now) said_sound = 0;
    say_byte(touched ? 1u : 0u);
    if (!touched) return;
    say_words(0, KEY_LOOPS);
    say_two(next_two());
    for (uint32_t n = 0; n < LEVELS; n++) say_byte(LEGAL ? next() % 128u : next());
    for (uint32_t n = 0; n < SOUND_COUNT; n++) { say_byte(LEGAL ? next() % CHORDS : next()); say_byte(LEGAL ? next() % (SND_MOVED + 1u) : next()); say_byte(LEGAL ? next() % (SND_WAVES + 1u) : next()); }
    static const uint8_t MOST[7] = {16, 16, 2, 2, 12, SOUND_DRUMS, 2};
    for (uint32_t n = 0; n < 7u; n++) { uint32_t v = LEGAL ? next() % MOST[n] : next(); say_byte(v); if (now && n == 5u) said_sound = v % SOUND_DRUMS; }
    say_sung(now);
}
static void say_kit(void) { say_byte(PART_KIT); say_choice_of_kit(); say_words(KEY_DRUMS, KEY_LOOPS); say_sung(0); }
static void say_sound(void)
{
    uint32_t kind = next() % SOUND_DRUMS;
    say_byte(PART_SOUND); say_byte(kind); say_choice_of_sound(kind);
    say_words(0, JOB_ROOM); say_byte(LEGAL ? next() % (SND_MOVED + 1u) : next()); say_byte(LEGAL ? next() % (SND_WAVES + 1u) : next()); say_byte(LEGAL ? next() % CHORDS : next()); }

static int16_t wanted_own[LOOP_COUNT][OWN_COUNT];
static void say_own(uint32_t pad)
{
    if (pad < LOOP_COUNT) { const loop_t plain = LOOP_NEW; memcpy(wanted_own[pad], plain.own, sizeof plain.own); }
    for (uint32_t n = next() % 6u; n; n--) {
        uint32_t own = next(), value = next_two();
        if (LEGAL || own < 200u) own %= OWN_COUNT;
        if (LEGAL || value < 60000u) value = own == OWN_SPEED ? (uint32_t)speed_value((int32_t)(value % 5u) - 2) : value % (VALUE_TOP + 1u);
        if (own < OWN_COUNT && pad < LOOP_COUNT) wanted_own[pad][own] = (int16_t)value;
        say_byte(own + 1u); say_two(value);
    }
    say_byte(0);
}

static void say_loop(uint32_t pad, uint32_t *budget)
{
    uint32_t content, copied, empty, ahead, count = next() % 24u, many = next();
    if (LEGAL) {
        uint32_t shape = next();
        content = shape & 1u ? (1u + next() % 64u) * TICKS_A_BEAT : (uint32_t)SHORTEST << next() % 9u;
        copied = shape & 2u ? (1u + next() % 16u) * BAR_TICKS : content;
        empty = shape & 4u ? next() % 16u * BAR_TICKS : 0u;
        if (copied + empty > LONGEST) empty = LONGEST - copied;
        ahead = next_two();
    } else {
        uint32_t odd = next() % 8u, bars = 1u + next() % 8u;
        content = odd == 1u ? some_two() : bars * TICKS_A_BEAT;
        copied = odd == 2u ? some_two() : odd == 3u ? LONGEST : content;
        empty = odd == 4u ? some_two() : odd == 3u || odd == 5u ? LONGEST - next() % 8u * BAR_TICKS : next() % 4u * BAR_TICKS;
        ahead = next_two() << (odd == 6u ? next() % 17u : 0u);
    }
    if (many > 240u) count = 24u * (many - 230u);
    if (count > *budget) count = *budget;
    *budget -= count;
    uint32_t plays_now = LEGAL ? next() & 1u : next(), age = LEGAL ? next_two() % (LOOP_OLDEST + 1u) : next_two();
    form_loop(pad, content, copied, empty, plays_now, age);
    say_own(pad);
    say_number(ahead);
    say_number(count);
    if (LEGAL && copied < content) { shorter = 1; if (!looks_past('c')) fprintf(stderr, "pad %u repeats %u of its %u ticks\n", pad + 1u, copied, content); }
    uint32_t sum = 1;
    const uint32_t HEAD[] = {content, copied, empty, count};
    for (uint32_t n = 0; n < sizeof HEAD / sizeof *HEAD; n++) sum = sum_of(sum, HEAD[n]);
    uint32_t at = 0, a = 0, b = 0, c = 0, d = 0;
    for (uint32_t n = 0; n < count; n++) {
        if (n < 24u) { a = next(); b = next_two(); c = next(); d = next(); }
        uint32_t later = (LEGAL || a <= 252u) && at + a >= content ? 0u : a, length = LEGAL ? 1u + b % LONGEST : b, part = d % 6u, note = part == DRUM_PART ? c % KIT_DRUMS : c & 127u, velocity = 1u + (c + d) % 127u;
        if (!LEGAL && a > 252u) later = a == 253u ? 0u - next_two() : next_two() << (a & 1u) * 16u;
        if (!LEGAL && d > 253u) { part = next(); note = next(); velocity = next(); }
        at += later;
        form_note(later, length, note, velocity, part);
        const uint32_t EACH[] = {at, length, note, velocity, part};
        for (uint32_t k = 0; k < 5u; k++) sum = sum_of(sum, EACH[k]);
    }
    if (pad < LOOP_COUNT) wanted_sum[pad] = sum;
}

enum { SAID_LINES = 8, SAID_NODES = 512 };
static struct { uint32_t key, nodes, span, from, first, asleep, kept; int32_t live; } said_line[SAID_LINES];
static node_t said_node[SAID_NODES];
static uint32_t said_lines, said_nodes, said_holds;

static uint32_t some_key(uint32_t pad)
{
    uint32_t kind = next(), key = kind & 1u ? own_key(pad % LOOP_COUNT, next() % OWN_ROOM) : kind & 6u ? sound_key(said_sound, MAP[PAGE_FIXED][SIDE_SMK][K4 + next() % 5u]) : next_two() % KEY_LOOPS;
    while (!key_repeats(key) || (of_loop(key) && (key - KEY_LOOPS) / OWN_ROOM != pad % LOOP_COUNT)) key = (key + 1u) % KEY_LIVE;
    return key;
}

static uint32_t say_nodes(uint32_t nodes, uint32_t span, uint32_t from)
{
    int32_t value = 0;
    uint32_t wide = span / nodes, at = 0, seed = next_two();
    for (uint32_t n = 0; n < nodes; n++) {
        uint32_t some = n < 24u ? next_two() : (seed = seed * 1103515245u + 12345u) >> 12, by = n && wide ? 1u + some % wide : LEGAL ? from : some % span;
        if (n && wide < 2u) by = 1u;
        int32_t to = (int32_t)((n < 24u ? next_two() : some >> 3) % (VALUE_TOP + 1u)), rises = to - value;
        if (!LEGAL && some % 97u == 1u) by = next_two();
        at = n ? (at + by) % span : by;
        form_node(by, rises);
        value = to;
        if (said_nodes < SAID_NODES) said_node[said_nodes++] = (node_t){(uint16_t)at, (int16_t)to, 0};
    }
    return at;
}

static void say_lines(uint32_t full)
{
    uint8_t seen[KEY_LIVE] = {0};
    uint16_t kept_of[KEY_LIVE] = {0};
    said_lines = said_nodes = 0;
    if (field_in_moves) { fields = 0; field_at %= 128u; }
    say_byte(PART_LINES);
    for (uint32_t n = next() % 6u + HANDS; n && (full || !LEGAL); n--) {
        uint32_t pad = next() % 18u, odd = LEGAL ? 0u : next() % 24u, shape = next();
        if (LEGAL || pad < LOOP_COUNT) for (pad %= LOOP_COUNT; full && !(full >> pad & 1u);) pad = (pad + 1u) % LOOP_COUNT;
        uint32_t key = some_key(pad);
        uint32_t keeps = said_holds == HOLDS_SET || !LEGAL ? next() : 0u, kept = keeps & 1u ? 1u + next_two() % ((1u << MOMENTS) - 1u) : 0u, asleep = keeps >> 1 & 1u;
        kept &= ~(uint32_t)kept_of[key];
        if (LEGAL) asleep &= kept != 0u;
        if (LEGAL && !asleep && seen[key]) continue;
        kept_of[key] |= (uint16_t)kept;
        seen[key] |= !asleep;
        uint32_t bits = (kept ? STORED_KEPT : 0u) | (asleep ? STORED_ASLEEP : 0u);
        if (!LEGAL && keeps > 250u) { bits = next() & 0xE0u; kept = next_two(); }
        uint32_t span = shape & 1u ? (uint32_t)SHORTEST << next() % 9u : (1u + next() % 64u) * TICKS_A_BEAT, nodes = !(shape & 14u) ? 0u : shape >= 250u ? 400u : 1u + shape / 8u, live = next_two() % (VALUE_TOP + 1u), from, at = next_two() % span;
        if (nodes > span) nodes = span;
        from = next_two() % span;
        if (odd == 2u) span = next_two() << next() % 17u;
        if (odd == 3u) from = next_two();
        if (odd == 4u) at = next_two();
        form_line(pad, bits, kept, odd == 6u ? next_two() : key, odd == 7u ? next_two() : live / 2u, odd == 8u ? next_two() : live, odd == 1u ? next_two() : nodes);
        if (said_lines < SAID_LINES) { said_line[said_lines].key = key; said_line[said_lines].nodes = nodes; said_line[said_lines].span = span; said_line[said_lines].from = from; said_line[said_lines].first = said_nodes; said_line[said_lines].asleep = asleep; said_line[said_lines].kept = kept; said_line[said_lines++].live = (int32_t)live; }
        if (!nodes) continue;
        form_round(span, from, at, shape >> 7);
        if (odd == 9u) for (uint32_t k = next(); k; k--) say_byte(next()); else (void)say_nodes(nodes, span ? span : 1u, from);
    }
    say_byte(0);
}

static uint32_t say_any(void)
{
    uint32_t kind = next(), holds = LEGAL ? kind & 1u ? HOLDS_SET : HOLDS_LOOPS : 1u + kind % 6u, budget = MOST_NOTES, pads = 0;
    memset(wanted_sum, 0, sizeof wanted_sum);
    shorter = 0;
    said_lines = said_nodes = 0;
    said_sound = in.now.sound;
    kind_said = kind;
    said_holds = holds;
    say_sung_too = kind >> 2 & 1u;
#if PHRASES
    memset(&wanted_phrase, 0, sizeof wanted_phrase);
    memset(wanted_sung, 0, sizeof wanted_sung);
    memset(wanted_sung_note, 0, sizeof wanted_sung_note);
#endif
    if (HANDS && kind >> 4 == 5u) holds = kind & 1u ? HOLDS_KIT : HOLDS_SOUND;
    if ((HANDS || !LEGAL && kind & 8u) && (holds == HOLDS_KIT || holds == HOLDS_SOUND)) { if (holds == HOLDS_KIT) say_kit(); else say_sound(); say_byte(PART_END); return holds; }
    if (!LEGAL && kind >= 128u && !looks_past('d')) { while (from_fuzzer < fuzzer_end) say_byte(next()); return holds; }
    say_byte(PART_TEMPO);
    say_number(LEGAL ? BPM_LOWEST + next_two() * 3u : next_two() << (next() & 15u));
    if (holds != HOLDS_LOOPS) { say_byte(PART_NOW); say_set(1); }
    if (holds == HOLDS_SET) for (uint32_t m = next() % 3u; m; m--) { say_byte(PART_MOMENT); say_byte(LEGAL ? next() % MOMENTS : next() % 12u); say_set(0); }
#if PHRASES
    if (holds == HOLDS_SET && kind & 2u) say_phrase();
#endif
    say_byte(PART_LOOPS);
    say_byte(LEGAL ? next() & 1u : next());
    for (uint32_t n = next() % 8u; n; n--) {
        uint32_t pad = next() % (LEGAL ? 16u : 18u);
        if ((LEGAL || looks_past('d')) && pads >> pad % LOOP_COUNT & 1u) continue;
        pads |= 1u << pad % LOOP_COUNT;
        say_loop(pad, &budget);
    }
    say_byte(0);
    say_lines(pads);
    say_byte(PART_END);
    return holds;
}

static void what_was_stored_is_there(uint32_t holds)
{
#if PHRASES
    if (holds == HOLDS_SET) {
        MUST("a phrase comes back as it was stored", phrase_same(&in.phrase, &wanted_phrase));
        for (uint32_t d = 0; d < KIT_DRUMS; d++) MUST("a drum comes back with its sound", in.now.sung[d] == wanted_sung[d] && (!wanted_sung[d] || in.now.sung_note[d] == wanted_sung_note[d]));
    }
#endif
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &in.loops.loop[pad];
        if (!wanted_sum[pad]) { MUST("a pad that was empty is empty", p->state == LOOP_EMPTY); continue; }
        MUST("a pad that was full is full", loop_full(p));
        uint32_t sum = 1;
        const uint32_t HEAD[] = {p->content, p->copied, p->room, in.loops.chain[p->chain].count};
        for (uint32_t n = 0; n < sizeof HEAD / sizeof *HEAD; n++) sum = sum_of(sum, HEAD[n]);
        for (uint32_t k = in.loops.chain[p->chain].head; k != NO_NOTE; k = in.loops.note[k].next) {
            const note_t *e = &in.loops.note[k];
            const uint32_t EACH[] = {e->at, e->length, e->note, e->velocity, e->part};
            for (uint32_t n = 0; n < 5u; n++) sum = sum_of(sum, EACH[n]);
        }
        MUST("a loop comes back as it was stored", sum == wanted_sum[pad]);
        for (uint32_t own = 0; own < OWN_COUNT; own++) if (!lines_find(&in.lines, own_key(pad, own))) MUST("a value of a loop comes back as it was stored", p->own[own] == wanted_own[pad][own]);
    }
    for (uint32_t n = 0; n < said_lines; n++) {
        const line_t *e = said_line[n].asleep ? 0 : lines_find(&in.lines, said_line[n].key);
        for (const line_t *s = in.lines.line; said_line[n].asleep && s < in.lines.line + LINE_COUNT; s++) if (s->state == LINE_ASLEEP && s->key == said_line[n].key && s->kept == said_line[n].kept) e = s;
        MUST("a move comes back", e);
        MUST("a move comes back to its setups and its loop", e->kept == said_line[n].kept && e->loop_born == in.loops.loop[e->pad].born);
        MUST("a move comes back as it was", e->nodes == said_line[n].nodes && e->live == said_line[n].live && (!e->nodes || (e->span == said_line[n].span && e->from == said_line[n].from)));
        for (uint32_t k = 0, at = e->head; k < e->nodes && said_line[n].first + k < SAID_NODES; k++, at = in.lines.node[at].next) MUST("a bend of a move comes back as it was", in.lines.node[at].at == said_node[said_line[n].first + k].at && in.lines.node[at].value == said_node[said_line[n].first + k].value);
    }
}

static void silence(void)
{
    instrument_key(&in, HELD_KEY, 0);
    for (uint32_t n = 0; n < LINE_COUNT; n++) line_drop(&in.lines, &in.lines.line[n]);
    in.now.value[0][J_ROLL] = in.now.value[0][J_REPEAT_LATCH] = 0;
    in.now.arps = in.now.repeats = 0;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_ARP_LATCH] = 0; arps_set(&in, s); }
    repeat_set(&in);
    if (in.loops.take != NO_PAD) (void)take_ends(&in);
    loops_stop(&in.loops, instrument_tick(&in));
    for (uint32_t n = 0; n < 3u * 44100u / LARGE; n++) turn(LARGE);
    MUST("no loop note is left", !in.loops.soundings);
#if PHRASES
    MUST("no phrase goes on", !phrase_sounds(in.phrases));
    for (uint32_t d = 0; d < KIT_DRUMS; d++) MUST("no drum holds its sound", !in.sung[d].waits);
#endif
    for (uint32_t n = 0; n < 128u; n++) MUST("no note is left on the way out", !ko[n]);
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) {
        const snd_voice_t *e = &rig.part[s].voices[v];
        if (e->gate && getenv("AUDIT_TALKS")) fprintf(stderr, "part %u voice %u key %u source %u mono %u keys %u arp %u sustain %u again %u sound %u\n", s, v, e->key, e->source, rig.part[s].patch.mono, rig.part[s].held, in.arp[s].on, in.sustain, in.again_on, in.now.sound);
        KNOWN('v', "no voice is left held", !e->gate || e->source != SND_LOOPS);
        MUST("no voice is left held", !e->gate);
    }
}

#if HANDS
static void button(uint32_t b, uint32_t down) { buttons[b] = (uint8_t)down; instrument_button(&in, b, (int)down); }
static void hears(uint32_t type, uint32_t count)
{
    const uint8_t head[6] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, (uint8_t)type};
    for (uint32_t n = 0; n < 6u; n++) link_in_byte(&in.link_in[0], head[n]);
    for (uint32_t n = 0; n < count; n++) link_in_byte(&in.link_in[0], next() & 127u);
    link_in_byte(&in.link_in[0], 0xF7);
}
static uint32_t knob_coming_in(uint32_t otherwise)
{
    for (uint32_t k = 0; k < CONTROL_KNOBS; k++) {
        what_t w = what_at(&in, NO_HOLD, k);
        if (in.bring.line < LINE_COUNT && key_of(&in, &w, k) == in.lines.line[in.bring.line].key) return k;
    }
    return otherwise;
}
static void a_hand(uint32_t *loads)
{
    uint32_t what = next(), which = next();
    if (getenv("AUDIT_TALKS")) fprintf(stderr, "%u ms bring %u what %u which %u\n", in.ms, in.bring.state, what % 16u, which);
    if (looks_past('a') && in.bring.state == BRING_LINES && in.bring.nodes) return;
    switch (what % 16u) {
    case 0: case 1: case 2: instrument_turn(&in, in.bring.state == BRING_LINES ? knob_coming_in(which % CONTROL_KNOBS) : which % CONTROL_KNOBS, which & 128u ? 600 : -600); break;
    case 3: instrument_turn(&in, which % CONTROL_KNOBS, (int32_t)which * 16 - 2048); break;
    case 4: button(BACK, 1); instrument_turn(&in, knob_coming_in(which % CONTROL_KNOBS), 600); button(BACK, 0); break;
    case 5: button(BACK, 1); button(SEQ, 1); button(SEQ, 0); button(BACK, 0); break;
    case 6: button(BACK, 1); button(BACK, 0); break;
    case 7: button(PLAY, 1); button(PLAY, 0); break;
    case 8: button(which % BUTTON_COUNT, !buttons[which % BUTTON_COUNT]); break;
    case 9: case 10: { uint32_t k = which % KEY_COUNT; keys[k] ^= 1u; instrument_key(&in, k, keys[k] ? 100 : 0); break; }
    case 11: { uint32_t p = which % PAD_COUNT; pads[p] ^= 1u; instrument_pad(&in, p, pads[p] ? 100 : 0); if (pads[p] && looks_past('e')) { pads[p] = 0; instrument_pad(&in, p, 0); } break; }
    case 12: if (*loads) { --*loads; bring_asks(&in, PLACE); } break;
    case 13: if (PHRASES && which & 1u) { static const uint8_t BY[8][2] = {{PATCH, LOW_B}, {PATCH, LOW_AS}, {GLOBE, LOW_G}, {GLOBE, LOW_GS}, {GLOBE, LOW_E}, {GLOBE, LOW_F}, {PATCH, LOW_B}, {GLOBE, LOW_F}}; const uint8_t *to = BY[which >> 1 & 7u]; if (!keys[to[1]]) { if (!buttons[to[0]]) button(to[0], 1); keys[to[1]] = 1; instrument_key(&in, to[1], 100); if (which & 16u) button(to[0], 0); } } else hears(FAR_ANNOUNCE, 5); break;
    case 14: hears(0x10u + which % 18u, which >> 3); break;
    default: break;
    }
}
static void hands_off(void)
{
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons[b]) { button(b, 0); turn(SMALL); }
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (keys[k]) { keys[k] = 0; instrument_key(&in, k, 0); turn(SMALL); }
    for (uint32_t p = 0; p < PAD_COUNT; p++) if (pads[p]) { pads[p] = 0; instrument_pad(&in, p, 0); turn(SMALL); }
    everything_quiet(&in, instrument_tick(&in));
}
#endif

#if HOLDING || MOVING
enum { OPS = 100, GRID = TICKS_A_STEP / 2 };
static int32_t place_was[LOOP_COUNT];
static int32_t place_of(uint32_t pad) { return ((int32_t)(in.loops.loop[pad].origin - in.loops.top) % (int32_t)GRID + (int32_t)GRID) % (int32_t)GRID; }
static loop_t unheld(uint32_t pad)
{
#ifdef LOOP_HELD
    loop_t kept = loop_unheld(loop_wanted(&in.loops, pad));
    kept.state = in.loops.loop[pad].state;
    return kept;
#else
    return in.loops.loop[pad];
#endif
}
static int moves_same(const instrument_t *was)
{
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *a = &was->lines.line[n], *b;
        if (a->state != LINE_ON || a->taking) continue;
        b = lines_find(&in.lines, a->key);
        int same = b && line_same(&was->lines, a, &in.lines, b);
        if (!same && getenv("AUDIT_TALKS")) { line_talks(&was->lines, a); if (b) line_talks(&in.lines, b); }
        if (!same) return 0;
    }
    return 1;
}
static int moves_back;
static uint32_t accepted, room_refused;
static uint32_t notes_of(uint32_t pad) { return loop_full(&in.loops.loop[pad]) ? in.loops.chain[in.loops.loop[pad].chain].count : 0u; }
static int comes_back(void)
{
    static instrument_t kept;
    static snd_rig_t rig_kept;
    static writer_t writer;
    static uint8_t ko_kept[128];
    if (in.loops.take != NO_PAD || in.bring.state != BRING_NONE || in.store.state == STORE_WRITES) return 1;
    uint32_t frames_kept = frames, turns_kept = turns;
    moves_back = 1;
    kept = in;
    rig_kept = rig;
    memcpy(ko_kept, ko, sizeof ko);
    loop_t own[LOOP_COUNT];
    uint32_t notes[LOOP_COUNT];
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) { own[pad] = unheld(pad); notes[pad] = notes_of(pad); }
    in.store.what = 0;
    in.store.place = PLACE;
    in.store.state = STORE_WRITES;
    store_writes(&in, &STUB_FLASH, &writer);
    if (in.store.state != STORE_DONE && in.store.full) { room_refused++; in = kept; return 1; }
    MUST("a set can be written", in.store.state == STORE_DONE);
    accepted++;
    places_t found = in.places;
    bring_asks(&in, PLACE);
    MUST("a set that was written can be asked for", in.bring.state == BRING_ASKED);
    uint32_t refused = 0;
    for (uint32_t most = 2000; in.bring.state != BRING_NONE; most--) { MUST("loading ends", most); turn(SMALL); refused |= in.notice == SAYS_FULL; }
    int same = !refused;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *a = &own[pad], *b = &in.loops.loop[pad];
        if (loop_full(a) != loop_full(b) || (WHOLE && notes[pad] != notes_of(pad))) same = 0;
        else if (loop_full(a) && (a->content != b->content || a->copied != b->copied || a->room != b->room || a->speed != b->speed)) same = 0;
        for (uint32_t own = 0; loop_full(a) && loop_full(b) && own < OWN_COUNT; own++) if (own != OWN_SPEED && !lines_find(&kept.lines, own_key(pad, own)) && a->own[own] != b->own[own]) same = 0;
        if (!same) { if (getenv("AUDIT_TALKS")) fprintf(stderr, "pad %u: speed %d stored, %d there, refused %u\n", pad, a->speed, b->speed, refused); break; }
    }
    moves_back = moves_same(&kept);
    in = kept;
    rig = rig_kept;
    in.places = found;
    frames = frames_kept;
    turns = turns_kept;
    have = 0;
    memcpy(ko, ko_kept, sizeof ko);
    return same;
}
static void beat_right(void)
{
    if (in.half_double || in.loops.take != NO_PAD) return;
    for (uint32_t pad = 0; pad < 3u; pad++) if (loop_full(&in.loops.loop[pad])) KNOWN('b', "a loop begins where it began beside the beat", place_of(pad) == place_was[pad]);
}
#endif
#if WHOLE
static void loads_whole(void)
{
    if (comes_back() && moves_back) return;
    fprintf(stderr, "STORE: [S] a set that STORE accepts loads whole: %s\n", moves_back ? "loops, notes or values differ" : "a move is lost or another");
    abort();
}
#endif
#if HOLDING
static int held_session(void)
{
    memset(buttons, 0, sizeof buttons);
    memset(keys, 0, sizeof keys);
    memset(pads, 0, sizeof pads);
    keys[HELD_KEY] = 1;
    memset(stub_chip, 0xFF, sizeof stub_chip);
    places_find(&in.places, &STUB_FLASH);
    uint32_t topped = 0;
    for (uint32_t pad = 0; pad < 3u; pad++) place_was[pad] = place_of(pad);
    for (uint32_t n = 0; from_fuzzer < fuzzer_end && n < OPS; n++) {
        uint32_t op = next() % 14u, what = next();
        if (getenv("AUDIT_TALKS")) fprintf(stderr, "%u ms op %u what %u, speeds %d %d %d, half %u stopped %u\n", in.ms, op, what, in.loops.loop[0].speed, in.loops.loop[1].speed, in.loops.loop[2].speed, in.half_double, in.loops.stopped);
        switch (op) {
        case 0: case 1: case 2: {
            uint32_t low = what & 1u ? LOW_F : LOW_E, waits = 0;
            for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) waits |= in.loops.changes >> pad & 1u && in.loops.coming[pad].own[OWN_SPEED] != in.loops.loop[pad].own[OWN_SPEED];
            if (looks_past('g') && waits) break;
            if (keys[low]) { keys[low] = 0; instrument_key(&in, low, 0); break; }
            if (!buttons[GLOBE]) { button(GLOBE, 1); ticks(HOLD_MS * 2u + 20u); }
            keys[low] = 1;
            instrument_key(&in, low, 100);
            turn(SMALL);
            if (what & 6u) button(GLOBE, 0);
            break;
        }
        case 3: button(GLOBE, !buttons[GLOBE]); break;
        case 4: case 5: case 6: {
            if (looks_past('g') && in.half_double && (op != 6u || what >> 5 == K3)) break;
            in.picked = (uint8_t)(what % 3u);
            button(SEQ, 1);
            ticks(60);
            uint32_t knob = op == 6u ? what >> 5 : CONTROL_KNOBS;
            for (uint32_t k = 0; op != 6u && k < CONTROL_KNOBS; k++) { what_t w = what_at(&in, SEQ, k); if (w.kind == WHAT_LOOP && w.job == J_LOOP_SPEED) knob = k; }
            for (uint32_t many = 1u + (what >> 2 & 7u) * 5u; many && knob < CONTROL_KNOBS; many--) { instrument_turn(&in, knob, what & 128u ? 400 : -400); turn(SMALL); }
            button(SEQ, 0);
            break;
        }
        case 7: button(PLAY, 1); turn(SMALL); button(PLAY, 0); topped = 1; break;
        case 8: case 9: ticks(what * 32u); break;
        case 10: if (loop_full(&in.loops.loop[what % 3u])) { instrument_pad(&in, what % 3u, 100); ticks(40); instrument_pad(&in, what % 3u, 0); } break;
        case 11: if (looks_past('k') && topped) break; button(BACK, 1); turn(SMALL); button(BACK, 0); break;
        case 12: if (in.places.place[PLACE].holds) bring_asks(&in, PLACE); break;
        case 13: in_range(); if (in.bring.state != BRING_NONE) break; if (!set_aside) beat_right(); if (!set_aside && !comes_back()) { KNOWN0('f', "a set just written comes back as it was", 0); } break;
        }
        turn(SMALL);
        if (set_aside) return 0;
    }
    for (uint32_t most = 2000; in.bring.state != BRING_NONE; most--) { MUST("loading ends", most); turn(SMALL); }
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (k != HELD_KEY && keys[k]) { keys[k] = 0; instrument_key(&in, k, 0); turn(SMALL); }
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons[b]) { button(b, 0); turn(SMALL); }
    in_range();
    if (!set_aside) beat_right();
    if (set_aside) return 0;
    if (!comes_back()) KNOWN0('f', "a set just written comes back as it was", 0);
    ticks(2u * BAR_TICKS);
    in_range();
    if (set_aside) return 0;
    hands_off();
    silence();
    return 0;
}
#endif
#if MOVING
#include "moves_session.h"
#endif

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t size)
{
    start_playing();
    set_aside = 0;
    from_fuzzer = d;
    fuzzer_end = d + size;
    stored_bytes = 0;
#if HOLDING
    return held_session();
#endif
#if MOVING
    return moves_session();
#endif
#if ONE_FIELD
    static const uint32_t EDGE[] = {0, 1, 14, 15, 16, 127, 128, 255, 256, 4095, 4096, 4097, 16383, 16384, 32768, 61440, 61441, 65535};
    uint32_t edge = next();
    fields = 0;
    field_at = next_two() % 700u;
    field_by = edge & 128u ? (int32_t)(next() & 127u) - 63 : 0;
    field_in_moves = edge >> 6 & 1u;
    field_to = edge < sizeof EDGE / sizeof *EDGE ? EDGE[edge] : next_two() << (edge & 16u);
#endif
    uint32_t act = next(), holds = say_any(), loads = 2;
#if HANDS
    memset(buttons, 0, sizeof buttons);
    memset(keys, 0, sizeof keys);
    memset(pads, 0, sizeof pads);
    keys[HELD_KEY] = 1;
#endif
    seal(PLACE, holds);
    places_find(&in.places, &STUB_FLASH);
    MUST("a sealed place is found", in.places.place[PLACE].holds == holds);
#if HANDS
    if (kind_said & 8u) {
        uint32_t by = kind_said & 32u ? GLOBE : PATCH, low = kind_said & 32u ? kind_said & 64u ? LOW_E : LOW_F : LOW_B;
        button(by, 1);
        ticks(HOLD_MS * 2u + 20u);
        if (kind_said & 128u) { keys[low] = 1; instrument_key(&in, low, 100); turn(SMALL); if (kind_said & 1u) button(by, 0); }
    }
#endif
    in.notice = SAYS_NOTHING;
    bring_asks(&in, PLACE);
    for (uint32_t most = 2000; in.bring.state != BRING_NONE; most--) { MUST("loading ends", most);
#if HANDS
        a_hand(&loads);
#endif
        uint32_t was = in.bring.state;
        turn(SMALL);
#if HANDS && PHRASES
        if (!ONE_FIELD && holds == HOLDS_SET && was == BRING_PLACES && in.notice == SAYS_LOADED && in.swapped == SWAPPED_ALL) KNOWN0('p', "the phrase that comes is the one that was stored", phrase_same(&in.phrase, &wanted_phrase));
#endif
        (void)was;
    }
#if HANDS && PHRASES
    if (in.takes_phrase && in.swapped == SWAPPED_ALL) {
        phrase_t was = in.phrase;
        phrase_closes(&in);
        KNOWN0('t', "letting go after a load adds nothing to its phrase", phrase_same(&in.phrase, &was));
    }
#endif
    if (HANDS) { turn(SMALL); in_range(); if (set_aside) return 0; }
    if (LEGAL && !HANDS && !ONE_FIELD && in.notice != SAYS_LOADED) {
        if (shorter && looks_past('c')) return 0;
        fprintf(stderr, "STORE: [%c] what the instrument could have stored can be loaded, notice %u\n", shorter ? 'c' : '-', in.notice);
        abort();
    }
    if (LEGAL && !HANDS && !ONE_FIELD) what_was_stored_is_there(holds);
    in_range();
    if (set_aside) return 0;
#if PHRASES
    if (in.phrase.count || say_sung_too) {
        static const uint8_t PRESSED[] = {0, 3, 7, 14, 19, 22, 27, 33};
        for (uint32_t k = 0; k < sizeof PRESSED; k++) if (!keys[PRESSED[k]]) { instrument_key(&in, PRESSED[k], 90); ticks(act * 3u); }
        ticks(BAR_TICKS);
        for (uint32_t k = 0; k < sizeof PRESSED; k++) if (!keys[PRESSED[k]]) instrument_key(&in, PRESSED[k], 0);
    }
#endif
    ticks(3u * BAR_TICKS);
    uint32_t pad = 0;
    while (pad < LOOP_COUNT && !loop_full(&in.loops.loop[(pad + act) % LOOP_COUNT])) pad++;
    if (pad < LOOP_COUNT) {
        pad = (pad + act) % LOOP_COUNT;
        in.picked = (uint8_t)pad;
        if (act & 16u && !keys[30] && loops_overdub(&in.loops, pad)) { instrument_key(&in, 30, 90); ticks(200); instrument_key(&in, 30, 0); loops_overdub_end(&in.loops, instrument_tick(&in)); }
        ticks(2u * BAR_TICKS);
        if (act & 32u) loop_set(&in, K2, J_ROOM, (int32_t)(act >> 6) * 5000);
        if (act & 64u) loop_set(&in, K1, J_COPY, (int32_t)(act & 15u) * 1000);
    }
    ticks(3u * BAR_TICKS);
    in_range();
    if (set_aside) return 0;
    if (act & 128u) undo(&in);
    ticks(2u * BAR_TICKS);
    in_range();
#if HANDS
    hands_off();
#endif
    silence();
    return 0;
}
