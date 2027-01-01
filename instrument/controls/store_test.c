/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "test_homes.h"
#include "instrument.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400], chip[PLACE_SECTORS * SECTOR_BYTES];
static int16_t room[SND_REVERB_WORDS];
static writer_t writer;
static uint32_t ms_whole, frames, checks, bad, erases, writes, acts, cut_at, cut_way, spoil_at, spoil_way, weak_at, weak_bit, seed = 7;
static float left[SND_BLOCK], right[SND_BLOCK];
static struct { uint32_t sector, page, bytes; } done[256];
enum { ERASED = 255, SMALL_SECTORS = 1, SMALL_PAGES = 1, FULL_SECTORS = 4, FULL_PAGES = 58 };
enum { CUT_BEFORE, CUT_FIRST_PART, CUT_SOME_BITS, CUT_ONE_BIT_SHORT, CUT_AFTER, CUT_WAYS };
enum { WRONG_BIT, WEAK_BIT, NOT_ERASED };
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t chance(uint32_t most) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % most; }
static int cuts(void) { return cut_at && acts == cut_at; }
static int act_begins(uint32_t sector, uint32_t page, uint32_t bytes)
{
    if (cut_at && acts >= cut_at) return 0;
    if (acts < sizeof done / sizeof *done) { done[acts].sector = sector; done[acts].page = page; done[acts].bytes = bytes; }
    acts++;
    return !cuts() || cut_way != CUT_BEFORE;
}
static int inside(uint32_t from, uint32_t n) { return from >= PLACES_FROM && from + n <= PLACES_FROM + sizeof chip; }
static int chip_read(void *self, uint32_t from, void *to, uint32_t n)
{
    (void)self;
    if (!inside(from, n)) abort();
    memcpy(to, chip + from - PLACES_FROM, n);
    if (weak_bit && weak_at >= from && weak_at < from + n) { ((uint8_t *)to)[weak_at - from] |= (uint8_t)weak_bit; weak_bit = 0; }
    return 0;
}
static int chip_erase(void *self, uint32_t sector)
{
    (void)self;
    if (!inside(sector, SECTOR_BYTES) || sector % SECTOR_BYTES) abort();
    if (!act_begins(sector, ERASED, SECTOR_BYTES)) return -1;
    erases++;
    if (spoil_at == acts && spoil_way == NOT_ERASED) return 0;
    uint8_t *at = chip + sector - PLACES_FROM;
    uint32_t most = SECTOR_BYTES, left = chance(SECTOR_HEAD), was = at[left];
    if (cuts() && cut_way == CUT_SOME_BITS) { for (uint32_t n = 0; n < SECTOR_BYTES; n++) at[n] |= (uint8_t)chance(256); return -1; }
    if (cuts() && cut_way == CUT_FIRST_PART) most = chance(SECTOR_BYTES);
    memset(at, 0xFF, most);
    if (cuts() && cut_way == CUT_ONE_BIT_SHORT) at[left] = (uint8_t)was;
    return cuts() ? -1 : 0;
}
static int chip_write(void *self, uint32_t to, const void *from, uint32_t n)
{
    (void)self;
    if (!inside(to, n) || to / PAGE_BYTES != (to + n - 1u) / PAGE_BYTES || !n) abort();
    if (!act_begins(to - to % SECTOR_BYTES, to % SECTOR_BYTES / PAGE_BYTES, n)) return -1;
    writes++;
    uint8_t *at = chip + to - PLACES_FROM;
    const uint8_t *what = from;
    uint32_t most = cuts() && cut_way == CUT_FIRST_PART ? chance(n) : n, wrong = chance(n);
    for (uint32_t b = 0; b < most; b++) at[b] &= (uint8_t)(what[b] | (cuts() && cut_way == CUT_SOME_BITS ? chance(256) : 0u));
    for (uint32_t b = 0; b < n && what[wrong] == 0xFF; b++) wrong = (wrong + 1u) % n;
    uint8_t bit = (uint8_t)(~what[wrong] & (what[wrong] + 1u));
    if ((cuts() && cut_way == CUT_ONE_BIT_SHORT) || (spoil_at == acts && spoil_way == WRONG_BIT)) at[wrong] |= bit;
    if (spoil_at == acts && spoil_way == WEAK_BIT) { weak_at = to + wrong; weak_bit = bit; }
    return cuts() ? -1 : 0;
}
static int chip_rest(void *self) { (void)self; return 0; }
static const flash_t FLASH = {0, chip_read, chip_erase, chip_write, chip_rest};

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static void main_loop(void)
{
    store_weighs(&in, &writer);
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
static void tap(uint32_t button) { press(button); let(button); if (button == BACK) wait(6); }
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
typedef struct { uint32_t span; uint16_t key, nodes, at; int16_t live, before; uint8_t pad, on, full; node_t node[LINE_NODES]; } shape_t;
static uint32_t lines_kept(const lines_t *l, shape_t *to)
{
    uint32_t n = 0;
    for (uint32_t key = 0; key < KEY_LIVE; key++) for (const line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state != LINE_ON || e->key != key || n == 8u) continue;
        to[n] = (shape_t){.key = e->key, .nodes = e->nodes, .span = e->span, .at = e->at, .full = e->full, .live = e->live, .before = e->before, .pad = e->pad, .on = 1};
        for (uint32_t p = 0, b = e->head; p < e->nodes; p++, b = l->node[b].next) to[n].node[p] = l->node[b];
        n++;
    }
    return n;
}
static int same_lines(const shape_t *a, const shape_t *b, uint32_t count)
{
    for (uint32_t n = 0; n < count; n++) {
        if (a[n].key != b[n].key || a[n].nodes != b[n].nodes || (a[n].nodes && (a[n].span != b[n].span || a[n].at != b[n].at || a[n].full != b[n].full)) || a[n].live != b[n].live || a[n].before != b[n].before || a[n].pad != b[n].pad) return 0;
        for (uint32_t p = 0; p < a[n].nodes; p++) if (a[n].node[p].at != b[n].node[p].at || a[n].node[p].value != b[n].node[p].value) return 0;
    }
    return 1;
}
static shape_t shaped[2][8];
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
    for (uint32_t n = 0; n < CLICK_EDGES - 1u; n++) { instrument_turn(&in, K8, -TURN_SLOW); wait(8); }
    EXPECT("one click of K8 is one place, slow as it is", in.store.place == PLACE_LAST - 1u);
    turn_to(K8, 40);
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
    for (uint32_t n = 0; n < 40; n++) { instrument_turn(&in, K6, n < 20 ? 300 : -290); wait(50); }
    in.moment[7] = in.now;
    in.moment[7].used = 1;
    in.now.arps = 0;
    tempo_set(&in, 133500);
    wait(3000);
    tap(PLAY);
    wait(200);
    levels_out(&in, &in.now);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (!loop_full(&in.loops.loop[pad])) in.now.level[pad] = 96;
    uint32_t loops = loops_sum(&in.loops), lines = lines_kept(&in.lines, shaped[0]);
    now = in.now;
    in.moment[3].used = 0;
    memcpy(moment, in.moment, sizeof moment);
    memset(&moment[3], 0, sizeof moment[3]);
    EXPECT("moves were caught", lines);
    open_store();
    tap(OCTAVE_UP);
    EXPECT("stored", in.store.state == STORE_DONE);
    power_on();
    EXPECT("the base state again", !plays(&in) && in.beat.bpm == 120000);
    load(1);
    EXPECT("the loops are the same", loops_sum(&in.loops) == loops);
    EXPECT("the moves are the same", lines_kept(&in.lines, shaped[1]) == lines && same_lines(shaped[0], shaped[1], lines));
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
    EXPECT("and the emptied moment is still empty", !memcmp(moment, in.moment, sizeof moment));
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
    press(OCTAVE_UP); wait(1010); let(OCTAVE_UP);
    EXPECT("ours again", in.store.state == STORE_DONE && !in.places.place[0].holds);
    power_on();
    EXPECT("is the first base state", in.now.value[0][J_KEYS] != 5000);
}

static void many_notes(void)
{
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        loop_t p = LOOP_NEW;
        p.content = p.copied = LONGEST;
        p.state = LOOP_PLAYING;
        p.chain = (uint8_t)chain_new(&in.loops);
        for (uint32_t n = 0; n < 128; n++) (void)chain_add(&in.loops, p.chain, (note_t){(uint16_t)(n * 470u), 200, NO_NOTE, (uint8_t)(n % 60u + 30u), 100, (uint8_t)(n % 5u), 0});
        in.loops.loop[pad] = p;
    }
    in.loops.stopped = 1;
}

static void full(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    for (uint32_t n = 1; n <= PLACE_LAST; n++) { in.now.root = (uint8_t)n; open_store(); turn_to(K1, 2); EXPECT("next place", in.store.place == n); tap(OCTAVE_UP); wait(1100); }
    EXPECT("six places", kept() == PLACE_LAST);
    open_store();
    EXPECT("full: none is offered", in.store.state == STORE_OPEN && !in.store.place && !store_offers(&in));
    turn_to(K8, 1);
    EXPECT("until K8 chooses one", in.store.place == 1 && store_offers(&in));
    turn_to(K1, 2);
    tap(OCTAVE_DOWN);
    many_notes();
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

static uint8_t raw[PLACE_SECTORS * SECTOR_ROOM];
static uint32_t raw_count, stored_what, stored_place;
static uint32_t puts_raw(uint32_t place, uint32_t holds, uint32_t count)
{
    raw_t from = {raw, raw_count = count};
    for (uint32_t n = 0; n < count; n++) raw[n] = (uint8_t)chance(256);
    return places_put(&in.places, &FLASH, &writer, place, holds, (const uint8_t[4]){0}, raw_says, &from);
}
static int stores_pairing(void) { raw_t from = {raw, raw_count}; return places_put(&in.places, &FLASH, &writer, PLACE_PAIRING, HOLDS_PAIRING, (const uint8_t[4]){0}, raw_says, &from) == PUT_DONE; }
static int stores_set(void)
{
    in.store = (store_t){.state = STORE_WRITES, .what = (uint8_t)stored_what, .place = (uint8_t)stored_place};
    store_writes(&in, &FLASH, &writer);
    return in.store.state == STORE_DONE;
}
static uint32_t held(const places_t *p, uint32_t place)
{
    const place_t *there = &p->place[place];
    if (!there->holds) return 0;
    reader_t r;
    uint32_t sum = check_of(there->holds, there->tells, sizeof there->tells);
    reader_start(&r, &FLASH, there);
    for (;;) { uint8_t byte = (uint8_t)reader_byte(&r); if (r.over) return sum; sum = check_of(sum, &byte, 1); }
}

static void fewest(const char *what, int (*stores)(void), uint32_t place, uint32_t sectors, uint32_t pages)
{
    acts = erases = writes = 0;
    EXPECT(what, stores());
    const place_t *there = &in.places.place[place];
    uint32_t n = 0;
    printf("%s:", what);
    for (uint32_t part = 0; part < there->parts; part++) {
        uint32_t sector = sector_at(there->sector[part]), bytes = SECTOR_HEAD + there->length[part];
        EXPECT("one erase before the pages of a sector", done[n].sector == sector && done[n].page == ERASED);
        n++;
        for (uint32_t page = 1; page * PAGE_BYTES < bytes; page++, n++) EXPECT("every page once and filled", done[n].sector == sector && done[n].page == page && done[n].bytes == (bytes - page * PAGE_BYTES < PAGE_BYTES ? bytes - page * PAGE_BYTES : PAGE_BYTES));
        EXPECT("the page with the head comes last", done[n].sector == sector && !done[n].page && done[n].bytes == (bytes < PAGE_BYTES ? bytes : PAGE_BYTES));
        n++;
        printf(" 0x%X %u bytes", sector, bytes);
    }
    printf(", %u erases, %u pages\n", erases, writes);
    EXPECT("and nothing else", n == acts && erases == there->parts);
    EXPECT("the fewest acts", erases == sectors && writes == pages);
}

static void cut_everywhere(const char *what, int (*stores)(void), uint32_t place)
{
    static uint8_t before[sizeof chip];
    places_t was, after;
    memcpy(before, chip, sizeof chip);
    places_find(&in.places, &FLASH);
    was = in.places;
    uint32_t sum[PLACES], olds = 0, news = 0;
    for (uint32_t p = 0; p < PLACES; p++) sum[p] = held(&was, p);
    acts = 0;
    EXPECT("whole without a cut", stores());
    uint32_t last = acts, fresh = held(&in.places, place);
    EXPECT("the new one differs", fresh != sum[place]);
    for (uint32_t at = 1; at <= last; at++) for (uint32_t way = 0; way < CUT_WAYS; way++) {
        memcpy(chip, before, sizeof chip);
        in.places = was;
        acts = 0;
        cut_at = at;
        cut_way = way;
        (void)stores();
        cut_at = 0;
        places_find(&after, &FLASH);
        uint32_t there = held(&after, place);
        if (at == last && way != CUT_BEFORE) EXPECT("a cut in the last act leaves the old one or the new one", there == fresh || (there == sum[place] && way != CUT_AFTER));
        else EXPECT("a cut before the last act leaves the old one", there == sum[place]);
        olds += there == sum[place];
        news += there == fresh;
        for (uint32_t p = 0; p < PLACES; p++) EXPECT("the other places stay", p == place || held(&after, p) == sum[p]);
        in.places = after;
        EXPECT("and the next store works", stores() && held(&in.places, place) == fresh);
    }
    printf("%s: %u acts cut in %u ways, the old one %u times, the new one %u times\n", what, last, (uint32_t)CUT_WAYS, olds, news);
}

static void wrong_pages(int (*stores)(void), uint32_t place)
{
    static uint8_t before[sizeof chip];
    places_t was, after;
    uint8_t frees[PLACE_SECTORS];
    places_find(&in.places, &FLASH);
    was = in.places;
    for (uint32_t n = places_free(&was, frees); n; n--) memset(chip + frees[n - 1u] * SECTOR_BYTES, 0, SECTOR_BYTES);
    memcpy(before, chip, sizeof chip);
    uint32_t old = held(&was, place);
    acts = 0;
    EXPECT("whole on a good chip", stores());
    uint32_t last = acts, fresh = held(&in.places, place);
    for (uint32_t at = 1; at <= last; at++) for (uint32_t way = WRONG_BIT; way <= NOT_ERASED; way++) {
        if ((done[at - 1u].page == ERASED) != (way == NOT_ERASED)) continue;
        memcpy(chip, before, sizeof chip);
        in.places = was;
        acts = weak_bit = 0;
        spoil_at = at;
        spoil_way = way;
        EXPECT("a page that is not what was written fails", !stores());
        EXPECT("and nothing is written after it", acts == at + (way == NOT_ERASED));
        spoil_at = 0;
        places_find(&after, &FLASH);
        EXPECT("the old one stands", held(&after, place) == (at == last && way == WEAK_BIT ? fresh : old));
    }
}

static void fewest_and_cut(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    tap(PLAY);
    wait(100);
    stored_what = 0;
    stored_place = 1;
    fewest("a small set", stores_set, 1, SMALL_SECTORS, SMALL_PAGES);
    fewest("a small set over an old one", stores_set, 1, SMALL_SECTORS, SMALL_PAGES);
    for (uint32_t n = 0; n < 9; n++) EXPECT("stored again and again", stores_set());
    tempo_set(&in, 98000);
    cut_everywhere("a small set", stores_set, 1);
    for (uint32_t m = 0; m < MOMENTS; m++) for (uint32_t d = 0; d < KEY_LOOPS; d += 2u) if (key_stored(d)) *set_at(&in.moment[m], d) = (int16_t)(d * 7u % 16000u);
    cut_everywhere("ten moments of their own", stores_set, 1);
    wrong_pages(stores_set, 1);
    uint32_t fresh = loops_sum(&in.loops);
    power_on();
    load(1);
    EXPECT("the loops come back after all that", fresh && loops_sum(&in.loops) == fresh);
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    tap(PLAY);
    wait(100);
    EXPECT("a small one before the full one", stores_set());
    power_on();
    many_notes();
    fresh = loops_sum(&in.loops);
    cut_everywhere("2,048 notes", stores_set, 1);
    fewest("2,048 notes", stores_set, 1, FULL_SECTORS, FULL_PAGES);
    wrong_pages(stores_set, 1);
    power_on();
    EXPECT("stored whole after all that", in.places.place[1].holds == HOLDS_SET);
    load(1);
    wait(300);
    EXPECT("and it is the full one", loops_sum(&in.loops) == fresh);
    memset(chip, 0xFF, sizeof chip);
    places_find(&in.places, &FLASH);
    raw_count = 105;
    for (uint32_t round = 0; round < 2; round++) {
        for (uint32_t n = 0; n < raw_count; n++) raw[n] = (uint8_t)chance(256);
        cut_everywhere(round ? "another pairing" : "the first pairing", stores_pairing, PLACE_PAIRING);
        fewest("a pairing", stores_pairing, PLACE_PAIRING, 1, 1);
    }
    wrong_pages(stores_pairing, PLACE_PAIRING);
}

static void base_taken_away(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    stored_what = 0;
    while (STORES[stored_what] != HOLDS_START) stored_what++;
    stored_place = 0;
    for (uint32_t n = 1; n <= 2; n++) { in.now.value[0][J_KEYS] = (int16_t)(n * 1000u); EXPECT("the base state", stores_set()); }
    stored_place = 1;
    erases = writes = 0;
    cut_everywhere("the base state taken away", stores_set, PLACE_START);
    EXPECT("none is left", !kept());
    stored_place = 0;
    EXPECT("and another can be stored", stores_set() && kept() == 1);
}

static void room_for_two(void)
{
    memset(chip, 0xFF, sizeof chip);
    places_find(&in.places, &FLASH);
    for (uint32_t place = PLACE_START; place < PLACE_LAST; place++) EXPECT("a place of one sector", puts_raw(place, place ? HOLDS_SOUND : HOLDS_START, 300) == PUT_DONE);
    acts = 0;
    uint32_t last = puts_raw(PLACE_LAST, HOLDS_LOOPS, SECTOR_ROOM + 1u);
    EXPECT("two sectors would leave no room to replace: refused before anything is erased", last == PUT_FULL && !acts);
    if (last == PUT_FULL) EXPECT("one sector fits", puts_raw(PLACE_LAST, HOLDS_LOOPS, SECTOR_ROOM) == PUT_DONE);
    for (uint32_t round = 0; round < PLACES; round++) {
        EXPECT("a new pairing in a full keyboard", puts_raw(PLACE_PAIRING, HOLDS_PAIRING, 105) == PUT_DONE);
        EXPECT("a place replaced in a full keyboard", puts_raw(round % PLACE_PAIRING, HOLDS_SOUND, 300 + round) == PUT_DONE);
        EXPECT("two sectors are refused", puts_raw(1, HOLDS_LOOPS, SECTOR_ROOM + 1u) == PUT_FULL);
        EXPECT("all eight are there", kept() == PLACES);
    }
}

static void spoiled(void)
{
    static uint8_t good[sizeof chip];
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    tap(PLAY);
    wait(100);
    for (uint32_t d = 0; d < KEY_LOOPS; d += 2u) if (key_stored(d)) *set_at(&in.moment[2], d) = (int16_t)(d * 7u % 16000u);
    open_store();
    tap(OCTAVE_UP);
    wait(1100);
    uint32_t length = in.places.place[1].length[0];
    EXPECT("enough to spoil", length > 600u && in.places.place[1].parts == 1u);
    memcpy(good, chip, sizeof chip);
    for (uint32_t n = 0; n < 400; n++) {
        memcpy(chip, good, sizeof chip);
        uint32_t at = chance(SECTOR_HEAD + 600u);
        for (uint32_t s = 0; s < PLACE_SECTORS; s++) if (chip[s * SECTOR_BYTES] != 0xFF) { uint32_t was = chip[s * SECTOR_BYTES + at]; chip[s * SECTOR_BYTES + at] ^= (uint8_t)(1u << chance(8)); EXPECT("a flip", chip[s * SECTOR_BYTES + at] != was); }
        places_find(&in.places, &FLASH);
        EXPECT("one wrong bit is never taken for a set", !kept());
    }
    for (uint32_t layout = 0; layout < 256u; layout++) {
        memcpy(chip, good, sizeof chip);
        for (uint32_t s = 0; s < PLACE_SECTORS; s++) {
            sector_head_t h;
            memcpy(&h, chip + s * SECTOR_BYTES, sizeof h);
            if (h.magic != PLACE_MAGIC) continue;
            h.layout = (uint8_t)layout;
            h.head_check = check_of(0, &h, sizeof h - 4u);
            memcpy(chip + s * SECTOR_BYTES, &h, sizeof h);
        }
        places_find(&in.places, &FLASH);
        EXPECT("only the present layout is read", kept() == (layout == PLACE_LAYOUT));
    }
    for (uint32_t at = 0; at < length; at++) {
        uint32_t is = good[SECTOR_HEAD + at];
        if (!is || is > LOOP_COUNT) continue;
        for (uint32_t other = 1; other < 4u; other++) {
            if (other == is) continue;
            memcpy(chip, good, sizeof chip);
            chip[SECTOR_HEAD + at] = (uint8_t)other;
            sector_head_t h;
            memcpy(&h, chip, sizeof h);
            h.check = check_of(0, chip + SECTOR_HEAD, h.length);
            h.head_check = check_of(0, &h, sizeof h - 4u);
            memcpy(chip, &h, sizeof h);
            places_find(&in.places, &FLASH);
            bring_asks(&in, 1);
            wait(120);
            loops_clear(&in.loops, instrument_tick(&in));
            while (in.loops.backs) back_remove(&in.loops, 0);
            EXPECT("a pad named twice leaves no notes behind", !in.loops.notes_used);
        }
    }
    memcpy(chip, good, sizeof chip);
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
        if (n % 100u != 99u) continue;
        loops_clear(&in.loops, instrument_tick(&in));
        while (in.loops.backs) back_remove(&in.loops, 0);
        EXPECT("nonsense leaves no notes behind", !in.loops.notes_used);
    }
}

static void long_move(uint32_t key, uint32_t bend, uint32_t pad)
{
    line_t *e = lines_begin(&in.lines, key, pad, 0, value_rests(&in, key), ++in.loops.step);
    uint32_t span = loop_period(&in.loops.loop[pad]);
    e->loop_born = in.loops.loop[pad].born;
    (void)line_moves(&in.lines, e, span, 0, 0);
    for (uint32_t t = 0; t < span - 15u; t += 15u) { e->live = (int16_t)(t * bend % 16000u); (void)line_goes_on(&in.lines, e, t); }
    e->touched = HAND_OFF;
}

static void lines_are_sound(void)
{
    const lines_t *l = &in.lines;
    static uint8_t owners[LINE_NODES];
    uint32_t used = 0;
    memset(owners, 0, sizeof owners);
    for (const line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state == LINE_FREE) continue;
        EXPECT("inside its loop", e->state != LINE_COMING && (!line_runs(e) || e->at < e->span));
        for (uint32_t n = e->head, left = e->nodes; left; left--, n = l->node[n].next) { EXPECT("each bend has one owner, in its loop", n < LINE_NODES && !owners[n % LINE_NODES] && l->node[n % LINE_NODES].at < e->span); owners[n % LINE_NODES] = 1; used++; }
    }
    EXPECT("the count of bends", used == l->used);
    for (uint32_t n = l->free; n != NO_NODE && used <= LINE_NODES; n = l->node[n].next) used++;
    EXPECT("no bend is lost", used == LINE_NODES);
}

static int loops_have_notes(void) { for (uint32_t n = 0; n < LOOP_COUNT; n++) if (loop_full(&in.loops.loop[n]) && in.loops.loop[n].chain >= CHAIN_COUNT) return 0; return 1; }

static void hands_on_loops(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    in.loops.loop[1].copied = (uint16_t)(in.loops.loop[1].content / 2u);
    own_put(&in, 0, OWN_SWING, VALUE_TOP);
    uint32_t whole = loops_sum(&in.loops);
    stored_what = 0;
    stored_place = 1;
    press(GLOBE);
    wait(400);
    instrument_key(&in, LOW_F, 100);
    wait(700);
    EXPECT("twice as fast while it is held", in.loops.loop[0].speed == 1 && in.loops.loop[1].speed == 1);
    EXPECT("stored with the key held", stores_set());
    bring_asks(&in, 1);
    for (uint32_t n = 0; n < 4000 && in.bring.state != BRING_NONE; n++) turn();
    wait(50);
    EXPECT("the stored set has its own speed", in.loops.loop[0].speed == 0 && in.loops.loop[1].speed == 0);
    instrument_key(&in, LOW_F, 0);
    let(GLOBE);
    wait(50);
    EXPECT("and keeps it when the key comes up", in.loops.loop[0].speed == 0 && in.loops.loop[1].speed == 0);
    EXPECT("a loop with half of itself comes back, and all the rest", loops_sum(&in.loops) == whole);
    tap_pad(5);
    key(22, 300);
    tap_pad(5);
    wait(100);
    EXPECT("a sixth loop", loop_full(&in.loops.loop[5]));
    instrument_pad(&in, 5, 100);
    wait(100);
    bring_asks(&in, 1);
    wait(1200);
    instrument_pad(&in, 5, 0);
    EXPECT("the load took it from under the finger", !loop_full(&in.loops.loop[5]) && loops_have_notes());
    for (uint32_t n = 0; n < 6; n++) { tap(BACK); wait(300); EXPECT("undo finds only loops with notes", loops_have_notes()); }
}

#define STORED_FORM 0x58ab958au
static void hands_while_it_comes(void)
{
    enum { TURNED, PLAYED, BACK_KNOB, BACK_SEQ, MOMENT, STEP_BACK, ACTS };
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    tap(PLAY);
    wait(200);
    uint32_t keys[3] = {sound_key(SOUND_BASS, J_SHAPE), sound_key(SOUND_BASS, J_FILTER), sound_key(SOUND_BASS, J_DRIVE)};
    for (uint32_t n = 0; n < 3; n++) long_move(keys[n], 7u + n, 1);
    in.moment[2] = in.now;
    in.moment[2].used = 1;
    lines_keep(&in, 2, 1);
    line_sleeps(lines_find(&in.lines, keys[2]), in.loops.step - 5u);
    in.now.sung[3] = SOUND_LEAD + 1u;
    in.now.sung_note[3] = 61;
    (void)phrase_add(&in.phrase, 0, 200, 40, 90);
    (void)phrase_add(&in.phrase, 480, 100, 43, 70);
    in.phrase.sound = SOUND_PAD;
    phrase_t phrase = in.phrase;
    uint32_t whole = lines_kept(&in.lines, shaped[0]);
    uint32_t setups = 0;
    for (uint32_t m = 0; m < MOMENTS; m++) setups |= (uint32_t)(in.moment[m].used != 0) << m;
    EXPECT("two moves run, one sleeps for its setup", whole == 2);
    open_store();
    tap(OCTAVE_UP);
    EXPECT("stored", in.store.state == STORE_DONE);
    for (uint32_t act = 0; act < ACTS; act++) for (uint32_t after = 0; after < 14; after++) {
        power_on();
        in.now.value[0][J_SET] = (int16_t)place_value(J_SET, 0);
        in.moment[2].used = 0;
        bring_asks(&in, 1);
        for (uint32_t n = 0; n < 4000 && in.bring.state != BRING_LINES; n++) turn();
        EXPECT("moves are coming", in.bring.state == BRING_LINES);
        uint32_t used = 0;
        for (uint32_t m = 0; m < MOMENTS; m++) used |= (uint32_t)(in.moment[m].used != 0) << m;
        EXPECT("the setups of the set are all there", setups >> 2 & 1u && used == setups);
        if (act == PLAYED) play_pressed(&in);
        for (uint32_t n = 0; n < after && in.bring.state == BRING_LINES; n++) turn();
        if (act == TURNED) own_set(&in, NO_HOLD, K8, 5000);
        if (act == PLAYED) own_set(&in, NO_HOLD, K8, 5000);
        if (act == BACK_KNOB) own_set(&in, BACK, K8, 0);
        if (act == BACK_SEQ) { lines_stop_coming(&in); swap_keep(&in); lines_leave(&in, in.swapped_step, KEY_LIVE); }
        if (act == MOMENT) for (uint32_t n = 0; n < 200 && in.bring.state != BRING_NONE; n++) turn();
        if (act == MOMENT) moment_call(&in, 2);
        if (act == STEP_BACK) undo(&in);
        for (uint32_t n = 0; n < 200; n++) turn();
        EXPECT("the rest has come", in.bring.state == BRING_NONE);
        lines_are_sound();
        if (act == MOMENT) EXPECT("the setup has its three moves again", lines_find(&in.lines, keys[0]) && lines_find(&in.lines, keys[1]) && lines_find(&in.lines, keys[2]) && line_runs(lines_find(&in.lines, keys[2])));
        if (act == STEP_BACK) EXPECT("nothing of the set is left", !lines_kept(&in.lines, shaped[1]) && !in.phrase.count);
        if (act == TURNED && after > 12) EXPECT("the other moves are there", lines_find(&in.lines, keys[1]) && !lines_find(&in.lines, keys[2]) && lines_find(&in.lines, keys[0]) && !line_runs(lines_find(&in.lines, keys[0])));
    }
    uint32_t form = 2166136261u;
    for (uint32_t n = 0; n < sizeof chip; n++) if (chip[n] != 0xFFu) form = (form ^ chip[n] ^ n) * 16777619u;
    if (PLACE_LAYOUT != 4 || form != STORED_FORM) printf("layout %u, form 0x%08x\n", (unsigned)PLACE_LAYOUT, form);
    EXPECT("what is stored has a new layout number when its form changes", PLACE_LAYOUT == 4 && form == STORED_FORM);
    power_on();
    in.now.value[0][J_SET] = (int16_t)place_value(J_SET, 0);
    bring_asks(&in, 1);
    turn();
    phrase_opens(&in);
    EXPECT("no phrase is begun while a set comes", in.notice == SAYS_NOT_THERE && !in.takes_phrase);
    for (uint32_t n = 0; n < 400; n++) turn();
    EXPECT("the set's own phrase", !memcmp(&phrase, &in.phrase, sizeof phrase));
    power_on();
    load(1);
    EXPECT("moves, drum and phrase as they were", lines_kept(&in.lines, shaped[1]) == whole && same_lines(shaped[0], shaped[1], whole) && in.now.sung[3] == SOUND_LEAD + 1u && in.now.sung_note[3] == 61 && !memcmp(&phrase, &in.phrase, sizeof phrase));
}

static void a_sound_that_is_gone(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    in.now.value[SOUND_LEAD][J_SOUND] = (int16_t)snd_sound(SOUND_LEAD, 4)->number;
    set_inside(&in.now, SOUND_LEAD);
    in.now.value[SOUND_LEAD][J_FILTER] = 3000;
    set_t was = in.now;
    stored_what = 0;
    stored_place = 1;
    EXPECT("stored", stores_set());
    power_on();
    load(1);
    EXPECT("the same sound by its number", same_set(&in.now, &was) && in.notice == SAYS_LOADED);
    EXPECT("each number finds its sound", sound_there(SOUND_LEAD, (uint32_t)was.value[SOUND_LEAD][J_SOUND]));
    EXPECT("a number that is gone, or of another kind, is not there", !sound_there(SOUND_STAB, 0xEEEE) && !sound_there(SOUND_STAB, (uint32_t)was.value[SOUND_LEAD][J_SOUND]));
    static uint8_t bytes[64];
    uint32_t n = 0;
    {
        bytes[n++] = PART_NOW;
        bytes[n++] = (uint8_t)SND_KIT_NUMBER[2]; bytes[n++] = 0;
        for (uint32_t s = 0; s < SOUND_DRUMS; s++) { uint32_t want = s == SOUND_STAB ? 0xEEEEu : SND_SOUND[s * SND_STYLES + 3u].number; bytes[n++] = (uint8_t)want; bytes[n++] = (uint8_t)(want >> 8); }
        bytes[n++] = 0;
        bytes[n++] = PART_LOOPS; bytes[n++] = 0; bytes[n++] = 0;
        bytes[n++] = PART_END;
    }
    raw_t raw = {bytes, n};
    uint8_t tells[4] = {0};
    EXPECT("a set by hand", places_put(&in.places, &FLASH, &writer, 2, HOLDS_SET, tells, raw_says, &raw) == PUT_DONE);
    load(2);
    EXPECT("it opens, says so, and the first stab plays", in.notice == SAYS_SOUND_GONE && in.now.value[0][J_KIT] == SND_KIT_NUMBER[2] && in.now.value[SOUND_STAB][J_SOUND] == (int16_t)sound_first(SOUND_STAB, 0) && in.now.value[SOUND_PAD][J_SOUND] == (int16_t)snd_sound(SOUND_PAD, 3)->number);
    bytes[1] = bytes[2] = 0xEE;
    { uint32_t stab = SND_SOUND[SOUND_STAB * SND_STYLES + 3u].number; bytes[3 + 2 * SOUND_STAB] = (uint8_t)stab; bytes[4 + 2 * SOUND_STAB] = (uint8_t)(stab >> 8); }
    EXPECT("another by hand", places_put(&in.places, &FLASH, &writer, 2, HOLDS_SET, tells, raw_says, &raw) == PUT_DONE);
    load(2);
    EXPECT("a kit that is gone is said too", in.notice == SAYS_SOUND_GONE && in.now.value[0][J_KIT] == (int16_t)kit_first(0));
}

static void mine_by_pads(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    press(PATCH);
    EXPECT("nothing stored: no MINE", !(patch_there(&in) >> PATCHES_MINE & 1u));
    let(PATCH);
    in.now.sound = in.route.sound = SOUND_LEAD;
    in.now.value[SOUND_LEAD][J_SOUND] = (int16_t)snd_sound(SOUND_LEAD, 2)->number;
    set_fresh(&in.now, SOUND_LEAD);
    int16_t lead_was[J_IN_SET];
    uint32_t apart = 0;
    for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND && j != J_SOUND && set_base(&in.moment[0], SOUND_BASS, j) != set_base(&in.now, SOUND_LEAD, j)) { in.now.value[SOUND_LEAD][j] = (int16_t)set_base(&in.moment[0], SOUND_BASS, j); apart++; }
    EXPECT("a lead rests elsewhere than a bass", apart);
    in.now.value[SOUND_LEAD][J_FILTER] = 3000;
    memcpy(lead_was, in.now.value[SOUND_LEAD], sizeof lead_was);
    stored_what = 2; stored_place = 3;
    EXPECT("a lead stored", stores_set() && in.places.place[3].tells[0] == SOUND_LEAD && in.places.place[3].tells[1] == snd_sound(SOUND_LEAD, 2)->number);
    in.now.value[0][J_KIT] = (int16_t)SND_KIT_NUMBER[1];
    set_drums(&in.now);
    in.now.drum[2][K3] = 4321;
    stored_what = 3; stored_place = 5;
    EXPECT("a kit stored", stores_set() && in.places.place[5].tells[1] == SND_KIT_NUMBER[1]);
    stored_what = 0; stored_place = 1;
    EXPECT("and a set", stores_set());
    power_on();
    two_loops();
    uint32_t lead = (uint32_t)in.now.value[SOUND_LEAD][J_SOUND], kit = set_kit(&in.now), sum = loops_sum(&in.loops);
    int16_t bass[J_IN_SET];
    memcpy(bass, in.now.value[SOUND_BASS], sizeof bass);
    press(PATCH);
    EXPECT("MINE is there, the set stays dark in it", patch_there(&in) >> PATCHES_MINE & 1u && patch_mine(&in) == (1u << 2 | 1u << 4));
    in.now.value[0][J_FAMILY] = VALUE_TOP;
    bass[J_FAMILY] = VALUE_TOP;
    EXPECT("K1 at its end", patch_page(&in) == PATCHES_MINE);
    tap_pad(0); wait(200);
    EXPECT("the set does nothing here", !in.swapped && loops_sum(&in.loops) == sum);
    tap_pad(2); wait(200);
    EXPECT("the lead goes to the leads and into the hand", in.now.sound == SOUND_LEAD && in.now.value[SOUND_LEAD][J_SOUND] == (int16_t)snd_sound(SOUND_LEAD, 2)->number && in.now.value[SOUND_LEAD][J_FILTER] == 3000);
    for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) EXPECT("every value of the lead comes back", in.now.value[SOUND_LEAD][j] == lead_was[j]);
    EXPECT("the bass stays", !memcmp(bass, in.now.value[SOUND_BASS], sizeof bass));
    tap_pad(4); wait(200);
    EXPECT("the kit too, the loops play on", set_kit(&in.now) == 1u && in.now.drum[2][K3] == 4321 && in.now.sound == SOUND_LEAD && loops_sum(&in.loops) == sum);
    let(PATCH);
    tap(BACK);
    EXPECT("one step brings back what was before the hold", in.now.sound == SOUND_BASS && (uint32_t)in.now.value[SOUND_LEAD][J_SOUND] == lead && set_kit(&in.now) == kit && loops_sum(&in.loops) == sum);
}

static void every_kind_of_sound_comes_back(void)
{
    for (uint32_t s = SOUND_BASS; s < SOUND_DRUMS; s++) {
        memset(chip, 0xFF, sizeof chip);
        power_on();
        in.now.sound = in.route.sound = (uint8_t)s;
        uint32_t apart = 0;
        for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND && j != J_SOUND) {
            uint32_t other = s == SOUND_BASS ? SOUND_LEAD : SOUND_BASS;
            apart += set_base(&in.now, other, j) != set_base(&in.now, s, j);
            in.now.value[s][j] = (int16_t)set_base(&in.now, other, j);
        }
        in.now.value[s][J_ARP_OCTAVES] = (int16_t)set_base(&in.moment[0], SOUND_BASS, J_ARP_OCTAVES);
        int16_t was[J_IN_SET];
        memcpy(was, in.now.value[s], sizeof was);
        stored_what = 2; stored_place = 1;
        EXPECT("a sound of each kind stored", stores_set() && apart);
        power_on();
        press(PATCH);
        in.now.value[0][J_FAMILY] = VALUE_TOP;
        tap_pad(0);
        wait(200);
        let(PATCH);
        for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND) EXPECT("each of its values comes back", in.now.value[s][j] == was[j]);
    }
}

static void a_take_thrown_and_back_is_stored(void)
{
    for (uint32_t ms = 300; ms < 2600u; ms += 57u) {
        memset(chip, 0xFF, sizeof chip);
        power_on();
        tap_pad(0);
        for (uint32_t at = 0; at + 60u < ms; at += 60u) key(20 + at / 60u % 5u, 40);
        press(BACK); let(BACK);
        press(BACK); tap_pad(0); let(BACK);
        EXPECT("the take is back", loop_full(&in.loops.loop[0]));
        for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&in.loops.loop[pad])) for (uint32_t n = in.loops.chain[in.loops.loop[pad].chain].head; n != NO_NOTE; n = in.loops.note[n].next) EXPECT("no note lies past the end", in.loops.note[n].at < in.loops.loop[pad].content);
        int full = loop_full(&in.loops.loop[0]);
        stored_what = 0; stored_place = 1;
        EXPECT("stored", stores_set());
        power_on();
        load(1);
        EXPECT("the set opens", in.notice == SAYS_LOADED && loop_full(&in.loops.loop[0]) == full);
    }
}

static uint32_t moves_on_loops(void)
{
    uint32_t count = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) count += in.lines.line[n].state == LINE_ON && line_runs(&in.lines.line[n]);
    return count;
}

static void a_move_past_its_loop_is_stored(void)
{
    static const uint32_t LONG[] = {250, 300, 500, 1000}, TURN[] = {60, 170, 500, 1100}, REST[] = {0, 130, 300, 480};
    uint32_t tried = 0;
    for (uint32_t n = 0; n < 64u; n++) {
        memset(chip, 0xFF, sizeof chip);
        power_on();
        tap_pad(0); key(20, 60); wait(LONG[n / 16u]); tap_pad(0); wait(700);
        for (uint32_t part = 0; part < 2u; part++) { for (uint32_t at = 0; at < TURN[n / 4u % 4u]; at += 20u) { instrument_turn(&in, K4, at / 200u & 1u ? -300 : 300); wait(20); } if (!part) wait(REST[n % 4u]); }
        wait(700);
        for (uint32_t at = 0; at < 200u; at += 20u) { instrument_turn(&in, K6, 300); wait(20); }
        wait(700);
        uint32_t there = moves_on_loops();
        stored_what = 0; stored_place = 1;
        EXPECT("stored", stores_set());
        power_on();
        load(1);
        wait(300);
        EXPECT("every move comes back", moves_on_loops() == there);
        if (moves_on_loops() != there) printf("loop %u, turn %u, rest %u: %u of %u\n", LONG[n / 16u], TURN[n / 4u % 4u], REST[n % 4u], moves_on_loops(), there);
        tried += there > 1u;
    }
    EXPECT("with moves there to lose", tried > 30u);
}

static void one_bad_note_costs_one_note(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    wait(500);
    uint32_t kept = in.loops.chain[in.loops.loop[1].chain].count, last = in.loops.chain[in.loops.loop[1].chain].head;
    while (in.loops.note[last].next != NO_NOTE) last = in.loops.note[last].next;
    in.loops.note[last].part = KO_PART + 1u;
    stored_what = 0; stored_place = 1;
    EXPECT("stored", stores_set());
    power_on();
    load(1);
    EXPECT("the rest is there", in.notice == SAYS_LOADED && loop_full(&in.loops.loop[0]) && loop_full(&in.loops.loop[1]) && in.loops.chain[in.loops.loop[1].chain].count == kept - 1u);
}

static void what_a_loop_keeps_flat_comes_back(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    wait(500);
    hand_moves(&in, own_key(0, OWN_DELAY), 12287, 1, 0);
    wait(700);
    hand_moves(&in, own_key(1, OWN_FILTER), 3000, 0, 0);
    wait(300);
    hand_moves(&in, own_key(1, OWN_FILTER), 9000, 0, 0);
    wait(700);
    stored_what = 0; stored_place = 1;
    EXPECT("stored", stores_set());
    power_on();
    load(1);
    instrument_button(&in, PLAY, 1); instrument_button(&in, PLAY, 0);
    wait(300);
    const line_t *e = lines_find(&in.lines, own_key(1, OWN_FILTER));
    EXPECT("the loop's delay", in.loops.loop[0].own[OWN_DELAY] == 12287);
    EXPECT("and the other's move after it", e && line_runs(e));
}

static void a_move_inside_a_sound_keeps_its_number(void)
{
    static const struct { uint8_t job, kept; } NUMBER[] = {{J_REVERB, 1}, {J_FILTER, 4}, {J_LENGTH, 12}, {J_CLOUD, 18}, {J_WIDTH, 33}, {J_RELEASE, 44}, {J_CHORD_SPREAD, 78}, {J_GROOVE, 81}, {J_TRACK, 99}, {J_SUB_DOWN, 125}};
    for (uint32_t n = 0; n < sizeof NUMBER / sizeof *NUMBER; n++) for (uint32_t s = 0; s < SOUND_COUNT; s++) {
        EXPECT("the number a set is stored under stays", kept_of_key(s * JOB_ROOM + NUMBER[n].job) == s * JOB_ROOM + NUMBER[n].kept);
        EXPECT("and is found again", key_of_kept(s * JOB_ROOM + NUMBER[n].kept) == s * JOB_ROOM + NUMBER[n].job);
    }
    for (uint32_t key = KEY_DRUMS; key < KEY_LIVE; key++) EXPECT("a drum or a loop has one number", kept_of_key(key) == key && key_of_kept(key) == key);
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    wait(500);
    uint32_t key = sound_key(in.now.sound, J_ENVELOPE);
    for (uint32_t n = 0; n < 20u; n++) { hand_turns(&in, key, (int32_t)(3000u + n * 400u)); wait(20); }
    wait(700);
    const line_t *e = lines_find(&in.lines, key);
    EXPECT("a move of ENVELOPE is there", e && line_runs(e));
    uint32_t nodes = e ? e->nodes : 0u;
    stored_what = 0; stored_place = 1;
    EXPECT("stored", stores_set());
    power_on();
    load(1);
    wait(300);
    e = lines_find(&in.lines, key);
    EXPECT("and comes back to ENVELOPE", e && line_runs(e) && e->nodes == nodes);
}

static void a_change_that_waits_is_stored(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    two_loops();
    loop_t to = loop_wanted(&in.loops, 0);
    to.speed = 1;
    to.own[OWN_SPEED] = (int16_t)speed_value(1);
    loop_change(&in.loops, 0, to);
    EXPECT("it waits for the end of the lap", in.loops.loop[0].speed == 0 && in.loops.changes & 1u);
    stored_what = 0; stored_place = 1;
    EXPECT("stored while it waits", stores_set());
    power_on();
    bring_asks(&in, 1);
    wait(6000);
    EXPECT("and is there after loading", loop_full(&in.loops.loop[0]) && loop_wanted(&in.loops, 0).speed == 1);
}

static void a_hold_ended_by_hand(void)
{
    for (uint32_t late = 0; late < 500; late += 70) {
        power_on();
        two_loops();
        uint32_t beside = (in.loops.loop[1].origin - in.loops.top) % TICKS_A_BEAT;
        press(GLOBE);
        wait(400 + late);
        instrument_key(&in, LOW_F, 100);
        wait(300);
        let(GLOBE);
        press(KNOB_BANK);
        press(FADER_BANK);
        press(SEQ);
        for (uint32_t n = 0; n < 60; n++) { instrument_turn(&in, K3, -800); wait(8); }
        let(SEQ);
        let(FADER_BANK);
        let(KNOB_BANK);
        wait(9000);
        instrument_key(&in, LOW_F, 0);
        wait(300);
        uint32_t off = (in.loops.loop[1].origin - in.loops.top + TICKS_A_BEAT - beside) % TICKS_A_BEAT;
        EXPECT("a new speed under a held one begins where the loop has its beat", in.loops.loop[1].speed == -2 && (off < 3u || off > TICKS_A_BEAT - 3u));
    }
    for (uint32_t way = 0; way < 4; way++) {
        memset(chip, 0xFF, sizeof chip);
        power_on();
        two_loops();
        press(GLOBE);
        wait(400);
        instrument_key(&in, way & 1u ? LOW_E : LOW_F, 100);
        let(GLOBE);
        if (way > 1u) tap(PLAY);
        press(KNOB_BANK);
        press(FADER_BANK);
        press(SEQ);
        for (uint32_t n = 0; n < 60; n++) { instrument_turn(&in, K3, way & 1u ? 900 : -900); wait(20); }
        let(SEQ);
        let(FADER_BANK);
        let(KNOB_BANK);
        if (way > 1u) { wait(200); tap(PLAY); }
        wait(9000);
        EXPECT("the hold has ended under the key", !in.loops.loop[1].held);
        instrument_key(&in, way & 1u ? LOW_E : LOW_F, 0);
        wait(100);
        EXPECT("a speed that can be stored", in.loops.loop[1].speed >= -2 && in.loops.loop[1].speed <= 2);
        stored_what = 0;
        stored_place = 1;
        EXPECT("stored", stores_set());
        uint32_t whole = loops_sum(&in.loops);
        power_on();
        load(1);
        EXPECT("and it comes back", loops_sum(&in.loops) == whole && loop_full(&in.loops.loop[1]));
    }
    power_on();
    two_loops();
    wait(500);
    uint32_t place = (in.loops.loop[0].origin - in.loops.top) % TICKS_A_BEAT;
    press(GLOBE);
    wait(400);
    instrument_key(&in, LOW_F, 100);
    let(GLOBE);
    tap(PLAY);
    wait(333);
    tap(PLAY);
    instrument_key(&in, LOW_F, 0);
    wait(20);
    uint32_t now = (in.loops.loop[0].origin - in.loops.top) % TICKS_A_BEAT;
    EXPECT("a held double speed over a stop leaves the loop on the beat", now == place || now - place < 3u || place - now < 3u);
}

static void a_place_is_emptied(void)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    many_notes();
    open_store();
    EXPECT("room for it is seen when the page opens", !in.store.full && in.store.wants == 4 && in.store.frees == PLACE_SECTORS - 2u);
    tap(OCTAVE_UP);
    wait(1200);
    EXPECT("a large set is stored", in.places.place[1].holds == HOLDS_SET);
    uint32_t before = erases + writes, sum = loops_sum(&in.loops), parts = in.places.place[1].parts;
    open_store();
    turn_to(K8, -40);
    EXPECT("over itself it fits only if the new copy fits beside it", in.store.place == 1 && in.store.wants == parts && in.store.full == (parts > in.store.frees));
    turn_to(K8, 1);
    store_weighs(&in, &writer);
    EXPECT("a second one does not: said before anything is tried", in.store.full && in.store.wants > in.store.frees && in.store.frees == PLACE_SECTORS - parts - 2u);
    uint8_t states[LOOP_COUNT];
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) { states[pad] = in.loops.loop[pad].state; in.loops.loop[pad].state = LOOP_EMPTY; }
    in.revision++;
    wait(5);
    EXPECT("what is erased meanwhile weighs nothing", in.store.wants < 4);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) in.loops.loop[pad].state = states[pad];
    in.revision++;
    wait(5);
    turn_to(K1, 1);
    turn_to(K1, 1);
    EXPECT("a sound fits", !in.store.full && in.store.wants == 1);
    turn_to(K1, 9);
    EXPECT("EMPTY looks for a full place", STORES[in.store.what] == HOLDS_NOTHING && in.store.place == 1 && store_offers(&in) && !in.store.full);
    turn_to(K8, 1);
    EXPECT("an empty place offers nothing", !store_offers(&in));
    tap(OCTAVE_UP);
    EXPECT("until here nothing was written", erases + writes == before && in.store.state == STORE_OPEN);
    turn_to(K8, -1);
    tap(OCTAVE_UP);
    EXPECT("a short press empties nothing", in.store.state == STORE_OPEN && kept() == 1 && erases + writes == before);
    press(OCTAVE_UP); wait(900); turn_to(K8, 1); turn_to(K8, -1); wait(300); let(OCTAVE_UP);
    EXPECT("nor one with a turn in it", in.store.state == STORE_OPEN && kept() == 1);
    press(OCTAVE_UP); wait(1010); let(OCTAVE_UP);
    EXPECT("emptied", in.store.state == STORE_DONE && !kept() && loops_sum(&in.loops) == sum);
    EXPECT("by its sectors alone", erases + writes == before + parts);
    uint8_t sector[PLACE_SECTORS];
    EXPECT("all of them are free", places_free(&in.places, sector) == PLACE_SECTORS);
    wait(1200);
    open_store();
    tap(OCTAVE_UP);
    wait(1200);
    EXPECT("stored again", in.places.place[1].holds == HOLDS_SET);
    loops_clear(&in.loops, instrument_tick(&in));
    open_store();
    turn_to(K8, -40);
    tap(OCTAVE_UP);
    EXPECT("a small set over the large one frees its sectors", in.store.state == STORE_DONE && in.places.place[1].parts == 1 && places_free(&in.places, sector) == PLACE_SECTORS - 1u);
    for (uint32_t cut = 1; cut <= parts; cut++) for (uint32_t way = 0; way < CUT_WAYS; way++) {
        memset(chip, 0xFF, sizeof chip);
        power_on();
        many_notes();
        stored_what = 0;
        stored_place = 1;
        EXPECT("stored", stores_set());
        wait(1200);
        open_store();
        turn_to(K1, 9);
        acts = 0;
        cut_at = cut;
        cut_way = way;
        press(OCTAVE_UP); wait(1010); let(OCTAVE_UP);
        cut_at = 0;
        power_on();
        EXPECT("after a cut the set is whole or gone", !kept() || (in.places.place[1].holds == HOLDS_SET && in.places.place[1].parts == parts));
        if (kept()) { load(1); wait(300); EXPECT("whole means whole", loops_sum(&in.loops) == sum); }
    }
}

int main(void)
{
    mine_by_pads();
    every_kind_of_sound_comes_back();
    a_move_inside_a_sound_keeps_its_number();
    a_change_that_waits_is_stored();
    a_take_thrown_and_back_is_stored();
    a_move_past_its_loop_is_stored();
    one_bad_note_costs_one_note();
    what_a_loop_keeps_flat_comes_back();
    a_sound_that_is_gone();
    a_hold_ended_by_hand();
    hands_while_it_comes();
    hands_on_loops();
    page();
    comes_back();
    hands_and_guests();
    smaller();
    full();
    a_place_is_emptied();
    pairing();
    fewest_and_cut();
    base_taken_away();
    room_for_two();
    spoiled();
    printf("store: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
