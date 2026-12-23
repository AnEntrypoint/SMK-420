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
    case SCR_FEEDBACK: return percent * 11;
    case SCR_TWO_WAY: case SCR_FILTER: case SCR_FILTER_BASS: case SCR_FILTER_PAD: case SCR_GATE_PUMP: case SCR_PHASER: case SCR_SUB_NOISE: return middle * 10;
    case SCR_GLIDE: return middle > 0 ? middle * 50 : 0;
    case SCR_SEMITONES: return places ? (place - (int32_t)(places - 1u) / 2) * 10 : value * 240 / VALUE_TOP - 120;
    case SCR_LEVEL: return value < 164 ? -999 : value >= 12288 ? (value - 12288) * 60 / 4095 : -(12288 - value) * 600 / 12124;
    case SCR_TIMES: return (int32_t)(scr_doubled(12500u, (uint32_t)value * 3u / 2u) / 10000u);
    case SCR_TEMPO: return 400 + (value * 2000 + VALUE_TOP / 2) / VALUE_TOP;
    case SCR_SWING: return 500 + value * 250 / VALUE_TOP;
    case SCR_BARS: return (place + 1) * 10;
    case SCR_COUNT: case SCR_GIVEN: case SCR_ON: case SCR_SPEED: return place * 10;
    case SCR_MILLISECONDS: return value * 1200 / VALUE_TOP;
    default: return percent * 10;
    }
}

static void scr_show_line(char *line, const scr_cell_t *c)
{
    line[0] = 0;
    scr_say(line, 32, c->small);
    if (c->small[0] && c->text[0]) scr_say(line, 32, " ");
    scr_say(line, 32, c->text);
}

static void screen_shown(const screen_view_t *v, screen_shown_t *shown)
{
    static const uint8_t LINES[4] = {SCR_CELL_BAR, SCR_CELL_TEMPO, SCR_CELL_VALUE, SCR_CELL_PANEL};
    scr_cell_t c;
    for (uint32_t i = 0; i < 4u; i++) { scr_describe(v, LINES[i], &c); scr_show_line(shown->line[i], &c); }
    scr_describe(v, SCR_CELL_NAME, &c);
    shown->line[4][0] = shown->line[5][0] = 0;
    scr_say(shown->line[4], 32, c.text);
    scr_say(shown->line[5], 32, c.small);
    for (uint32_t i = 0; i < CONTROL_COUNT; i++) {
        uint32_t job = scr_job(v, i), gone = v->missing >> i & 1u;
        scr_dial_t *d = &shown->dial[i];
        d->name[0] = 0;
        scr_say(d->name, sizeof d->name, gone ? "" : scr_name_at(v, i, VALUE_MIDDLE));
        scr_say_value(d->text, sizeof d->text, scr_shows(v, job), scr_places(job), v->value[i], gone ? "-" : v->given[i]);
        d->tenths = (int16_t)scr_tenths(scr_shows(v, job), scr_places(job), v->value[i]);
    }
    int offers = scr_low(v) == SCR_LOW_KEYS;
    for (uint32_t i = 0; i < 12u; i++) { shown->choice[i][0] = 0; if (offers) scr_say(shown->choice[i], 12, SCR_PAGE[v->page].low[i]); }
    for (uint32_t i = 0; i < SCR_MODES; i++) { shown->mode[i][0] = 0; if (offers && v->page == PAGE_GLOBE) scr_say(shown->mode[i], 12, v->modes[i]); }
}
