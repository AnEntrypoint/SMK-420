/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "far.h"

static uint32_t bad;
#define CHECK(x) do { if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static far_t far;
static screen_far_t shown;
static screen_view_t view;
static const screen_extra_t CLEAN = {.loop = SCR_NOBODY};

static void fresh(void)
{
    far_start(&far);
    far.at_ms = 1000;
    memset(&shown, 0, sizeof shown);
    memset(&view, 0, sizeof view);
    view.take = view.next_free = SCR_NOBODY;
}

static void loop_of(uint32_t i, uint32_t state, uint32_t length, uint32_t groups, uint32_t holds)
{
    far.state[i] = (uint8_t)state;
    far.length[i] = (uint16_t)length;
    far.groups[i] = (uint8_t)groups;
    far.holds[i] = (uint8_t)holds;
    far.volume[i] = 127;
    far.outline[i][0] = 7;
}

static void loops_told(void)
{
    fresh();
    far.origin = 40;
    loop_of(0, FAR_PLAYS, 512, 4, FAR_HOLDS_DRUMS | FAR_HOLDS_KEYS);
    loop_of(1, FAR_FINISHING, 512, 1, 0);
    loop_of(2, FAR_RECORDS, 512, 1, FAR_HOLDS_KEYS);
    loop_of(3, FAR_MUTED, 256, 1, FAR_HOLDS_INPUT);
    loop_of(4, FAR_PLAYS, 0, 1, 0);
    for (uint32_t i = 0; i < 5u; i++) far.start[i] = 100;
    view.take_length = 77;
    view.notes = (const uint8_t (*)[SCREEN_PARTS])far.outline;
    view.shapes = far.start;
    scr_far_loops(&shown, &far, 100, 1000, 0, &view);
    CHECK(view.loop[0].state == SCR_PLAYS && view.loop[0].coming == SCR_PLAYS);
    CHECK(view.loop[0].length == 512 && view.loop[0].start == 60 && view.loop[0].level == 127);
    CHECK(view.loop[0].sign == 'D' && view.loop[0].loud == 4);
    CHECK(view.loop[1].state == SCR_RECORDS && view.loop[1].coming == SCR_PLAYS && view.loop[1].length == 0);
    CHECK(view.loop[1].loud == 0 && view.loop[1].sign == 0);
    CHECK(view.loop[2].coming == SCR_RECORDS && view.loop[2].sign == 'K');
    CHECK(view.loop[3].state == SCR_MUTED && view.loop[3].coming == SCR_MUTED);
    CHECK(view.loop[3].sign == 'I' && view.loop[3].loud == 0 && view.loop[3].length == 256);
    CHECK(view.loop[4].loud == 0);
    CHECK(view.take == 1 && view.take_length == 0 && view.next_free == 5);
    CHECK(view.bars_of == 2 && view.bars_at == 1);
    CHECK(view.notes == NULL && view.shapes == NULL);
    far.volume[0] = 0;
    scr_far_loops(&shown, &far, 100, 1049, 0, &view);
    CHECK(view.loop[0].loud == 4);
    scr_far_loops(&shown, &far, 100, 1050, 0, &view);
    CHECK(view.loop[0].loud == 4);
    scr_far_loops(&shown, &far, 100, 1060, 0, &view);
    CHECK(view.loop[0].loud == 4);
    scr_far_loops(&shown, &far, 100, 1100, 0, &view);
    CHECK(view.loop[0].loud == 3);
}

static void free_and_bars(uint32_t length, uint32_t count, uint32_t of, uint32_t at)
{
    fresh();
    loop_of(0, FAR_PLAYS, length, 1, 0);
    far.start[0] = 100;
    scr_far_loops(&shown, &far, count, 1000, 99, &view);
    CHECK(view.bars_of == of);
    CHECK(view.bars_at == at);
    CHECK(view.next_free == 1);
    CHECK(view.take == SCR_NOBODY);
    loop_of(0, FAR_IS_EMPTY, 0, 0, 0);
    scr_far_loops(&shown, &far, count, 1000, 99, &view);
    CHECK(view.next_free == 0);
    CHECK(view.bars_of == 0 && view.bars_at == 1);
}

static void look(uint32_t page, int held, uint32_t hold)
{
    view.page = (uint8_t)page;
    view.held = (uint8_t)held;
    view.side = SIDE_MC420;
    scr_far_controls(&shown, &far, hold, &view);
}

static void controls_told(void)
{
    fresh();
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) { far.value[PAGE_FIXED][c] = (int16_t)(100 + c); far.value[PAGE_PARA][c] = (int16_t)(300 + c); view.value[c] = 123; }
    view.moves = 0x55;
    far.station = 0;
    view.station = 1;
    far.inputs = 2;
    look(PAGE_ARP, 1, ARP);
    CHECK(view.moves == 0 && view.station == 0 && view.inputs == 2 && view.value[K1] == 123);

    look(PAGE_FIXED, 0, PARA);
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) CHECK(view.value[c] == (int32_t)(100 + c));
    for (uint32_t c = 0; c < 4u; c++) CHECK(view.envelope[c] == (int32_t)(300 + F1 + c));
    CHECK(view.cutoff == 100 + K6 && view.resonance == 100 + K5);
    CHECK(view.state == NULL && view.missing == 0 && view.moves == 0);
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) CHECK(view.given[c] == NULL);

    memset(far.text, 'x', sizeof far.text);
    far.text_of = FAR_NUMBER_LEVEL;
    look(PAGE_FIXED, 0, NO_HOLD);
    CHECK(view.given[F1] != NULL && strlen(view.given[F1]) == FAR_TEXT - 1u);
    CHECK(view.given[F4] == NULL && view.given[K1] == NULL);
    far.text_of = FAR_NUMBER_LENGTH;
    look(PAGE_FIXED, 0, NO_HOLD);
    CHECK(view.given[F4] != NULL && view.given[F1] == NULL);
    far.text[0] = 0;
    look(PAGE_FIXED, 0, NO_HOLD);
    CHECK(view.given[F4] == NULL);

    memcpy(far.sound, "BELL", 5);
    far.not_there[0] = 1u << 2;
    far.moves_synth[1] = 1u << 3;
    look(PAGE_PARA, 1, PARA);
    CHECK(view.state != NULL && !strcmp(view.state, "BELL"));
    CHECK(view.value[K1] == 300 + K1);
    CHECK(view.missing == 1u << 2);
    CHECK(view.moves == 1u << 10);

    far.tempo = 1234;
    look(PAGE_GLOBE, 1, GLOBE);
    CHECK(view.state != NULL && !strcmp(view.state, "123.4"));
    look(PAGE_GLOBE, 1, GLOBE);
    CHECK(view.state != NULL && !strcmp(view.state, "123.4"));
}

static void station_told(void)
{
    fresh();
    far.station = 1;
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) far.synth[c] = (int16_t)(500 + c);
    far.not_there[FAR_STATION[0] / 7u] = (uint8_t)(1u << FAR_STATION[0] % 7u);
    far.moves_synth[FAR_STATION[1] / 7u] = (uint8_t)(1u << FAR_STATION[1] % 7u);
    memcpy(far.text, "HALL", 5);
    far.text_of = FAR_STATION[2];
    look(PAGE_FIXED, 0, NO_HOLD);
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) CHECK(view.value[c] == (int32_t)(500 + c));
    CHECK(view.missing == 1u);
    CHECK(view.moves == 2u);
    CHECK(view.base[K4] == VALUE_TOP);
    CHECK(view.base[K1] == job_base(J_REVERB));
    CHECK(view.given[K3] != NULL && !strcmp(view.given[K3], "HALL"));
    CHECK(view.given[K1] == NULL);
}

static void farther(uint32_t hold, uint32_t now_ms)
{
    view.extra = &CLEAN;
    screen_far(&shown, &far, hold, now_ms, &view);
}

static void whole(void)
{
    fresh();
    far.there = 1;
    far.tempo = 1280;
    far.places = 5;
    far.limits = 1;
    memcpy(far.family, "ROOTS", 6);
    memcpy(far.sound, "BELL", 5);
    view.side = SIDE_MC420;
    screen_extra_t noisy = {.loop = SCR_NOBODY, .lanes = LANE_MOVE, .automation = AUTOMATION_LIVE, .pad_held = 1};
    view.extra = &noisy;
    screen_far(&shown, &far, NO_HOLD, 1000, &view);
    CHECK(view.extra == &shown.extra);
    CHECK(shown.extra.lanes == LANE_NONE && shown.extra.automation == AUTOMATION_OFF && shown.extra.pad_held == 0);
    CHECK(view.runs == 1 && view.tempo == 1280 && view.link == SCR_LINK_THERE);
    CHECK(view.filled == 5 && view.limits == 1);
    CHECK(view.family != NULL && !strcmp(view.family, "ROOTS"));
    CHECK(view.sound != NULL && !strcmp(view.sound, "BELL"));
    CHECK(view.picked == LOOP_COUNT && view.take == SCR_NOBODY);
    CHECK(view.erases == SCR_NOBODY && view.progress == 0 && view.notice == NULL);
    CHECK(!strcmp(view.modes[SCR_MODE_LENGTHS], "POWERS") && !strcmp(view.modes[SCR_MODE_IN1], "PLAIN") && !strcmp(view.modes[SCR_MODE_IN2], "PLAIN"));
    view.extra = NULL;
    far.switches = FAR_ANY_BEAT | FAR_IN1 | FAR_IN2;
    far.tempo = 0;
    screen_far(&shown, &far, NO_HOLD, 1000, &view);
    CHECK(shown.extra.loop == SCR_NOBODY);
    CHECK(view.runs == 0);
    CHECK(!strcmp(view.modes[SCR_MODE_LENGTHS], "ANY BEAT") && !strcmp(view.modes[SCR_MODE_IN1], "FX") && !strcmp(view.modes[SCR_MODE_IN2], "FX"));
}

static void holding(uint32_t hold, uint32_t loop, uint32_t needed, uint32_t elapsed, uint32_t erases, uint32_t progress)
{
    far.hold = (uint8_t)hold;
    far.hold_loop = (uint8_t)loop;
    far.held = 0;
    far.needed = (uint16_t)needed;
    far.hold_ms = 5000u - elapsed;
    farther(NO_HOLD, 5000);
    CHECK(view.erases == erases);
    CHECK(view.progress == progress);
}

static void holds_and_saves(void)
{
    fresh();
    far.there = 1;
    view.side = SIDE_MC420;
    holding(1, 3, 200, 1990, 3, 99);
    holding(1, LOOP_COUNT, 100, 2000, SCR_NOBODY, 100);
    holding(2, 0, 100, 500, LOOP_COUNT, 50);
    holding(0, 0, 0, 500, SCR_NOBODY, 0);
    far.save = 1;
    view.notice = NULL;
    view.notice_small = view.notice_value = "OLD";
    farther(NO_HOLD, 5000);
    CHECK(view.notice != NULL && !strcmp(view.notice, "SAVING"));
    CHECK(view.notice_small == NULL && view.notice_value == NULL);
    far.save = 2;
    view.notice = NULL;
    farther(NO_HOLD, 5000);
    CHECK(view.notice != NULL && !strcmp(view.notice, "NOT SAVED"));
    view.notice = "OTHER";
    farther(NO_HOLD, 5000);
    CHECK(!strcmp(view.notice, "OTHER"));
}

static void left_alone(void)
{
    fresh();
    far.tempo = 1200;
    view.side = SIDE_SMK;
    farther(NO_HOLD, 1000);
    CHECK(view.tempo == 0 && view.link == SCR_LINK_NONE);
    far.there = 1;
    view.take = 3;
    farther(NO_HOLD, 1000);
    CHECK(view.tempo == 0 && view.link == SCR_LINK_NONE);
    view.take = SCR_NOBODY;
    view.side = SIDE_MC420;
    view.held = 1;
    view.page = PAGE_SEQ;
    farther(SEQ, 1000);
    CHECK(view.tempo == 0 && view.link == SCR_LINK_NONE);
}

static void own_take_and_lost(void)
{
    fresh();
    far.there = 1;
    loop_of(0, FAR_RECORDS, 0, 0, 0);
    view.side = SIDE_MC420;
    view.take = 3;
    view.picked = 3;
    view.loop[0].state = SCR_PLAYS;
    farther(NO_HOLD, 1000);
    CHECK(view.take == 3 && view.picked == 3 && view.loop[0].state == SCR_PLAYS);
    far.there = 0;
    farther(NO_HOLD, 1000);
    CHECK(view.take == 3 && view.link == SCR_LINK_LOST);
    view.take = SCR_NOBODY;
    farther(NO_HOLD, 1000);
    CHECK(view.take == SCR_NOBODY && view.link == SCR_LINK_LOST && view.loop[0].state == SCR_RECORDS);
}

static void meant_faders(void)
{
    fresh();
    far.there = 1;
    view.side = SIDE_MC420;
    view.held = 1;
    view.page = PAGE_LOOPS;
    for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) far.dial[k] = 64;
    far.value[PAGE_LOOPS][0] = far.value[PAGE_LOOPS][1] = VALUE_TOP;
    far.ours_ms[PAGE_LOOPS][0] = 4990;
    far.ours_ms[PAGE_LOOPS][1] = 5000 - FAR_OURS_MS;
    screen_extra_t meant = {.loop = SCR_NOBODY, .meant = 1u << 2 | 1u << 5};
    view.extra = &meant;
    screen_far(&shown, &far, FADER_BANK, 5000, &view);
    CHECK(shown.extra.automation == AUTOMATION_HELD && shown.extra.loop == 2);
    CHECK(shown.extra.volumes[2][0] == 1024 && shown.extra.volumes[2][1] == 512 && shown.extra.volumes[2][7] == 512);
    CHECK(view.value[0] == VALUE_TOP && view.value[1] == VALUE_MIDDLE);
    for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) CHECK(view.base[k] == 0 && view.given[k] == NULL);
}

static void automation(void)
{
    fresh();
    far.there = 1;
    view.side = SIDE_MC420;
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) far.value[PAGE_FIXED][c] = VALUE_TOP;
    farther(NO_HOLD, 1000);
    CHECK(shown.extra.tells == TELLS_NOTHING && shown.extra.automation == AUTOMATION_OFF && shown.extra.volumes[16][0] == 0);
    far.live_automation = 1;
    farther(NO_HOLD, 2000);
    CHECK(shown.extra.automation == AUTOMATION_LIVE && shown.extra.tells == TELLS_VOLUMES);
    for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) CHECK(shown.extra.volumes[16][k] == 1024);
    for (uint32_t k = 0; k < CONTROL_KNOBS; k++) CHECK(view.base[k] == 0 && view.given[k] == NULL);
    farther(NO_HOLD, 2000 + NOTICE_MS - 1);
    CHECK(shown.extra.tells == TELLS_VOLUMES);
    farther(NO_HOLD, 2000 + NOTICE_MS);
    CHECK(shown.extra.tells == TELLS_NOTHING && shown.extra.automation == AUTOMATION_LIVE);
    view.held = 1;
    view.page = PAGE_BIG;
    farther(KNOB_BANK, 5000);
    CHECK(shown.extra.volumes[16][0] == 0 && view.base[K4] == VALUE_MIDDLE && view.base[K8] == VALUE_MIDDLE);
    view.held = 0;
    view.page = PAGE_FIXED;
    far.station = 1;
    farther(NO_HOLD, 5000);
    CHECK(view.base[K4] == VALUE_TOP);
}

static void from_the_keyboard(uint32_t page, uint32_t hold, uint32_t picks)
{
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) { view.value[c] = 111; view.given[c] = "q"; view.base[c] = 222; }
    view.side = SIDE_SMK;
    view.page = (uint8_t)page;
    view.picks = (uint8_t)picks;
    view.held = page != PAGE_FIXED;
    view.take = SCR_NOBODY;
    farther(hold, 1000);
}

static void only(uint32_t from, uint32_t to, uint32_t hold)
{
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        if (c >= from && c <= to) CHECK(view.value[c] == far_value(&far, hold, c) && view.given[c] == NULL);
        else CHECK(view.value[c] == 111 && view.given[c] != NULL);
    }
}

static void seen_beside(void)
{
    fresh();
    far.there = 1;
    far.picked = 0;
    for (uint32_t p = 0; p < PAGE_COUNT; p++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) far.value[p][c] = (int16_t)(1000 + p * 20 + c);
    for (uint32_t i = 0; i < 4u; i++) far.volume[i] = 100;
    far.missing_big = 0x0104;
    far.page_told = PAGE_BIG;
    far.moves_dials = 2;
    from_the_keyboard(PAGE_FIXED, NO_HOLD, SCR_PICKS_LOOP);
    only(F2, F2, NO_HOLD);
    from_the_keyboard(PAGE_LOOPS, FADER_BANK, SCR_PICKS_LOOP);
    only(F1, F4, FADER_BANK);
    from_the_keyboard(PAGE_LOOPS, FADER_BANK, SCR_PICKS_DRUM);
    only(F2, F2, FADER_BANK);
    from_the_keyboard(PAGE_BIG, KNOB_BANK, SCR_PICKS_LOOP);
    only(K1, K8, KNOB_BANK);
    CHECK(view.missing == 0x0104 && view.moves == 2);
    from_the_keyboard(PAGE_PATCH, PATCH, SCR_PICKS_LOOP);
    only(1, 0, PATCH);
    far.inputs = 1;
    from_the_keyboard(PAGE_GLOBE, GLOBE, SCR_PICKS_LOOP);
    CHECK(view.inputs == 1 && view.value[K1] == far_value(&far, GLOBE, K1) && view.base[K1] == VALUE_MIDDLE && view.given[K1] == NULL);
    CHECK(view.value[K2] == 111 && view.value[F2] == 111);
}

int main(void)
{
    loops_told();
    free_and_bars(256, 100, 0, 1);
    free_and_bars(257, 100, 2, 1);
    free_and_bars(512, 400, 2, 2);
    free_and_bars(2048, 700, 8, 3);
    controls_told();
    station_told();
    whole();
    holds_and_saves();
    left_alone();
    own_take_and_lost();
    meant_faders();
    automation();
    seen_beside();
    return bad != 0;
}
