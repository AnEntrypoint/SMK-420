/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "live.h"
#include "shown.h"

static uint32_t bad;
static screen_view_t v;
static screen_shown_t shown;
static screen_extra_t extra;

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

static uint32_t control_of(uint32_t job)
{
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) if (scr_job(&v, c) == job) return c;
    printf("no control has job %u on page %u\n", job, v.page);
    exit(1);
}

static void clean(void)
{
    memset(&v, 0, sizeof v);
    memset(&extra, 0, sizeof extra);
    v.touched = v.erases = v.picked = SCR_NOBODY;
    v.take = NO_PAD;
    v.filters = SCR_FILTER;
    v.family = "BASS";
    v.flags = "ARP ";
    v.sound = "DEEP SUB";
    v.state = "STATE";
    v.tempo = 1380;
}

static void draw(void)
{
    memset(&shown, 'x', sizeof shown);
    screen_shown(&v, &shown);
}

static void tenths(void)
{
    CHECK(scr_tenths(SCR_PERCENT, 0, 0) == 0);
    CHECK(scr_tenths(SCR_PERCENT, 0, VALUE_TOP) == 1000);
    CHECK(scr_tenths(SCR_NOTHING, 0, VALUE_TOP) == 1000);
    CHECK(scr_tenths(SCR_FEEDBACK, 0, VALUE_TOP) == 1100);
    CHECK(scr_tenths(SCR_FEEDBACK, 0, 100) == 10);
    CHECK(scr_tenths(SCR_BRIGHTNESS, 0, 0) == 500);
    CHECK(scr_tenths(SCR_BRIGHTNESS, 0, VALUE_TOP) == 1000);
    CHECK(scr_tenths(SCR_LEVEL, 0, 0) == -999);
    CHECK(scr_tenths(SCR_OUTPUT, 0, 0) == -999);
    CHECK(scr_tenths(SCR_LEVEL, 0, 12288) == 0);
    CHECK(scr_tenths(SCR_LEVEL, 0, 6144) == -120);
    CHECK(scr_tenths(SCR_OUTPUT, 0, VALUE_TOP) == 0);
    CHECK(scr_tenths(SCR_TWO_OCTAVES, 0, 0) == -240);
    CHECK(scr_tenths(SCR_TWO_OCTAVES, 0, VALUE_TOP) == 240);
    static const uint8_t SIDED[] = {SCR_TWO_WAY, SCR_FILTER, SCR_FILTER_BASS, SCR_FILTER_PAD, SCR_FILTER_DRUMS, SCR_FILTER_ALL, SCR_GATE_PUMP, SCR_PHASER, SCR_SUB_NOISE};
    for (uint32_t n = 0; n < sizeof SIDED; n++) {
        CHECK(scr_tenths(SIDED[n], 0, 0) == -1000);
        CHECK(scr_tenths(SIDED[n], 0, VALUE_MIDDLE) == 0);
        CHECK(scr_tenths(SIDED[n], 0, VALUE_TOP) == 1000);
    }
    CHECK(scr_tenths(SCR_GLIDE, 0, 0) == 0);
    CHECK(scr_tenths(SCR_GLIDE, 0, VALUE_MIDDLE) == 0);
    CHECK(scr_tenths(SCR_GLIDE, 0, VALUE_TOP) == 5000);
    CHECK(scr_tenths(SCR_SEMITONES, 25, 0) == -120);
    CHECK(scr_tenths(SCR_SEMITONES, 25, VALUE_MIDDLE) == 0);
    CHECK(scr_tenths(SCR_SEMITONES, 25, VALUE_TOP) == 120);
    CHECK(scr_tenths(SCR_SEMITONES, 0, 0) == -120);
    CHECK(scr_tenths(SCR_SEMITONES, 0, VALUE_TOP) == 120);
    CHECK(scr_tenths(SCR_TIMES, 0, 0) == 1);
    CHECK(scr_tenths(SCR_TIMES, 0, VALUE_MIDDLE) == 10);
    CHECK(scr_tenths(SCR_TEMPO, 0, 0) == 400);
    CHECK(scr_tenths(SCR_TEMPO, 0, 5) == 401);
    CHECK(scr_tenths(SCR_TEMPO, 0, VALUE_TOP) == 2400);
    CHECK(scr_tenths(SCR_SWING, 0, 0) == 500);
    CHECK(scr_tenths(SCR_SWING, 0, VALUE_TOP) == 750);
    CHECK(scr_tenths(SCR_BARS, 16, 0) == 10);
    CHECK(scr_tenths(SCR_BARS, 16, VALUE_TOP) == 160);
    CHECK(scr_tenths(SCR_COUNT, 16, VALUE_TOP) == 150);
    CHECK(scr_tenths(SCR_GIVEN, 5, VALUE_TOP) == 40);
    CHECK(scr_tenths(SCR_SPEED, 5, VALUE_MIDDLE) == 20);
    CHECK(scr_tenths(SCR_ON, 2, VALUE_TOP) == 10);
    CHECK(scr_tenths(SCR_ON, 2, 0) == 0);
    CHECK(scr_tenths(SCR_MILLISECONDS, 0, VALUE_TOP) == 1200);
}

static void on_touch(void)
{
    clean();
    uint32_t c = control_of(J_REVERB);
    v.touched = (uint8_t)c;
    v.value[c] = VALUE_TOP;
    draw();
    TEXT(shown.line[4], "REVERB");
    TEXT(shown.line[2], "100");
    TEXT(shown.line[5], "BASE 0");
    TEXT(shown.dial[c].text, "100");
    CHECK(shown.dial[c].tenths == 1000);
    v.value[c] = 1000;
    static const struct { int16_t base; uint8_t told; } AWAY[] = {{840, 0}, {839, 1}, {1160, 0}, {1161, 1}};
    for (uint32_t n = 0; n < 4u; n++) {
        v.base[c] = AWAY[n].base;
        draw();
        CHECK(!strncmp(shown.line[5], "BASE ", 5) == AWAY[n].told);
        CHECK(AWAY[n].told || !shown.line[5][0]);
    }
    v.moves = (uint16_t)(1u << c);
    draw();
    TEXT(shown.line[5], "MOVES");
    v.missing = (uint16_t)(1u << c);
    draw();
    TEXT(shown.line[2], "-");
    TEXT(shown.line[5], "");
    TEXT(shown.dial[c].text, "-");
    TEXT(shown.dial[c].name, "");
    clean();
    c = control_of(J_FILTER);
    v.touched = (uint8_t)c;
    v.value[c] = VALUE_TOP;
    v.base[c] = VALUE_TOP;
    draw();
    TEXT(shown.line[4], "FILTER");
    clean();
    v.page = PAGE_BIG;
    v.held = 1;
    c = control_of(J_ALL_FILTER);
    v.touched = (uint8_t)c;
    v.value[c] = 0;
    draw();
    TEXT(shown.line[4], "FILTER");
    c = control_of(J_GATE_PUMP);
    v.touched = (uint8_t)c;
    v.value[c] = VALUE_TOP;
    draw();
    TEXT(shown.line[4], "PUMP");
    c = control_of(J_ROLL);
    v.touched = (uint8_t)c;
    v.value[c] = VALUE_TOP;
    v.base[c] = 0;
    v.given[c] = "1/32";
    draw();
    TEXT(shown.line[2], "1/32");
    TEXT(shown.line[5], "");
    TEXT(shown.dial[c].text, "1/32");
}

static void stores(void)
{
    static const struct { uint8_t store, keeps; const char *word, *small; } SAID[] = {
        {SCR_STORE_EMPTY_PLACE, 1, "STORE", "KIT"}, {SCR_STORE_PLAYS, 0, "STOP FIRST", "STOPS SOUND"}, {SCR_STORE_FAILED, 1, "NOT STORED", "OLD ONE SAFE"}, {SCR_STORE_FAILED, 0, "NOT STORED", "KIT"},
        {SCR_STORE_EMPTY_FAILED, 1, "NOT EMPTIED", "OLD ONE SAFE"}, {SCR_STORE_EMPTY_FAILED, 0, "NOT EMPTIED", "KIT"}, {SCR_STORE_DONE, 1, "STORED", "KIT"},
    };
    for (uint32_t n = 0; n < sizeof SAID / sizeof *SAID; n++) {
        clean();
        v.store = SAID[n].store;
        v.keeps = SAID[n].keeps;
        v.store_what = "KIT";
        v.store_where = "2 EMPTY";
        v.erases = 3;
        v.notice = "NOTHING";
        draw();
        TEXT(shown.line[4], SAID[n].word);
        TEXT(shown.line[5], SAID[n].small);
        TEXT(shown.line[2], "2 EMPTY");
    }
    v.store = SCR_STORE_OPENING;
    draw();
    TEXT(shown.line[4], "STORE");
    TEXT(shown.line[2], "");
}

static void focus(void)
{
    clean();
    draw();
    TEXT(shown.line[4], "BASS");
    TEXT(shown.line[5], "ARP ");
    TEXT(shown.line[2], "DEEP SUB");
    v.erases = 3;
    draw();
    TEXT(shown.line[4], "ERASE 4");
    v.erases = 15;
    draw();
    TEXT(shown.line[4], "ERASE 16");
    v.erases = 16;
    draw();
    TEXT(shown.line[4], "CLEAR ALL");
    clean();
    v.extra = &extra;
    extra.tells = TELLS_CLEAN;
    draw();
    TEXT(shown.line[2], "CLEAN");
    TEXT(shown.line[4], "");
    extra.tells = TELLS_VOLUMES;
    draw();
    TEXT(shown.line[2], "DEEP SUB");
    extra.tells = TELLS_CLEAN;
    v.touched = (uint8_t)control_of(J_REVERB);
    draw();
    TEXT(shown.line[4], "REVERB");
    clean();
    v.notice = "LATCHED";
    v.notice_small = "SMALL";
    draw();
    TEXT(shown.line[2], "LATCHED");
    TEXT(shown.line[4], "");
    TEXT(shown.line[5], "");
    v.notice_value = "LOOP 3";
    draw();
    TEXT(shown.line[4], "LATCHED");
    TEXT(shown.line[5], "SMALL");
    TEXT(shown.line[2], "LOOP 3");
    v.page = PAGE_FX;
    v.held = 1;
    draw();
    TEXT(shown.line[4], "LATCHED");
    v.alarm = 1;
    draw();
    TEXT(shown.line[4], "FX");
    v.held = 0;
    v.page = PAGE_FIXED;
    draw();
    TEXT(shown.line[4], "LATCHED");
    v.touched = (uint8_t)control_of(J_REVERB);
    draw();
    TEXT(shown.line[4], "REVERB");
    clean();
    v.page = PAGE_FX;
    v.held = 1;
    v.touched = SCR_LOW_KEY + 2;
    draw();
    TEXT(shown.line[4], "FX");
    TEXT(shown.line[2], "DLY");
    v.chosen = "THROW DLY";
    draw();
    TEXT(shown.line[2], "THROW DLY");
    v.touched = SCR_LOW_KEY;
    v.chosen = 0;
    draw();
    TEXT(shown.line[2], "REV");
    v.touched = SCR_NOBODY;
    draw();
    TEXT(shown.line[4], "FX");
    TEXT(shown.line[2], "STATE");
    v.page = PAGE_PATCH;
    draw();
    TEXT(shown.line[4], "SOUND");
    TEXT(shown.line[2], "DEEP SUB");
}

static void takes(void)
{
    clean();
    v.take = 2;
    v.loop[2].coming = SCR_RECORDS;
    v.beat = 5 * SCR_BEAT;
    draw();
    TEXT(shown.line[3], "REC 3 2.2");
    TEXT(shown.line[0], "");
    TEXT(shown.line[4], "");
    TEXT(shown.line[2], "");
    v.held = 1;
    v.page = PAGE_SEQ;
    v.loop[2].coming = SCR_PLAYS;
    draw();
    TEXT(shown.line[0], "LOOP 3 2.2");
    TEXT(shown.line[3], "");
    v.store = SCR_STORE_EMPTY_PLACE;
    v.store_what = "KIT";
    v.store_where = "1 EMPTY";
    draw();
    TEXT(shown.line[0], "");
    TEXT(shown.line[3], "");
    clean();
    draw();
    TEXT(shown.line[1], "138.0");
    v.bars_at = 2;
    v.bars_of = 4;
    draw();
    TEXT(shown.line[1], "2/4 138.0");
    v.link = SCR_LINK_LOST;
    draw();
    TEXT(shown.line[1], "NO LINK");
}

static void choices(void)
{
    static const char *const MODES[SCR_MODES] = {"ABCDEFGHIJKLMNOP", "ANY BEAT", "PLAIN", "ABCDEFGHIJKLMNOP"};
    static screen_drum_t drum[12];
    for (uint32_t d = 0; d < 12u; d++) memcpy(drum[d].name, "ABCDEFGHIJKLM", 14);
    clean();
    for (uint32_t m = 0; m < SCR_MODES; m++) v.modes[m] = MODES[m];
    v.page = PAGE_GLOBE;
    v.held = 1;
    draw();
    TEXT(shown.choice[0], "TOP");
    TEXT(shown.choice[11], "CLR");
    TEXT(shown.mode[0], "ABCDEFGHIJK");
    TEXT(shown.mode[1], "ANY BEAT");
    TEXT(shown.mode[2], "PLAIN");
    TEXT(shown.mode[3], "ABCDEFGHIJK");
    v.page = PAGE_FX;
    draw();
    TEXT(shown.choice[4], "FRZ");
    for (uint32_t m = 0; m < SCR_MODES; m++) TEXT(shown.mode[m], "");
    v.page = PAGE_LOOPS;
    v.drum = drum;
    draw();
    TEXT(shown.choice[0], "ABCDEFGHIJK");
    TEXT(shown.choice[11], "ABCDEFGHIJK");
    v.drum = 0;
    draw();
    TEXT(shown.choice[11], "12");
    v.page = PAGE_GLOBE;
    v.store = SCR_STORE_EMPTY_PLACE;
    v.store_what = "KIT";
    v.store_where = "1 EMPTY";
    draw();
    for (uint32_t n = 0; n < 12u; n++) TEXT(shown.choice[n], "");
    for (uint32_t m = 0; m < SCR_MODES; m++) TEXT(shown.mode[m], "");
    v.store = SCR_STORE_CLOSED;
    v.held = 0;
    draw();
    for (uint32_t n = 0; n < 12u; n++) TEXT(shown.choice[n], "");
    for (uint32_t m = 0; m < SCR_MODES; m++) TEXT(shown.mode[m], "");
    v.held = 1;
    v.page = PAGE_PARA;
    draw();
    TEXT(shown.choice[0], "FLT");
    v.touched = SCR_LOW_KEY;
    draw();
    TEXT(shown.choice[0], "FLT");
    v.touched = K1;
    draw();
    TEXT(shown.choice[0], "");
    v.page = PAGE_SEQ;
    v.touched = SCR_NOBODY;
    draw();
    TEXT(shown.choice[0], "");
}

static void strip(void)
{
    clean();
    v.extra = &extra;
    extra.pad_held = 1;
    extra.loop = 3;
    extra.own_works = 0x0F;
    draw();
    TEXT(shown.dial[K1].name, "LEVEL");
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        if (c >= K5 && c <= K8) {
            TEXT(shown.dial[c].name, "");
            TEXT(shown.dial[c].text, "-");
        } else CHECK(shown.dial[c].name[0] != 0);
    }
}

int main(void)
{
    tenths();
    on_touch();
    stores();
    focus();
    takes();
    choices();
    strip();
    if (bad) printf("%u wrong on what is shown\n", bad);
    return bad != 0;
}
