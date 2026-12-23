/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "instrument.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400], chip[PLACE_SECTORS * SECTOR_BYTES];
static int16_t room[SND_REVERB_WORDS];
static writer_t writer;
static uint32_t ms_whole, frames, checks, bad, erases, writes, acts, cut_at, seed = 7;
static float left[SND_BLOCK], right[SND_BLOCK];
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t chance(uint32_t most) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % most; }
static int cut(void) { return cut_at && ++acts >= cut_at; }
static int inside(uint32_t from, uint32_t n) { return from >= PLACES_FROM && from + n <= PLACES_FROM + sizeof chip; }
static int chip_read(void *self, uint32_t from, void *to, uint32_t n) { (void)self; if (!inside(from, n)) abort(); memcpy(to, chip + from - PLACES_FROM, n); return 0; }
static int chip_erase(void *self, uint32_t sector)
{
    (void)self;
    if (!inside(sector, SECTOR_BYTES) || sector % SECTOR_BYTES) abort();
    if (cut_at && acts >= cut_at) return -1;
    erases++;
    if (cut()) { for (uint32_t n = 0; n < SECTOR_BYTES; n++) chip[sector - PLACES_FROM + n] |= (uint8_t)chance(256); return -1; }
    memset(chip + sector - PLACES_FROM, 0xFF, SECTOR_BYTES);
    return 0;
}
static int chip_write(void *self, uint32_t to, const void *from, uint32_t n)
{
    (void)self;
    if (!inside(to, n) || to / PAGE_BYTES != (to + n - 1u) / PAGE_BYTES || !n) abort();
    if (cut_at && acts >= cut_at) return -1;
    writes++;
    uint32_t most = cut() ? chance(n) : n;
    for (uint32_t b = 0; b < most; b++) chip[to - PLACES_FROM + b] &= ((const uint8_t *)from)[b];
    return most < n ? -1 : 0;
}
static int chip_rest(void *self) { (void)self; return 0; }
static const flash_t FLASH = {0, chip_read, chip_erase, chip_write, chip_rest};

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static void main_loop(void)
{
    if (in.store.state == STORE_WRITES) store_writes(&in, &FLASH, &writer);
    if (in.bring.state == BRING_ASKED) bring_reads(&in, &FLASH);
}
static void turn(void)
{
    instrument_run(&in, ms_whole, SND_BLOCK);
    if (in.store.state != STORE_WRITES) snd_rig_block(&rig, left, right, SND_BLOCK);
    main_loop();
    frames += SND_BLOCK;
    ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u);
}
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void power_on(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = 0;
    places_find(&in.places, &FLASH);
    start_brings(&in, &FLASH);
    wait(600);
}
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void two_loops(void)
{
    tap_pad(0);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    tap_pad(1);
    for (uint32_t n = 0; n < 4; n++) { key(20 + n, 60); wait(440); }
    tap_pad(1);
}
static void open_store(void) { instrument_button(&in, OCTAVE_DOWN, 1); instrument_button(&in, OCTAVE_UP, 1); wait(1100); instrument_button(&in, OCTAVE_DOWN, 0); instrument_button(&in, OCTAVE_UP, 0); wait(20); }
static void turn_to(uint32_t knob, int32_t steps) { instrument_turn(&in, knob, steps * STORE_KNOB_STEP); wait(5); }
static void load(uint32_t place)
{
    in.now.value[0][J_SET] = (int16_t)place_value(J_SET, place - 1u);
    press(GLOBE);
    wait(400);
    key(LOW_A, 30);
    let(GLOBE);
    wait(200);
}

static uint32_t loops_sum(const loops_t *l)
{
    uint32_t sum = 0;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &l->loop[pad];
        if (!loop_full(p)) continue;
        uint32_t period = loop_ticks(p, loop_period(p)), from = p->origin - l->top;
        const uint32_t head[] = {pad, p->content, p->copied, p->room, p->note_length, p->state, p->quantise, p->swing, (uint32_t)p->speed, (uint32_t)p->transpose, (int32_t)from < 0 ? (period - (0u - from) % period) % period : from % period};
        sum = check_of(sum, head, sizeof head);
        for (uint32_t n = l->chain[p->chain].head; n != NO_NOTE; n = l->note[n].next) {
            const uint32_t e[] = {l->note[n].at, l->note[n].length, l->note[n].note, l->note[n].velocity, l->note[n].part};
            sum = check_of(sum, e, sizeof e);
        }
    }
    return sum;
}
static uint32_t lines_sum(const lines_t *l)
{
    uint32_t sum = 0;
    for (uint32_t key = 0; key < 255u; key++) for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &l->line[n];
        if (!e->bars || e->key != key) continue;
        const uint32_t head[] = {key, e->bars};
        sum = check_of(sum, head, sizeof head);
        for (uint32_t b = 0; b < e->bars; b++) if (e->chunk[b] != NO_CHUNK) for (uint32_t v = 0; v < POINTS_A_BAR; v++) if (l->chunk[e->chunk[b]].recorded >> v & 1u) sum = check_of(sum, &l->chunk[e->chunk[b]].value[v], 1);
    }
    return sum;
}
static int same_set(const set_t *a, const set_t *b)
{
    set_t x = *a, y = *b;
    x.value[0][J_SET] = y.value[0][J_SET] = x.value[0][J_LIGHT] = y.value[0][J_LIGHT] = x.value[0][J_OUTPUT] = y.value[0][J_OUTPUT] = 0;
    return !memcmp(&x, &y, sizeof x);
}
static uint32_t kept(void) { uint32_t n = 0; for (uint32_t p = 0; p < PLACES; p++) n += in.places.place[p].holds != 0; return n; }

static void page(void)
{
    memset(chip, 0xFF, sizeof chip);
    erases = writes = 0;
    power_on();
    instrument_button(&in, OCTAVE_DOWN, 1);
    instrument_button(&in, OCTAVE_UP, 1);
    wait(900);
    EXPECT("not open before a second", in.store.state == STORE_CLOSED);
    let(OCTAVE_UP);
    let(OCTAVE_DOWN);
    EXPECT("let go early: no octave, no page", in.store.state == STORE_CLOSED && !in.route.octave);
    open_store();
    EXPECT("open on the first empty place", in.store.state == STORE_OPEN && in.store.place == 1 && !in.store.what);
    turn_to(K8, 2);
    EXPECT("K8 chooses the place", in.store.place == 3);
    turn_to(K8, 40);
    EXPECT("K8 ends at the last place", in.store.place == PLACE_LAST);
    int32_t filter = in.now.value[0][J_REVERB];
    turn_to(K1, 4);
    EXPECT("K1 chooses what", STORES[in.store.what] == HOLDS_START && in.now.value[0][J_REVERB] == filter);
    turn_to(K1, -4);
    tap(OCTAVE_DOWN);
    EXPECT("dropped", in.store.state == STORE_CLOSED && !in.route.octave);
    open_store();
    wait(9000);
    EXPECT("still open", in.store.state == STORE_OPEN);
    wait(1200);
    EXPECT("ten seconds untouched is a drop", in.store.state == STORE_CLOSED);
    two_loops();
    open_store();
    EXPECT("the page opens while it plays", in.store.state == STORE_OPEN);
    tap(OCTAVE_UP);
    EXPECT("nothing is stored while it plays", in.store.state == STORE_OPEN && plays(&in));
    EXPECT("until here nothing was written", !erases && !writes);
    tap(PLAY);
    wait(100);
    tap(OCTAVE_UP);
    EXPECT("stored after PLAY", in.store.state == STORE_DONE && in.places.place[1].holds == HOLDS_SET);
    wait(1200);
    EXPECT("and back", in.store.state == STORE_CLOSED);
    printf("two loops and ten moments: %u erases, %u writes\n", erases, writes);
}

static void comes_back(void)
{
    set_t now, moment[MOMENTS];
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    instrument_turn(&in, K4, 3000);
    wait(700);
    for (uint32_t n = 0; n < 40; n++) { instrument_turn(&in, K1, n < 20 ? 300 : -300); wait(50); }
    in.moment[7] = in.now;
    in.moment[7].used = 1;
    in.now.arps = 0;
    tempo_set(&in, 133500);
    wait(3000);
    tap(PLAY);
    wait(200);
    uint32_t loops = loops_sum(&in.loops), lines = lines_sum(&in.lines);
    now = in.now;
    memcpy(moment, in.moment, sizeof moment);
    EXPECT("moves were caught", lines);
    open_store();
    tap(OCTAVE_UP);
    EXPECT("stored", in.store.state == STORE_DONE);
    power_on();
    EXPECT("the base state again", !plays(&in) && in.beat.bpm == 120000);
    load(1);
    EXPECT("the loops are the same", loops_sum(&in.loops) == loops);
    EXPECT("the moves are the same", lines_sum(&in.lines) == lines);
    EXPECT("the set is the same", same_set(&in.now, &now));
    EXPECT("the moments are the same", !memcmp(moment, in.moment, sizeof moment));
    EXPECT("the tempo is the same", in.beat.bpm == 133500);
    EXPECT("it waits for PLAY", !plays(&in));
    tap(PLAY);
    wait(500);
    EXPECT("PLAY starts it", plays(&in));
    tap(BACK);
    EXPECT("one undo returns what was there", !loop_full(&in.loops.loop[0]) && !loop_full(&in.loops.loop[1]) && in.beat.bpm == 120000 && !in.moment[7].used);
    two_loops();
    uint32_t mine = loops_sum(&in.loops);
    load(1);
    EXPECT("loaded while it plays, it plays on", plays(&in) && loop_full(&in.loops.loop[1]));
    tap(BACK);
    EXPECT("and undo brings the played loops back", loops_sum(&in.loops) == mine);
    load(4);
    EXPECT("an empty place does nothing", loops_sum(&in.loops) == mine);
    for (uint32_t n = 0; n < BACK_COUNT; n++) load(1);
    uint32_t used = in.loops.notes_used;
    for (uint32_t n = 0; n < 60; n++) load(1);
    EXPECT("sixty loads leave no notes behind", in.loops.notes_used == used);
}

static void hands_and_guests(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    wait(3000);
    EXPECT("nothing sounds, nobody touches", !something_sounds(&in) && untouched_for(&in, 3000));
    in.outside = 1;
    EXPECT("a note held from outside sounds", something_sounds(&in));
    in.outside = 0;
    in.drum_ms = in.ms;
    wait(DRUM_RINGS_MS / 2);
    EXPECT("a drum from outside still rings", something_sounds(&in));
    wait(DRUM_RINGS_MS);
    EXPECT("and has rung out", !something_sounds(&in));
    instrument_turn(&in, K3, 32);
    EXPECT("a turned knob is a touch", !untouched_for(&in, 1000));
    wait(1100);
    EXPECT("a second later the hands are off", untouched_for(&in, 1000));
    instrument_button(&in, PATCH, 1);
    wait(1100);
    EXPECT("a held button is a hand", !untouched_for(&in, 1000));
    instrument_button(&in, PATCH, 0);
    instrument_key(&in, LOW_KEYS, 90);
    wait(1100);
    EXPECT("so is a held key", !untouched_for(&in, 1000));
    instrument_key(&in, LOW_KEYS, 0);
    instrument_pad(&in, 3, 90);
    wait(1100);
    EXPECT("and a pad", !untouched_for(&in, 1000));
    instrument_pad(&in, 3, 0);
}

static void smaller(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    tap(PATCH);
    uint32_t s = in.now.sound;
    instrument_turn(&in, K4, 2500);
    wait(50);
    int16_t filter = in.now.value[s][J_FILTER];
    open_store();
    turn_to(K1, 2);
    tap(OCTAVE_UP);
    wait(1100);
    in.now.drum[3][K4] = 1234;
    open_store();
    turn_to(K1, 3);
    EXPECT("the next empty place", in.store.place == 2);
    tap(OCTAVE_UP);
    wait(1100);
    in.now.value[0][J_KEYS] = 5000;
    open_store();
    turn_to(K1, 4);
    tap(OCTAVE_UP);
    EXPECT("three things kept", kept() == 3);
    power_on();
    EXPECT("our own base state", in.now.value[0][J_KEYS] == 5000 && in.now.sound == s);
    in.now.value[s][J_FILTER] = 0;
    in.now.drum[3][K4] = 0;
    load(1);
    EXPECT("the sound", in.now.value[s][J_FILTER] == filter && !in.now.drum[3][K4]);
    load(2);
    EXPECT("the kit", in.now.drum[3][K4] == 1234);
    open_store();
    turn_to(K1, 4);
    turn_to(K8, 1);
    tap(OCTAVE_UP);
    EXPECT("ours again", in.store.state == STORE_DONE && !in.places.place[0].holds);
    power_on();
    EXPECT("is the first base state", in.now.value[0][J_KEYS] != 5000);
}

static void full(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    for (uint32_t n = 1; n <= PLACE_LAST; n++) { in.now.level[0] = (uint8_t)n; open_store(); turn_to(K1, 2); EXPECT("next place", in.store.place == n); tap(OCTAVE_UP); wait(1100); }
    EXPECT("six places", kept() == PLACE_LAST);
    open_store();
    EXPECT("full: none is offered", in.store.state == STORE_OPEN && !in.store.place && !store_offers(&in));
    turn_to(K8, 1);
    EXPECT("until K8 chooses one", in.store.place == 1 && store_offers(&in));
    turn_to(K1, 2);
    tap(OCTAVE_DOWN);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        loop_t p = {.content = LONGEST, .copied = LONGEST, .state = LOOP_PLAYING, .quantise = NATURAL, .note_length = LENGTH_ONE, .chain = (uint8_t)chain_new(&in.loops)};
        for (uint32_t n = 0; n < 128; n++) (void)chain_add(&in.loops, p.chain, (note_t){(uint16_t)(n * 470u), 200, NO_NOTE, (uint8_t)(n % 60u + 30u), 100, (uint8_t)(n % 5u), 0});
        in.loops.loop[pad] = p;
    }
    in.loops.stopped = 1;
    uint32_t before = erases + writes, sum = loops_sum(&in.loops);
    open_store();
    turn_to(K1, 1);
    turn_to(K8, 1);
    tap(OCTAVE_UP);
    EXPECT("too much for what is free: refused before anything is erased", in.store.state == STORE_FAILED && in.store.full && erases + writes == before && kept() == PLACE_LAST);
    wait(3000);
    memset(chip, 0xFF, sizeof chip);
    places_find(&in.places, &FLASH);
    open_store();
    turn_to(K1, 1);
    tap(OCTAVE_UP);
    EXPECT("2,048 notes fit an empty keyboard", in.store.state == STORE_DONE);
    printf("2,048 notes: %u sectors\n", in.places.place[1].parts);
    power_on();
    load(1);
    wait(300);
    EXPECT("and come back", loops_sum(&in.loops) == sum);
}

static void pairing(void)
{
    uint8_t bytes[105], back[105];
    raw_t from = {bytes, sizeof bytes}, to = {back, sizeof back};
    memset(chip, 0xFF, sizeof chip);
    power_on();
    for (uint32_t n = 1; n <= PLACE_LAST; n++) { open_store(); turn_to(K1, 2); tap(OCTAVE_UP); EXPECT("a sound in every place", in.store.state == STORE_DONE); wait(1100); }
    open_store();
    turn_to(K1, 4);
    tap(OCTAVE_UP);
    EXPECT("and our own base state", in.store.state == STORE_DONE);
    wait(1100);
    for (uint32_t round = 0; round < 12; round++) {
        for (uint32_t n = 0; n < sizeof bytes; n++) bytes[n] = (uint8_t)chance(256);
        EXPECT("the pairing always has room", places_put(&in.places, &FLASH, &writer, PLACE_PAIRING, HOLDS_PAIRING, bytes, raw_says, &from) == PUT_DONE);
        EXPECT("and is read back", raw_reads(&in.places, &FLASH, PLACE_PAIRING, HOLDS_PAIRING, to) && !memcmp(bytes, back, sizeof back));
        open_store();
        turn_to(K1, 2);
        turn_to(K8, 1 + (int32_t)(round % PLACE_LAST));
        tap(OCTAVE_UP);
        EXPECT("every place can still be replaced", in.store.state == STORE_DONE);
        wait(1100);
    }
    EXPECT("all eight are there", kept() == PLACES);
}

static void power_cuts(void)
{
    static uint8_t before[sizeof chip];
    memset(chip, 0xFF, sizeof chip);
    cut_at = 0;
    power_on();
    two_loops();
    tap(PLAY);
    wait(100);
    uint32_t old = loops_sum(&in.loops), serial, tries = 0, news = 0;
    for (uint32_t n = 0; n < 9; n++) { open_store(); if (n) turn_to(K8, -10); tap(OCTAVE_UP); EXPECT("stored again and again", in.store.state == STORE_DONE); wait(1100); }
    serial = in.places.place[1].serial;
    memcpy(before, chip, sizeof chip);
    two_loops();
    tap_pad(2);
    for (uint32_t n = 0; n < 60; n++) key(20 + n % 9u, 20);
    tap_pad(2);
    for (uint32_t m = 0; m < MOMENTS; m++) for (uint32_t d = 0; d < SET_WORDS; d += 2u) *set_word(&in.moment[m], d) = (int16_t)(d * 7u % 16000u);
    tap(PLAY);
    wait(100);
    uint32_t fresh = loops_sum(&in.loops);
    for (cut_at = 1;; cut_at++) {
        memcpy(chip, before, sizeof chip);
        places_find(&in.places, &FLASH);
        in.store = (store_t){.state = STORE_WRITES, .place = 1};
        acts = 0;
        store_writes(&in, &FLASH, &writer);
        if (acts < cut_at) break;
        tries++;
        places_t after;
        uint32_t was = cut_at;
        cut_at = 0;
        places_find(&after, &FLASH);
        EXPECT("after a cut the place is there", after.place[1].holds == HOLDS_SET && (after.place[1].serial == serial || after.place[1].serial == serial + 1u));
        news += after.place[1].serial != serial;
        in.places = after;
        in.store = (store_t){.state = STORE_WRITES, .place = 1};
        store_writes(&in, &FLASH, &writer);
        EXPECT("and the next store works", in.store.state == STORE_DONE);
        cut_at = was;
    }
    cut_at = 0;
    EXPECT("whole at last", in.store.state == STORE_DONE);
    in.loops.stopped = 1;
    in.store.state = STORE_CLOSED;
    load(1);
    EXPECT("the new one is whole", loops_sum(&in.loops) == fresh && fresh != old);
    printf("%u power cuts, the old one stood after %u\n", tries, tries - news);
}

static void spoiled(void)
{
    static uint8_t good[sizeof chip];
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    tap(PLAY);
    wait(100);
    open_store();
    tap(OCTAVE_UP);
    wait(1100);
    memcpy(good, chip, sizeof chip);
    for (uint32_t n = 0; n < 400; n++) {
        memcpy(chip, good, sizeof chip);
        uint32_t at = chance(SECTOR_HEAD + 600u);
        for (uint32_t s = 0; s < PLACE_SECTORS; s++) if (chip[s * SECTOR_BYTES] != 0xFF) { uint32_t was = chip[s * SECTOR_BYTES + at]; chip[s * SECTOR_BYTES + at] ^= (uint8_t)(1u << chance(8)); EXPECT("a flip", chip[s * SECTOR_BYTES + at] != was); }
        places_find(&in.places, &FLASH);
        EXPECT("one wrong bit is never taken for a set", !kept());
    }
    for (uint32_t n = 0; n < 3000; n++) {
        for (uint32_t b = 0; b < 700; b++) chip[SECTOR_HEAD + b] = n & 1u ? (uint8_t)chance(256) : good[SECTOR_HEAD + b] ^ (uint8_t)(chance(40) ? 0 : chance(256));
        sector_head_t h = {.magic = PLACE_MAGIC, .serial = 1, .length = 700, .place = 1, .holds = (uint8_t)(1u + chance(4)), .parts = 1, .layout = PLACE_LAYOUT};
        h.check = check_of(0, chip + SECTOR_HEAD, h.length);
        h.head_check = check_of(0, &h, sizeof h - 4u);
        memcpy(chip, &h, sizeof h);
        memset(chip + SECTOR_BYTES, 0xFF, sizeof chip - SECTOR_BYTES);
        places_find(&in.places, &FLASH);
        bring_asks(&in, 1);
        wait(120);
        EXPECT("nonsense ends", in.bring.state == BRING_NONE);
        if (n % 5u == 0u) tap(BACK);
        if (n % 7u == 0u) tap(PLAY);
    }
    loops_clear(&in.loops, instrument_tick(&in));
    while (in.loops.backs) back_remove(&in.loops, 0);
    EXPECT("nonsense leaves no notes behind", !in.loops.notes_used);
}

int main(void)
{
    page();
    comes_back();
    hands_and_guests();
    smaller();
    full();
    pairing();
    power_cuts();
    spoiled();
    printf("store: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
