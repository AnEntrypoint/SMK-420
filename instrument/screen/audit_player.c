/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "player.h"

enum { TAPE = 66400 };
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static screen_live_t live;
static screen_view_t view;
static screen_extra_t extra;
static uint32_t bad;

#define CHECK(right) check(__LINE__, (right))
#define TEXT(got, wanted) text_is(__LINE__, (got), (wanted))

static void check(uint32_t line, int right)
{
    if (right) return;
    bad++;
    printf("line %u is wrong\n", line);
}

static void text_is(uint32_t line, const char *got, const char *wanted)
{
    if (got && !strcmp(got, wanted)) return;
    bad++;
    printf("line %u: \"%s\" instead of \"%s\"\n", line, got ? got : "(none)", wanted);
}

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }

static void begin(void)
{
    instrument_begin(&in, &rig, sent, 0);
    memset(&live, 0, sizeof live);
    memset(&view, 0, sizeof view);
    memset(&extra, 0, sizeof extra);
}

static void holds_button(uint32_t button)
{
    in.controls.depth = 1;
    in.controls.order[0] = (uint8_t)button;
}

static void lets_go(void) { in.controls.depth = 0; }

static uint32_t control_of(uint32_t page, uint32_t job)
{
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) if (job_at(page, SIDE_SMK, c) == job) return c;
    printf("no control has job %u on page %u\n", job, page);
    exit(1);
}

static uint8_t stores_as(uint32_t holds)
{
    uint8_t what = 0;
    while (STORES[what] != holds) what++;
    return what;
}

static const char *given(uint32_t job, int32_t value)
{
    what_t w = {WHAT_VALUE, 0, (uint8_t)job, 0};
    return scr_given_at(&live, &in, &w, value);
}

static void names(void)
{
    begin();
    TEXT(given(J_TIME, 0), "1/64");
    TEXT(given(J_TIME, VALUE_TOP), "1/2");
    TEXT(given(J_ROLL, 0), "OFF");
    TEXT(given(J_ROLL, VALUE_TOP), "1/32");
    TEXT(given(J_RATE, 0), "1/1");
    TEXT(given(J_RATE, VALUE_TOP), "1/32");
    TEXT(given(J_SPEED, 0), "8 BARS");
    TEXT(given(J_SPEED, VALUE_TOP), "1/32");
    TEXT(given(J_MOD_RATE, 0), "8 BARS");
    TEXT(given(J_MOD_RATE, VALUE_TOP), "1/16");
    TEXT(given(J_ARP_RATE, 0), "ROLL");
    TEXT(given(J_ARP_RATE, VALUE_TOP), "1/32T");
    TEXT(given(J_ARP_DIRECTION, 0), "UP");
    TEXT(given(J_ARP_DIRECTION, VALUE_TOP), "PLAYED");
    TEXT(given(J_REPEAT_RATE, 0), "NATURAL");
    TEXT(given(J_REPEAT_RATE, VALUE_TOP), "1/32T");
    TEXT(given(J_SCALE_KIND, 0), "MINOR");
    TEXT(given(J_SCALE_KIND, VALUE_TOP), "WHOLE");
    static const char *const PAGES[PATCHES_MINE + 1] = {"PSY", "PSYDUB", "ROOTS", "DEEP", "KITS", "MINE"};
    TEXT(given(J_FAMILY, place_value(J_FAMILY, 0)), PAGES[patch_page(&in)]);
    in.now.value[0][J_FAMILY] = (int16_t)place_value(J_FAMILY, 4);
    TEXT(given(J_FAMILY, place_value(J_FAMILY, 4)), "KITS");
    TEXT(given(J_ARP_GATE, 0), "5");
    TEXT(given(J_ARP_GATE, VALUE_TOP), "150");
    TEXT(given(J_ARP_GATE, VALUE_TOP), "150");
    in.places.place[6].holds = HOLDS_KIT;
    TEXT(given(J_SET, VALUE_TOP), "6 KIT");
    TEXT(given(J_SET, VALUE_TOP), "6 KIT");
    CHECK(given(J_REVERB, VALUE_TOP) == 0);
}

static void tells(void)
{
    begin();
    char to[3][12];
    const char *kit = SND_KIT_NAME[set_kit(&in.now)], *sound = set_sound(&in.now, 0)->name;
    uint8_t said[4] = {5, (uint8_t)in.now.value[0][J_KIT], 1380 & 255, 1380 >> 8};
    char name[12];
    name[0] = 0;
    scr_say(name, sizeof name, kit);
    memset(to, 'x', sizeof to);
    scr_tells(to, HOLDS_NOTHING, said);
    TEXT(to[0], "");
    TEXT(to[1], "");
    TEXT(to[2], "");
    memset(to, 0, sizeof to);
    scr_tells(to, HOLDS_SET, said);
    TEXT(to[0], "5 LOOPS");
    TEXT(to[1], name);
    TEXT(to[2], "138.0");
    scr_tells(to, HOLDS_LOOPS, said);
    TEXT(to[0], "5 LOOPS");
    TEXT(to[1], "");
    TEXT(to[2], "138.0");
    scr_tells(to, HOLDS_KIT, said);
    TEXT(to[0], "KIT");
    TEXT(to[1], name);
    TEXT(to[2], "");
    scr_tells(to, HOLDS_START, said);
    TEXT(to[0], "START");
    TEXT(to[1], name);
    TEXT(to[2], "138.0");
    said[1] = (uint8_t)in.now.value[0][J_SOUND];
    name[0] = 0;
    scr_say(name, sizeof name, sound);
    scr_tells(to, HOLDS_SOUND, said);
    TEXT(to[0], "SOUND");
    TEXT(to[1], name);
    TEXT(to[2], "");
}

static void stored(uint32_t holds, uint32_t state, uint32_t place)
{
    in.store.what = stores_as(holds);
    in.store.state = (uint8_t)state;
    in.store.place = (uint8_t)place;
    memset(&view, 0, sizeof view);
    scr_player_store(&live, &in, &view);
}

static void store_closed(void)
{
    begin();
    in.ms = 5000;
    stored(HOLDS_SET, STORE_CLOSED, 0);
    CHECK(view.store == SCR_STORE_CLOSED);
    in.store.both_ms = 1000;
    in.ms = 1149;
    stored(HOLDS_SET, STORE_CLOSED, 0);
    CHECK(view.store == SCR_STORE_CLOSED);
    in.ms = 1150;
    stored(HOLDS_SET, STORE_CLOSED, 0);
    CHECK(view.store == SCR_STORE_OPENING);
    CHECK(view.progress == 15);
    in.ms = 3000;
    stored(HOLDS_SET, STORE_CLOSED, 0);
    CHECK(view.progress == 100);
}

static void store_keeps(void)
{
    begin();
    in.ms = 5000;
    in.beat.bpm = 138000;
    in.loops.loop[0].state = in.loops.loop[1].state = LOOP_MUTED;
    in.loops.stopped = 1;
    stored(HOLDS_SET, STORE_OPEN, 2);
    CHECK(view.store == SCR_STORE_EMPTY_PLACE);
    CHECK(view.keeps == 0);
    TEXT(view.store_what, "WHOLE SET");
    TEXT(view.store_where, "2 EMPTY");
    TEXT(view.store_now[0], "2 LOOPS");
    TEXT(view.store_now[2], "138.0");
    CHECK(view.store_now[1][0] != 0);
    TEXT(view.store_there[0], "");
    in.places.place[2].holds = HOLDS_LOOPS;
    in.places.place[2].tells[0] = 7;
    in.places.place[2].tells[2] = 1200 & 255;
    in.places.place[2].tells[3] = 1200 >> 8;
    stored(HOLDS_SET, STORE_OPEN, 2);
    CHECK(view.store == SCR_STORE_REPLACES);
    CHECK(view.keeps == 1);
    TEXT(view.store_where, "2 LOOPS");
    TEXT(view.store_there[0], "7 LOOPS");
    TEXT(view.store_there[1], "");
    TEXT(view.store_there[2], "120.0");
    stored(HOLDS_SET, STORE_OPEN, 0);
    CHECK(view.store == SCR_STORE_FULL);
    TEXT(view.store_where, "FULL");
    stored(HOLDS_SET, STORE_WRITES, 2);
    CHECK(view.store == SCR_STORE_WRITES);
    stored(HOLDS_SET, STORE_DONE, 3);
    CHECK(view.store == SCR_STORE_DONE);
    TEXT(view.store_where, "IN 3");
    stored(HOLDS_SET, STORE_FAILED, 2);
    CHECK(view.store == SCR_STORE_FAILED);
    TEXT(view.store_where, "2 LOOPS");
    in.store.full = 1;
    stored(HOLDS_SET, STORE_FAILED, 2);
    CHECK(view.store == SCR_STORE_NO_ROOM);
    stored(HOLDS_SET, STORE_OPEN, 2);
    CHECK(view.store == SCR_STORE_NO_ROOM);
    in.outside = 1;
    stored(HOLDS_SET, STORE_OPEN, 2);
    CHECK(view.store == SCR_STORE_PLAYS);
    in.outside = 0;
    in.store.full = 0;
    static const struct { uint8_t wants, frees, less; } ROOM[] = {{3, 1, 67}, {2, 1, 50}, {4, 4, 0}, {2, 4, 0}, {4, 0, 0}};
    for (uint32_t n = 0; n < sizeof ROOM / sizeof *ROOM; n++) {
        in.store.wants = ROOM[n].wants;
        in.store.frees = ROOM[n].frees;
        stored(HOLDS_SET, STORE_OPEN, 2);
        CHECK(view.too_big == ROOM[n].less);
        CHECK(view.fewer == (ROOM[n].frees != 0));
        stored(HOLDS_LOOPS, STORE_OPEN, 2);
        CHECK(view.fewer == (ROOM[n].frees != 0));
        stored(HOLDS_KIT, STORE_OPEN, 2);
        CHECK(view.fewer == 0);
    }
}

static void store_start(void)
{
    begin();
    in.ms = 5000;
    stored(HOLDS_START, STORE_OPEN, 0);
    CHECK(view.store == SCR_STORE_EMPTY_PLACE);
    TEXT(view.store_where, "MINE");
    TEXT(view.store_what, "START");
    in.places.place[PLACE_START].holds = HOLDS_START;
    stored(HOLDS_START, STORE_OPEN, 0);
    CHECK(view.store == SCR_STORE_REPLACES);
    in.outside = 1;
    stored(HOLDS_START, STORE_OPEN, 1);
    CHECK(view.store == SCR_STORE_PLAYS);
    TEXT(view.store_where, "OURS AGAIN");
    in.outside = 0;
    stored(HOLDS_START, STORE_OPEN, 1);
    CHECK(view.store == SCR_STORE_EMPTIES);
    TEXT(view.store_where, "MY START");
    stored(HOLDS_START, STORE_DONE, 1);
    CHECK(view.store == SCR_STORE_EMPTIED);
    TEXT(view.store_where, "START IS EMPTY");
}

static void store_empty(void)
{
    begin();
    in.ms = 1500;
    in.places.place[3].holds = HOLDS_SET;
    in.places.place[0].holds = HOLDS_START;
    stored(HOLDS_NOTHING, STORE_OPEN, 3);
    CHECK(view.store == SCR_STORE_EMPTIES);
    CHECK(view.progress == 0);
    TEXT(view.store_what, "EMPTY");
    TEXT(view.store_where, "3 WHOLE SET");
    in.store.empties_ms = 1000;
    stored(HOLDS_NOTHING, STORE_OPEN, 3);
    CHECK(view.store == SCR_STORE_EMPTYING);
    CHECK(view.progress == 50);
    in.ms = 3000;
    stored(HOLDS_NOTHING, STORE_OPEN, 3);
    CHECK(view.progress == 100);
    in.store.empties_ms = 0;
    stored(HOLDS_NOTHING, STORE_OPEN, 0);
    CHECK(view.store == SCR_STORE_NOTHING);
    TEXT(view.store_where, "TO EMPTY");
    stored(HOLDS_NOTHING, STORE_OPEN, 4);
    CHECK(view.store == SCR_STORE_NOTHING);
    TEXT(view.store_where, "TO EMPTY");
    stored(HOLDS_NOTHING, STORE_WRITES, 3);
    CHECK(view.store == SCR_STORE_EMPTY_WRITES);
    stored(HOLDS_NOTHING, STORE_DONE, 3);
    CHECK(view.store == SCR_STORE_EMPTIED);
    TEXT(view.store_where, "3 IS EMPTY");
    stored(HOLDS_NOTHING, STORE_FAILED, 3);
    CHECK(view.store == SCR_STORE_EMPTY_FAILED);
    TEXT(view.store_where, "3 WHOLE SET");
    stored(HOLDS_NOTHING, STORE_FAILED, 4);
    CHECK(view.store == SCR_STORE_GONE);
    TEXT(view.store_where, "4 IS GONE");
    in.outside = 1;
    stored(HOLDS_NOTHING, STORE_OPEN, 3);
    CHECK(view.store == SCR_STORE_PLAYS);
}

static void values(void)
{
    begin();
    in.now.sound = SOUND_LEAD;
    in.now.value[SOUND_LEAD][J_FILTER] = 3000;
    in.now.value[SOUND_LEAD][J_RESONANCE] = 205;
    in.now.value[SOUND_LEAD][J_ATTACK] = 101;
    in.now.value[SOUND_LEAD][J_DECAY] = 102;
    in.now.value[SOUND_LEAD][J_SUSTAIN] = 103;
    in.now.value[SOUND_LEAD][J_RELEASE] = 104;
    uint32_t c = control_of(PAGE_FIXED, J_FILTER);
    view.moves = 0xFFFF;
    live.extra.returns = 0xFFFF;
    scr_player_values(&live, &in, NO_HOLD, &view);
    CHECK(view.value[c] == 3000);
    CHECK(view.moves == 0);
    CHECK(live.extra.returns == 0);
    CHECK(view.given[c] == 0);
    CHECK(view.cutoff == 3000);
    CHECK(view.resonance == 205);
    CHECK(view.envelope[0] == 101 && view.envelope[1] == 102 && view.envelope[2] == 103 && view.envelope[3] == 104);
    static const uint8_t FILTERS[SOUND_COUNT] = {SCR_FILTER_BASS, SCR_FILTER, SCR_FILTER, SCR_FILTER_PAD, SCR_FILTER_DRUMS};
    for (uint32_t sound = 0; sound < SOUND_COUNT; sound++) {
        in.now.sound = (uint8_t)sound;
        scr_player_values(&live, &in, NO_HOLD, &view);
        CHECK(view.filters == FILTERS[sound]);
    }
    in.now.sound = SOUND_LEAD;
    in.lines.line[LINE_COUNT - 1].state = LINE_ON;
    in.lines.line[LINE_COUNT - 1].key = (uint16_t)sound_key(SOUND_LEAD, J_FILTER);
    scr_player_values(&live, &in, NO_HOLD, &view);
    CHECK(view.moves == 1u << c);
    in.lines.line[LINE_COUNT - 1].state = LINE_ASLEEP;
    scr_player_values(&live, &in, NO_HOLD, &view);
    CHECK(view.moves == 0);
    in.lines.line[0].state = LINE_ON;
    in.lines.line[0].key = (uint16_t)sound_key(SOUND_LEAD, J_REVERB);
    scr_player_values(&live, &in, NO_HOLD, &view);
    CHECK(view.moves == 0);
    in.briefs = 1;
    in.brief[0].key = (uint16_t)sound_key(SOUND_LEAD, J_FILTER);
    in.brief[0].was = 1234;
    scr_player_values(&live, &in, NO_HOLD, &view);
    CHECK(view.base[c] == 1234);
    CHECK(live.extra.returns == 1u << c);
    what_t level = {WHAT_LEVEL, 0, J_LEVEL_1, 0};
    CHECK(scr_base_at(&in, &level, F1) >= 12287 && scr_base_at(&in, &level, F1) <= 12288);
    what_t pads = {WHAT_PADS, 0, J_PUMP, 0};
    CHECK(scr_base_at(&in, &pads, K1) == job_base(J_PUMP));
    what_t drum = {WHAT_DRUM, 0, F3, 1};
    CHECK(scr_base_at(&in, &drum, F3) == 12288);
}

static void choices(void)
{
    begin();
    in.choices = 0x155;
    CHECK(scr_player_choices(&in) == 0x155);
    holds_button(SCALE);
    in.now.scales = 1;
    in.now.root = 14;
    CHECK(scr_player_choices(&in) == 1u << 2);
    in.now.scales = 0;
    CHECK(scr_player_choices(&in) == 0);
    holds_button(CHORD);
    in.now.sound = SOUND_STAB;
    in.now.chords = 1u << SOUND_STAB;
    in.now.chord[SOUND_STAB] = CHORDS + 3;
    CHECK(scr_player_choices(&in) == 1u << 3);
    in.now.chords = 1u << SOUND_BASS;
    CHECK(scr_player_choices(&in) == 0);
    holds_button(PARA);
    static const uint8_t MOVES[7] = {LOW_C, LOW_D, LOW_E, LOW_F, LOW_G, LOW_A, LOW_B}, WAVES[5] = {LOW_CS, LOW_DS, LOW_FS, LOW_GS, LOW_AS};
    for (uint32_t n = 0; n < 7u; n++) {
        in.now.moves[SOUND_STAB] = (uint8_t)n;
        in.now.wave[SOUND_STAB] = (uint8_t)(n % 5u);
        CHECK(scr_player_choices(&in) == (1u << MOVES[n] | 1u << WAVES[n % 5u]));
    }
    in.now.moves[SOUND_STAB] = SND_MOVED;
    in.now.wave[SOUND_STAB] = SND_WAVES;
    CHECK(scr_player_choices(&in) == 0);
    holds_button(FADER_BANK);
    in.picked_drum = 4;
    CHECK(scr_player_choices(&in) == 1u << 4);
    in.picked_drum = NOBODY;
    CHECK(scr_player_choices(&in) == 0);
}

static void chosen(void)
{
    begin();
    view.modes[SCR_MODE_LENGTHS] = "ANY BEAT";
    view.modes[SCR_MODE_LOW_KEYS] = "DRUMS";
    in.chosen = 2;
    view.page = PAGE_FX;
    TEXT(scr_player_chosen(&in, &view), "THROW DLY");
    view.page = PAGE_PARA;
    TEXT(scr_player_chosen(&in, &view), "SHAPE");
    view.page = PAGE_CHORD;
    TEXT(scr_player_chosen(&in, &view), "MINOR 7");
    view.page = PAGE_GLOBE;
    TEXT(scr_player_chosen(&in, &view), "CUT");
    in.chosen = LOW_CS;
    TEXT(scr_player_chosen(&in, &view), "ANY BEAT");
    in.chosen = LOW_DS;
    TEXT(scr_player_chosen(&in, &view), "DRUMS");
    view.page = PAGE_SEQ;
    CHECK(scr_player_chosen(&in, &view) == 0);
}

static const char *state(uint32_t page, uint32_t drum) { return scr_player_state(&live, &in, &view, page, drum); }

static void states(void)
{
    begin();
    static screen_drum_t drum[12];
    memcpy(drum[11].name, "SHAKER", 7);
    in.picked_loop = 15;
    TEXT(state(PAGE_LOOPS, NOBODY), "LOOP 16");
    TEXT(state(PAGE_LOOPS, NOBODY), "LOOP 16");
    TEXT(state(PAGE_LOOPS, 11), "DRUM 12");
    view.drum = drum;
    TEXT(state(PAGE_LOOPS, 11), "SHAKER");
    in.picked_loop = LOOP_COUNT;
    TEXT(state(PAGE_LOOPS, NOBODY), "");
    in.picked = 0;
    TEXT(state(PAGE_SEQ, NOBODY), "1");
    in.picked = 15;
    TEXT(state(PAGE_SEQ, NOBODY), "16");
    in.picked = LOOP_COUNT;
    TEXT(state(PAGE_SEQ, NOBODY), "");
    in.now.sound = SOUND_LEAD;
    TEXT(state(PAGE_PARA, NOBODY), set_sound(&in.now, SOUND_LEAD)->name);
    in.now.value[SOUND_LEAD][J_ARP_RATE] = (int16_t)place_value(J_ARP_RATE, 3);
    in.now.arps = 1u << SOUND_BASS;
    TEXT(state(PAGE_ARP, NOBODY), "OFF");
    in.now.arps = 1u << SOUND_LEAD;
    TEXT(state(PAGE_ARP, NOBODY), "1/4");
    in.now.value[0][J_REPEAT_RATE] = (int16_t)place_value(J_REPEAT_RATE, 5);
    in.now.repeats = 0;
    TEXT(state(PAGE_REPEAT, NOBODY), "OFF");
    in.now.repeats = 1;
    TEXT(state(PAGE_REPEAT, NOBODY), "1/16");
    in.now.chord[SOUND_LEAD] = 3;
    in.now.chords = 1u << SOUND_BASS;
    TEXT(state(PAGE_CHORD, NOBODY), "OFF");
    in.now.chords = 1u << SOUND_LEAD;
    TEXT(state(PAGE_CHORD, NOBODY), "MAJOR 7");
    in.now.scales = 0;
    TEXT(state(PAGE_SCALE, NOBODY), "OFF");
    in.now.scales = 1;
    in.now.root = 14;
    in.now.value[0][J_SCALE_KIND] = (int16_t)place_value(J_SCALE_KIND, 2);
    TEXT(state(PAGE_SCALE, NOBODY), "D DORIAN");
    in.beat.follows = 0;
    in.beat.bpm = 138500;
    in.beat.far_bpm = 90000;
    TEXT(state(PAGE_GLOBE, NOBODY), "138.5");
    in.beat.follows = 1;
    TEXT(state(PAGE_GLOBE, NOBODY), "90.0");
    TEXT(state(PAGE_FIXED, NOBODY), "");
}

static void flags(const char *wanted, uint32_t line)
{
    memset(&view, 0, sizeof view);
    scr_player_flags(&live, &in, &view);
    text_is(line, view.flags, wanted);
}

static void all_flags(void)
{
    begin();
    in.now.sound = SOUND_LEAD;
    in.now.arps = in.now.chords = 1u << SOUND_BASS;
    in.now.scales = 0;
    flags("", __LINE__);
    in.live = 1;
    in.now.arps = 1u << SOUND_LEAD;
    flags("LIVE ARP ", __LINE__);
    in.live = 0;
    in.now.arps = 0;
    in.now.chords = 1u << SOUND_LEAD;
    in.now.scales = 1;
    in.now.root = 14;
    in.now.value[0][J_SCALE_KIND] = 0;
    flags("CHORD D MINOR", __LINE__);
    in.route.out = 1;
    in.route.drums_low = 1;
    flags("DRUMS > KO", __LINE__);
    in.route.drums_low = 0;
    flags("KEYS > KO", __LINE__);
}

static void in_take(void)
{
    begin();
    in.far.there = 1;
    in.link.port = 0;
    in.far.state[FAR_LOOPS - 1] = FAR_RECORDS;
    in.loops.loop[LOOP_COUNT - 1].state = LOOP_PLAYING;
    CHECK(scr_in_take(&in) != 0);
    in.far.state[FAR_LOOPS - 1] = FAR_FINISHING;
    CHECK(scr_in_take(&in) != 0);
    memset(&view, 0, sizeof view);
    live.starts = 2;
    scr_player_notice(&live, &in, &view);
    TEXT(view.notice, "SMK IN TAKE");
    CHECK(view.alarm == 1);
    in.loops.stopped = 1;
    CHECK(!scr_in_take(&in));
    in.loops.stopped = 0;
    in.loops.loop[LOOP_COUNT - 1].state = LOOP_MUTED;
    CHECK(!scr_in_take(&in));
    in.loops.loop[LOOP_COUNT - 1].state = LOOP_PLAYING;
    in.far.state[FAR_LOOPS - 1] = 0;
    CHECK(!scr_in_take(&in));
    in.far.state[0] = FAR_RECORDS;
    CHECK(scr_in_take(&in) != 0);
    in.far.there = 0;
    CHECK(!scr_in_take(&in));
}

static void notice_at(uint32_t now_ms)
{
    memset(&view, 0, sizeof view);
    view.now_ms = now_ms;
    view.alarm = 1;
    view.notice = view.notice_small = view.notice_value = "x";
    scr_player_notice(&live, &in, &view);
}

static void starting(void)
{
    begin();
    in.revision = 5;
    notice_at(1000);
    TEXT(view.notice, "SMK-420");
    CHECK(view.alarm == 0 && view.notice_value == 0 && view.notice_small == 0);
    notice_at(2499);
    TEXT(view.notice, "SMK-420");
    notice_at(2500);
    CHECK(view.notice == 0);
    notice_at(2501);
    CHECK(view.notice == 0);
    begin();
    notice_at(1000);
    in.revision++;
    notice_at(1001);
    CHECK(view.notice == 0);
    begin();
    notice_at(1000);
    live.touched = 1;
    notice_at(1001);
    CHECK(view.notice == 0);
    begin();
    live.starts = 2;
    live.began_ms = 1000;
    for (uint32_t n = 0; n < 2u; n++) {
        memset(&view, 0, sizeof view);
        view.warns = SCR_WARNS_PADS;
        view.now_ms = n ? 6000 : 5999;
        live.touched = 0;
        scr_player_notice(&live, &in, &view);
        if (n) CHECK(view.notice == 0 && view.alarm == 0);
        else {
            TEXT(view.notice, "PADS UNEVEN");
            TEXT(view.notice_value, "RESTORE ON PC");
            CHECK(view.alarm == 1);
        }
    }
    memset(&view, 0, sizeof view);
    view.warns = SCR_WARNS_PADS;
    view.now_ms = 2000;
    live.touched = 1;
    scr_player_notice(&live, &in, &view);
    CHECK(view.notice == 0);
}

static void say(uint32_t what, uint32_t with)
{
    in.notice = (uint8_t)what;
    in.notice_with = (uint8_t)with;
    notice_at(20000);
}

static void notices(void)
{
    begin();
    live.starts = 2;
    in.ms = 10000;
    in.notice_ms = 9000;
    in.now.root = 2;
    in.now.value[0][J_SCALE_KIND] = 0;
    in.places.place[3].holds = HOLDS_SET;
    static const struct { uint8_t what, with; const char *text, *value; } SAID[] = {
        {SAYS_FULL, 0, "FULL", 0}, {SAYS_ALONE, 0, "ALONE", 0}, {SAYS_CLEAN, 0, "", 0}, {SAYS_DROP, 0, "", 0}, {SAYS_STOP, 0, "", 0}, {SAYS_PLAY, 0, "", 0},
        {SAYS_BACK, 3, "BACK", "LOOP 4"}, {SAYS_BACK, 3, "BACK", "LOOP 4"}, {SAYS_BACK, 15, "BACK", "LOOP 16"}, {SAYS_BACK, 16, "BACK", "SOUNDS"}, {SAYS_BACK, 255, "BACK", "SOUNDS"},
        {SAYS_THROWN, 0, "THROWN", "LOOP 1"}, {SAYS_STORED, 0, "KEPT", "A1"}, {SAYS_CALLED, 9, "CALLED", "A10"}, {SAYS_EMPTIED, 1, "EMPTIED", "A2"}, {SAYS_KEPT, 2, "KEPT", "LOOP 3"},
        {SAYS_NOT_THERE, 0, "NOTHING", 0}, {SAYS_CLEARED, 0, "ALL CLEAR", 0}, {SAYS_DROPPED, 0, "DROPPED", 0}, {SAYS_LOADED, 3, "LOADED", "3 WHOLE SET"}, {SAYS_ARP_LATCHED, 0, "LATCHED", 0},
        {SAYS_REPEAT_LATCHED, 0, "LATCHED", 0}, {SAYS_SCALE, 0, " ", "D MINOR"}, {SAYS_PADS, 1, "PADS", "MC-420"}, {SAYS_PADS, 0, "PADS", "SMK-420"},
        {SAYS_PHRASE_OFF, 0, "NO PHRASE", 0}, {SAYS_FLAT, 4, "STAYS FLAT", "LOOP 5"}, {SAYS_AUTOMATION, 0, "", 0}, {SAYS_SOUND_GONE, 3, "SOUND GONE", "3 WHOLE SET"},
    };
    for (uint32_t n = 0; n < sizeof SAID / sizeof *SAID; n++) {
        say(SAID[n].what, SAID[n].with);
        TEXT(view.notice, SAID[n].text);
        CHECK(view.alarm == 0);
        if (SAID[n].value) TEXT(view.notice_value, SAID[n].value);
        else CHECK(view.notice_value == 0);
    }
    say(SAYS_DRUM, 0);
    TEXT(view.notice, "DRUM <");
    say(SAYS_PHRASE, 0);
    TEXT(view.notice, "PHRASE");
    say(SAYS_NOTHING, 0);
    CHECK(view.notice == 0);
    say(SAYS_SOUND_GONE + 1, 0);
    CHECK(view.notice == 0);
    in.ms = 10499;
    say(SAYS_FULL, 0);
    TEXT(view.notice, "FULL");
    in.ms = 10500;
    say(SAYS_FULL, 0);
    CHECK(view.notice == 0);
    in.ms = 10000;
    live.touched = 1;
    live.touched_ms = 9001;
    say(SAYS_FULL, 0);
    CHECK(view.notice == 0);
    live.touched_ms = 9000;
    say(SAYS_FULL, 0);
    TEXT(view.notice, "FULL");
    live.touched_ms = 8999;
    say(SAYS_FULL, 0);
    TEXT(view.notice, "FULL");
}

static void loops_look(void)
{
    memset(&view, 0, sizeof view);
    scr_player_loops(&live, &in, 100, &view);
}

static void loops(void)
{
    begin();
    in.loops.top = instrument_tick(&in);
    in.loops.note[0].at = 0;
    in.loops.note[0].length = 1;
    in.loops.note[0].next = NO_NOTE;
    in.loops.note[0].velocity = 127;
    in.loops.note[0].part = 0;
    in.loops.chain[0].head = 0;
    in.loops.chain[0].count = 1;
    loop_t *p = &in.loops.loop[3];
    p->state = LOOP_PLAYING;
    p->chain = 0;
    p->content = p->copied = TICKS_A_BEAT;
    p->origin = in.loops.top;
    p->own[OWN_LEVEL] = 56 << 7;
    loops_look();
    CHECK(view.loop[3].level == 56);
    CHECK(view.loop[3].loud == 4);
    CHECK(live.shape[3] != 0);
    CHECK(view.erases == SCR_NOBODY);
    in.picked = 4;
    in.picked_loop = 7;
    loops_look();
    CHECK(view.picked == 4);
    holds_button(FADER_BANK);
    loops_look();
    CHECK(view.picked == 7);
    in.picked_loop = LOOP_COUNT;
    loops_look();
    CHECK(view.picked == 4);
    lets_go();
    in.pads = 1u << 5;
    in.pad_ms[5] = 1000;
    static const struct { uint16_t ms; uint8_t erases, progress; } HELD[] = {{2000, SCR_NOBODY, 0}, {2001, 5, 0}, {2500, 5, 50}, {3000, 5, 100}, {5000, 5, 100}};
    for (uint32_t n = 0; n < sizeof HELD / sizeof *HELD; n++) {
        in.ms = HELD[n].ms;
        loops_look();
        CHECK(view.erases == HELD[n].erases);
        CHECK(view.progress == HELD[n].progress);
    }
    in.pads_took = 1u << 5;
    loops_look();
    CHECK(view.erases == SCR_NOBODY);
}

static void lane(void)
{
    begin();
    uint32_t c = control_of(PAGE_FIXED, J_FILTER), key = sound_key(in.now.sound, J_FILTER);
    view.touched = SCR_NOBODY;
    extra.lanes = LANE_MOVE;
    scr_player_lane(&extra, &in, NO_HOLD, &view);
    CHECK(extra.lanes == LANE_NONE);
    view.touched = (uint8_t)c;
    extra.lanes = LANE_MOVE;
    scr_player_lane(&extra, &in, NO_HOLD, &view);
    CHECK(extra.lanes == LANE_NONE);
    line_t *e = &in.lines.line[0];
    e->state = LINE_ON;
    e->key = (uint16_t)key;
    e->live = 1600;
    e->pad = 0;
    scr_player_lane(&extra, &in, NO_HOLD, &view);
    CHECK(extra.lanes == LANE_FLAT);
    for (uint32_t n = 0; n < SCREEN_LANE; n++) CHECK(extra.lane[n] == 100);
    CHECK(extra.lane_written == SCREEN_LANE && extra.lane_at == 0 && extra.lane_from == 0);
    in.beat.at = (uint64_t)10000 << 32;
    loop_t *p = &in.loops.loop[0];
    p->state = LOOP_PLAYING;
    p->content = p->copied = 960;
    p->origin = 10000 - 480;
    in.lines.node[0].at = 0;
    in.lines.node[0].value = 8000;
    in.lines.node[0].next = NO_NODE;
    e->head = e->tail = 0;
    e->reads = NO_NODE;
    e->nodes = 1;
    e->span = 960;
    e->from = 240;
    e->at = 720;
    e->touched = HAND_WRITES;
    scr_player_lane(&extra, &in, NO_HOLD, &view);
    CHECK(extra.lanes == LANE_MOVE);
    for (uint32_t n = 0; n < SCREEN_LANE; n++) CHECK(extra.lane[n] == 500);
    CHECK(extra.lane_at == 119);
    CHECK(extra.lane_from == 8);
    CHECK(extra.lane_written == 17);
}

static void volumes(void)
{
    begin();
    in.ms = 5000;
    in.loops.loop[2].own[OWN_SHAPES + 3] = 1600;
    in.loops.loop[2].own[0] = 3200;
    in.shape[5] = 3200;
    in.far_means = 0x1234;
    scr_player_volumes(&extra, &in, NO_HOLD, 0);
    CHECK(extra.volumes[2][3] == 100);
    CHECK(extra.volumes[16][5] == 200);
    CHECK(extra.automation == AUTOMATION_OFF);
    CHECK(extra.loop == SCR_NOBODY);
    CHECK(extra.drum_held == 0 && extra.pad_held == 0);
    CHECK(extra.meant == 0x1234);
    CHECK(extra.tells == TELLS_NOTHING);
    in.automation = 1;
    scr_player_volumes(&extra, &in, NO_HOLD, 0);
    CHECK(extra.automation == AUTOMATION_LIVE);
    in.automation = 0;
    in.drum_held = 3;
    in.drum_held_ms = in.ms - HOLD_MS;
    scr_player_volumes(&extra, &in, NO_HOLD, 0);
    CHECK(extra.drum_held == 1);
    scr_player_volumes(&extra, &in, FX, 0);
    CHECK(extra.drum_held == 0);
    in.drum_held = NOBODY;
    in.loops.loop[2].state = LOOP_PLAYING;
    in.pads = 1u << 2;
    in.pad_ms[2] = in.ms - 199;
    scr_player_volumes(&extra, &in, NO_HOLD, 0);
    CHECK(extra.pad_held == 0);
    scr_player_volumes(&extra, &in, NO_HOLD, 1);
    CHECK(extra.pad_held == 1);
    in.pad_ms[2] = in.ms - 200;
    scr_player_volumes(&extra, &in, NO_HOLD, 0);
    CHECK(extra.pad_held == 1);
    CHECK(extra.loop == 2);
    CHECK(extra.own_works == 255);
    CHECK(extra.own[0] == 200);
    holds_button(FADER_BANK);
    scr_player_volumes(&extra, &in, FADER_BANK, 0);
    CHECK(extra.automation == AUTOMATION_HELD);
    CHECK(extra.loop == 2);
    CHECK(extra.pad_held == 0);
    in.pads = 0;
    in.picked_loop = 2;
    scr_player_volumes(&extra, &in, FADER_BANK, 0);
    CHECK(extra.pad_held == 1);
    CHECK(extra.loop == 2);
    CHECK(extra.automation == AUTOMATION_OFF);
    lets_go();
    in.notice_ms = 1000;
    static const struct { uint8_t says, tells; } TOLD[] = {{SAYS_AUTOMATION, TELLS_VOLUMES}, {SAYS_CLEAN, TELLS_CLEAN}, {SAYS_DROP, TELLS_DROP}};
    for (uint32_t n = 0; n < 3u; n++) {
        in.notice = TOLD[n].says;
        in.ms = 2499;
        scr_player_volumes(&extra, &in, NO_HOLD, 0);
        CHECK(extra.tells == TOLD[n].tells);
        in.ms = 2500;
        scr_player_volumes(&extra, &in, NO_HOLD, 0);
        CHECK(extra.tells == TELLS_NOTHING);
    }
    in.notice = SAYS_NOTHING;
    for (uint32_t tapped = 1; tapped <= 2u; tapped++) {
        in.tapped = (uint8_t)tapped;
        in.taps_ms[tapped - 1u] = 10000;
        in.ms = 11499;
        scr_player_volumes(&extra, &in, NO_HOLD, 0);
        CHECK(extra.tells == TELLS_TAP);
        in.ms = 11500;
        scr_player_volumes(&extra, &in, NO_HOLD, 0);
        CHECK(extra.tells == TELLS_NOTHING);
        in.taps_ms[tapped - 1u] = 0;
    }
    in.tapped = 0;
    in.controls.held = in.controls.pair;
    scr_player_volumes(&extra, &in, NO_HOLD, 0);
    CHECK(extra.tells == TELLS_FLAT);
}

static void look(uint32_t now_ms) { screen_player(&live, &in, now_ms, &view); }

static void whole(void)
{
    begin();
    in.beat.bpm = 138000;
    in.beat.follows = 0;
    in.station = 1;
    in.out.linked = 1;
    for (uint32_t m = 0; m < MOMENTS; m++) in.moment[m].used = 0;
    in.moment[0].used = in.moment[3].used = 1;
    in.route.drums_low = 1;
    in.loops.any_beat = 1;
    view.station = view.inputs = 7;
    view.filled = 0xFFFF;
    view.chosen = "x";
    look(1000);
    CHECK(view.tempo == 1380);
    CHECK(view.station == 1);
    CHECK(view.link == SCR_LINK_THERE);
    CHECK(view.filled == 9);
    CHECK(view.inputs == 0);
    CHECK(view.chosen == 0);
    CHECK(view.loud[0] == SCR_NOBODY && view.loud[1] == SCR_NOBODY && view.loud[2] == SCR_NOBODY);
    CHECK(view.extra == &live.extra);
    CHECK(view.picks == SCR_PICKS_NOTHING);
    TEXT(view.family, "BASS");
    TEXT(view.sound, set_sound(&in.now, SOUND_BASS)->name);
    TEXT(view.modes[SCR_MODE_LOW_KEYS], "DRUMS");
    TEXT(view.modes[SCR_MODE_LENGTHS], "ANY BEAT");
    TEXT(view.modes[SCR_MODE_IN1], "PLAIN");
    TEXT(view.modes[SCR_MODE_IN2], "PLAIN");
    in.station = 0;
    in.out.linked = 0;
    in.route.drums_low = 0;
    in.loops.any_beat = 0;
    in.beat.follows = 1;
    in.beat.far_bpm = 90000;
    in.picked_loop = 2;
    look(1001);
    CHECK(view.tempo == 900);
    CHECK(view.station == 0);
    CHECK(view.link == SCR_LINK_NONE);
    CHECK(view.picks == SCR_PICKS_LOOP);
    TEXT(view.modes[SCR_MODE_LOW_KEYS], "KEYS");
    TEXT(view.modes[SCR_MODE_LENGTHS], "POWERS");
    in.picked_loop = NOBODY;
    in.picked_far = 1;
    look(1002);
    CHECK(view.picks == SCR_PICKS_LOOP);
    uint32_t kick = 0, other = 0;
    while (kick < LOW_KEYS && !is_kick(&in.now, kick)) kick++;
    while (other < LOW_KEYS && is_kick(&in.now, other)) other++;
    CHECK(kick < LOW_KEYS && other < LOW_KEYS);
    in.picked_drum = (uint8_t)kick;
    look(1003);
    CHECK(view.picks == SCR_PICKS_KICK);
    in.drum_held = (uint8_t)other;
    in.ms = 1000;
    in.drum_held_ms = 0;
    look(1004);
    CHECK(view.picks == SCR_PICKS_DRUM);
    if (view.drum) TEXT(view.state, view.drum[other].name);
    else CHECK(view.state && !strncmp(view.state, "DRUM ", 5));
}

static void touches(void)
{
    begin();
    in.controls.place[2] = 100;
    look(1000);
    CHECK(view.touched == SCR_NOBODY);
    in.controls.place[2] = 200;
    look(1010);
    CHECK(view.touched == F3);
    look(3000);
    CHECK(view.touched == SCR_NOBODY);
    screen_touch(&live, K2, 3000);
    look(3001);
    CHECK(view.touched == K2);
    in.picked_loop = 2;
    look(3002);
    CHECK(view.touched == SCR_NOBODY);
    screen_touch(&live, K2, 3002);
    look(3003);
    CHECK(view.touched == K2);
    in.picked_drum = 1;
    look(3004);
    CHECK(view.touched == SCR_NOBODY);
}

static void keys_tell(void)
{
    begin();
    look(1000);
    CHECK(live.extra.tells == TELLS_NOTHING);
    in.route.far = 1;
    look(2000);
    CHECK(live.extra.tells == TELLS_KEYS);
    look(3199);
    CHECK(live.extra.tells == TELLS_KEYS);
    look(3200);
    CHECK(live.extra.tells == TELLS_NOTHING);
}

static void held_pages(void)
{
    begin();
    holds_button(FX);
    look(1000);
    CHECK(view.page == PAGE_FIXED);
    in.chosen = 2;
    look(1300);
    CHECK(view.page == PAGE_FX);
    CHECK(view.touched == SCR_LOW_KEY + 2);
    TEXT(view.chosen, "THROW DLY");
    CHECK(view.lower == 1);
    in.chosen = NOBODY;
    look(1301);
    CHECK(view.touched == SCR_NOBODY && view.chosen == 0);
    begin();
    holds_button(CHORD);
    in.choices = 1;
    in.chosen = 11;
    look(1000);
    CHECK(view.page == PAGE_CHORD);
    TEXT(view.chosen, "DUB MINOR");
    CHECK(view.lower == 0);
    begin();
    holds_button(FX);
    in.loops.loop[1].state = LOOP_PLAYING;
    in.pads = 1u << 1;
    look(1000);
    CHECK(view.page == PAGE_FX);
    begin();
    holds_button(SEQ);
    in.choices = 1;
    in.chosen = 2;
    look(1000);
    CHECK(view.page == PAGE_SEQ);
    CHECK(view.touched == SCR_NOBODY && view.chosen == 0);
    begin();
    holds_button(FADER_BANK);
    in.choices = 1;
    look(1000);
    CHECK(live.extra.automation == AUTOMATION_HELD);
}

int main(void)
{
    snd_rig_start(&rig, tape, sizeof tape, room);
    names();
    tells();
    store_closed();
    store_keeps();
    store_start();
    store_empty();
    values();
    choices();
    chosen();
    states();
    all_flags();
    in_take();
    starting();
    notices();
    loops();
    lane();
    volumes();
    whole();
    touches();
    keys_tell();
    held_pages();
    if (bad) printf("%u wrong on what the player sees\n", bad);
    return bad != 0;
}
