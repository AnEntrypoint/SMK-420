/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "faces.h"
#include "pages.h"

enum { SCR_EMPTY, SCR_RECORDS, SCR_PLAYS, SCR_MUTED };
enum { SCR_PICKS_LOOP, SCR_PICKS_NOTHING, SCR_PICKS_DRUM, SCR_PICKS_KICK };
enum { SCR_LINK_NONE, SCR_LINK_THERE, SCR_LINK_LOST };
enum { SCR_TO_SMK, SCR_TO_MC420, SCR_TO_KO };
enum { SCR_NOBODY = 255, SCR_LOW_KEY = CONTROL_COUNT, SCR_BEAT = 64, SCR_BAR = 4 * SCR_BEAT };
enum { SCR_STORE_CLOSED, SCR_STORE_OPENING, SCR_STORE_EMPTY_PLACE, SCR_STORE_REPLACES, SCR_STORE_PLAYS, SCR_STORE_WRITES, SCR_STORE_DONE, SCR_STORE_FAILED, SCR_STORE_FULL, SCR_STORE_NO_ROOM, SCR_STORE_EMPTIES, SCR_STORE_EMPTYING, SCR_STORE_EMPTY_WRITES, SCR_STORE_EMPTIED, SCR_STORE_EMPTY_FAILED, SCR_STORE_NOTHING, SCR_STORE_GONE, SCR_STORE_STATES };
static const char SCR_STORE_WORD[SCR_STORE_STATES][16] = {"", "STORE", "STORE", "STORE", "STOP FIRST", "WRITING", "STORED", "NOT STORED", "FULL", "TOO BIG", "EMPTY", "KEEP HOLDING", "EMPTYING", "EMPTIED", "NOT EMPTIED", "NOTHING", "WRITE FAILED"};

enum { SCR_MODE_LOW_KEYS, SCR_MODE_LENGTHS, SCR_MODE_IN1, SCR_MODE_IN2, SCR_MODES };
typedef struct { uint32_t start; uint16_t length; uint8_t state, coming, level, loud; char sign; } scr_loop_t;
enum { SCREEN_VOLUMES = 8, SCREEN_LANE = 32, SCREEN_PATCHES = 16, SCREEN_PARTS = 128 };
typedef struct { char name[16]; uint8_t bright, lasts, moves, sign; } screen_patch_t;
enum { HIT_LOW, HIT_SKIN, HIT_WOOD, HIT_METAL, HIT_NOISE, HIT_KINDS };
typedef struct { char name[14]; uint8_t kind, lasts; } screen_drum_t;
enum { AUTOMATION_OFF, AUTOMATION_HELD, AUTOMATION_LIVE };
enum { LANE_NONE, LANE_MOVE, LANE_FLAT };
enum { TELLS_NOTHING, TELLS_VOLUMES, TELLS_CLEAN, TELLS_DROP, TELLS_TAP, TELLS_KEYS, TELLS_FLAT, TELLS_ALL };
enum { SCREEN_KEPT = 4, KEPT_TELLS_NOTHING = 0, KEPT_TELLS_KEPT, KEPT_TELLS_FREED, KEPT_TELLS_ALL_FREED, KEPT_TELLS_FULL, KEPT_OFFERS_NOTHING = 0, KEPT_OFFERS_KNOB, KEPT_OFFERS_FREEDOM, KEPT_OFFERS_SWAP };
static const char *const SCR_TELLS_WORD[TELLS_ALL] = {[TELLS_CLEAN] = "CLEAN", [TELLS_DROP] = "DROP", [TELLS_FLAT] = "FLAT"};
typedef struct {
    int16_t volumes[17][SCREEN_VOLUMES], lane[SCREEN_LANE], own[SCREEN_VOLUMES];
    uint16_t returns, meant;
    uint8_t automation, loop, lanes, lane_from, lane_written, lane_at, pad_held, drum_held, tells, own_works, undoing;
} screen_extra_t;
_Static_assert(sizeof(screen_extra_t) % 4u == 0, "what is shown is compared by words");

typedef struct {
    uint32_t beat, now_ms;
    int32_t value[CONTROL_COUNT], base[CONTROL_COUNT], cutoff, resonance, envelope[4];
    scr_loop_t loop[16];
    const screen_extra_t *extra;
    const uint8_t (*notes)[SCREEN_PARTS];
    const uint32_t *shapes;
    const uint8_t *bank;
    const screen_patch_t *patch;
    const screen_drum_t *drum;
    const char *family_name, *const *of_pad;
    const char *given[CONTROL_COUNT], *sound, *family, *flags, *state, *chosen, *notice, *notice_small, *notice_value;
    const char *store_what, *store_where, *store_now[3], *store_there[3], *modes[SCR_MODES];
    uint16_t tempo, choices, filled, moves, missing, take_length;
    uint8_t octave, filters, loud[3], runs, link, side, keys_to, low_to, take, picked, next_free, page, held, touched, erases, progress, store, station, alarm, limits, bars_at, bars_of, picks, inputs, patches, patch_now, family_now, families, lower, too_big, fewer, keeps, warns;
    uint8_t kept[SCREEN_KEPT], kept_sign[SCREEN_KEPT], kept_of[SCREEN_KEPT], kept_rests[SCREEN_KEPT], kept_tells, kept_knob, offers, offers_knob, version, sweet_from, sweet_to;
} screen_view_t;

enum { SCR_FACE_LABEL, SCR_FACE_TEXT, SCR_FACE_VALUE, SCR_FACE_HERO, SCR_FACE_GIANT, SCR_FACE_HUGE };
enum { SCR_BAND = 24, SCR_PIXELS = 120 * SCR_BAND };
typedef struct { uint8_t x, y, w, h; } screen_rect_t;

#define SCR_RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define SCR_INK SCR_RGB(243, 238, 248)
#define SCR_GROUND 0
#define SCR_SHADE SCR_RGB(44, 41, 56)
#define SCR_FAINT SCR_RGB(140, 134, 160)
#define SCR_RED SCR_RGB(235, 24, 36)
#define SCR_DARK_RED SCR_RGB(110, 12, 20)
#define SCR_DEEP_RED SCR_RGB(64, 0, 8)
#define SCR_GREEN SCR_RGB(40, 220, 90)
#define SCR_DARK_GREEN SCR_RGB(10, 78, 34)
#define SCR_YELLOW SCR_RGB(255, 205, 40)
#define SCR_DARK_YELLOW SCR_RGB(84, 66, 8)
static const uint16_t SCR_SIDE_INK[3] = {SCR_RGB(255, 168, 56), SCR_RGB(84, 164, 255), SCR_RGB(64, 220, 190)};

static void scr_say(char *to, uint32_t room, const char *from)
{
    uint32_t i = 0;
    while (to[i]) i++;
    while (from && *from && i + 1u < room) to[i++] = *from++;
    to[i] = 0;
}

static void scr_say_number(char *to, uint32_t room, int32_t number)
{
    char digits[12];
    uint32_t i = sizeof digits - 1u, size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    digits[i] = 0;
    do digits[--i] = (char)('0' + size % 10u); while (size /= 10u);
    if (number < 0) digits[--i] = '-';
    scr_say(to, room, digits + i);
}

static void scr_say_tenths(char *to, uint32_t room, int32_t tenths)
{
    if (tenths < 0) { scr_say(to, room, "-"); tenths = -tenths; }
    scr_say_number(to, room, tenths / 10);
    scr_say(to, room, ".");
    scr_say_number(to, room, tenths % 10);
}

static uint32_t scr_doubled(uint32_t from, uint32_t octaves_q12)
{
    uint32_t part = octaves_q12 & 4095u, curve = 4096u + part - (part * (4096u - part) >> 12) * 1409u / 4096u;
    uint64_t whole = (uint64_t)from << (octaves_q12 >> 12);
    return (uint32_t)(whole * curve >> 12);
}

static void scr_say_hertz(char *to, uint32_t room, uint32_t tenths)
{
    if (tenths >= 10000u) { scr_say_tenths(to, room, (int32_t)((tenths + 500u) / 1000u)); scr_say(to, room, "k"); }
    else scr_say_number(to, room, (int32_t)((tenths + 5u) / 10u));
}

static void scr_say_milliseconds(char *to, uint32_t room, uint32_t microseconds)
{
    if (microseconds >= 1000000u) { scr_say_tenths(to, room, (int32_t)((microseconds + 50000u) / 100000u)); scr_say(to, room, "s"); }
    else if (microseconds >= 10000u) scr_say_number(to, room, (int32_t)((microseconds + 500u) / 1000u));
    else scr_say_tenths(to, room, (int32_t)((microseconds + 50u) / 100u));
}

static int32_t scr_from_middle(int32_t value)
{
    int32_t away = value - 8192, dead = 246, span = 8191 - dead;
    int32_t past = away > dead ? away - dead : away < -dead ? away + dead : 0;
    int32_t percent = (past * 200 / span + (past < 0 ? -1 : 1)) / 2;
    return past ? percent ? percent : past < 0 ? -1 : 1 : 0;
}

static void scr_say_signed(char *to, uint32_t room, int32_t number)
{
    if (number > 0) scr_say(to, room, "+");
    scr_say_number(to, room, number);
}


static int32_t scr_two_octaves(int32_t value) { int32_t by = (value - VALUE_MIDDLE) * 24; return (by + (by < 0 ? -4096 : 4096)) / 8192; }

static int32_t scr_input_level(int32_t value)
{
    int32_t level = 12;
    for (uint32_t step = 16383u * 62u; level > -48 && (uint32_t)value * 64u < step; level--) step = step * 3867u / 4096u;
    return level;
}

enum { SCR_SILENT = -61, SCR_PLAIN_LEVEL = 12288 };
static int32_t scr_decibels(int32_t value, uint32_t plain)
{
    int32_t level = 5;
    for (uint64_t edge = (uint64_t)plain * 84914u; level > SCR_SILENT && ((uint64_t)value << 16) < edge; level--) edge = edge * 61870u >> 16;
    return level;
}

static void scr_say_decibels(char *to, uint32_t room, int32_t level) { if (level <= SCR_SILENT) scr_say(to, room, "OFF"); else scr_say_signed(to, room, level); }

static void scr_say_value(char *to, uint32_t room, uint32_t shows, uint32_t places, int32_t value, const char *given)
{
    static const char *const SPEEDS[5] = {"x1/4", "x1/2", "x1", "x2", "x4"};
    int32_t percent = (value * 200 / VALUE_TOP + 1) / 2, middle = scr_from_middle(value);
    int32_t place = places > 1u ? (value * (int32_t)(places - 1u) + VALUE_TOP / 2) / VALUE_TOP : 0;
    to[0] = 0;
    if (given && *given) { scr_say(to, room, given); return; }
    switch (shows) {
    case SCR_PERCENT: scr_say_number(to, room, percent); break;
    case SCR_FEEDBACK: scr_say_number(to, room, (value * 110 + VALUE_TOP / 2) / VALUE_TOP); break;
    case SCR_BRIGHTNESS: scr_say_number(to, room, 50 + percent / 2); break;
    case SCR_TWO_OCTAVES: scr_say_signed(to, room, scr_two_octaves(value)); break;
    case SCR_OUTPUT:
        scr_say_decibels(to, room, scr_decibels(value, VALUE_TOP));
        break;
    case SCR_TWO_WAY: scr_say_signed(to, room, middle); break;
    case SCR_GATE_PUMP: case SCR_PHASER: case SCR_SUB_NOISE: scr_say_number(to, room, middle < 0 ? -middle : middle); break;
    case SCR_GLIDE:
        if (middle <= 0) scr_say(to, room, "ON");
        else { scr_say_number(to, room, (middle * middle + 10) / 20); scr_say(to, room, "ms"); }
        break;
    case SCR_SPEED: scr_say(to, room, SPEEDS[place > 4 ? 4 : place]); break;
    case SCR_BARS: case SCR_COUNT: scr_say_number(to, room, place + (shows == SCR_BARS)); break;
    case SCR_FILTER: case SCR_FILTER_BASS: case SCR_FILTER_PAD: case SCR_FILTER_DRUMS: case SCR_FILTER_ALL:
        if (!middle) scr_say(to, room, "OPEN");
        else if (middle < 0 && shows != SCR_FILTER_DRUMS && shows != SCR_FILTER_ALL) scr_say_signed(to, room, middle);
        else if (middle < 0) scr_say_hertz(to, room, shows == SCR_FILTER_DRUMS ? scr_doubled(600u, (uint32_t)(100 + middle) * 337u) : scr_doubled(1500u, (uint32_t)(100 + middle) * 283u));
        else scr_say_hertz(to, room, scr_doubled(200u, (uint32_t)middle * (shows == SCR_FILTER_BASS ? 123u : shows == SCR_FILTER_PAD || shows == SCR_FILTER_ALL ? 285u : 337u)));
        break;
    case SCR_CUT: scr_say_hertz(to, room, scr_doubled(424u, (uint32_t)value * 221u / 96u)); break;
    case SCR_LOW_CUT:
        if (!percent) scr_say(to, room, "OPEN");
        else scr_say_hertz(to, room, scr_doubled(200u, (uint32_t)value * 5u / 2u));
        break;
    case SCR_HIGH_CUT:
        if (percent >= 100) scr_say(to, room, "OPEN");
        else scr_say_hertz(to, room, scr_doubled(200u, (uint32_t)value * 5u / 2u));
        break;
    case SCR_SEMITONES: scr_say_signed(to, room, places ? place - (int32_t)(places - 1u) / 2 : ((value < VALUE_MIDDLE ? value / 128 : 64 + ((value - VALUE_MIDDLE) * 63 + VALUE_TOP - VALUE_MIDDLE - 1) / (VALUE_TOP - VALUE_MIDDLE)) * 24 + 63) / 127 - 12); break;
    case SCR_LEVEL:
        scr_say_decibels(to, room, scr_decibels(value, SCR_PLAIN_LEVEL));
        break;
    case SCR_INPUT:
        if (value < 512) scr_say(to, room, "OFF");
        else { scr_say_signed(to, room, scr_input_level(value)); scr_say(to, room, "dB"); }
        break;
    case SCR_TIMES:
        scr_say(to, room, "x");
        { uint32_t tenths = (scr_doubled(12500u, (uint32_t)value * 3u / 2u) + 5000u) / 10000u; if (tenths >= 95u) scr_say_number(to, room, (int32_t)((tenths + 5u) / 10u)); else scr_say_tenths(to, room, (int32_t)tenths); }
        break;
    case SCR_TEMPO: scr_say_tenths(to, room, 400 + (value * 2000 + VALUE_TOP / 2) / VALUE_TOP); break;
    case SCR_SECONDS: scr_say_milliseconds(to, room, scr_doubled(300000u, (uint32_t)value * 5u / 3u)); break;
    case SCR_ATTACK: scr_say_milliseconds(to, room, scr_doubled(1000u, (uint32_t)value * 3u)); break;
    case SCR_DECAY: scr_say_milliseconds(to, room, scr_doubled(5000u, (uint32_t)value * 11u / 4u)); break;
    case SCR_MILLISECONDS: scr_say_number(to, room, value * 120 / VALUE_TOP); scr_say(to, room, "ms"); break;
    case SCR_SWING: scr_say_number(to, room, 50 + value * 25 / VALUE_TOP); break;
    case SCR_QUICK: scr_say_milliseconds(to, room, scr_doubled(500u, (uint32_t)value * 3u)); break;
    case SCR_LONG: scr_say_milliseconds(to, room, scr_doubled(500u, (uint32_t)value * 61u / 16u)); break;
    case SCR_NOTE: scr_say_number(to, room, (int32_t)(((uint32_t)value * 132u + VALUE_TOP / 2) / VALUE_TOP)); break;
    case SCR_SEMIS: scr_say_number(to, room, (int32_t)(((uint32_t)value * 48u + VALUE_TOP / 2) / VALUE_TOP)); break;
    case SCR_HZ: {
        uint32_t hz100 = scr_doubled(5u, (uint32_t)value * 2u);
        if (hz100 >= 10u) scr_say_tenths(to, room, (int32_t)((hz100 + 5u) / 10u));
        else { scr_say(to, room, "0.0"); scr_say_number(to, room, (int32_t)hz100); }
        scr_say(to, room, "Hz");
        break;
    }
    case SCR_ON: scr_say(to, room, place ? "ON" : "OFF"); break;
    default: scr_say(to, room, "-"); break;
    }
}

typedef struct { uint8_t face, times; } scr_style_t;
static const scr_style_t SCR_STYLE[6] = {{0, 1}, {1, 1}, {0, 2}, {1, 2}, {2, 2}, {2, 4}};

static const scr_glyph_t *scr_glyph(const scr_face_t *f, char letter)
{
    uint8_t code = (uint8_t)letter;
    if (code >= 'a' && code <= 'z') code -= 32;
    return code < f->first || code > f->last ? 0 : &f->glyphs[code - f->first];
}

static int32_t scr_wide_of(uint32_t style, const char *text)
{
    const scr_face_t *f = &SCR_FACES[SCR_STYLE[style].face];
    int32_t wide = 0;
    for (; *text; text++) { const scr_glyph_t *g = scr_glyph(f, *text); wide += g ? g->advance : 0; }
    return (wide * SCR_STYLE[style].times + 8) >> 4;
}

static int scr_strip(const screen_view_t *v) { return v->extra && v->extra->pad_held && v->extra->loop < 16u && v->extra->automation != AUTOMATION_HELD && (!v->held || v->page == PAGE_LOOPS); }
static const uint8_t SCR_OF_DRUM[CONTROL_COUNT] = {J_REVERB, J_DELAY, J_TIME, J_TONE, J_RESONANCE, J_DRIVE, SCR_TUNE, J_SHAPE, J_KEYS, J_LOOPS, J_DRUMS, J_LENGTH};
static uint32_t scr_kept(const screen_view_t *v, uint32_t control) { return control - K5 < (uint32_t)SCREEN_KEPT ? v->kept[control - K5] : 0u; }
static uint32_t scr_job(const screen_view_t *v, uint32_t control)
{
    if (scr_kept(v, control)) return scr_kept(v, control);
    if (v->inputs && v->held && v->page == PAGE_GLOBE && control == K1) return J_FAR_INPUT;
    if (v->station && !v->held && control < CONTROL_KNOBS) return v->side ? SCR_STATION[control] : job_banked(PAGE_PARA, SIDE_SMK, control, v->bank);
    if (v->extra && control < CONTROL_KNOBS && ((v->extra->automation == AUTOMATION_HELD && v->extra->loop < 16u) || (v->extra->automation == AUTOMATION_LIVE && !v->held && !v->extra->drum_held))) return J_PUMP + control;
    if (scr_strip(v) && control < CONTROL_KNOBS) return job_at(PAGE_STRIP, SIDE_SMK, control);
    if (((v->held && v->page == PAGE_LOOPS) || (v->extra && v->extra->drum_held && !v->held)) && v->picks) return v->picks == SCR_PICKS_KICK && control == K3 ? SCR_RUMBLE : v->picks >= SCR_PICKS_DRUM ? SCR_OF_DRUM[control] : MAP[PAGE_FIXED][v->side][control];
    if (v->held && v->page == PAGE_PATCH && v->side && control == K4) return SCR_FILTER_TYPE;
    if (scr_strip(v)) return job_at(PAGE_STRIP, SIDE_SMK, control);
    return job_banked(v->page, v->side, control, v->bank);
}

static int scr_of_hold(const screen_view_t *v, uint32_t control)
{
    if ((v->page == PAGE_LOOPS && (v->picks || v->picked != SCR_NOBODY)) || (v->extra && v->extra->drum_held)) return 1;
    return scr_job(v, control) != MAP[PAGE_FIXED][v->side][control];
}

static uint32_t scr_places(uint32_t job) { return job < J_COUNT ? JOB[job].places : 0u; }

static uint32_t scr_filter_of(uint32_t sign) { return sign == 'B' ? SCR_FILTER_BASS : sign == 'P' ? SCR_FILTER_PAD : sign == 'D' ? SCR_FILTER_DRUMS : SCR_FILTER; }
static uint32_t scr_shows(const screen_view_t *v, uint32_t job) { return job == J_FILTER ? v->filters : v->side && SCR_JOB[job].shows == SCR_LEVEL ? (uint32_t)SCR_PERCENT : SCR_JOB[job].shows; }

static uint32_t scr_shows_at(const screen_view_t *v, uint32_t control)
{
    uint32_t job = scr_job(v, control);
    if (!scr_kept(v, control)) return scr_shows(v, job);
    return job == J_FILTER ? scr_filter_of(v->kept_sign[control - K5]) : SCR_JOB[job].shows;
}

static const char *scr_name(uint32_t job, int32_t value)
{
    int32_t middle = scr_from_middle(value);
    switch (job) {
    case SCR_CUTOFF: return "CUTOFF";
    case SCR_FILTER_TYPE: return "TYPE";
    case SCR_RUMBLE: return "RUMBLE";
    case SCR_TUNE: return "PITCH";
    case J_GATE_PUMP: return middle < 0 ? "GATE" : middle > 0 ? "PUMP" : JOB[job].name;
    case J_PHASER: return middle < 0 ? "PHASER" : middle > 0 ? "FLANGER" : "PHASER";
    case J_SUB_NOISE: return middle < 0 ? "SUB" : middle > 0 ? "NOISE" : JOB[job].name;
    case J_GLIDE: return middle > 0 ? "GLIDE" : value <= VALUE_MIDDLE ? "POLY" : "MONO";
    case J_FILTER: case J_ALL_FILTER: return middle < 0 ? "LOWPASS" : middle > 0 ? "HIGHPASS" : "FILTER";
    default: return JOB[job].name;
    }
}

static int scr_blink(const screen_view_t *v) { return v->runs ? !(v->beat >> 5 & 1u) : !(v->now_ms >> 8 & 1u); }
static int scr_takes(const screen_view_t *v) { return v->take < 16u; }
static uint16_t scr_side_ink(const screen_view_t *v) { return SCR_SIDE_INK[v->side ? SCR_TO_MC420 : SCR_TO_SMK]; }

static void scr_say_taken(const screen_view_t *v, char *to, uint32_t room)
{
    uint32_t taken = v->beat - v->loop[v->take].start, length = v->loop[v->take].length;
    if (length) taken %= length;
    scr_say_number(to, room, (int32_t)(taken / SCR_BAR) + 1);
    scr_say(to, room, ".");
    scr_say_number(to, room, (int32_t)(taken % SCR_BAR / SCR_BEAT) + 1);
}

static void scr_say_take(const screen_view_t *v, char *to, uint32_t room)
{
    scr_say(to, room, v->loop[v->take].coming == SCR_PLAYS ? "LOOP " : "REC ");
    scr_say_number(to, room, v->take + 1);
}

static const char *scr_name_at(const screen_view_t *v, uint32_t control, int32_t value)
{
    static const char LOOP[16][8] = {"LOOP 1", "LOOP 2", "LOOP 3", "LOOP 4", "LOOP 5", "LOOP 6", "LOOP 7", "LOOP 8", "LOOP 9", "LOOP 10", "LOOP 11", "LOOP 12", "LOOP 13", "LOOP 14", "LOOP 15", "LOOP 16"};
    uint32_t job = scr_job(v, control);
    if (job == J_FAR_INPUT && v->inputs > 1u) return v->inputs == 2u ? "INPUT 2" : "INPUTS";
    return job >= J_LEVEL_1 && job <= J_LEVEL_4 ? LOOP[(v->picked < 16u ? v->picked / 4u * 4u : 0u) + job - J_LEVEL_1] : scr_name(job, value);
}

static const uint8_t SCR_MODE_KEY[SCR_MODES] = {3, 1, 8, 10};
static const char SCR_MODE_RESTS[SCR_MODES][8] = {"KEYS", "POWERS", "PLAIN", "PLAIN"};

static const char *scr_mode_on(const screen_view_t *v, uint32_t mode)
{
    const char *now = v->modes[mode], *rests = SCR_MODE_RESTS[mode];
    if (!now) return 0;
    for (uint32_t i = 0; now[i] == rests[i]; i++) if (!now[i]) return 0;
    return now;
}

#include "draw.h"

typedef uint32_t __attribute__((may_alias)) scr_word_t;
static uint32_t scr_summed(uint32_t sum, const void *from, uint32_t words)
{
    for (const scr_word_t *word = from; words--; word++) { sum = (sum ^ *word) * 16777619u; sum ^= sum >> 15; }
    return sum;
}

static uint32_t scr_mixed_text(uint32_t sum, const char *text)
{
    while (text && *text) sum = (sum ^ (uint8_t)*text++) * 16777619u;
    return sum * 31u;
}

enum { SCR_WELL, SCR_WARNS_FLASH, SCR_WARNS_PADS, SCR_WARNS_WATCHDOG, SCR_WARNS_START, SCR_WARNINGS };
enum { SCR_CURE_NONE, SCR_CURE_POWER, SCR_CURE_COMPUTER };
typedef struct { char what[16], step[16]; uint8_t cure; } scr_warning_t;
static const scr_warning_t SCR_WARNING[SCR_WARNINGS] = {
    [SCR_WARNS_FLASH] = {"NO MEMORY", "OFF THEN ON", SCR_CURE_POWER},
    [SCR_WARNS_PADS] = {"PADS UNEVEN", "RESTORE ON PC", SCR_CURE_COMPUTER},
    [SCR_WARNS_WATCHDOG] = {"NO WATCHDOG", "OFF THEN ON", SCR_CURE_POWER},
    [SCR_WARNS_START] = {"SET NOT LOADED", "WAIT 30S>OFF>ON", SCR_CURE_POWER},
};
static uint8_t scr_warns(int memory, int tuned, int watched, int skipped) { return !memory ? SCR_WARNS_FLASH : !tuned ? SCR_WARNS_PADS : !watched ? SCR_WARNS_WATCHDOG : skipped ? SCR_WARNS_START : SCR_WELL; }

static uint32_t scr_seen(const screen_view_t *v)
{
    uint32_t beat = v->beat, blink = v->runs ? 0u : v->now_ms >> 8 & 1u;
    const char *const words[] = {v->sound, v->family, v->flags, v->state, v->chosen, v->notice, v->notice_small, v->notice_value, v->store_what, v->store_where};
    uint32_t sum = scr_summed(beat * 2u + blink, v->value, (uint32_t)(sizeof *v - __builtin_offsetof(screen_view_t, value)) / 4u);
    if (v->extra) sum = scr_summed(sum, v->extra, sizeof *v->extra / 4u);
    sum = (sum ^ (uint32_t)(uintptr_t)v->drum) * 16777619u ^ (uint32_t)(uintptr_t)v->patch;
    if (v->shapes) sum = scr_summed(sum, v->shapes, 16);
    if (v->patch) sum = scr_summed(sum, v->patch, sizeof(screen_patch_t) * SCREEN_PATCHES / 4u);
    if (v->drum) sum = scr_summed(sum, v->drum, sizeof(screen_drum_t) * 12u / 4u);
    for (uint32_t i = 0; i < CONTROL_COUNT; i++) if (v->given[i]) sum = scr_mixed_text(sum, v->given[i]);
    for (uint32_t i = 0; i < sizeof words / sizeof words[0]; i++) if (words[i]) sum = scr_mixed_text(sum, words[i]);
    for (uint32_t i = 0; i < SCR_MODES && v->held; i++) sum = scr_mixed_text(sum, v->modes[i]);
    for (uint32_t i = 0; i < 3u && v->store; i++) sum = scr_mixed_text(scr_mixed_text(sum, v->store_now[i]), v->store_there[i]);
    return sum;
}

#include "stage.h"
