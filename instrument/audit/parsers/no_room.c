/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <string.h>
#include "../../controls/instrument.h"
#include "../../controls/lights.h"
#include "../../screen/player.h"
#include "../../screen/shown.h"
#include "by_hand.h"
typedef struct { uint32_t there, loops, notes, sum, parts; } held_t;
static screen_live_t live;
static screen_view_t view;
static screen_shown_t words;
static held_t held_in[PLACES];
static uint8_t chip_was[sizeof stub_chip];
static uint32_t odd, refused_open, refused_over, accepted, too_soon, silent, wrote, lost, percent;

static uint32_t sum_of_loops(void)
{
    uint32_t sum = 1;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        if (!loop_full(&in.loops.loop[pad])) continue;
        sum = (sum ^ (pad * 65536u + in.loops.loop[pad].content)) * 16777619u;
        for (uint32_t n = in.loops.chain[in.loops.loop[pad].chain].head; n != NO_NOTE; n = in.loops.note[n].next) sum = (sum ^ (in.loops.note[n].at << 12 ^ (uint32_t)in.loops.note[n].note << 24 ^ in.loops.note[n].length)) * 16777619u;
    }
    return sum;
}
static held_t now_here(void) { held_t h = {.there = 1}; h.loops = loops_there(&h.notes); h.sum = sum_of_loops(); return h; }
static void one_byte(void *self, writer_t *w) { (void)self; writer_byte(w, PART_END); }
static void put_small(uint32_t place, uint32_t holds) { const uint8_t tells[4] = {0}; if (places_put(&in.places, &STUB_FLASH, &writer, place, holds, tells, one_byte, 0) != PUT_DONE) { printf("the pairing or the start state cannot be put\n"); exit(2); } }
static void loops_of(uint32_t loops, uint32_t notes, uint32_t from)
{
    power_on(); wait(300);
    for (uint32_t pad = 0; pad < loops; pad++) {
        uint32_t begins = instrument_tick(&in) - 3840u;
        if (!loops_record(&in.loops, pad, begins, 0)) { printf("no take\n"); exit(2); }
        for (uint32_t n = 0; n < notes; n++) (void)chain_add(&in.loops, in.loops.loop[pad].chain, (note_t){(uint16_t)(3840u * n / notes), (uint16_t)(150u + n), 0, (uint8_t)(20u + (n * 7u + from + pad) % 90u), 100, KO_PART, 0});
        if (loops_finish(&in.loops, begins + 3840u, 0) != 3840u) { printf("no loop\n"); exit(2); }
    }
    in.loops.any_beat = 1;
    in.revision++;
    wait(100);
}
static void looks(void)
{
    for (uint32_t n = 0; n < 8u; n++) { turn(); store_weighs(&in, &writer); }
    screen_player(&live, &in, in.ms, &view);
    screen_shown(&view, &words);
}
static int said(const char *what) { for (uint32_t n = 0; n < sizeof words.line / sizeof *words.line; n++) if (strstr(words.line[n], what)) return 1; return 0; }
static uint32_t sectors_taken(void) { uint32_t taken = 0; for (uint32_t p = 0; p < PLACES; p++) taken += in.places.place[p].holds ? in.places.place[p].parts : 0u; return taken; }
static void old_ones_load(const char *when)
{
    for (uint32_t p = 1; p <= PLACE_LAST; p++) {
        if (!held_in[p].there) continue;
        power_on(); wait(100);
        in.notice = SAYS_NOTHING;
        bring_asks(&in, p);
        for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
        held_t is = now_here();
        if (in.notice == SAYS_LOADED && is.loops == held_in[p].loops && is.notes == held_in[p].notes && is.sum == held_in[p].sum) continue;
        if (lost++ < 4u) printf("%s: the set in place %u does not load as it was: notice %u, %u of %u loops, %u of %u notes\n", when, p, in.notice, is.loops, held_in[p].loops, is.notes, held_in[p].notes);
    }
}
static int page_opens(uint32_t place)
{
    if (!stands()) return 0;
    press(OCTAVE_DOWN); wait(10); press(OCTAVE_UP); wait(STORE_HOLD_MS + 60u); let(OCTAVE_DOWN); let(OCTAVE_UP); wait(40);
    if (in.store.state != STORE_OPEN) return 0;
    for (uint32_t most = 20; most && in.store.place != place; most--) { instrument_turn(&in, K8, in.store.place < place ? STORE_KNOB_STEP : -STORE_KNOB_STEP); wait(10); }
    looks();
    return in.store.place == place;
}
static void tries(uint32_t place, uint32_t loops, uint32_t notes, uint32_t from)
{
    loops_of(loops, notes, from);
    held_t made = now_here();
    if (!page_opens(place)) { printf("the page does not open on place %u\n", place); odd++; return; }
    int over = held_in[place].there != 0, warned = view.store == SCR_STORE_NO_ROOM;
    uint32_t taken = sectors_taken(), free_now = PLACE_SECTORS - taken, touched = stub_touched, much = view.too_big;
    if (warned) {
        percent += much != 0;
        if (!said("TOO BIG") || in.store.wants <= in.store.frees || (in.store.frees && !much)) { if (silent++ < 4u) printf("place %u, %u loops of %u notes: refused, wants %u, %u free, %u%% too big, says %s | %s\n", place, loops, notes, in.store.wants, in.store.frees, much, words.line[0], words.line[1]); }
    }
    uint32_t wants = in.store.wants;
    memcpy(chip_was, stub_chip, sizeof chip_was);
    press(OCTAVE_UP); wait(40); let(OCTAVE_UP);
    for (uint32_t n = 0; n < 4000u && in.store.state == STORE_WRITES; n++) turn();
    if (in.store.state == STORE_DONE) {
        accepted++;
        if (warned) { odd++; printf("place %u: said to be too big, and stored\n", place); }
        held_in[place] = made;
        held_in[place].parts = in.places.place[place].parts;
        return;
    }
    refused_open += warned;
    refused_over += over;
    looks();
    if (!warned && !said("TOO BIG")) { if (silent++ < 4u) printf("place %u, %u loops of %u notes: refused without a word about room: %s | %s\n", place, loops, notes, words.line[0], words.line[1]); }
    if (stub_touched != touched || memcmp(chip_was, stub_chip, sizeof chip_was)) { if (wrote++ < 4u) printf("place %u: refused, and %u erases or writes were done\n", place, stub_touched - touched); }
    if (wants && wants + 2u <= free_now) { if (too_soon++ < 4u) printf("place %u: %u sectors wanted, %u of %u stand free, and refused\n", place, wants, free_now, (uint32_t)PLACE_SECTORS); }
    wait(STORE_LEFT_MS + 500u);
    in.places = (places_t){0};
    old_ones_load(over ? "refused over itself" : "refused beside it");
}

int main(void)
{
    static const uint32_t LOOPS[] = {4, 8, 16, 16, 16}, NOTES[] = {100, 100, 32, 64, 120};
    for (uint32_t size = 0; size < 5u; size++) for (uint32_t both = 0; both < 2u; both++) {
        memset(stub_chip, 0xFF, sizeof stub_chip);
        memset(held_in, 0, sizeof held_in);
        power_on();
        if (both) { put_small(PLACE_PAIRING, HOLDS_PAIRING); put_small(PLACE_START, HOLDS_START); }
        for (uint32_t place = 1; place <= PLACE_LAST; place++) tries(place, LOOPS[size], NOTES[size], place * 13u);
        for (uint32_t round = 0; round < 2u; round++) for (uint32_t place = 1; place <= PLACE_LAST; place++) if (held_in[place].there) tries(place, LOOPS[size], NOTES[size], place * 13u + 40u + round);
        old_ones_load("at the end");
    }
    printf("%u sets stored, %u refused while the page is open, %u of them over an old one, %u with a share too big\n", accepted, refused_open, refused_over, percent);
    told("A54: a set that is refused is refused for room, and the page says so before anything is tried", !silent && !odd && refused_open && percent);
    told("A54: STORE does not refuse while room stands free", !too_soon);
    told("A54: a refusal erases and writes nothing", !wrote && refused_open);
    told("A54: after a refusal every old set loads whole", !lost && refused_open && refused_over);
    return wrong != 0;
}
