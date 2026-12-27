/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "memory.h"
#include "map.h"

enum { FAR_LOOPS = 20, FAR_NUMBERS = 50, FAR_DIALS = 12, FAR_GROUP = 32, FAR_PARTS = 4 * FAR_GROUP, FAR_TEXT = 12, FAR_HEAD = 6, FAR_MOVING = 35 };
enum { FAR_SILENCE_MS = 3000, FAR_SETTLES_MS = 40, FAR_HOLD_MS = 80, FAR_OURS_MS = 500, FAR_REST = 9375, FAR_BEATS = 16, FAR_INPUT_MS = 200, FAR_NO_PAGE = 255 };
enum {
    FAR_ANNOUNCE = 0x01, FAR_BYE = 0x0F, FAR_TIME = 0x10, FAR_LOOP = 0x11, FAR_NAME = 0x12, FAR_VALUES = 0x13, FAR_HOLD = 0x14, FAR_UNDO = 0x15, FAR_LIMITING = 0x16,
    FAR_PLACES = 0x18, FAR_SYNTH = 0x19, FAR_SYNTH_TEXT = 0x1A, FAR_NOT_THERE = 0x1B, FAR_STATES = 0x1C, FAR_OUTLINE = 0x1D, FAR_HOLDS = 0x1E, FAR_PENDING = 0x1F, FAR_MODES = 0x21, FAR_MOVES = 0x22, FAR_CHOICE = 0x23, FAR_TYPES
};
enum { FAR_IS_EMPTY, FAR_RECORDS, FAR_FINISHING, FAR_PLAYS, FAR_MUTED };
enum { FAR_HOLDS_DRUMS = 1, FAR_HOLDS_KEYS = 2, FAR_HOLDS_INPUT = 4 };
enum { FAR_ANY_BEAT = 1, FAR_IN1 = 2, FAR_IN2 = 4 };
enum { FAR_NUMBER_LEVEL = 16, FAR_NUMBER_TYPE = 34, FAR_NUMBER_LENGTH = 45, FAR_ALL_LOOPS = 9, FAR_DRUMS = 11, FAR_OF_STATION = 128 };
static const uint8_t FAR_STATION[CONTROL_KNOBS] = {31, 32, 33, 12, 13, 15, 30, 29};

typedef struct {
    uint32_t revision, count, rest, at_ms, heard_ms, held_ms, due_ms, hold_ms, origin, start[FAR_LOOPS], pending_at, ours_ms[PAGE_COUNT][CONTROL_COUNT], synth_ms[CONTROL_KNOBS];
    int16_t value[PAGE_COUNT][CONTROL_COUNT], synth[CONTROL_KNOBS];
    uint32_t beat_bpm;
    uint16_t moves_dials, ahead, aheads[FAR_BEATS], session, tempo, held, needed, places, missing_big, missing_fx, length[FAR_LOOPS];
    uint8_t state[FAR_LOOPS], volume[FAR_LOOPS], holds[FAR_LOOPS], groups[FAR_LOOPS], outline[FAR_LOOPS][FAR_GROUP * 2];
    uint8_t dial[FAR_DIALS], number[FAR_NUMBERS], not_there[(FAR_NUMBERS + 6) / 7], moves_synth[FAR_MOVING / 7];
    uint8_t beats, beat_at, there, lost, frames, flags, save, hold, hold_loop, undo, undo_loop, limits, pending, pending_loop, live_automation, switches, shapes, sound_number, kit_number, text_of, page_told, page_held, fresh, picked, station, inputs;
    char name[FAR_TEXT], sound[FAR_TEXT], family[FAR_TEXT], text[FAR_TEXT];
} far_t;

enum { FAR_NONE_OF_THESE = 127 };
static int32_t far_wide(uint32_t seven) { return seven < 64u ? (int32_t)seven * 128 : VALUE_MIDDLE + ((int32_t)(seven & 127u) - 64) * (VALUE_TOP - VALUE_MIDDLE) / 63; }
static uint32_t far_two(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 7; }
static uint32_t far_page_of(uint32_t hold) { return hold == NO_HOLD || hold >= BUTTON_COUNT ? PAGE_FIXED : PAGE_OF[hold]; }
static uint32_t far_part(const far_t *f, uint32_t loop, uint32_t part) { return f->outline[loop][part / 2u] >> (part & 1u) * 4u & 7u; }

static void far_start(far_t *f)
{
    memset(f, 0, sizeof *f);
    f->picked = f->text_of = FAR_NO_PAGE;
    f->sound_number = f->kit_number = FAR_NONE_OF_THESE;
    f->page_told = f->page_held = PAGE_FIXED;
    for (uint32_t page = 0; page < PAGE_COUNT; page++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) f->value[page][c] = (int16_t)job_base(job_at(page, SIDE_MC420, c));
    f->synth[K7] = f->synth[K8] = VALUE_MIDDLE;
}

static uint32_t far_count(const far_t *f, uint32_t now_ms)
{
    uint32_t since = now_ms - f->at_ms;
    return f->count + (f->rest + (since < 60000u ? since : 60000u) * f->tempo) / FAR_REST;
}

static void far_runs_to(far_t *f, uint32_t now_ms)
{
    uint32_t since = now_ms - f->at_ms, parts = f->rest + (since < 60000u ? since : 60000u) * f->tempo;
    f->count += parts / FAR_REST;
    f->rest = parts % FAR_REST;
    f->at_ms = now_ms;
}

static void far_text(char to[FAR_TEXT], const uint8_t *from, uint32_t count)
{
    uint32_t n = 0;
    for (; n < count && n < 10u; n++) to[n] = from[n] < 32u ? ' ' : (char)from[n];
    to[n] = 0;
}

static void far_pairs(uint8_t to[FAR_LOOPS], const uint8_t *from) { for (uint32_t i = 0; i < FAR_LOOPS; i++) to[i] = from[i / 2u] >> (i & 1u) * 3u & 7u; }

static int far_same(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static uint32_t far_page_named(const char *name)
{
    static const char STATION[][FAR_TEXT] = {"DUB", "DUB 2", "BUILD", "SAMPLER", "CLOUD", "SYNTH", "SYNTH 2", "ARP", "SEQUENCE", "BUILD+", "CLOUD+"};
    if (far_same(name, "BIG MOVES")) return PAGE_BIG;
    if (far_same(name, "FX")) return PAGE_FX;
    for (uint32_t i = 0; i < sizeof STATION / sizeof STATION[0]; i++) if (far_same(name, STATION[i])) return PAGE_FIXED;
    return FAR_NO_PAGE;
}

static void far_news(far_t *f, uint32_t now_ms)
{
    if (!f->fresh || (int32_t)(now_ms + FAR_SETTLES_MS - f->due_ms) > 0) f->due_ms = now_ms + FAR_SETTLES_MS;
    f->fresh = 1;
}

static void far_moves_end(far_t *f)
{
    f->moves_dials = 0;
    memset(f->moves_synth, 0, sizeof f->moves_synth);
    f->revision++;
}

static uint32_t far_left(uint32_t beats, uint32_t passed) { return beats > passed ? beats - passed : 0u; }
static uint32_t far_late(const far_t *f) { return f->tempo * 4u / 125u + 4u; }
static uint32_t far_passed(const far_t *f, const uint8_t *when, int told, uint32_t now_ms)
{
    if (!told || !f->beats) return 0;
    uint32_t passed = (far_count(f, now_ms) + f->ahead - far_two(when)) & 8191u;
    return passed <= far_late(f) ? passed : 0u;
}

static void far_beat(far_t *f, uint32_t bpm, uint32_t beat_1024, uint32_t now_ms)
{
    uint32_t ahead = (beat_1024 / 16u - far_count(f, now_ms)) & 8191u, moved = (ahead - f->ahead) & 8191u;
    if (!f->beats || bpm != f->beat_bpm || (moved > 4096u ? 8192u - moved : moved) > far_late(f)) f->beats = f->beat_at = 0;
    f->beat_bpm = bpm;
    f->aheads[f->beat_at] = (uint16_t)ahead;
    f->beat_at = (uint8_t)((f->beat_at + 1u) % FAR_BEATS);
    if (f->beats < FAR_BEATS) f->beats++;
    uint32_t least = f->aheads[0];
    for (uint32_t n = 1; n < f->beats; n++) if (((f->aheads[n] - least) & 8191u) < 4096u) least = f->aheads[n];
    f->ahead = (uint16_t)least;
}

static int far_ours(const uint8_t *bytes, uint32_t length)
{
    static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
    return length >= FAR_HEAD + 1u && bytes[length - 1u] == 0xF7 && !memcmp(bytes, HEAD, sizeof HEAD);
}

static int far_message(far_t *f, const uint8_t *bytes, uint32_t length, uint32_t now_ms)
{
    static const uint8_t LEAST[FAR_TYPES] = {
        [FAR_ANNOUNCE] = 5, [FAR_TIME] = 7, [FAR_LOOP] = 7, [FAR_NAME] = 1, [FAR_VALUES] = 2, [FAR_HOLD] = 6, [FAR_UNDO] = 2, [FAR_LIMITING] = 1, [FAR_PLACES] = 2,
        [FAR_SYNTH] = 2, [FAR_SYNTH_TEXT] = 1, [FAR_NOT_THERE] = 5, [FAR_STATES] = 10, [FAR_OUTLINE] = 18, [FAR_HOLDS] = 10, [FAR_PENDING] = 4, [FAR_MODES] = 2, [FAR_MOVES] = 7, [FAR_CHOICE] = 2,
    };
    if (!far_ours(bytes, length)) return 0;
    uint32_t type = bytes[5], count = length - FAR_HEAD - 1u;
    const uint8_t *b = bytes + FAR_HEAD;
    if (count > 32u) return 0;
    for (uint32_t i = 0; i < count; i++) if (b[i] & 0x80u) return 0;
    if (type < FAR_TYPES && count < LEAST[type]) return 0;
    f->heard_ms = now_ms;
    if (type == FAR_ANNOUNCE) {
        uint32_t session = far_two(b + 1);
        if (!f->there || session != f->session) { if (!f->there) f->revision++; far_moves_end(f); f->frames = 0; f->session = (uint16_t)session; f->there = 1; }
        f->lost = b[3] != f->frames;
        return 1;
    }
    if (type == FAR_BYE) { f->there = 0; far_moves_end(f); f->revision++; return 1; }
    f->frames = (uint8_t)((f->frames + 1u) & 127u);
    if (type >= FAR_TYPES) return 1;
    f->revision++;
    switch (type) {
    case FAR_TIME:
        far_runs_to(f, now_ms);
        f->flags = b[0];
        f->tempo = b[0] & 1u ? (uint16_t)far_two(b + 1) : 0u;
        f->origin = f->count - far_two(b + 4) - far_passed(f, b + 7, count >= 9u, now_ms);
        f->save = b[6];
        break;
    case FAR_LOOP:
        if (b[0] >= FAR_LOOPS) break;
        f->volume[b[0]] = b[2];
        f->length[b[0]] = (uint16_t)far_two(b + 3);
        f->start[b[0]] = far_count(f, now_ms) - far_two(b + 5) - far_passed(f, b + 7, count >= 9u, now_ms);
        break;
    case FAR_NAME:
        if (b[0] == 34u) far_text(f->sound, b + 1, count - 1u);
        if (b[0] == 35u) far_text(f->family, b + 1, count - 1u);
        if (b[0] != 32u) break;
        far_text(f->name, b + 1, count - 1u);
        f->page_told = (uint8_t)far_page_named(f->name);
        far_news(f, now_ms);
        break;
    case FAR_VALUES: for (uint32_t i = 1; i < count && b[0] + i - 1u < FAR_DIALS; i++) f->dial[b[0] + i - 1u] = b[i]; far_news(f, now_ms); break;
    case FAR_SYNTH: for (uint32_t i = 1; i < count && b[0] + i - 1u < FAR_NUMBERS; i++) {
            uint32_t n = b[0] + i - 1u;
            if (n == f->text_of && f->number[n] != b[i]) f->text_of = FAR_NO_PAGE;
            f->number[n] = b[i];
        }
        far_news(f, now_ms);
        break;
    case FAR_SYNTH_TEXT: f->text_of = b[0]; far_text(f->text, b + 1, count - 1u); break;
    case FAR_HOLD: f->hold = b[0]; f->hold_loop = b[1]; f->held = (uint16_t)far_two(b + 2); f->needed = (uint16_t)far_two(b + 4); f->hold_ms = now_ms; break;
    case FAR_UNDO: f->undo = b[0]; f->undo_loop = b[1]; break;
    case FAR_LIMITING: f->limits = b[0] & 1u; break;
    case FAR_PLACES: f->places = (uint16_t)far_two(b); break;
    case FAR_NOT_THERE:
        f->missing_big = (uint16_t)far_two(b);
        f->missing_fx = (uint16_t)far_two(b + 2);
        for (uint32_t i = 4; i < count && i - 4u < sizeof f->not_there; i++) f->not_there[i - 4u] = b[i];
        break;
    case FAR_STATES:
        for (uint32_t i = 0; i < FAR_LOOPS; i++) {
            uint32_t now = b[i / 2u] >> (i & 1u) * 3u & 7u;
            if (now == FAR_RECORDS && f->state[i] != FAR_RECORDS) f->picked = (uint8_t)i;
            if (now == FAR_IS_EMPTY) f->groups[i] = 0;
            f->state[i] = (uint8_t)now;
        }
        break;
    case FAR_HOLDS: far_pairs(f->holds, b); break;
    case FAR_PENDING: f->pending = b[0]; f->pending_loop = b[1]; f->pending_at = far_count(f, now_ms) + far_left(far_two(b + 2), far_passed(f, b + 4, count >= 6u, now_ms)); break;
    case FAR_MOVES: f->moves_dials = (uint16_t)far_two(b); memcpy(f->moves_synth, b + 2, sizeof f->moves_synth); break;
    case FAR_MODES: f->live_automation = b[0]; f->switches = b[1]; break;
    case FAR_CHOICE: f->sound_number = b[0]; f->kit_number = b[1]; break;
    case FAR_OUTLINE: {
        uint32_t group = b[1] & 3u, groups = (b[1] >> 2 & 3u) + 1u;
        if (b[0] >= FAR_LOOPS || group >= groups) break;
        if (f->groups[b[0]] != groups) memset(f->outline[b[0]], 0, sizeof f->outline[b[0]]);
        f->groups[b[0]] = (uint8_t)groups;
        for (uint32_t i = 0; i < FAR_GROUP / 2; i++) f->outline[b[0]][group * (FAR_GROUP / 2) + i] = (uint8_t)((b[2u + i] & 7u) | (b[2u + i] >> 3 & 7u) << 4);
        break;
    }
    default: break;
    }
    return 1;
}

static int far_takes(far_t *f, int16_t *value, uint32_t *ours_ms, uint32_t seven, uint32_t now_ms)
{
    int32_t told = far_wide(seven), kept = *value;
    if ((uint32_t)(kept * 127 + VALUE_TOP / 2) / VALUE_TOP == seven && seven && seven != 127u) return 1;
    if (*ours_ms && now_ms - *ours_ms < FAR_OURS_MS) return 0;
    *ours_ms = 0;
    if (told != kept) { *value = (int16_t)told; f->revision++; }
    return 1;
}
static int far_take_over(far_t *f, uint32_t page, uint32_t control, uint32_t seven, uint32_t now_ms) { return far_takes(f, &f->value[page][control], &f->ours_ms[page][control], seven, now_ms); }

static void far_turn(far_t *f, uint32_t now_ms)
{
    if (now_ms - f->at_ms >= 1000u) far_runs_to(f, now_ms);
    if (f->there && now_ms - f->heard_ms >= FAR_SILENCE_MS) { f->there = 0; far_moves_end(f); f->revision++; }
    if (!f->fresh || (int32_t)(now_ms - f->due_ms) < 0) return;
    uint32_t page = f->page_held;
    int whole = 1;
    if (page < PAGE_COUNT && (page == f->page_told || f->shapes)) for (uint32_t c = 0; c < CONTROL_KNOBS; c++) whole &= far_take_over(f, c == K1 && f->inputs && !f->shapes ? (uint32_t)PAGE_GLOBE : page, c, f->dial[c], now_ms);
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) whole &= far_take_over(f, PAGE_PARA, c, f->number[c], now_ms);
    for (uint32_t k = 0; k < CONTROL_KNOBS; k++) whole &= far_takes(f, &f->synth[k], &f->synth_ms[k], f->number[FAR_STATION[k]], now_ms);
    whole &= far_take_over(f, PAGE_FIXED, F1, f->number[FAR_NUMBER_LEVEL], now_ms);
    whole &= far_take_over(f, PAGE_FIXED, F2, f->dial[FAR_ALL_LOOPS], now_ms);
    whole &= far_take_over(f, PAGE_FIXED, F3, f->dial[FAR_DRUMS], now_ms);
    whole &= far_take_over(f, PAGE_FIXED, F4, f->number[FAR_NUMBER_LENGTH], now_ms);
    f->fresh = !whole;
    f->due_ms = now_ms + FAR_SETTLES_MS;
}

static void far_held(far_t *f, uint32_t hold, uint32_t now_ms)
{
    uint32_t page = far_page_of(hold), shows = f->shapes ? PAGE_LOOPS : page == PAGE_PATCH || page == PAGE_PARA ? FAR_NO_PAGE : page == PAGE_BIG || page == PAGE_FX ? page : PAGE_FIXED;
    if (shows == f->page_held) return;
    f->page_held = (uint8_t)shows;
    f->fresh = 1;
    f->due_ms = now_ms + FAR_HOLD_MS;
}

static void far_input(far_t *f, uint32_t input, int on, uint32_t now_ms)
{
    f->inputs = (uint8_t)(on ? f->inputs | input : f->inputs & ~input);
    f->fresh = 1;
    f->due_ms = now_ms + FAR_INPUT_MS;
    f->revision++;
}

static int far_missing(const far_t *f, uint32_t hold, uint32_t control)
{
    uint32_t page = far_page_of(hold), knob = control & 7u, number = control & FAR_OF_STATION ? FAR_STATION[knob] : page == PAGE_PARA ? control : FAR_NUMBERS;
    if (number < FAR_NUMBERS) return f->not_there[number / 7u] >> number % 7u & 1u;
    if (control >= CONTROL_KNOBS) return 0;
    if (page == PAGE_GLOBE && control == K1) return !f->inputs;
    return page == PAGE_BIG ? f->missing_big >> control & 1u : page == PAGE_FX ? f->missing_fx >> control & 1u : 0;
}

static int far_moves(const far_t *f, uint32_t hold, uint32_t control)
{
    uint32_t page = far_page_of(hold), number = FAR_NUMBERS;
    if (control & FAR_OF_STATION) number = FAR_STATION[control & 7u];
    else if (page == PAGE_PARA) number = control;
    else if (page == PAGE_FIXED && control == F1) number = FAR_NUMBER_LEVEL;
    if (number < FAR_MOVING) return f->moves_synth[number / 7u] >> number % 7u & 1u;
    if (control >= CONTROL_KNOBS || (page != PAGE_FIXED && page != PAGE_BIG && page != PAGE_FX) || page != f->page_told) return 0;
    return f->moves_dials >> control & 1u;
}

static uint32_t far_kept(const far_t *f, uint32_t page, uint32_t control) { return MAP[page][SIDE_MC420][control] || (page == PAGE_LOOPS && f->shapes) ? page : (uint32_t)PAGE_FIXED; }

static int32_t far_value(const far_t *f, uint32_t hold, uint32_t control)
{
    uint32_t page = far_page_of(hold), picked = f->picked;
    if (control & FAR_OF_STATION) return f->synth[control & 7u];
    if (page == PAGE_PATCH && control == K4) return far_wide(f->number[FAR_NUMBER_TYPE]);
    if (control >= CONTROL_COUNT) return 0;
    if (page == PAGE_LOOPS && control >= F1 && picked < 16u) return far_wide(f->volume[picked / 4u * 4u + control - F1]);
    if (page == PAGE_GLOBE && control == K3) { int32_t place = (int32_t)f->tempo - 400; return place <= 0 ? 0 : place >= 2000 ? VALUE_TOP : place * VALUE_TOP / 2000; }
    return f->value[far_kept(f, page, control)][control];
}

static void far_turned(far_t *f, uint32_t hold, uint32_t control, int32_t value, uint32_t now_ms)
{
    uint32_t page = far_page_of(hold), picked = f->picked;
    value = value < 0 ? 0 : value > VALUE_TOP ? VALUE_TOP : value;
    if (control & FAR_OF_STATION) { f->synth[control & 7u] = (int16_t)value; f->synth_ms[control & 7u] = now_ms ? now_ms : 1u; f->revision++; return; }
    if (control >= CONTROL_COUNT) return;
    f->revision++;
    if (page == PAGE_LOOPS && control >= F1 && picked < 16u) { f->volume[picked / 4u * 4u + control - F1] = (uint8_t)((value * 127 + VALUE_TOP / 2) / VALUE_TOP); return; }
    page = far_kept(f, page, control);
    f->value[page][control] = (int16_t)value;
    f->ours_ms[page][control] = now_ms ? now_ms : 1u;
}
