/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../controls/instrument.h"
#include "store_stub.h"
#ifndef PAST
#define PAST ""
#endif
#ifndef HANDS
#define HANDS 0
#endif
#ifndef LEGAL
#define LEGAL 0
#endif
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "STORE: %s, line %d\n", what, __LINE__); abort(); } } while (0)
#define KNOWN(letter, what, ok) do { if (!(ok)) { if (looks_past(letter)) { set_aside = 1; return; } fprintf(stderr, "STORE: [%c] %s, line %d\n", letter, what, __LINE__); abort(); } } while (0)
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

static void lines_right(void)
{
    uint8_t held[LINE_CHUNKS] = {0};
    uint32_t used = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &in.lines.line[n];
        if (!e->bars) continue;
        MUST("a line has a power of two of bars, sixteen at most", e->bars <= LINE_BARS && !(e->bars & (e->bars - 1u)));
        MUST("a line belongs to a control", e->key < in.caught * SOUND_COUNT);
        for (uint32_t b = 0; b < LINE_BARS; b++) if (e->chunk[b] != NO_CHUNK) {
            MUST("a piece that can be", e->chunk[b] < LINE_CHUNKS);
            MUST("a piece in one line only", !held[e->chunk[b]]);
            held[e->chunk[b]] = 1;
            used++;
        }
    }
    MUST("as many pieces used as lines hold", used == in.lines.used);
}

static void turn(uint32_t n)
{
#if HANDS
    static writer_t writer;
    in.link.up = 1;
    in.link.room[0] = 64;
    in.link.r = in.link.w;
    if (in.store.state == STORE_WRITES) store_writes(&in, 0, &writer);
#endif
    frames += n;
    instrument_run(&in, (uint32_t)((uint64_t)frames * 17u / 750u), n);
    if (in.bring.state == BRING_ASKED) bring_reads(&in, &STUB_FLASH);
    lines_right();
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
static uint32_t wanted_sum[LOOP_COUNT], shorter;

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
        MUST("speed and transpose", p->speed >= -2 && p->speed <= 2 && p->transpose >= -24 && p->transpose <= 24);
        KNOWN('q', "quantise", p->quantise <= QUANTISE_MOST || p->quantise == NATURAL);
        KNOWN('s', "swing", p->swing <= SWING_MOST);
        KNOWN('l', "note length", p->note_length >= SHORTEST_SHARE && p->note_length <= LONGEST_SHARE);
    }
    for (uint32_t b = 0; b < l->backs; b++) if (l->back[b].loop.chain != NO_CHAIN) owners[l->back[b].loop.chain]++;
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) {
        MUST("no chain is lost", l->chain[c].owners == owners[c]);
        if (!owners[c]) continue;
        uint32_t n = 0, last = 0;
        for (uint32_t k = l->chain[c].head; k != NO_NOTE; k = l->note[k].next, n++) {
            MUST("a chain ends", k < NOTE_COUNT && n < NOTE_COUNT);
            const note_t *e = &l->note[k];
            KNOWN('o', "notes in order", e->at >= last);
            MUST("a note that can be", e->note < 128u && e->velocity && e->velocity < 128u && e->part <= KO_PART && e->length);
            last = e->at;
        }
        MUST("count of notes", n == l->chain[c].count);
        notes += n;
    }
    for (uint32_t k = l->free; k != NO_NOTE; k = l->note[k].next) MUST("the free notes end", ++spare <= NOTE_COUNT);
    MUST("no note is lost", spare + notes == NOTE_COUNT && l->notes_used == notes);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&l->loop[pad])) for (uint32_t k = l->chain[l->loop[pad].chain].head; k != NO_NOTE; k = l->note[k].next) MUST("a note lies inside its loop", l->note[k].at < l->loop[pad].content);
    uint32_t used = 0, taken = 0;
    for (uint32_t c = 0; c < LINE_CHUNKS; c++) taken += l && in.lines.taken[c];
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &in.lines.line[n];
        MUST("bars of a line", e->bars <= LINE_BARS);
        for (uint32_t b = 0; b < e->bars; b++) if (e->chunk[b] != NO_CHUNK) { MUST("a piece of a line", e->chunk[b] < LINE_CHUNKS && in.lines.taken[e->chunk[b]]); used++; }
    }
    MUST("no piece of a line is lost", used == taken && used == in.lines.used);
    for (uint32_t n = 0; n < SET_WORDS; n++) MUST("a value that can be", *set_word(&in.now, n) >= 0 && *set_word(&in.now, n) <= VALUE_TOP);
    MUST("a sound that can be", in.now.sound < SOUND_DRUMS && in.now.root < 12u && in.now.gate_mode < GATE_MODES);
}

static uint32_t some_two(void)
{
    static const uint16_t EDGE[] = {0, 1, 239, 240, 241, 3840, 4096, 61440, 61441, 65534, 65535};
    uint32_t which = next();
    return which < sizeof EDGE / sizeof *EDGE ? EDGE[which] : next_two();
}

static void say_set(void)
{
    say_byte(LEGAL ? next() % STYLES : next());
    uint32_t left_words = SET_WORDS;
    for (uint32_t n = next() % 12u; n && left_words; n--) {
        uint32_t skip = 1u + next() % (left_words < 90u ? left_words : 90u);
        say_number(LEGAL || next() < 250u ? skip : next_two());
        say_two(LEGAL ? next_two() % (VALUE_TOP + 1u) : next_two());
        left_words -= skip;
    }
    say_number(0);
    say_two(next_two());
    for (uint32_t n = 0; n < LEVELS; n++) say_byte(LEGAL ? next() % 128u : next());
    for (uint32_t n = 0; n < SOUND_COUNT; n++) { say_byte(LEGAL ? next() % CHORDS : next()); say_byte(LEGAL ? next() % (SND_MOVED + 1u) : next()); say_byte(LEGAL ? next() % (SND_WAVES + 1u) : next()); }
    static const uint8_t MOST[8] = {16, 16, 2, 2, 12, SOUND_DRUMS, GATE_MODES, 2};
    for (uint32_t n = 0; n < 8u; n++) say_byte(LEGAL ? next() % MOST[n] : next());
}

static void say_loop(uint32_t pad, uint32_t *budget)
{
    uint32_t content, copied, empty, share, quantise, swing, speed, transpose, ahead, count = next() % 24u, many = next();
    if (LEGAL) {
        uint32_t shape = next();
        content = shape & 1u ? (1u + next() % 64u) * TICKS_A_BEAT : (uint32_t)SHORTEST << next() % 9u;
        copied = shape & 2u ? (1u + next() % 16u) * BAR_TICKS : content;
        empty = shape & 4u ? next() % 16u * BAR_TICKS : 0u;
        if (copied + empty > LONGEST) empty = LONGEST - copied;
        share = SHORTEST_SHARE + next_two() % (LONGEST_SHARE - SHORTEST_SHARE + 1u);
        quantise = next();
        if (quantise > QUANTISE_MOST) quantise = NATURAL;
        swing = next() % (SWING_MOST + 1u);
        speed = next() % 5u - 2u;
        transpose = next() % 49u - 24u;
        ahead = next_two();
    } else {
        uint32_t odd = next() % 16u, bars = 1u + next() % 8u;
        content = odd == 1u ? some_two() : bars * TICKS_A_BEAT;
        copied = odd == 2u ? some_two() : odd == 3u ? LONGEST : content;
        empty = odd == 4u ? some_two() : odd == 3u || odd == 5u ? LONGEST - next() % 8u * BAR_TICKS : next() % 4u * BAR_TICKS;
        share = odd == 6u ? some_two() : 256u;
        quantise = odd == 7u ? next() : next() % (QUANTISE_MOST + 1u);
        swing = odd == 8u ? next() : next() % (SWING_MOST + 1u);
        speed = odd == 9u ? next() % 7u - 3u : next() % 5u - 2u;
        transpose = odd == 10u ? next() : next() % 49u - 24u;
        ahead = next_two() << (odd == 11u ? next() % 17u : 0u);
    }
    if (many > 240u) count = 24u * (many - 230u);
    if (count > *budget) count = *budget;
    *budget -= count;
    say_byte(pad + 1u);
    say_two(content); say_two(copied); say_two(empty); say_two(share);
    say_byte(LEGAL ? next() & 1u : next());
    say_byte(quantise); say_byte(swing); say_byte(speed); say_byte(transpose);
    say_number(ahead);
    say_number(count);
    if (LEGAL && copied < content) { shorter = 1; if (!looks_past('c')) fprintf(stderr, "pad %u repeats %u of its %u ticks\n", pad + 1u, copied, content); }
    uint32_t sum = 1;
    const uint32_t HEAD[] = {content, copied, empty, share, quantise, swing, speed & 255u, transpose & 255u, count};
    for (uint32_t n = 0; n < sizeof HEAD / sizeof *HEAD; n++) sum = sum_of(sum, HEAD[n]);
    uint32_t at = 0, a = 0, b = 0, c = 0, d = 0;
    for (uint32_t n = 0; n < count; n++) {
        if (n < 24u) { a = next(); b = next_two(); c = next(); d = next(); }
        uint32_t later = (LEGAL || a <= 252u) && at + a >= content ? 0u : a, length = LEGAL ? 1u + b % LONGEST : b, part = d % 6u, note = part == DRUM_PART ? c % KIT_DRUMS : c & 127u, velocity = 1u + (c + d) % 127u;
        if (!LEGAL && a > 252u) later = a == 253u ? 0u - next_two() : next_two() << (a & 1u) * 16u;
        if (!LEGAL && d > 253u) { part = next(); note = next(); velocity = next(); }
        at += later;
        say_number(later); say_number(length); say_byte(note); say_byte(velocity); say_byte(part);
        const uint32_t EACH[] = {at, length, note, velocity, part};
        for (uint32_t k = 0; k < 5u; k++) sum = sum_of(sum, EACH[k]);
    }
    if (pad < LOOP_COUNT) wanted_sum[pad] = sum;
}

static void say_lines(void)
{
    uint32_t seen[8] = {0};
    say_byte(PART_LINES);
    for (uint32_t n = next() % 5u + HANDS; n; n--) {
        uint32_t bars = HANDS ? 16u >> next() % 3u : 1u << next() % 5u, key = next() % (in.caught * SOUND_COUNT);
        what_t w = what_at(&in, NO_HOLD, key % CONTROL_KNOBS);
        if (HANDS && key & 32u && w.kind == WHAT_VALUE && in.caught_at[w.job]) key = line_key(&in, w.sound, w.job);
        if (LEGAL && seen[key / 32u] >> key % 32u & 1u) continue;
        seen[key / 32u] |= 1u << key % 32u;
        say_byte(LEGAL ? bars : next() < 200u ? bars : next());
        say_byte(LEGAL ? key : next() < 200u ? key : next());
        say_two(LEGAL ? next_two() % (VALUE_TOP + 1u) : next_two());
        for (uint32_t bar = 0; bar < bars; bar++) {
            uint32_t there = next() & 1u, bits = 0;
            say_byte(there);
            if (!there) continue;
            for (uint32_t k = 0; k < 8u; k++) { uint32_t some = next(); say_byte(some); bits += (uint32_t)__builtin_popcount(some); }
            for (uint32_t k = 0; k < bits; k++) say_byte(k < 4u ? next() : k);
        }
    }
    say_byte(0);
}

static uint32_t say_any(void)
{
    uint32_t kind = next(), holds = LEGAL ? kind & 1u ? HOLDS_SET : HOLDS_LOOPS : 1u + kind % 6u, budget = MOST_NOTES, pads = 0;
    memset(wanted_sum, 0, sizeof wanted_sum);
    shorter = 0;
    if (!LEGAL && kind >= 128u && !looks_past('d')) { while (from_fuzzer < fuzzer_end) say_byte(next()); return holds; }
    say_byte(PART_TEMPO);
    say_number(LEGAL ? BPM_LOWEST + next_two() * 3u : next_two() << (next() & 15u));
    if (holds != HOLDS_LOOPS) { say_byte(PART_NOW); say_set(); }
    if (holds == HOLDS_SET) for (uint32_t m = next() % 3u; m; m--) { say_byte(PART_MOMENT); say_byte(LEGAL ? next() % MOMENTS : next() % 12u); say_set(); }
    say_byte(PART_LOOPS);
    say_byte(LEGAL ? next() & 1u : next());
    for (uint32_t n = next() % 8u; n; n--) {
        uint32_t pad = next() % (LEGAL ? 16u : 18u);
        if ((LEGAL || looks_past('d')) && pads >> pad % LOOP_COUNT & 1u) continue;
        pads |= 1u << pad % LOOP_COUNT;
        say_loop(pad, &budget);
    }
    say_byte(0);
    say_lines();
    say_byte(PART_END);
    return holds;
}

static void what_was_stored_is_there(void)
{
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &in.loops.loop[pad];
        if (!wanted_sum[pad]) { MUST("a pad that was empty is empty", p->state == LOOP_EMPTY); continue; }
        MUST("a pad that was full is full", loop_full(p));
        uint32_t sum = 1;
        const uint32_t HEAD[] = {p->content, p->copied, p->room, p->note_length, p->quantise, p->swing, (uint8_t)p->speed, (uint8_t)p->transpose, in.loops.chain[p->chain].count};
        for (uint32_t n = 0; n < sizeof HEAD / sizeof *HEAD; n++) sum = sum_of(sum, HEAD[n]);
        for (uint32_t k = in.loops.chain[p->chain].head; k != NO_NOTE; k = in.loops.note[k].next) {
            const note_t *e = &in.loops.note[k];
            const uint32_t EACH[] = {e->at, e->length, e->note, e->velocity, e->part};
            for (uint32_t n = 0; n < 5u; n++) sum = sum_of(sum, EACH[n]);
        }
        MUST("a loop comes back as it was stored", sum == wanted_sum[pad]);
    }
}

static void silence(void)
{
    instrument_key(&in, HELD_KEY, 0);
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (in.lines.line[n].bars) { lines_empty(&in.lines, &in.lines.line[n]); in.lines.line[n].bars = 0; }
    in.now.value[0][J_ROLL] = in.now.value[0][J_REPEAT_LATCH] = 0;
    in.now.arps = in.now.repeats = 0;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_ARP_LATCH] = 0; arps_set(&in, s); }
    repeat_set(&in);
    if (in.loops.take != NO_PAD) (void)take_ends(&in);
    loops_stop(&in.loops, instrument_tick(&in));
    for (uint32_t n = 0; n < 3u * 44100u / LARGE; n++) turn(LARGE);
    MUST("no loop note is left", !in.loops.soundings);
    for (uint32_t n = 0; n < 128u; n++) MUST("no note is left on the way out", !ko[n]);
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) {
        const snd_voice_t *e = &rig.part[s].voices[v];
        if (e->gate && getenv("AUDIT_TALKS")) fprintf(stderr, "part %u voice %u key %u source %u mono %u keys %u arp %u sustain %u again %u sound %u\n", s, v, e->key, e->source, rig.part[s].patch.mono, rig.part[s].held, in.arp[s].on, in.sustain, in.again_on, in.now.sound);
        KNOWN('v', "no voice is left held", !e->gate || e->source != SND_LOOPS);
        MUST("no voice is left held", !e->gate);
    }
}

#if HANDS
static uint8_t buttons[BUTTON_COUNT], keys[KEY_COUNT], pads[PAD_COUNT];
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
        if (w.kind == WHAT_VALUE && in.caught_at[w.job] && line_key(&in, w.sound, w.job) == in.lines.line[in.bring.line].key) return k;
    }
    return otherwise;
}
static void a_hand(uint32_t *loads)
{
    uint32_t what = next(), which = next();
    if (getenv("AUDIT_TALKS")) fprintf(stderr, "%u ms bring %u what %u which %u\n", in.ms, in.bring.state, what % 16u, which);
    if (looks_past('a') && in.bring.state == BRING_LINES && in.bring.bars) return;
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
    case 13: hears(FAR_ANNOUNCE, 5); break;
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

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t size)
{
    start_playing();
    set_aside = 0;
    from_fuzzer = d;
    fuzzer_end = d + size;
    stored_bytes = 0;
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
    in.notice = SAYS_NOTHING;
    bring_asks(&in, PLACE);
    for (uint32_t most = 2000; in.bring.state != BRING_NONE; most--) { MUST("loading ends", most);
#if HANDS
        a_hand(&loads);
#endif
        turn(SMALL);
    }
    if (HANDS) { turn(SMALL); in_range(); if (set_aside) return 0; }
    if (LEGAL && !HANDS && in.notice != SAYS_LOADED) {
        if (shorter && looks_past('c')) return 0;
        fprintf(stderr, "STORE: [%c] what the instrument could have stored can be loaded, notice %u\n", shorter ? 'c' : '-', in.notice);
        abort();
    }
    if (LEGAL && !HANDS) what_was_stored_is_there();
    in_range();
    if (set_aside) return 0;
    ticks(3u * BAR_TICKS);
    uint32_t pad = 0;
    while (pad < LOOP_COUNT && !loop_full(&in.loops.loop[(pad + act) % LOOP_COUNT])) pad++;
    if (pad < LOOP_COUNT) {
        pad = (pad + act) % LOOP_COUNT;
        in.picked = (uint8_t)pad;
        if (act & 16u && !in.key[30].count && loops_overdub(&in.loops, pad)) { instrument_key(&in, 30, 90); ticks(200); instrument_key(&in, 30, 0); loops_overdub_end(&in.loops, instrument_tick(&in)); }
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
