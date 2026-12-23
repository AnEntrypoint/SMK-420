/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "screen.h"
#include "sign_draw.h"

enum { STAGE_ITEMS = 64, STAGE_ROWS = 10, STAGE_COLUMNS = 30, STAGE_BAND = 24, STAGE_COLUMN = 8, STAGE_WIDE = 15, STAGE_FULL = 0x3FFFFFFF, STAGE_GLIDES_MS = 180, STAGE_GLIDE_STEPS = 16 };
enum { STAGE_REST, STAGE_TAKE, STAGE_HOLD, STAGE_LOOP, STAGE_MOVED, STAGE_GLIDES, STAGE_SHAPES, STAGE_SHAPED, STAGE_LIVE, STAGE_STORE, STAGE_ERASE, STAGE_NOTICE, STAGE_SCENES };
enum { STAGE_KEYBOARD = 255, STAGE_MARK = 2 };
enum { ITEM_BOX, ITEM_TEXT, ITEM_SIGN, ITEM_PAD, ITEM_BEATS, ITEM_DOOR, ITEM_SHAPE, ITEM_LANE, ITEM_KNOBS, ITEM_DASHES, ITEM_FRAME, ITEM_KEYS, ITEM_BACK };

typedef struct {
    uint8_t kind, x, y, w, h, sign, style, align, lit, count;
    uint16_t ink, paper;
    int16_t v, rest, at;
    uint32_t extra;
    char text[16];
} __attribute__((aligned(4))) stage_item_t;
_Static_assert(sizeof(stage_item_t) == 40, "items are compared by their bytes");

typedef struct { uint32_t print; int16_t at; uint8_t x, y, w, h, kind; } stage_known_t;

typedef struct {
    uint32_t seen, scene, dirty[STAGE_ROWS], glass[STAGE_ROWS][STAGE_COLUMNS], left_ms;
    stage_item_t item[STAGE_ITEMS], moved;
    stage_known_t known[STAGE_ITEMS];
    int16_t last, home;
    uint8_t items, many, row, touched, glides, returns;
    const screen_extra_t *extra;
} screen_t;

#define STAGE_VIOLET SCR_RGB(178, 112, 255)
#define STAGE_TEAL SCR_RGB(64, 220, 190)
#define STAGE_PINK SCR_RGB(255, 96, 180)
#define STAGE_ORANGE SCR_RGB(255, 168, 56)
#define STAGE_BLUE SCR_RGB(84, 164, 255)
#define STAGE_SKY SCR_RGB(120, 220, 255)
#define STAGE_CREAM SCR_RGB(255, 236, 190)

static const uint16_t STAGE_DOOR_INK[18] = {STAGE_CREAM, STAGE_BLUE, SCR_INK, SCR_INK, SCR_FAINT, SCR_FAINT, STAGE_SKY, STAGE_SKY, STAGE_PINK, STAGE_PINK, STAGE_CREAM, STAGE_BLUE, STAGE_ORANGE, STAGE_ORANGE, STAGE_VIOLET, STAGE_TEAL, SCR_GREEN, SCR_RED};
static const uint8_t STAGE_BUTTON_OF[PAGE_COUNT] = {[PAGE_BIG] = KNOB_BANK, [PAGE_LOOPS] = FADER_BANK, [PAGE_PATCH] = PATCH, [PAGE_PARA] = PARA, [PAGE_FX] = FX, [PAGE_SEQ] = SEQ, [PAGE_ARP] = ARP, [PAGE_REPEAT] = NOTE_REPEAT, [PAGE_SCALE] = SCALE, [PAGE_CHORD] = CHORD, [PAGE_GLOBE] = GLOBE};

static const uint8_t STAGE_SIGN_OF[SCR_JOBS] = {
    [J_REVERB] = SIGN_REVERB, [J_DELAY] = SIGN_ECHO, [J_TIME] = SIGN_TIME, [J_FILTER] = SIGN_FILTER, [J_RESONANCE] = SIGN_PEAK, [J_DRIVE] = SIGN_DRIVE, [J_PITCH] = SIGN_PITCH, [J_SHAPE] = SIGN_FORM,
    [J_KEYS] = SIGN_LEVEL, [J_LOOPS] = SIGN_LEVEL, [J_DRUMS] = SIGN_LEVEL, [J_LENGTH] = SIGN_LENGTH, [J_FAR_TIME] = SIGN_TIME, [J_FAR_HIGHPASS] = SIGN_FILTER, [J_FAR_LOWPASS] = SIGN_FILTER, [J_FAR_PITCH] = SIGN_PITCH, [J_FAR_FORMANT] = SIGN_FORM,
    [J_CLOUD] = SIGN_CLOUD, [J_ROLL] = SIGN_REPEATS, [J_RATE] = SIGN_RATE, [J_ALL_FILTER] = SIGN_FILTER, [J_NOISE] = SIGN_NOISE, [J_SCATTER] = SIGN_SCATTER, [J_SHIMMER] = SIGN_SHIMMER, [J_GATE_PUMP] = SIGN_PUMP,
    [J_LEVEL_1] = SIGN_LEVEL, [J_LEVEL_2] = SIGN_LEVEL, [J_LEVEL_3] = SIGN_LEVEL, [J_LEVEL_4] = SIGN_LEVEL, [J_FAMILY] = SIGN_FAMILY, [J_SOUND] = SIGN_CHOICE, [J_KIT] = SIGN_KIT,
    [J_WIDTH] = SIGN_WIDTH, [J_MOTION] = SIGN_DEPTH, [J_SPEED] = SIGN_RATE, [J_ENVELOPE] = SIGN_TONE, [J_BITE] = SIGN_CRUSH, [J_SUB_NOISE] = SIGN_SUB, [J_INTERVAL] = SIGN_PITCH, [J_GLIDE] = SIGN_GLIDE,
    [J_ATTACK] = SIGN_ATTACK, [J_DECAY] = SIGN_DECAY, [J_SUSTAIN] = SIGN_SUSTAIN, [J_RELEASE] = SIGN_RELEASE,
    [J_TAIL] = SIGN_REVERB, [J_FEEDBACK] = SIGN_ECHO, [J_MOD_RATE] = SIGN_RATE, [J_TONE] = SIGN_TONE, [J_PHASER] = SIGN_COMB, [J_CRUSH] = SIGN_CRUSH, [J_FAR_DRIVE] = SIGN_DRIVE, [J_WARBLE] = SIGN_WOBBLE, [J_SPREAD] = SIGN_WIDTH,
    [J_COPY] = SIGN_BARS, [J_ROOM] = SIGN_LENGTH, [J_LOOP_SPEED] = SIGN_SPEED, [J_NOTE_LENGTH] = SIGN_DECAY, [J_QUANTISE] = SIGN_QUANTISE, [J_SWING] = SIGN_SWING, [J_TRANSPOSE] = SIGN_PITCH, [J_MOVES] = SIGN_CHOICE,
    [J_ARP_LATCH] = SIGN_LATCH, [J_ARP_OCTAVES] = SIGN_CHOICE, [J_ARP_RATE] = SIGN_REPEATS, [J_ARP_GATE] = SIGN_GATE, [J_ARP_ACCENT] = SIGN_ACCENT, [J_ARP_SWING] = SIGN_SWING, [J_ARP_TRANSPOSE] = SIGN_PITCH, [J_ARP_DIRECTION] = SIGN_SCATTER,
    [J_REPEAT_LATCH] = SIGN_LATCH, [J_REPEAT_RATE] = SIGN_REPEATS, [J_REPEAT_GATE] = SIGN_GATE, [J_REPEAT_ACCENT] = SIGN_ACCENT, [J_REPEAT_SWING] = SIGN_SWING, [J_SCALE_KIND] = SIGN_CHOICE,
    [J_STRUM] = SIGN_STRUM, [J_INVERSION] = SIGN_CHOICE, [J_CHORD_SPREAD] = SIGN_WIDTH, [J_TEMPO] = SIGN_TEMPO, [J_LIGHT] = SIGN_LIGHT, [J_GROOVE] = SIGN_SWING, [J_SET] = SIGN_CHOICE, [J_OUTPUT] = SIGN_LEVEL, [J_FAR_INPUT] = SIGN_LEVEL,
    [SCR_CUTOFF] = SIGN_FILTER, [SCR_FILTER_TYPE] = SIGN_TYPE, [SCR_RUMBLE] = SIGN_WOBBLE,
};

typedef struct { uint8_t sign; int16_t v; char word[8]; } stage_key_t;
static const stage_key_t STAGE_KEYS[PAGE_COUNT][12] = {
    [PAGE_FX] = {{SIGN_REVERB, 1024, ""}, {SIGN_REPEATS, 0, "1"}, {SIGN_ECHO, 1024, ""}, {SIGN_REPEATS, 256, "2"}, {SIGN_LATCH, 1024, ""}, {SIGN_FILTER, 800, ""}, {SIGN_REPEATS, 512, "4"}, {SIGN_SHIMMER, 1024, ""}, {SIGN_REPEATS, 700, "8"}, {SIGN_GATE, 900, ""}, {SIGN_REPEATS, 700, "16"}, {SIGN_STOP, 1024, ""}},
    [PAGE_PARA] = {{SIGN_FILTER, 300, ""}, {SIGN_FORM, 0, ""}, {SIGN_SUB, 100, ""}, {SIGN_FORM, 256, ""}, {SIGN_PITCH, 1024, ""}, {SIGN_LEVEL, 700, ""}, {SIGN_FORM, 512, ""}, {SIGN_PAN, 900, ""}, {SIGN_FORM, 768, ""}, {SIGN_CRUSH, 900, ""}, {SIGN_FORM, 1024, ""}, {SIGN_WIDTH, 900, ""}},
    [PAGE_LOOPS] = {{0, 0, "KICK"}, {0, 0, "RIM"}, {0, 0, "SNARE"}, {0, 0, "CLAP"}, {0, 0, "KICK2"}, {0, 0, "LOW"}, {0, 0, "HAT"}, {0, 0, "HIGH"}, {0, 0, "SHAKE"}, {0, 0, "TOM"}, {0, 0, "OPEN"}, {0, 0, "RIDE"}},
    [PAGE_PATCH] = {{0, 0, "1"}, {0, 0, "2"}, {0, 0, "3"}, {0, 0, "4"}, {0, 0, "5"}, {0, 0, "6"}, {0, 0, "7"}, {0, 0, "8"}, {0, 0, "9"}, {0, 0, "10"}, {SIGN_DECAY, 300, ""}, {SIGN_SHIMMER, 1024, ""}},
    [PAGE_SCALE] = {{0, 0, "C"}, {0, 0, "C#"}, {0, 0, "D"}, {0, 0, "D#"}, {0, 0, "E"}, {0, 0, "F"}, {0, 0, "F#"}, {0, 0, "G"}, {0, 0, "G#"}, {0, 0, "A"}, {0, 0, "A#"}, {0, 0, "B"}},
    [PAGE_CHORD] = {{0, 0, "MIN"}, {0, 0, "MAJ"}, {0, 0, "MIN 7"}, {0, 0, "MAJ 7"}, {0, 0, "MIN 9"}, {0, 0, "SUS 2"}, {0, 0, "SUS 4"}, {0, 0, "DIM"}, {0, 0, "5TH"}, {0, 0, "8VE"}, {0, 0, "4TH"}, {0, 0, "DUB"}},
    [PAGE_GLOBE] = {{SIGN_START, 0, ""}, {SIGN_QUANTISE, 1024, ""}, {SIGN_DECAY, 300, ""}, {SIGN_PUMP, 900, ""}, {0, 0, "1/2"}, {0, 0, "X2"}, {SIGN_BARS, 1024, ""}, {SIGN_KEYS, 0, ""}, {0, 0, "IN1"}, {SIGN_FETCH, 1024, ""}, {0, 0, "IN2"}, {SIGN_CROSS, 1024, ""}},
};

static uint16_t stage_loop_ink(char sign)
{
    static const struct { char sign; uint16_t ink; } INKS[7] = {{'D', SCR_RGB(255, 236, 224)}, {'B', SCR_RGB(84, 140, 255)}, {'L', SCR_RGB(255, 88, 176)}, {'S', SCR_RGB(64, 224, 240)}, {'P', SCR_RGB(178, 112, 255)}, {'K', SCR_RGB(84, 140, 255)}, {'I', SCR_RGB(255, 88, 176)}};
    uint32_t i = 0;
    while (i < 6u && INKS[i].sign != sign) i++;
    return INKS[i].ink;
}

static uint16_t stage_dim(uint16_t ink, uint32_t of32) { return scr_mixed(0, ink, of32); }

static int32_t stage_v(int32_t value) { return value * SIGN_ONE / VALUE_TOP; }

static stage_item_t *stage_put(screen_t *s, uint32_t kind, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    stage_item_t *i = &s->item[s->items < STAGE_ITEMS ? s->items++ : STAGE_ITEMS - 1u];
    *i = (stage_item_t){.kind = (uint8_t)kind, .x = (uint8_t)x, .y = (uint8_t)y, .w = (uint8_t)w, .h = (uint8_t)h, .ink = ink, .rest = -1};
    return i;
}

static stage_item_t *stage_word(screen_t *s, int32_t x, int32_t y, int32_t w, int32_t h, const char *text, uint32_t style, uint32_t align, uint16_t ink)
{
    stage_item_t *i = stage_put(s, ITEM_TEXT, x, y, w, h, ink);
    i->style = (uint8_t)style;
    i->align = (uint8_t)align;
    scr_say(i->text, sizeof i->text, text);
    return i;
}

static uint32_t stage_places(uint32_t job) { return job == SCR_FILTER_TYPE ? 9u : scr_places(job); }

static stage_item_t *stage_sign(screen_t *s, const screen_view_t *v, uint32_t c, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    uint32_t job = scr_job(v, c);
    stage_item_t *i = stage_put(s, ITEM_SIGN, x, y, w, h, ink);
    int32_t value = v->value[c];
    i->sign = v->missing >> c & 1u ? SIGN_DARK : STAGE_SIGN_OF[job];
    if (job == J_GATE_PUMP) { i->sign = value < VALUE_MIDDLE - 200 ? SIGN_GATE : SIGN_PUMP; value = value < VALUE_MIDDLE ? (VALUE_MIDDLE - value) * 2 : (value - VALUE_MIDDLE) * 2; }
    if (job == J_FAR_LOWPASS || job == SCR_CUTOFF) value = value * 7740 / VALUE_TOP;
    if (job == J_FAR_HIGHPASS) value = 8640 + value * 7740 / VALUE_TOP;
    i->v = (int16_t)stage_v(value > VALUE_TOP ? VALUE_TOP : value);
    i->count = i->sign == SIGN_CHOICE || i->sign == SIGN_FAMILY || i->sign == SIGN_KIT ? (uint8_t)stage_places(job) : 0;
    return i;
}

static const uint8_t STAGE_OWN[SIGN_VOLUMES] = {SIGN_LEVEL, SIGN_FILTER, SIGN_ECHO, SIGN_REVERB, SIGN_PITCH, SIGN_DECAY, SIGN_PAN, SIGN_START};

static int stage_pad_held(const screen_t *s) { return s->extra && s->extra->pad_held && s->extra->loop < 16u && s->extra->automation != AUTOMATION_HELD; }

static void stage_title(screen_t *s, const screen_view_t *v, uint32_t loop, uint16_t ink)
{
    char number[4] = "";
    scr_say_number(number, sizeof number, (int32_t)loop + 1);
    stage_put(s, ITEM_BOX, 0, 0, 36, 26, ink);
    stage_word(s, 0, 0, 36, 26, number, SCR_FACE_TEXT, 1, SCR_GROUND);
    static const struct { char sign, name[8]; } NAMES[7] = {{'B', "BASS"}, {'L', "LEAD"}, {'S', "STAB"}, {'P', "PAD"}, {'D', "DRUMS"}, {'K', "KEYS"}, {'I', "INPUT"}};
    for (uint32_t i = 0; i < 7u; i++) if (NAMES[i].sign == v->loop[loop].sign) stage_word(s, 44, 0, 194, 26, NAMES[i].name, SCR_FACE_TEXT, 0, SCR_INK);
}

static void stage_lane(screen_t *s, int32_t y, int32_t h, uint16_t ink)
{
    stage_item_t *i = stage_put(s, ITEM_LANE, 0, y, 240, h, ink);
    i->extra = scr_summed(s->extra->lane_from * 64u + s->extra->lane_written, s->extra->lane, SIGN_LANE / 2u);
    i->at = s->extra->lane_at;
}

static void stage_volume_signs(screen_t *s, uint32_t which, int32_t y, int32_t left, int32_t w, int32_t h, uint16_t ink)
{
    for (uint32_t k = 0; k < SIGN_VOLUMES; k++) {
        int32_t v = s->extra->volumes[which][k];
        stage_item_t *i = stage_put(s, ITEM_SIGN, left + (int32_t)k * 27, y + (left ? 0 : (int32_t)(k & 1u) * 62), w, h, v < 8 ? stage_dim(SCR_FAINT, 14) : ink);
        i->sign = SIGN_VOLUME[k];
        i->v = (int16_t)v;
    }
}

static uint32_t stage_volumes_on(const screen_t *s, uint32_t which)
{
    uint32_t on = 0;
    for (uint32_t k = 0; k < SIGN_VOLUMES; k++) on |= (uint32_t)(s->extra->volumes[which][k] >= 8) << k;
    return on;
}

static void stage_loop(screen_t *s, const screen_view_t *v)
{
    uint32_t loop = s->extra->loop;
    uint16_t ink = stage_loop_ink(v->loop[loop].sign);
    stage_title(s, v, loop, ink);
    stage_put(s, ITEM_KNOBS, 0, 82, 240, 11, ink);
    for (uint32_t k = 0; k < SIGN_VOLUMES; k++) { stage_item_t *i = stage_put(s, ITEM_SIGN, (int32_t)k * 27, 32 + (int32_t)(k & 1u) * 62, 48, 48, ink); i->sign = STAGE_OWN[k]; i->v = s->extra->own[k]; }
    if (s->extra->lanes) stage_lane(s, 152, 88, ink);
}

static uint32_t stage_rows(const screen_view_t *v)
{
    uint32_t two = v->next_free >= 8u && v->next_free < 16u;
    for (uint32_t i = 8; i < 16u; i++) two |= v->loop[i].state != SCR_EMPTY;
    return two ? 2u : 1u;
}

static void stage_pads(screen_t *s, const screen_view_t *v, int32_t y, int32_t h, uint32_t rows)
{
    for (uint32_t pad = 0; pad < rows * 8u; pad++) {
        const scr_loop_t *l = &v->loop[pad];
        stage_item_t *i = stage_put(s, ITEM_PAD, (int32_t)(pad % 8u) * 30, y + (int32_t)(pad / 8u) * (h + 3), 28, h, SCR_SHADE);
        int changes = l->coming != l->state;
        uint32_t state = changes && scr_blink(v) ? l->coming : l->state;
        i->lit = (uint8_t)(l->state == SCR_EMPTY ? v->next_free == pad ? 2 : 0 : 1);
        if (l->state == SCR_EMPTY) { i->ink = v->next_free == pad ? SCR_RED : SCR_SHADE; continue; }
        scr_state_inks(state, &i->ink, &i->paper);
        i->text[0] = l->sign;
        i->count = v->picked == pad;
        i->at = l->length && l->state != SCR_RECORDS ? (int16_t)((v->beat - l->start) % l->length * (uint32_t)h / l->length) : (int16_t)h;
    }
}

static void stage_lit(screen_t *s, uint32_t from, uint32_t to)
{
    for (uint32_t n = s->items - (to - from + 1u); s->extra && n < s->items; n++) s->item[n].lit = s->extra->bright >> s->item[n].sign & 1u;
}

static void stage_middle(screen_t *s, const screen_view_t *v, int32_t y)
{
    char tempo[12] = "";
    for (uint32_t b = KNOB_BANK; b <= FADER_BANK; b++) stage_put(s, ITEM_DOOR, (int32_t)b * 40, y, 38, 44, STAGE_DOOR_INK[b])->sign = (uint8_t)b;
    stage_lit(s, KNOB_BANK, FADER_BANK);
    uint16_t low = s->extra && s->extra->low_drums ? stage_loop_ink('D') : scr_side_ink(v);
    for (int32_t k = 0; k < 3; k++) stage_put(s, ITEM_BOX, 86 + k * 52, y + 39, 50, 5, k ? scr_side_ink(v) : low);
    stage_item_t *i = stage_put(s, ITEM_BEATS, 86, y, 154, 11, v->limits ? SCR_RED : v->runs ? SCR_SIDE_INK[v->keys_to] : SCR_FAINT);
    i->paper = v->limits ? SCR_RED : v->runs ? SCR_SIDE_INK[v->low_to] : SCR_FAINT;
    i->at = (int16_t)(v->beat % SCR_BAR * 154u / SCR_BAR);
    if (v->link == SCR_LINK_LOST) { stage_word(s, 146, y + 13, 90, 26, "NO LINK", SCR_FACE_TEXT, 2, SCR_RED); return; }
    scr_say_tenths(tempo, sizeof tempo, v->tempo);
    stage_word(s, 170, y + 13, 66, 26, tempo, SCR_FACE_TEXT, 2, SCR_INK);
    stage_word(s, 86, y + 13, 86, 26, v->limits ? "TOO LOUD" : v->sound, SCR_FACE_TEXT, 0, v->limits ? SCR_RED : scr_side_ink(v));
}

static void stage_doors(screen_t *s, int32_t y, int32_t h)
{
    for (uint32_t b = ARP; b <= REC; b++) stage_put(s, ITEM_DOOR, (int32_t)((b - ARP) % 6u) * 40, y + (int32_t)((b - ARP) / 6u) * (h + 2), 38, h, STAGE_DOOR_INK[b])->sign = (uint8_t)b;
    stage_lit(s, ARP, REC);
}

static void stage_rest(screen_t *s, const screen_view_t *v, uint32_t scene)
{
    uint32_t rows = stage_rows(v);
    int32_t high = rows == 2u ? 48 : 76, middle = rows == 2u ? 102 : 80, grid = middle + 48, tall = (240 - grid - 2) / 2;
    stage_pads(s, v, 0, high, rows);
    if (scene == STAGE_TAKE) {
        char number[4] = "", taken[12] = "";
        int ends = v->loop[v->take].coming == SCR_PLAYS;
        scr_say_number(number, sizeof number, v->take + 1);
        scr_say_taken(v, taken, sizeof taken);
        stage_put(s, ITEM_BOX, 0, middle, 240, 240 - middle, ends ? SCR_GREEN : SCR_RED);
        stage_word(s, 10, middle, 60, 240 - middle, number, SCR_FACE_GIANT, 0, ends ? SCR_GROUND : SCR_INK);
        stage_word(s, 72, middle, 160, 240 - middle, taken, SCR_FACE_HUGE, 2, ends ? SCR_GROUND : SCR_INK);
        return;
    }
    stage_middle(s, v, middle);
    if (scene == STAGE_NOTICE) {
        uint16_t ink = v->alarm ? SCR_RED : SCR_INK;
        stage_word(s, 4, grid, 232, v->notice_value ? 40 : 240 - grid, v->notice, v->notice_value ? SCR_FACE_VALUE : SCR_FACE_HERO, v->notice_value ? 0 : 1, ink);
        if (v->notice_value) stage_word(s, 4, grid + 40, 232, 200 - grid, v->notice_value, SCR_FACE_HERO, 2, ink);
        return;
    }
    if (scene == STAGE_ERASE) {
        char number[4] = "";
        if (v->erases < 16u) scr_say_number(number, sizeof number, v->erases + 1);
        stage_word(s, 4, grid, 76, 240 - grid, v->erases < 16u ? number : "ALL", SCR_FACE_GIANT, 0, SCR_RED);
        stage_put(s, ITEM_BOX, 84, grid + 20, 156, 200 - grid, SCR_SHADE);
        if (v->progress < 100u) stage_put(s, ITEM_BOX, 84, grid + 20, 156 - v->progress * 156 / 100, 200 - grid, SCR_RED);
        return;
    }
    stage_doors(s, grid, tall);
}

static void stage_keys(screen_t *s, const screen_view_t *v, int32_t y, int32_t h, uint16_t ink)
{
    static const uint8_t AT[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    for (uint32_t pass = 0; pass < 2u; pass++) for (uint32_t k = 0; k < 12u; k++) {
        uint32_t black = 0x54Au >> k & 1u, words = v->page == PAGE_LOOPS || v->page == PAGE_CHORD;
        int32_t deep = words ? h / 2 : h * 5 / 9;
        const stage_key_t *key = &STAGE_KEYS[v->page][k];
        if (black != pass) continue;
        stage_item_t *i = black ? stage_put(s, ITEM_KEYS, 1 + AT[k] * 34 - 14, y, 27, deep, ink) : stage_put(s, ITEM_KEYS, 1 + AT[k] * 34, y, 33, h, ink);
        i->sign = key->sign;
        i->v = key->v;
        i->lit = v->choices >> k & 1u;
        i->count = (uint8_t)(black ? 1 : deep + 2);
        i->paper = i->lit ? ink : stage_dim(ink, black ? 14 : 7);
        scr_say(i->text, sizeof i->text, key->word);
        i->style = (uint8_t)words;
        if (v->page != PAGE_GLOBE) continue;
        for (uint32_t mode = 0; mode < SCR_MODES; mode++) if (SCR_MODE_KEY[mode] == k && scr_mode_on(v, mode)) { i->lit = 1; i->paper = ink; }
    }
}

static void stage_eight(screen_t *s, const screen_view_t *v, int32_t y, int32_t h, uint16_t ink)
{
    stage_put(s, ITEM_KNOBS, 0, y + h + 2, 240, 11, ink);
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) stage_sign(s, v, c, (int32_t)c * 27, y + (int32_t)(c & 1u) * (h + 14), 48, h, scr_of_hold(v, c) ? ink : stage_dim(scr_side_ink(v), 18));
}

static void stage_hold(screen_t *s, const screen_view_t *v)
{
    uint16_t ink = STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]];
    int faders = v->page == PAGE_PARA || v->page == PAGE_BIG || v->page == PAGE_LOOPS || v->page == PAGE_GLOBE;
    stage_word(s, 0, 0, faders ? 116 : 120, 24, SCR_PAGE[v->page].title, SCR_FACE_TEXT, 0, ink);
    if (faders) for (uint32_t f = 0; f < CONTROL_FADERS; f++) stage_sign(s, v, F1 + f, 120 + (int32_t)f * 31, 0, 27, 23, scr_of_hold(v, F1 + f) ? ink : stage_dim(scr_side_ink(v), 18));
    else stage_word(s, 122, 0, 118, 24, scr_takes(v) ? "REC" : v->page == PAGE_CHORD && v->touched != SCR_NOBODY && v->touched >= SCR_LOW_KEY && v->chosen ? v->chosen : v->state, SCR_FACE_TEXT, 2, scr_takes(v) ? SCR_RED : SCR_INK);
    if (v->page == PAGE_BIG || v->page == PAGE_ARP || v->page == PAGE_REPEAT) { stage_eight(s, v, 30, 98, ink); return; }
    stage_eight(s, v, 28, 48, ink);
    if (v->page == PAGE_SEQ) { stage_pads(s, v, 146, 45, 2); return; }
    stage_keys(s, v, 144, 96, ink);
}

static int stage_returns(const screen_t *s, const screen_view_t *v, uint32_t c) { return s->extra && s->extra->returns >> c & 1u && !(v->missing >> c & 1u); }

static void stage_glides(screen_t *s)
{
    stage_item_t *i = &s->item[s->items++];
    *i = s->moved;
    i->v = (int16_t)(s->last + (s->home - s->last) * s->glides / STAGE_GLIDE_STEPS);
}

static int stage_says(uint32_t shows)
{
    return shows == SCR_GIVEN || shows == SCR_SEMITONES || shows == SCR_TEMPO || shows == SCR_BARS || shows == SCR_COUNT || shows == SCR_SPEED;
}

static void stage_moved(screen_t *s, const screen_view_t *v)
{
    uint32_t c = v->touched, job = scr_job(v, c), shows = scr_shows(v, job), own = stage_pad_held(s) && c < CONTROL_KNOBS, says = own ? c == 4u : (uint32_t)stage_says(shows) || v->given[c] != 0, lanes = s->extra ? s->extra->lanes : LANE_NONE;
    uint16_t ink = v->held && scr_of_hold(v, c) ? STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]] : s->extra && s->extra->loop < 16u ? stage_loop_ink(v->loop[s->extra->loop].sign) : scr_side_ink(v);
    int back = stage_returns(s, v, c);
    int32_t tall = lanes || says ? 150 : back ? 196 : 214, dashes = tall + 6;
    stage_item_t *i = stage_sign(s, v, c, 0, 0, 240, tall, ink);
    if (own) { i->sign = STAGE_OWN[c]; i->v = s->extra->own[c]; i->count = 0; }
    if (stage_returns(s, v, c)) i->rest = (int16_t)stage_v(v->base[c]);
    s->moved = *i;
    if (back && !lanes) { stage_item_t *b = stage_put(s, ITEM_BACK, 0, says ? 224 : 214, 240, says ? 16 : 26, ink); b->v = i->v; b->rest = i->rest; }
    i = stage_put(s, ITEM_DASHES, 0, dashes, 240, 6, ink);
    i->count = c < CONTROL_KNOBS ? 8 : 4;
    i->sign = (uint8_t)(c < CONTROL_KNOBS ? c : c - CONTROL_KNOBS);
    if (says) {
        char text[16] = "";
        if (own) scr_say_signed(text, sizeof text, (s->extra->own[c] * 48 + SIGN_MIDDLE) / SIGN_ONE - 24);
        else scr_say_value(text, sizeof text, shows, scr_places(job), v->value[c], v->missing >> c & 1u ? "-" : v->given[c]);
        stage_word(s, 0, 166, 240, lanes ? 30 : back ? 56 : 74, text, lanes ? SCR_FACE_VALUE : SCR_FACE_GIANT, 1, SCR_INK);
    }
    if (!lanes) return;
    stage_lane(s, says ? 198 : 168, says ? 42 : 72, ink);
}

static void stage_shapes(screen_t *s, const screen_view_t *v, uint32_t scene)
{
    static const uint8_t KEEPS = 4;
    const screen_extra_t *e = s->extra;
    uint32_t which = scene == STAGE_LIVE ? 16u : e->loop & 15u;
    uint16_t ink = scene == STAGE_LIVE ? STAGE_ORANGE : stage_loop_ink(v->loop[which].sign);
    if (scene == STAGE_SHAPES) {
        for (uint32_t pad = 0; pad < 16u; pad++) {
            const scr_loop_t *l = &v->loop[pad];
            int32_t x = (int32_t)(pad % 8u) * 30, y = (int32_t)(pad / 8u) * 121;
            if (l->state == SCR_EMPTY) { stage_put(s, ITEM_FRAME, x, y, 28, 118, SCR_SHADE)->count = 1; continue; }
            stage_word(s, x, y, 28, 22, "", SCR_FACE_TEXT, 1, stage_loop_ink(l->sign))->text[0] = l->sign;
            stage_item_t *i = stage_put(s, ITEM_SHAPE, x, y + 22, 28, 96, stage_loop_ink(l->sign));
            i->sign = (uint8_t)pad;
            i->extra = scr_summed(pad, e->volumes[pad], SIGN_VOLUMES / 2u);
            i->at = -1;
        }
        return;
    }
    int32_t left = scene == STAGE_LIVE ? 12 : 0, wide = 240 - 2 * left;
    stage_item_t *i = stage_put(s, ITEM_SHAPE, left, scene == STAGE_LIVE ? 12 : 30, wide, scene == STAGE_LIVE ? 100 : 94, ink);
    i->sign = (uint8_t)which;
    i->extra = scr_summed(which, e->volumes[which], SIGN_VOLUMES / 2u);
    i->at = (int16_t)(v->beat % SCR_BAR * (uint32_t)(wide - 2) / SCR_BAR);
    if (scene == STAGE_LIVE) {
        stage_put(s, ITEM_FRAME, 0, 0, 240, 240, ink)->count = KEEPS;
        stage_word(s, 14, 186, 100, 44, "LIVE", SCR_FACE_HERO, 0, ink);
        stage_put(s, ITEM_DOOR, 120, 186, 106, 44, SCR_INK)->sign = STAGE_KEYBOARD;
        stage_volume_signs(s, which, 128, 14, 24, 44, ink);
        return;
    }
    stage_title(s, v, which, ink);
    stage_put(s, ITEM_KNOBS, 0, 180, 240, 11, ink)->extra = ~stage_volumes_on(s, which) & 255u;
    stage_volume_signs(s, which, 130, 0, 48, 48, ink);
}

static void stage_store(screen_t *s, const screen_view_t *v)
{
    static const char *const DOING[9] = {"", "STORE", "STORE", "STORE", "STOP FIRST", "WRITING", "STORED", "NOT STORED", "FULL"};
    int offers = v->store == SCR_STORE_EMPTY_PLACE || v->store == SCR_STORE_REPLACES, replaces = v->store == SCR_STORE_REPLACES;
    stage_word(s, 4, 0, 232, 34, DOING[v->store % 9u], SCR_FACE_VALUE, 0, v->store == SCR_STORE_FAILED ? SCR_RED : SCR_INK);
    if (v->store == SCR_STORE_OPENING) { stage_put(s, ITEM_BOX, 0, 80, 240, 60, SCR_SHADE); if (v->progress) stage_put(s, ITEM_BOX, 0, 80, v->progress * 240 / 100, 60, SCR_INK); return; }
    stage_word(s, 4, 36, 232, 34, v->store_what, SCR_FACE_VALUE, 0, STAGE_ORANGE);
    for (uint32_t n = 0; n < 3u; n++) {
        stage_word(s, 4, 74 + (int32_t)n * 24, 114, 24, v->store_now[n], SCR_FACE_TEXT, 0, SCR_INK);
        stage_word(s, 122, 74 + (int32_t)n * 24, 114, 24, v->store_there[n], SCR_FACE_TEXT, 2, SCR_FAINT);
    }
    stage_word(s, 4, 148, 232, 36, v->store_where, SCR_FACE_HERO, 2, replaces || v->store == SCR_STORE_FAILED ? SCR_RED : SCR_INK);
    if (!offers && v->store != SCR_STORE_PLAYS && v->store != SCR_STORE_FULL) return;
    stage_put(s, ITEM_BOX, 0, 190, 118, 50, SCR_INK);
    stage_word(s, 0, 190, 118, 50, "DROP", SCR_FACE_VALUE, 1, SCR_GROUND);
    if (!offers) return;
    stage_put(s, ITEM_BOX, 122, 190, 118, 50, replaces ? SCR_RED : SCR_GREEN);
    stage_word(s, 122, 190, 118, 50, replaces ? "REPLACE" : "STORE", SCR_FACE_VALUE, 1, SCR_GROUND);
}

static uint32_t stage_scene(const screen_t *s, const screen_view_t *v)
{
    if (v->store) return STAGE_STORE;
    if (v->erases != SCR_NOBODY) return STAGE_ERASE;
    if (v->touched < CONTROL_COUNT && !(v->touched < CONTROL_KNOBS && s->extra && s->extra->automation == AUTOMATION_HELD && s->extra->loop < 16u)) return STAGE_MOVED;
    if (s->glides) return STAGE_GLIDES;
    if (s->extra && s->extra->automation == AUTOMATION_HELD) return s->extra->loop < 16u ? STAGE_SHAPED : STAGE_SHAPES;
    if (stage_pad_held(s)) return STAGE_LOOP;
    if (v->held && v->page != PAGE_FIXED) return STAGE_HOLD;
    if (v->notice && *v->notice) return STAGE_NOTICE;
    if (scr_takes(v)) return STAGE_TAKE;
    return s->extra && s->extra->automation == AUTOMATION_LIVE ? STAGE_LIVE : STAGE_REST;
}

#include "stage_draw.h"
