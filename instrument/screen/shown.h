/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "screen.h"

typedef struct { char name[12], text[12]; int16_t tenths; } scr_dial_t;
typedef struct { char line[6][32]; scr_dial_t dial[CONTROL_COUNT]; char choice[12][12], mode[SCR_MODES][12]; } screen_shown_t;

static int32_t scr_tenths(uint32_t shows, uint32_t places, int32_t value)
{
    int32_t percent = (value * 200 / VALUE_TOP + 1) / 2, middle = scr_from_middle(value), place = places > 1u ? (value * (int32_t)(places - 1u) + VALUE_TOP / 2) / VALUE_TOP : 0;
    switch (shows) {
    case SCR_PERCENT: return percent * 10;
    case SCR_FEEDBACK: return (value * 110 + VALUE_TOP / 2) / VALUE_TOP * 10;
    case SCR_BRIGHTNESS: return 500 + percent * 5;
    case SCR_OUTPUT: case SCR_LEVEL: { int32_t level = scr_decibels(value, shows == SCR_LEVEL ? SCR_PLAIN_LEVEL : VALUE_TOP); return level <= SCR_SILENT ? -999 : level * 10; }
    case SCR_TWO_OCTAVES: return scr_two_octaves(value) * 10;
    case SCR_TWO_WAY: case SCR_FILTER: case SCR_FILTER_BASS: case SCR_FILTER_PAD: case SCR_FILTER_DRUMS: case SCR_FILTER_ALL: case SCR_GATE_PUMP: case SCR_PHASER: case SCR_SUB_NOISE: return middle * 10;
    case SCR_GLIDE: return middle > 0 ? middle * middle / 2 : 0;
    case SCR_SEMITONES: return places ? (place - (int32_t)(places - 1u) / 2) * 10 : value * 240 / VALUE_TOP - 120;
    case SCR_TIMES: return (int32_t)((scr_doubled(12500u, (uint32_t)value * 3u / 2u) + 5000u) / 10000u);
    case SCR_TEMPO: return 400 + (value * 2000 + VALUE_TOP / 2) / VALUE_TOP;
    case SCR_SWING: return 500 + value * 250 / VALUE_TOP;
    case SCR_BARS: return (place + 1) * 10;
    case SCR_COUNT: case SCR_GIVEN: case SCR_ON: case SCR_SPEED: return place * 10;
    case SCR_MILLISECONDS: return value * 1200 / VALUE_TOP;
    case SCR_QUICK: return (int32_t)((scr_doubled(500u, (uint32_t)value * 3u) + 50000u) / 100000u);
    case SCR_LONG: return (int32_t)((scr_doubled(500u, (uint32_t)value * 61u / 16u) + 50000u) / 100000u);
    case SCR_NOTE: return (int32_t)(((uint32_t)value * 1320u + VALUE_TOP / 2) / VALUE_TOP);
    case SCR_SEMIS: return (int32_t)(((uint32_t)value * 480u + VALUE_TOP / 2) / VALUE_TOP);
    case SCR_HZ: return (int32_t)(scr_doubled(5u, (uint32_t)value * 2u) / 10u);
    default: return percent * 10;
    }
}

typedef struct { char text[16], small[16]; } scr_words_t;

static void scr_say_touched(const screen_view_t *v, scr_words_t *name, scr_words_t *value)
{
    uint32_t control = v->touched, job = scr_job(v, control), shows = scr_shows_at(v, control), places = scr_places(job);
    scr_say(name->text, sizeof name->text, scr_name_at(v, control, job == J_FILTER || job == J_ALL_FILTER ? VALUE_MIDDLE : v->value[control]));
    if (v->missing >> control & 1u) { scr_say(value->text, sizeof value->text, "-"); return; }
    scr_say_value(value->text, sizeof value->text, shows, places, v->value[control], v->given[control]);
    int32_t away = v->value[control] - v->base[control];
    if (v->moves >> control & 1u) scr_say(name->small, sizeof name->small, "MOVES");
    else if ((away > 160 || away < -160) && shows != SCR_GIVEN) {
        char base[12];
        scr_say_value(base, sizeof base, shows, places, v->base[control], 0);
        scr_say(name->small, sizeof name->small, "BASE ");
        scr_say(name->small, sizeof name->small, base);
    }
}

static void scr_say_focus(const screen_view_t *v, scr_words_t *name, scr_words_t *value)
{
    if (v->store) {
        scr_say(name->text, sizeof name->text, SCR_STORE_WORD[v->store % SCR_STORE_STATES]);
        scr_say(name->small, sizeof name->small, (v->store == SCR_STORE_FAILED || v->store == SCR_STORE_EMPTY_FAILED) && v->keeps ? "OLD ONE SAFE" : v->store == SCR_STORE_PLAYS ? "STOPS SOUND" : v->store_what);
        if (v->store != SCR_STORE_OPENING) scr_say(value->text, sizeof value->text, v->store_where);
    } else if (v->erases != SCR_NOBODY) {
        scr_say(name->text, sizeof name->text, v->erases < 16 ? "ERASE " : "CLEAR ALL");
        if (v->erases < 16) scr_say_number(name->text, sizeof name->text, v->erases + 1);
    } else if (v->extra && SCR_TELLS_WORD[v->extra->tells % TELLS_ALL] && v->touched == SCR_NOBODY) {
        scr_say(value->text, sizeof value->text, SCR_TELLS_WORD[v->extra->tells % TELLS_ALL]);
    } else if (v->notice && !(v->alarm && (v->held || v->touched != SCR_NOBODY))) {
        if (!v->notice_value) { scr_say(value->text, sizeof value->text, v->notice); return; }
        scr_say(name->text, sizeof name->text, v->notice);
        scr_say(name->small, sizeof name->small, v->notice_small);
        scr_say(value->text, sizeof value->text, v->notice_value);
    } else if (v->touched != SCR_NOBODY && v->touched >= SCR_LOW_KEY) {
        scr_say(name->text, sizeof name->text, SCR_PAGE[v->page].title);
        scr_say(value->text, sizeof value->text, v->chosen ? v->chosen : v->page == PAGE_LOOPS && v->drum ? v->drum[v->touched - SCR_LOW_KEY].name : SCR_PAGE[v->page].low[v->touched - SCR_LOW_KEY]);
    } else if (v->touched != SCR_NOBODY) scr_say_touched(v, name, value);
    else if (v->held) {
        scr_say(name->text, sizeof name->text, SCR_PAGE[v->page].title);
        scr_say(value->text, sizeof value->text, v->page == PAGE_PATCH ? v->sound : v->state);
    } else if (!scr_takes(v)) {
        scr_say(name->text, sizeof name->text, v->family);
        scr_say(name->small, sizeof name->small, v->flags);
        scr_say(value->text, sizeof value->text, v->sound);
    }
}

static void scr_show_line(char *line, const scr_words_t *w)
{
    line[0] = 0;
    scr_say(line, 32, w->small);
    if (w->small[0] && w->text[0]) scr_say(line, 32, " ");
    scr_say(line, 32, w->text);
}

static void screen_shown(const screen_view_t *v, screen_shown_t *shown)
{
    scr_words_t line[4], name;
    memset(line, 0, sizeof line);
    memset(&name, 0, sizeof name);
    if (scr_takes(v) && !v->store) { scr_words_t *take = &line[v->held ? 0 : 3]; scr_say_take(v, take->small, sizeof take->small); scr_say_taken(v, take->text, sizeof take->text); }
    if (v->link == SCR_LINK_LOST) scr_say(line[1].text, sizeof line[1].text, "NO LINK");
    else {
        scr_say_tenths(line[1].text, sizeof line[1].text, v->tempo);
        if (v->bars_of) { scr_say_number(line[1].small, sizeof line[1].small, v->bars_at); scr_say(line[1].small, sizeof line[1].small, "/"); scr_say_number(line[1].small, sizeof line[1].small, v->bars_of); }
    }
    scr_say_focus(v, &name, &line[2]);
    for (uint32_t i = 0; i < 4u; i++) scr_show_line(shown->line[i], &line[i]);
    shown->line[4][0] = shown->line[5][0] = 0;
    scr_say(shown->line[4], 32, name.text);
    scr_say(shown->line[5], 32, name.small);
    for (uint32_t i = 0; i < CONTROL_COUNT; i++) {
        uint32_t job = scr_job(v, i), gone = v->missing >> i & 1u || (scr_strip(v) && i < CONTROL_KNOBS && !(v->extra->own_works >> i & 1u));
        scr_dial_t *d = &shown->dial[i];
        d->name[0] = 0;
        scr_say(d->name, sizeof d->name, gone ? "" : scr_name_at(v, i, VALUE_MIDDLE));
        scr_say_value(d->text, sizeof d->text, scr_shows_at(v, i), scr_places(job), v->value[i], gone ? "-" : v->given[i]);
        d->tenths = (int16_t)scr_tenths(scr_shows_at(v, i), scr_places(job), v->value[i]);
    }
    int offers = v->held && !v->store && SCR_PAGE[v->page].low[0][0] && !(v->page == PAGE_PARA && v->touched < SCR_LOW_KEY);
    for (uint32_t i = 0; i < 12u; i++) { shown->choice[i][0] = 0; if (offers) scr_say(shown->choice[i], 12, v->page == PAGE_LOOPS && v->drum ? v->drum[i].name : SCR_PAGE[v->page].low[i]); }
    for (uint32_t i = 0; i < SCR_MODES; i++) { shown->mode[i][0] = 0; if (offers && v->page == PAGE_GLOBE) scr_say(shown->mode[i], 12, v->modes[i]); }
}
