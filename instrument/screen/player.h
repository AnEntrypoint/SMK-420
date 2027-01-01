/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../controls/instrument.h"
#include "../controls/seen.h"
#include "live.h"

static const char SCR_TIME_NAME[14][8] = {"1/64", "1/32", "1/16T", "1/32.", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/4.", "1/2", "1/2"};
static const char SCR_ROLL_NAME[5][8] = {"OFF", "1/4", "1/8", "1/16", "1/32"};
static const char SCR_RATE_NAME[10][8] = {"1/1", "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char SCR_SPEED_NAME[SPEED_PLACES][8] = {"8 BARS", "4 BARS", "2 BARS", "1/1", "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char SCR_BEAT_NAME[SND_BEAT_PLACES][8] = {"FREE", "1/16", "1/8", "1/4", "3/8", "1/2", "3/4", "1", "1.5", "2", "3", "4", "6", "8", "12", "16"};
static const char SCR_MOD_NAME[8][8] = {"8 BARS", "4 BARS", "2 BARS", "1/1", "1/2", "1/4", "1/8", "1/16"};
static const char SCR_ARP_NAME[ARP_RATES][8] = {"ROLL", "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"};
static const char SCR_WAY_NAME[5][8] = {"UP", "DOWN", "UP DOWN", "RANDOM", "PLAYED"};
static const char SCR_REPEAT_NAME[REPEAT_RATES][8] = {"NATURAL", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"};
static const char SCR_SCALE_NAME[SCALES][12] = {"MINOR", "PHRYGIAN", "DORIAN", "HARMONIC", "PENTATONIC", "MAJOR", "BLUES", "WHOLE"};
static const char SCR_VERSION_NAME[4][9] = {"SOFT", "PLAIN", "HARD", "WILD"};
static const char SCR_SOUND_NAME[SOUND_COUNT][8] = {"BASS", "LEAD", "STAB", "PAD", "DRUMS"};
static const char *scr_kit_name(uint32_t number) { uint32_t kit = snd_kit_numbered(number); return kit < SND_KITS ? SND_KIT_NAME[kit] : ""; }
static const char *scr_sound_name(uint32_t number) { const snd_sound_t *sound = snd_sound_numbered(number); return sound ? sound->name : ""; }
static const char SCR_CHORD_NAME[CHORDS][12] = {"MINOR", "MAJOR", "MINOR 7", "MAJOR 7", "MINOR 9", "SUS 2", "SUS 4", "DIMINISH", "FIFTH", "OCTAVES", "FOURTHS", "DUB MINOR"};
static const char SCR_FX_NAME[LOW_KEYS][12] = {"THROW VERB", "REPEAT 1/1", "THROW DLY", "REPEAT 1/2", "FREEZE", "LOW CUT", "REPEAT 1/4", "SWEEP", "REPEAT 1/8", "CHOP", "REPEAT /16", "TAPE STOP"};
static const char SCR_INSIDE_NAME[LOW_KEYS][12] = {"FILTER", "SINE", "SHAPE", "SAW", "PITCH", "LEVEL", "SAW UP", "PAN", "SQUARE", "BITE", "RANDOM", "WIDTH"};
static const char SCR_GLOBE_NAME[LOW_KEYS][12] = {"TO THE TOP", "", "CUT", "", "HALF", "DOUBLE", "RESAMPLE", "LIVE", "IN 1", "LOAD", "IN 2", "CLEAR ALL"};

enum { KEPT_SHOWN_MS = 2500 };
static const char SCR_HOLDS_NAME[HOLDS][12] = {"EMPTY", "SOUND", "KIT", "LOOPS", "WHOLE SET", "START", ""};

static const char *scr_place_said(char *to, uint32_t room, const instrument_t *i, uint32_t place)
{
    to[0] = 0;
    scr_say_number(to, room, (int32_t)place);
    scr_say(to, room, " ");
    scr_say(to, room, SCR_HOLDS_NAME[i->places.place[place % PLACES].holds % HOLDS]);
    return to;
}

static void scr_tells(char to[3][12], uint32_t holds, const uint8_t tells[4])
{
    uint32_t tempo = tells[2] | (uint32_t)(tells[3] & 15u) << 8;
    for (uint32_t n = 0; n < 3u; n++) to[n][0] = 0;
    if (!holds) return;
    if (holds == HOLDS_SET || holds == HOLDS_LOOPS) { scr_say_number(to[0], sizeof to[0], tells[0]); scr_say(to[0], sizeof to[0], " LOOPS"); }
    else scr_say(to[0], sizeof to[0], SCR_HOLDS_NAME[holds % HOLDS]);
    if (holds != HOLDS_LOOPS) scr_say(to[1], sizeof to[1], holds == HOLDS_SOUND ? scr_sound_name(tells[1]) : scr_kit_name(tells[1]));
    if (holds == HOLDS_SOUND || holds == HOLDS_KIT) return;
    scr_say_number(to[2], sizeof to[2], (int32_t)(tempo / 10u));
    scr_say(to[2], sizeof to[2], ".");
    scr_say_number(to[2], sizeof to[2], (int32_t)(tempo % 10u));
}

static void scr_player_store(screen_live_t *s, const instrument_t *i, screen_view_t *v)
{
    const store_t *p = &i->store;
    uint32_t holds = STORES[p->what % sizeof STORES], starts = holds == HOLDS_START, place = starts ? (uint32_t)PLACE_START : p->place % PLACES;
    uint8_t tells[4];
    v->store = SCR_STORE_CLOSED;
    if (p->state == STORE_CLOSED) {
        if (!p->both_ms || i->ms - p->both_ms < 150u) return;
        v->store = SCR_STORE_OPENING;
        v->progress = (uint8_t)((i->ms - p->both_ms) * 100u / STORE_HOLD_MS > 100u ? 100u : (i->ms - p->both_ms) * 100u / STORE_HOLD_MS);
    } else if (p->state == STORE_OPEN) v->store = something_sounds(i) ? SCR_STORE_PLAYS : !starts && !p->place ? SCR_STORE_FULL : i->places.place[place].holds && !(starts && p->place) ? SCR_STORE_REPLACES : SCR_STORE_EMPTY_PLACE;
    else v->store = p->state == STORE_WRITES ? SCR_STORE_WRITES : p->state == STORE_DONE ? SCR_STORE_DONE : p->full ? SCR_STORE_NO_ROOM : SCR_STORE_FAILED;
    if (p->state == STORE_OPEN && p->full && v->store != SCR_STORE_PLAYS) v->store = SCR_STORE_NO_ROOM;
    v->keeps = i->places.place[place].holds != 0;
    v->too_big = p->frees && p->wants > p->frees ? (uint8_t)(((uint32_t)(p->wants - p->frees) * 100u + p->wants - 1u) / p->wants) : 0u;
    v->fewer = (holds == HOLDS_SET || holds == HOLDS_LOOPS) && p->frees;
    if (p->state != STORE_CLOSED && store_empties(i) && v->store != SCR_STORE_PLAYS) {
        v->progress = (uint8_t)(!p->empties_ms ? 0u : i->ms - p->empties_ms >= STORE_HOLD_MS ? 100u : (i->ms - p->empties_ms) * 100u / STORE_HOLD_MS);
        v->store = p->state == STORE_WRITES ? SCR_STORE_EMPTY_WRITES : p->state == STORE_DONE ? SCR_STORE_EMPTIED : p->state != STORE_OPEN ? i->places.place[place].holds ? SCR_STORE_EMPTY_FAILED : SCR_STORE_GONE : !i->places.place[place].holds || (!starts && !place) ? SCR_STORE_NOTHING : p->empties_ms ? SCR_STORE_EMPTYING : SCR_STORE_EMPTIES;
    }
    v->store_what = SCR_HOLDS_NAME[holds];
    if (v->store == SCR_STORE_EMPTIED || v->store == SCR_STORE_NOTHING || v->store == SCR_STORE_GONE) {
        s->where[0] = 0;
        if (v->store != SCR_STORE_NOTHING && starts) scr_say(s->where, sizeof s->where, "START");
        else if (v->store != SCR_STORE_NOTHING) scr_say_number(s->where, sizeof s->where, (int32_t)place);
        scr_say(s->where, sizeof s->where, v->store == SCR_STORE_EMPTIED ? " IS EMPTY" : v->store == SCR_STORE_GONE ? " IS GONE" : "TO EMPTY");
    }
    else if (v->store >= SCR_STORE_EMPTIES && starts) { s->where[0] = 0; scr_say(s->where, sizeof s->where, "MY START"); }
    else if (starts) { s->where[0] = 0; scr_say(s->where, sizeof s->where, p->place ? "OURS AGAIN" : "MINE"); }
    else if (v->store == SCR_STORE_FULL) { s->where[0] = 0; scr_say(s->where, sizeof s->where, "FULL"); }
    else if (p->state == STORE_DONE) { s->where[0] = 0; scr_say(s->where, sizeof s->where, "IN "); scr_say_number(s->where, sizeof s->where, (int32_t)place); }
    else (void)scr_place_said(s->where, sizeof s->where, i, place);
    v->store_where = s->where;
    store_tells(i, tells);
    scr_tells(s->now, holds, tells);
    scr_tells(s->there, i->places.place[place].holds, i->places.place[place].tells);
    for (uint32_t n = 0; n < 3u; n++) { v->store_now[n] = s->now[n]; v->store_there[n] = s->there[n]; }
}

static const char *scr_given_at(screen_live_t *s, const instrument_t *i, const what_t *w, int32_t value)
{
    uint32_t place = JOB[w->job].places ? job_place(w->job, value) : 0u;
    switch (w->job) {
    case J_TIME: return SCR_TIME_NAME[place];
    case J_ROLL: return SCR_ROLL_NAME[place];
    case J_RATE: return SCR_RATE_NAME[place];
    case J_SPEED: return SCR_SPEED_NAME[place];
    case J_BEATS: return SCR_BEAT_NAME[place];
    case J_ENERGY: return SCR_VERSION_NAME[place];
    case J_MOD_RATE: return SCR_MOD_NAME[place];
    case J_ARP_RATE: return SCR_ARP_NAME[place];
    case J_ARP_DIRECTION: return SCR_WAY_NAME[place];
    case J_REPEAT_RATE: return SCR_REPEAT_NAME[place];
    case J_SCALE_KIND: return SCR_SCALE_NAME[place];
    case J_FAMILY: { static const char FAMILY_NAME[PATCHES_MINE + 1][8] = {"PSY", "PSYDUB", "ROOTS", "DEEP", "KITS", "MINE"}; return FAMILY_NAME[patch_page(i)]; }
    case J_ARP_GATE: s->gate[0] = 0; scr_say_number(s->gate, sizeof s->gate, 5 + value * 145 / VALUE_TOP); return s->gate;
    case J_SET: return scr_place_said(s->set, sizeof s->set, i, place + 1u);
    default: return 0;
    }
}

static int32_t scr_base_at(const instrument_t *i, const what_t *w, uint32_t control)
{
    (void)control;
    if (w->kind == WHAT_DRUM) return drum_base(&i->now, w->drum, w->job);
    if (w->kind == WHAT_LEVEL) return 96 * VALUE_TOP / 128;
    return w->kind != WHAT_VALUE ? job_base(w->job) : set_base(&i->now, w->sound, w->job);
}

static uint32_t scr_has_line(const instrument_t *i, const what_t *w, uint32_t control)
{
    uint32_t key = key_of(i, w, control);
    if (key == NO_KEY || !key_repeats(key)) return 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (i->lines.line[n].state == LINE_ON && i->lines.line[n].key == key) return 1;
    return 0;
}

static void scr_player_values(screen_live_t *s, const instrument_t *i, uint32_t hold, screen_view_t *v)
{
    v->moves = s->extra.returns = 0;
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        what_t w = what_at(i, hold, c);
        v->value[c] = own_get((void *)(uintptr_t)i, hold, c);
        v->base[c] = scr_base_at(i, &w, c);
        int32_t rests;
        if (returns_now(i, hold, c, &rests)) { s->extra.returns |= (uint16_t)(1u << c); v->base[c] = (int16_t)rests; }
        v->given[c] = w.kind == WHAT_VALUE ? scr_given_at(s, i, &w, v->value[c]) : 0;
        v->moves |= (uint16_t)(scr_has_line(i, &w, c) << c);
    }
    uint32_t sound = i->now.sound % SOUND_COUNT;
    for (uint32_t n = 0; n < 4u; n++) v->envelope[n] = i->now.value[sound][J_ATTACK + n];
    v->cutoff = i->now.value[sound][J_FILTER];
    v->filters = sound >= SOUND_DRUMS ? SCR_FILTER_DRUMS : sound == SOUND_BASS ? SCR_FILTER_BASS : sound == SOUND_PAD ? SCR_FILTER_PAD : SCR_FILTER;
    v->resonance = i->now.value[sound][J_RESONANCE];
}

static void scr_player_far_kept(const instrument_t *i, uint32_t key, uint32_t c, screen_view_t *v)
{
    uint32_t hold = far_macro_hold(key), control = key & 15u, shown = mc_control(i, hold, control), page = far_page_of(hold);
    uint32_t job = shown & FAR_OF_STATION ? SCR_STATION[control] : page == PAGE_PATCH && control == K4 ? (uint32_t)SCR_FILTER_TYPE : job_at(page, SIDE_MC420, control);
    v->kept[c - K5] = (uint8_t)job;
    v->kept_sign[c - K5] = 'M';
    v->value[c] = far_value(&i->far, hold, shown);
    v->base[c] = job < J_COUNT ? job_base(job) : VALUE_TOP;
    v->given[c] = 0;
    v->moves &= (uint16_t)~(1u << c);
}

static void scr_player_kept(const screen_live_t *s, const instrument_t *i, uint32_t hold, screen_view_t *v)
{
    static const char SIGN[SOUND_COUNT] = {'B', 'L', 'S', 'P', 'D'};
    uint32_t tells = i->notice == SAYS_KNOB_KEPT ? KEPT_TELLS_KEPT : i->notice == SAYS_KNOB_FREED ? KEPT_TELLS_FREED : i->notice == SAYS_KNOBS_FREED ? KEPT_TELLS_ALL_FREED : i->notice == SAYS_KNOBS_FULL ? KEPT_TELLS_FULL : KEPT_TELLS_NOTHING;
    int later = s->touched && (int32_t)(s->touched_ms - i->notice_ms) > 0 && !(i->macro_new && s->touched > K5 && s->touched <= CONTROL_KNOBS && s->touched != i->hand_control);
    v->kept_tells = (uint8_t)(i->macro_asks ? (uint32_t)KEPT_TELLS_FULL : !later && (i->macro_new || i->ms - i->notice_ms < KEPT_SHOWN_MS) ? tells : (uint32_t)KEPT_TELLS_NOTHING);
    for (uint32_t n = 0; n < SCREEN_KEPT; n++) {
        uint32_t key = v->kept_tells ? i->macro[n] : macro_of(i, hold, K5 + n);
        v->kept[n] = v->kept_sign[n] = v->kept_of[n] = 0;
        v->kept_rests[n] = (uint8_t)job_banked(i->station ? PAGE_PARA : PAGE_FIXED, SIDE_SMK, K5 + n, v->bank);
        if (!key || (far_macro(key) && !mc_there(i))) continue;
        if (far_macro(key)) { scr_player_far_kept(i, key, K5 + n, v); continue; }
        what_t w = what_of(key);
        v->kept[n] = (uint8_t)(w.kind != WHAT_DRUM ? w.job : w.job == RUMBLE_KNOB ? (uint32_t)SCR_RUMBLE : SCR_OF_DRUM[w.job]);
        v->kept_of[n] = w.drum;
        v->kept_sign[n] = (uint8_t)(w.kind == WHAT_DRUM ? 'K' : w.kind == WHAT_PADS ? 'O' : JOB[w.job].scope == PER_SOUND ? SIGN[w.sound % SOUND_COUNT] : 'A');
    }
    v->kept_knob = i->notice_with;
    v->sweet_from = v->sweet_to = 0;
    if (v->touched < CONTROL_COUNT && (!v->link || !v->side)) {
        what_t w = what_at(i, hold, v->touched);
        uint32_t sweet = w.kind == WHAT_VALUE && hold != GLOBE ? sweet_of(&i->now, w.sound, w.job) : 0u;
        v->sweet_from = (uint8_t)(sweet >> 8);
        v->sweet_to = (uint8_t)sweet;
    }
    v->offers = KEPT_OFFERS_NOTHING;
    uint32_t key = v->touched < CONTROL_COUNT && v->touched + 1u == i->hand_control ? macro_offers(i) : 0u, there = macro_place(i, key), free = macro_place(i, 0);
    if (!key) return;
    v->offers = there < MACROS ? KEPT_OFFERS_FREEDOM : free < MACROS ? KEPT_OFFERS_KNOB : KEPT_OFFERS_SWAP;
    v->offers_knob = (uint8_t)(there < MACROS ? there : free);
}

static uint32_t scr_player_choices(const instrument_t *i)
{
    static const uint8_t MOVES_KEY[SND_MOVED] = {LOW_C, LOW_D, LOW_E, LOW_F, LOW_G, LOW_A, LOW_B}, WAVE_KEY[SND_WAVES] = {LOW_CS, LOW_DS, LOW_FS, LOW_GS, LOW_AS};
    uint32_t sound = i->now.sound % SOUND_COUNT, lit = i->choices;
    switch (controls_hold(&i->controls)) {
    case SCALE: return i->now.scales ? 1u << i->now.root % 12u : 0u;
    case CHORD: return i->now.chords >> sound & 1u ? 1u << i->now.chord[sound] % CHORDS : 0u;
    case PARA:
        lit = 0;
        if (i->now.moves[sound] < SND_MOVED) lit |= 1u << MOVES_KEY[i->now.moves[sound]];
        if (i->now.wave[sound] < SND_WAVES) lit |= 1u << WAVE_KEY[i->now.wave[sound]];
        return lit;
    case FADER_BANK: return i->picked_drum < LOW_KEYS ? 1u << i->picked_drum : 0u;
    default: return lit;
    }
}

static const char *scr_player_chosen(const instrument_t *i, const screen_view_t *v)
{
    uint32_t key = i->chosen % LOW_KEYS;
    switch (v->page) {
    case PAGE_FX: return SCR_FX_NAME[key];
    case PAGE_PARA: return SCR_INSIDE_NAME[key];
    case PAGE_CHORD: return SCR_CHORD_NAME[key];
    case PAGE_GLOBE: return key == LOW_CS ? v->modes[SCR_MODE_LENGTHS] : key == LOW_DS ? v->modes[SCR_MODE_LOW_KEYS] : SCR_GLOBE_NAME[key];
    default: return 0;
    }
}

static const char *scr_player_state(screen_live_t *s, const instrument_t *i, const screen_view_t *v, uint32_t page, uint32_t drum)
{
    uint32_t sound = i->now.sound % SOUND_COUNT;
    s->what[0] = 0;
    switch (page) {
    case PAGE_LOOPS:
        if (drum < LOW_KEYS && v->drum) return v->drum[drum].name;
        if (drum < LOW_KEYS) { scr_say(s->what, sizeof s->what, "DRUM "); scr_say_number(s->what, sizeof s->what, (int32_t)drum + 1); return s->what; }
        if (i->picked_loop >= LOOP_COUNT) return "";
        scr_say(s->what, sizeof s->what, "LOOP ");
        scr_say_number(s->what, sizeof s->what, i->picked_loop + 1);
        return s->what;
    case PAGE_SEQ:
        if (i->picked < LOOP_COUNT) scr_say_number(s->what, sizeof s->what, i->picked + 1);
        return s->what;
    case PAGE_PARA: return set_sound(&i->now, sound)->name;
    case PAGE_ARP: return i->now.arps >> sound & 1u ? SCR_ARP_NAME[job_place(J_ARP_RATE, i->now.value[sound][J_ARP_RATE])] : "OFF";
    case PAGE_REPEAT: return i->now.repeats ? SCR_REPEAT_NAME[job_place(J_REPEAT_RATE, i->now.value[0][J_REPEAT_RATE])] : "OFF";
    case PAGE_CHORD: return i->now.chords >> sound & 1u ? SCR_CHORD_NAME[i->now.chord[sound] % CHORDS] : "OFF";
    case PAGE_SCALE:
        if (!i->now.scales) return "OFF";
        scr_say(s->what, sizeof s->what, SCR_PAGE[PAGE_SCALE].low[i->now.root % 12u]);
        scr_say(s->what, sizeof s->what, " ");
        scr_say(s->what, sizeof s->what, SCR_SCALE_NAME[job_place(J_SCALE_KIND, i->now.value[0][J_SCALE_KIND])]);
        return s->what;
    case PAGE_GLOBE: scr_say_tenths(s->what, sizeof s->what, (int32_t)((i->beat.follows ? i->beat.far_bpm : i->beat.bpm) / 100u)); return s->what;
    default: return "";
    }
}

static void scr_player_flags(screen_live_t *s, const instrument_t *i, screen_view_t *v)
{
    uint32_t sound = i->now.sound % SOUND_COUNT;
    s->flags[0] = 0;
    v->flags = s->flags;
    if (i->live) scr_say(s->flags, sizeof s->flags, "LIVE ");
    if (i->route.out) { scr_say(s->flags, sizeof s->flags, i->route.drums_low ? "DRUMS > KO" : "KEYS > KO"); return; }
    if (i->now.arps >> sound & 1u) scr_say(s->flags, sizeof s->flags, "ARP ");
    if (i->now.chords >> sound & 1u) scr_say(s->flags, sizeof s->flags, "CHORD ");
    if (i->now.scales) {
        scr_say(s->flags, sizeof s->flags, SCR_PAGE[PAGE_SCALE].low[i->now.root % 12u]);
        scr_say(s->flags, sizeof s->flags, " ");
        scr_say(s->flags, sizeof s->flags, SCR_SCALE_NAME[job_place(J_SCALE_KIND, i->now.value[0][J_SCALE_KIND])]);
    }
}

static int scr_in_take(const instrument_t *i)
{
    uint32_t takes = 0, sounds = 0;
    for (uint32_t n = 0; n < FAR_LOOPS; n++) takes |= i->far.state[n] == FAR_RECORDS || i->far.state[n] == FAR_FINISHING;
    for (uint32_t n = 0; n < LOOP_COUNT; n++) sounds |= (uint32_t)loop_sounds(&i->loops.loop[n]);
    return mc_there(i) && takes && sounds && !i->loops.stopped;
}

static void scr_player_notice(screen_live_t *s, const instrument_t *i, screen_view_t *v)
{
    static const struct { char text[12]; uint8_t with; } SAID[] = {
        [SAYS_NOTHING] = {"", 0}, [SAYS_FULL] = {"FULL", 0}, [SAYS_ALONE] = {"ALONE", 0}, [SAYS_CLEAN] = {"", 0}, [SAYS_DROP] = {"", 0}, [SAYS_STOP] = {"", 0},
        [SAYS_PLAY] = {"", 0}, [SAYS_BACK] = {"BACK", 1}, [SAYS_THROWN] = {"THROWN", 1}, [SAYS_STORED] = {"KEPT", 2}, [SAYS_CALLED] = {"CALLED", 2},
        [SAYS_EMPTIED] = {"EMPTIED", 2}, [SAYS_KEPT] = {"KEPT", 1}, [SAYS_NOT_THERE] = {"NOTHING", 0}, [SAYS_CLEARED] = {"ALL CLEAR", 0}, [SAYS_DROPPED] = {"DROPPED", 0}, [SAYS_LOADED] = {"LOADED", 3}, [SAYS_ARP_LATCHED] = {"LATCHED", 0}, [SAYS_REPEAT_LATCHED] = {"LATCHED", 0}, [SAYS_SCALE] = {" ", 5}, [SAYS_PADS] = {"PADS", 6}, [SAYS_DRUM] = {"DRUM <", 7}, [SAYS_PHRASE] = {"PHRASE", 7}, [SAYS_PHRASE_OFF] = {"NO PHRASE", 0}, [SAYS_FLAT] = {"STAYS FLAT", 1}, [SAYS_AUTOMATION] = {"", 0}, [SAYS_SOUND_GONE] = {"SOUND GONE", 3}, [SAYS_RESAMPLE] = {"RESAMPLE", 0}, [SAYS_PLAIN_TAKE] = {"PLAIN TAKE", 0},
    };
    uint32_t says = i->notice, with = i->notice_with;
    v->notice = v->notice_small = v->notice_value = 0;
    v->alarm = 0;
    if (!s->starts) { s->starts = 1; s->began_ms = v->now_ms; s->began = i->revision; }
    if (s->starts == 1 && (v->now_ms - s->began_ms >= SCR_START_MS || s->began != i->revision || s->touched)) s->starts = 2;
    if (s->starts == 1) v->notice = "SMK-420";
    if (s->starts == 2 && v->warns && !s->touched && v->now_ms - s->began_ms < SCR_WARN_MS) { v->notice = SCR_WARNING[v->warns % SCR_WARNINGS].what; v->notice_value = SCR_WARNING[v->warns % SCR_WARNINGS].step; v->alarm = 1; }
    if (scr_in_take(i)) { v->notice = "SMK IN TAKE"; v->alarm = 1; }
    if (!says || says >= sizeof SAID / sizeof SAID[0] || i->ms - i->notice_ms >= NOTICE_MS) return;
    if (s->touched && (int32_t)(s->touched_ms - i->notice_ms) > 0) return;
    v->notice = SAID[says].text;
    v->alarm = 0;
    if (!SAID[says].with) return;
    s->what[0] = 0;
    scr_say(s->what, sizeof s->what, SAID[says].with == 3 || SAID[says].with == 5 ? "" : SAID[says].with == 6 ? (with ? "MC-420" : "SMK-420") : SAID[says].with == 7 ? SCR_SOUND_NAME[with % SOUND_COUNT] : SAID[says].with == 2 ? "A" : with < LOOP_COUNT ? "LOOP " : "SOUNDS");
    if (SAID[says].with == 5) { scr_say(s->what, sizeof s->what, SCR_PAGE[PAGE_SCALE].low[i->now.root % 12u]); scr_say(s->what, sizeof s->what, " "); scr_say(s->what, sizeof s->what, SCR_SCALE_NAME[job_place(J_SCALE_KIND, i->now.value[0][J_SCALE_KIND])]); }
    else if (SAID[says].with == 3) (void)scr_place_said(s->what, sizeof s->what, i, with);
    else if (SAID[says].with == 2 || (SAID[says].with == 1 && with < LOOP_COUNT)) scr_say_number(s->what, sizeof s->what, (int32_t)with + 1);
    v->notice_value = s->what;
}

static void scr_player_loops(screen_live_t *s, const instrument_t *i, uint32_t now_ms, screen_view_t *v)
{
    uint8_t heard[LOOP_COUNT];
    uint32_t hold = controls_hold(&i->controls), picked = hold == FADER_BANK && i->picked_loop < LOOP_COUNT ? i->picked_loop : i->picked;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) { uint32_t volume = (uint32_t)(i->loops.loop[pad].own[OWN_LEVEL] >> 7) * 127u / 96u; heard[pad] = (uint8_t)(volume > 127u ? 127u : volume); }
    for (uint32_t tries = 0; tries < 3u; tries++) {
        uint32_t revision = *(const volatile uint32_t *)&i->revision;
        __asm__ volatile("" ::: "memory");
        screen_loops(s, &i->loops, instrument_tick(i), now_ms, picked, heard, v);
        __asm__ volatile("" ::: "memory");
        if (revision == *(const volatile uint32_t *)&i->revision) break;
        memset(s->shape, 0, sizeof s->shape);
    }
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) v->loop[pad].level = (uint8_t)(i->loops.loop[pad].own[OWN_LEVEL] >> 7);
    v->erases = SCR_NOBODY;
    for (uint32_t pad = 0; pad < PAD_COUNT; pad++) {
        uint32_t held = i->ms - i->pad_ms[pad];
        if (!(i->pads >> pad & 1u) || i->pads_took >> pad & 1u || held <= LOOP_WARNS_MS) continue;
        v->erases = (uint8_t)pad;
        v->progress = (uint8_t)(held >= LOOP_ERASE_MS ? 100u : (held - LOOP_WARNS_MS) * 100u / (LOOP_ERASE_MS - LOOP_WARNS_MS));
    }
}

static void scr_player_lane(screen_extra_t *to, const instrument_t *i, uint32_t hold, const screen_view_t *v)
{
    line_view_t seen;
    to->lanes = LANE_NONE;
    if (v->touched >= CONTROL_COUNT) return;
    uint32_t kind = (uint32_t)line_shown(i, hold, v->touched, &seen);
    if (kind == SEEN_NONE) return;
    to->lanes = kind == SEEN_FLAT ? LANE_FLAT : LANE_MOVE;
    for (uint32_t n = 0; n < SCREEN_LANE; n++) to->lane[n] = (int16_t)(seen.value[n] >> 4);
    to->lane_at = (uint8_t)(seen.place * 238u / SEEN_PLACES);
    to->lane_from = (uint8_t)(seen.from % SCREEN_LANE);
    to->lane_written = (uint8_t)(kind == SEEN_FLAT || seen.written > SCREEN_LANE ? (uint32_t)SCREEN_LANE : seen.written);
}

static void scr_player_volumes(screen_extra_t *to, const instrument_t *i, uint32_t hold, uint32_t touched)
{
    uint32_t pad = pad_in_hand(i);
    for (uint32_t of = 0; of < 17u; of++) for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) to->volumes[of][k] = (int16_t)volume_effect(i, of, k);
    to->automation = hold == FADER_BANK ? AUTOMATION_HELD : automation_now(i) == 2u ? AUTOMATION_LIVE : AUTOMATION_OFF;
    to->loop = hold == FADER_BANK && pad < LOOP_COUNT ? (uint8_t)pad : SCR_NOBODY;
    to->drum_held = hold == NO_HOLD && drum_in_hand(i) < LOW_KEYS;
    to->meant = i->far_means;
    to->pad_held = 0;
    to->undoing = i->controls.held >> BACK & 1u && i->ms - i->controls.since[BACK] >= SCR_HOLD_MS;
#ifdef SEEN_STRIP
    int tapped = hold == FADER_BANK && !held_pads(i) && i->picked_loop < LOOP_COUNT && loop_full(&i->loops.loop[i->picked_loop]);
    uint32_t strip = tapped ? i->picked_loop : strip_beside(i, touched - 1u);
    if (tapped) to->automation = AUTOMATION_OFF;
    if (strip < LOOP_COUNT && (tapped || touched || i->ms - i->pad_ms[strip % PAD_COUNT] >= SCR_HOLD_MS)) {
        to->pad_held = 1;
        to->loop = (uint8_t)strip;
        to->own_works = (uint8_t)strip_works();
        for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) to->own[k] = (int16_t)(strip_value(i, strip, k) >> 4);
    }
#endif
    uint32_t says = i->ms - i->notice_ms < NOTICE_MS ? i->notice : (uint32_t)SAYS_NOTHING;
    to->tells = says == SAYS_AUTOMATION ? TELLS_VOLUMES : says == SAYS_CLEAN ? TELLS_CLEAN : says == SAYS_DROP ? TELLS_DROP : TELLS_NOTHING;
    if (i->tapped && i->ms - i->taps_ms[(i->tapped - 1u) & 3u] < 1500u) to->tells = TELLS_TAP;
    if (controls_pair(&i->controls) && !i->macro_waits) to->tells = TELLS_FLAT;
}

#include "patches.h"

static void screen_player(screen_live_t *s, const instrument_t *i, uint32_t now_ms, screen_view_t *v)
{
    uint32_t hold = controls_hold(&i->controls), sound = i->now.sound % SOUND_COUNT;
    for (uint32_t f = 0; f < CONTROL_FADERS; f++) {
        int32_t place = i->controls.place[f];
        if (place != s->fader[f] && s->fader[f] && place >= 0) screen_touch(s, F1 + f, now_ms);
        s->fader[f] = place;
    }
    if (s->drum != i->picked_drum || s->loop != i->picked_loop) s->touched = 0;
    s->drum = i->picked_drum;
    s->loop = i->picked_loop;
    scr_player_loops(s, i, now_ms, v);
    s->acts = i->choices || held_pads(i);
    v->bank = sound_bank(set_sound(&i->now, sound)->number);
    screen_controls(s, &i->controls, now_ms, v);
    v->octave = (i->controls.held & (1u << OCTAVE_DOWN | 1u << OCTAVE_UP)) != 0u;
    screen_route(&i->route, v);
    uint8_t keys_to = (uint8_t)(1u + v->keys_to + 4u * v->low_to);
    if (s->keys_to && s->keys_to != keys_to) s->keys_ms = now_ms;
    s->keys_to = keys_to;
    hold = s->shown ? s->shown - 1u : NO_HOLD;
    scr_player_volumes(&s->extra, i, hold, s->touched);
    if (s->keys_ms && now_ms - s->keys_ms < 1200u && v->page == PAGE_FIXED && !s->extra.tells) s->extra.tells = TELLS_KEYS;
    v->extra = &s->extra;
    uint32_t drum = s->extra.drum_held ? drum_in_hand(i) : i->picked_drum;
    scr_player_values(s, i, hold, v);
    scr_player_kept(s, i, hold, v);
    v->station = i->station;
    v->inputs = 0;
    v->picks = drum < LOW_KEYS ? is_kick(&i->now, drum) ? SCR_PICKS_KICK : SCR_PICKS_DRUM : i->picked_loop < LOOP_COUNT || i->picked_far ? SCR_PICKS_LOOP : SCR_PICKS_NOTHING;
    v->tempo = (uint16_t)((i->beat.follows ? i->beat.far_bpm : i->beat.bpm) / 100u);
    v->link = i->out.linked ? SCR_LINK_THERE : SCR_LINK_NONE;
    v->sound = set_sound(&i->now, sound)->name;
    v->version = (uint8_t)snd_version_of(set_sound(&i->now, sound)->number);
    v->family = SCR_SOUND_NAME[sound];
    screen_patches(i, v);
    v->filled = 0;
    for (uint32_t m = 0; m < MOMENTS; m++) v->filled |= (uint16_t)((i->moment[m].used != 0) << m);
    v->modes[SCR_MODE_LOW_KEYS] = i->route.drums_low ? "DRUMS" : "KEYS";
    v->modes[SCR_MODE_LENGTHS] = i->loops.any_beat ? "ANY BEAT" : "POWERS";
    v->modes[SCR_MODE_IN1] = (mc_there(i) ? i->far.switches & FAR_IN1 : i->inputs_fx & 1u) ? "FX" : "PLAIN";
    v->modes[SCR_MODE_IN2] = (mc_there(i) ? i->far.switches & FAR_IN2 : i->inputs_fx & 2u) ? "FX" : "PLAIN";
    v->choices = (uint16_t)scr_player_choices(i);
    v->state = scr_player_state(s, i, v, s->extra.drum_held ? (uint32_t)PAGE_LOOPS : v->page, drum);
    v->chosen = 0;
    if (v->held && i->chosen < LOW_KEYS && v->touched == SCR_NOBODY && SCR_PAGE[v->page].low[0][0]) {
        v->touched = (uint8_t)(SCR_LOW_KEY + i->chosen);
        v->chosen = scr_player_chosen(i, v);
        v->lower = v->page == PAGE_PARA || v->page == PAGE_FX || v->page == PAGE_GLOBE;
    }
    scr_player_flags(s, i, v);
    scr_player_notice(s, i, v);
    scr_player_store(s, i, v);
    for (uint32_t m = 0; m < 3u; m++) v->loud[m] = SCR_NOBODY;
    scr_player_lane(&s->extra, i, hold, v);
}
