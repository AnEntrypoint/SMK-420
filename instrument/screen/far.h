/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../controls/far.h"
#include "player.h"

typedef struct {
    scr_levels_t levels;
    screen_extra_t extra;
    uint32_t turned_ms, turned_at, switched_ms;
    uint8_t automated, switched;
    char state[12], text[FAR_TEXT];
} screen_far_t;

static uint32_t scr_far_loud(const far_t *f, uint32_t loop, uint32_t groups, uint32_t since, uint32_t passed, uint32_t length)
{
    uint32_t parts = groups * FAR_GROUP, at = since % length * parts / length, loud = far_part(f, loop, at);
    for (uint32_t n = 1, all = scr_parts_passed(since, passed, length, parts); n < all; n++) {
        at = (at ? at : parts) - 1u;
        uint32_t is = far_part(f, loop, at);
        if (is > loud) loud = is;
    }
    return loud;
}

static void scr_far_loops(screen_far_t *s, const far_t *f, uint32_t count, uint32_t now_ms, uint32_t picked, screen_view_t *v)
{
    static const uint8_t STATE[8] = {SCR_EMPTY, SCR_RECORDS, SCR_RECORDS, SCR_PLAYS, SCR_MUTED};
    uint32_t turns = now_ms - s->turned_ms >= SCR_LEVEL_MS, longest = 0, longest_at = 0, passed = count - s->turned_at;
    if (turns) { s->turned_ms = now_ms; s->turned_at = count; }
    if (picked >= LOOP_COUNT) picked = LOOP_COUNT - 1u;
    v->take = v->next_free = SCR_NOBODY;
    v->take_length = 0;
    for (uint32_t i = 0; i < LOOP_COUNT; i++) {
        scr_loop_t *to = &v->loop[i];
        v->notes = 0;
        v->shapes = 0;
        uint32_t told = *(const volatile uint8_t *)&f->state[i] & 7u, length = *(const volatile uint16_t *)&f->length[i], start = f->start[i], volume = f->volume[i], groups = *(const volatile uint8_t *)&f->groups[i], holds = f->holds[i];
        uint32_t parts = groups * FAR_GROUP <= FAR_PARTS ? groups : 0u;
        to->state = STATE[told];
        to->coming = told == FAR_FINISHING ? SCR_PLAYS : to->state;
        to->length = (uint16_t)(to->state > SCR_RECORDS ? length : 0u);
        to->start = start - f->origin;
        to->level = (uint8_t)volume;
        to->sign = holds & FAR_HOLDS_DRUMS ? 'D' : holds & FAR_HOLDS_KEYS ? 'K' : holds & FAR_HOLDS_INPUT ? 'I' : 0;
        uint32_t loud = to->state == SCR_PLAYS && parts && length ? scr_level_heard(scr_far_loud(f, i, parts, count - start, passed, length), volume) : 0u;
        if (turns) (void)scr_level_turn(&s->levels, i, loud);
        to->loud = s->levels.step[i];
        if (to->state == SCR_RECORDS && v->take == SCR_NOBODY) v->take = (uint8_t)i;
        if (to->length > longest) { longest = to->length; longest_at = (count - start) % longest; }
    }
    for (uint32_t i = 1; i <= LOOP_COUNT && v->next_free == SCR_NOBODY; i++) if (v->loop[(picked + i) % LOOP_COUNT].state == SCR_EMPTY) v->next_free = (uint8_t)((picked + i) % LOOP_COUNT);
    v->bars_of = (uint8_t)(longest > SCR_BAR ? (longest + SCR_BAR - 1u) / SCR_BAR : 0u);
    v->bars_at = (uint8_t)(longest_at / SCR_BAR + 1u);
}

static uint32_t scr_far_number(const screen_view_t *v, uint32_t c)
{
    if (v->station && !v->held && c < CONTROL_KNOBS) return FAR_STATION[c];
    if (v->page == PAGE_PATCH && c == K4) return FAR_NUMBER_TYPE;
    return v->page == PAGE_PARA ? c : c == F1 ? (uint32_t)FAR_NUMBER_LEVEL : c == F4 ? (uint32_t)FAR_NUMBER_LENGTH : (uint32_t)FAR_NO_PAGE;
}

static uint16_t scr_far_moves(const screen_view_t *v, const far_t *f, uint32_t hold)
{
    uint32_t moves = 0;
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        uint32_t number = c < CONTROL_KNOBS || job_at(v->page, SIDE_MC420, c) == J_KEYS || v->page == PAGE_PARA ? scr_far_number(v, c) : (uint32_t)FAR_NO_PAGE;
        moves |= (uint32_t)(number < FAR_MOVING ? f->moves_synth[number / 7u] >> number % 7u & 1u : (uint32_t)far_moves(f, hold, c)) << c;
    }
    return (uint16_t)moves;
}

static void scr_far_seen(const far_t *f, uint32_t hold, screen_view_t *v)
{
    uint32_t from = v->page == PAGE_BIG ? (uint32_t)K1 : v->page == PAGE_LOOPS && v->picks == SCR_PICKS_LOOP ? (uint32_t)F1 : (uint32_t)F2, to = v->page == PAGE_BIG ? (uint32_t)K8 : v->page == PAGE_LOOPS && v->picks == SCR_PICKS_LOOP ? (uint32_t)F4 : (uint32_t)F2;
    if (v->page == PAGE_GLOBE && f->inputs) { v->inputs = f->inputs; v->value[K1] = far_value(f, hold, K1); v->base[K1] = VALUE_MIDDLE; v->given[K1] = 0; return; }
    if (v->page == PAGE_BIG) { v->missing = f->missing_big; v->moves = scr_far_moves(v, f, hold) & 255u; }
    else if (v->page != PAGE_FIXED && v->page != PAGE_LOOPS) return;
    for (uint32_t c = from; c <= to; c++) { v->value[c] = far_value(f, v->page == PAGE_FIXED ? NO_HOLD : hold, c); v->given[c] = 0; }
}

static void scr_far_automation(screen_far_t *s, const far_t *f, uint32_t now_ms, screen_view_t *v)
{
    uint8_t automated = (uint8_t)(f->there ? f->live_automation ? AUTOMATION_LIVE : AUTOMATION_HELD : AUTOMATION_OFF);
    if (automated != s->automated) { s->switched = s->automated && automated; s->switched_ms = now_ms; s->automated = automated; }
    if (now_ms - s->switched_ms >= NOTICE_MS) s->switched = 0;
    int live = automated == AUTOMATION_LIVE;
    if (live) s->extra.automation = AUTOMATION_LIVE;
    if (!v->held && s->switched) s->extra.tells = TELLS_VOLUMES;
    for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) s->extra.volumes[16][k] = (int16_t)(live && !v->held ? far_value(f, NO_HOLD, k) * 1024 / VALUE_TOP : 0);
    for (uint32_t k = 0; k < CONTROL_KNOBS && live && !v->held && !v->station; k++) if (!scr_kept(v, k)) { v->base[k] = 0; v->given[k] = 0; }
}

static void scr_far_controls(screen_far_t *s, const far_t *f, uint32_t hold, screen_view_t *v)
{
    v->moves = 0;
    v->station = f->station;
    v->inputs = f->inputs;
    v->missing = 0;
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) v->missing |= (uint16_t)(far_missing(f, v->held ? hold : NO_HOLD, f->station && !v->held && c < CONTROL_KNOBS ? c | FAR_OF_STATION : c) << c);
    if (v->page == PAGE_ARP || v->page == PAGE_REPEAT || v->page == PAGE_SCALE || v->page == PAGE_CHORD) return;
    if (v->page == PAGE_FIXED) hold = NO_HOLD;
    v->moves = scr_far_moves(v, f, hold);
    memcpy(s->text, f->text, sizeof s->text);
    s->text[FAR_TEXT - 1] = 0;
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        if (scr_kept(v, c)) { v->missing &= (uint16_t)~(1u << c); continue; }
        uint32_t number = scr_far_number(v, c), station = v->station && !v->held && c < CONTROL_KNOBS, job = station ? SCR_STATION[c] : job_at(v->page, SIDE_MC420, c);
        v->value[c] = far_value(f, hold, station ? c | FAR_OF_STATION : c);
        v->base[c] = job < J_COUNT ? job_base(job) : VALUE_TOP;
        v->given[c] = number != FAR_NO_PAGE && number == f->text_of && s->text[0] ? s->text : 0;
    }
    for (uint32_t c = 0; c < 4u; c++) v->envelope[c] = far_value(f, PARA, F1 + c);
    v->cutoff = far_value(f, NO_HOLD, K6);
    v->resonance = far_value(f, NO_HOLD, K5);
    s->state[0] = 0;
    if (v->page == PAGE_PARA) v->state = f->sound;
    if (v->page == PAGE_GLOBE) { scr_say_tenths(s->state, sizeof s->state, f->tempo); v->state = s->state; }
}

static void screen_far(screen_far_t *s, const far_t *f, uint32_t hold, uint32_t now_ms, screen_view_t *v)
{
    if ((v->held && v->page == PAGE_SEQ) || (v->side != SIDE_MC420 && (!f->there || v->take != SCR_NOBODY))) return;
    int own_take = v->take != SCR_NOBODY;
    uint32_t count = 0, picked = f->picked < LOOP_COUNT ? f->picked : LOOP_COUNT;
    for (uint32_t tries = 0; tries < 3u; tries++) {
        uint32_t revision = *(const volatile uint32_t *)&f->revision;
        __asm__ volatile("" ::: "memory");
        count = far_count(f, now_ms);
        if (!own_take) {
            v->beat = count - f->origin;
            scr_far_loops(s, f, count, now_ms, picked, v);
            v->picked = v->take != SCR_NOBODY ? v->take : (uint8_t)picked;
        }
        if (v->side == SIDE_MC420) scr_far_controls(s, f, hold, v);
        else scr_far_seen(f, hold, v);
        __asm__ volatile("" ::: "memory");
        if (revision == *(const volatile uint32_t *)&f->revision) break;
    }
    v->runs = f->tempo != 0;
    v->tempo = f->tempo;
    v->link = f->there ? SCR_LINK_THERE : SCR_LINK_LOST;
    if (!f->there && !own_take) v->take = SCR_NOBODY;
    s->extra = v->extra ? *v->extra : (screen_extra_t){.loop = SCR_NOBODY};
    if (v->side == SIDE_MC420) { s->extra.lanes = LANE_NONE; s->extra.automation = AUTOMATION_OFF; s->extra.pad_held = 0; }
    if (v->side == SIDE_MC420 && hold == FADER_BANK && s->extra.meant) {
        uint32_t meant = 0;
        while (!(s->extra.meant >> meant & 1u)) meant++;
        s->extra.automation = AUTOMATION_HELD;
        s->extra.loop = (uint8_t)meant;
        v->missing &= (uint16_t)~255u;
        for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) {
            uint32_t kept = PAGE_LOOPS, ours = f->ours_ms[kept][k];
            int32_t now = ours && now_ms - ours < FAR_OURS_MS ? f->value[kept][k] : far_wide(f->dial[k]);
            s->extra.volumes[meant][k] = (int16_t)(now * 1024 / VALUE_TOP);
            v->value[k] = (int16_t)now;
            v->base[k] = 0;
            v->given[k] = 0;
        }
    }
    v->extra = &s->extra;
    if (v->side == SIDE_MC420 && hold != FADER_BANK) scr_far_automation(s, f, now_ms, v);
    if (v->side == SIDE_MC420) { v->family = f->family; v->sound = f->sound; v->filled = f->places; }
    v->limits = f->limits;
    uint32_t held = f->held + (now_ms - f->hold_ms) / 10u, needed = *(const volatile uint16_t *)&f->needed;
    v->erases = f->hold == 1u && f->hold_loop < LOOP_COUNT ? f->hold_loop : f->hold == 2u ? LOOP_COUNT : SCR_NOBODY;
    v->progress = (uint8_t)(needed && held < needed ? held * 100u / needed : needed ? 100u : 0u);
    v->modes[SCR_MODE_LENGTHS] = f->switches & FAR_ANY_BEAT ? "ANY BEAT" : "POWERS";
    v->modes[SCR_MODE_IN1] = f->switches & FAR_IN1 ? "FX" : "PLAIN";
    v->modes[SCR_MODE_IN2] = f->switches & FAR_IN2 ? "FX" : "PLAIN";
    if (f->save && !v->notice) { v->notice = f->save == 1u ? "SAVING" : "NOT SAVED"; v->notice_small = v->notice_value = 0; }
}
