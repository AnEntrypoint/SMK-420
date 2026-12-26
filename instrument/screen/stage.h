/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "screen.h"
#include "sign_draw.h"

enum { STAGE_ITEMS = 64, STAGE_ROWS = 10, STAGE_COLUMNS = 30, STAGE_BAND = 24, STAGE_COLUMN = 8, STAGE_WIDE = 15, STAGE_FULL = 0x3FFFFFFF, STAGE_GLIDES_MS = 180, STAGE_GLIDE_STEPS = 16 };
enum { STAGE_REST, STAGE_TAKE, STAGE_HOLD, STAGE_LOOP, STAGE_MOVED, STAGE_GLIDES, STAGE_SHAPES, STAGE_SHAPED, STAGE_LIVE, STAGE_STORE, STAGE_ERASE, STAGE_NOTICE, STAGE_DRUM, STAGE_TELLS, STAGE_WARNS, STAGE_SCENES };
enum { STAGE_MARK = 2 };
enum { PAD_RUNS, PAD_STILL, PAD_TAKES };
enum { ITEM_BOX, ITEM_TEXT, ITEM_SIGN, ITEM_PAD, ITEM_BEATS, ITEM_SHAPE, ITEM_LANE, ITEM_KNOBS, ITEM_DASHES, ITEM_FRAME, ITEM_KEYS, ITEM_BACK, ITEM_PATCH };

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
    const uint8_t (*notes)[SCREEN_PARTS];
} screen_t;

#define STAGE_VIOLET SCR_RGB(178, 112, 255)
#define STAGE_TEAL SCR_RGB(64, 220, 190)
#define STAGE_PINK SCR_RGB(255, 96, 180)
#define STAGE_ORANGE SCR_RGB(255, 168, 56)
#define STAGE_BLUE SCR_RGB(84, 164, 255)
#define STAGE_SKY SCR_RGB(120, 220, 255)
#define STAGE_CREAM SCR_RGB(255, 236, 190)

static const uint16_t STAGE_DOOR_INK[18] = {STAGE_CREAM, STAGE_BLUE, SCR_INK, SCR_INK, SCR_FAINT, SCR_FAINT, STAGE_SKY, STAGE_SKY, STAGE_PINK, STAGE_PINK, STAGE_CREAM, STAGE_BLUE, STAGE_ORANGE, STAGE_ORANGE, STAGE_VIOLET, STAGE_TEAL, SCR_GREEN, SCR_RED};
static const uint8_t STAGE_BUTTON_OF[PAGE_COUNT] = {[PAGE_BIG] = KNOB_BANK, [PAGE_LOOPS] = FADER_BANK, [PAGE_PATCH] = PATCH, [PAGE_PARA] = PARA, [PAGE_FX] = FX, [PAGE_SEQ] = SEQ, [PAGE_ARP] = ARP, [PAGE_REPEAT] = NOTE_REPEAT, [PAGE_SCALE] = SCALE, [PAGE_CHORD] = CHORD, [PAGE_GLOBE] = GLOBE, [PAGE_STRIP] = FADER_BANK, [PAGE_SHAPES] = FADER_BANK};

static const uint8_t STAGE_SIGN_OF[SCR_JOBS] = {
    [J_REVERB] = SIGN_REVERB, [J_DELAY] = SIGN_ECHO, [J_TIME] = SIGN_TIME, [J_FILTER] = SIGN_FILTER, [J_RESONANCE] = SIGN_PEAK, [J_DRIVE] = SIGN_DRIVE, [J_PITCH] = SIGN_PITCH, [J_SHAPE] = SIGN_FORM,
    [J_KEYS] = SIGN_LEVEL, [J_LOOPS] = SIGN_LEVEL, [J_DRUMS] = SIGN_LEVEL, [J_LENGTH] = SIGN_LENGTH, [J_FAR_TIME] = SIGN_TIME, [J_FAR_HIGHPASS] = SIGN_FILTER, [J_FAR_LOWPASS] = SIGN_FILTER, [J_FAR_PITCH] = SIGN_PITCH, [J_FAR_FORMANT] = SIGN_FORM,
    [J_CLOUD] = SIGN_CLOUD, [J_ROLL] = SIGN_REPEATS, [J_RATE] = SIGN_RATE, [J_ALL_FILTER] = SIGN_FILTER, [J_NOISE] = SIGN_NOISE, [J_SCATTER] = SIGN_SCATTER, [J_SHIMMER] = SIGN_SHIMMER, [J_GATE_PUMP] = SIGN_PUMP,
    [J_LEVEL_1] = SIGN_LEVEL, [J_LEVEL_2] = SIGN_LEVEL, [J_LEVEL_3] = SIGN_LEVEL, [J_LEVEL_4] = SIGN_LEVEL, [J_FAMILY] = SIGN_FAMILY, [J_SOUND] = SIGN_CHOICE, [J_KIT] = SIGN_KIT,
    [J_WIDTH] = SIGN_WIDTH, [J_MOTION] = SIGN_DEPTH, [J_SPEED] = SIGN_RATE, [J_ENVELOPE] = SIGN_STRUCK, [J_BITE] = SIGN_CRUSH, [J_SUB_NOISE] = SIGN_SUB, [J_INTERVAL] = SIGN_PITCH, [J_GLIDE] = SIGN_GLIDE,
    [J_ATTACK] = SIGN_ATTACK, [J_DECAY] = SIGN_DECAY, [J_SUSTAIN] = SIGN_SUSTAIN, [J_RELEASE] = SIGN_RELEASE,
    [J_TAIL] = SIGN_REVERB, [J_FEEDBACK] = SIGN_ECHO, [J_MOD_RATE] = SIGN_RATE, [J_TONE] = SIGN_TONE, [J_PHASER] = SIGN_COMB, [J_CRUSH] = SIGN_CRUSH, [J_FAR_DRIVE] = SIGN_DRIVE, [J_WARBLE] = SIGN_WOBBLE, [J_SPREAD] = SIGN_WIDTH,
    [J_COPY] = SIGN_BARS, [J_ROOM] = SIGN_LENGTH, [J_LOOP_SPEED] = SIGN_SPEED, [J_NOTE_LENGTH] = SIGN_DECAY, [J_QUANTISE] = SIGN_QUANTISE, [J_SWING] = SIGN_SWING, [J_TRANSPOSE] = SIGN_PITCH, [J_START] = SIGN_START,
    [J_ARP_LATCH] = SIGN_LATCH, [J_ARP_OCTAVES] = SIGN_CHOICE, [J_ARP_RATE] = SIGN_REPEATS, [J_ARP_GATE] = SIGN_GATE, [J_ARP_ACCENT] = SIGN_ACCENT, [J_ARP_SWING] = SIGN_SWING, [J_ARP_TRANSPOSE] = SIGN_PITCH, [J_ARP_DIRECTION] = SIGN_SCATTER,
    [J_REPEAT_LATCH] = SIGN_LATCH, [J_REPEAT_RATE] = SIGN_REPEATS, [J_REPEAT_GATE] = SIGN_GATE, [J_REPEAT_ACCENT] = SIGN_ACCENT, [J_REPEAT_SWING] = SIGN_SWING, [J_SCALE_KIND] = SIGN_CHOICE,
    [J_STRUM] = SIGN_STRUM, [J_INVERSION] = SIGN_CHOICE, [J_CHORD_SPREAD] = SIGN_WIDTH, [J_TEMPO] = SIGN_TEMPO, [J_LIGHT] = SIGN_LIGHT, [J_GROOVE] = SIGN_SWING, [J_SET] = SIGN_PLACES, [J_OUTPUT] = SIGN_LEVEL, [J_FAR_INPUT] = SIGN_LEVEL,
    [J_LOOP_LEVEL] = SIGN_LEVEL, [J_LOOP_FILTER] = SIGN_FILTER, [J_LOOP_DELAY] = SIGN_ECHO, [J_LOOP_REVERB] = SIGN_REVERB, [J_LOOP_DECAY] = SIGN_DECAY, [J_LOOP_DRIVE] = SIGN_DRIVE,
    [J_PUMP] = SIGN_PUMP, [J_GATE] = SIGN_GATE, [J_OFFBEAT] = SIGN_OFFBEAT, [J_GALLOP] = SIGN_GALLOP, [J_TREMOLO] = SIGN_TREMOLO, [J_SHORTEN] = SIGN_SHORTEN, [J_SWELL] = SIGN_SWELL, [J_DROPS] = SIGN_DROPS,
    [J_TRACK] = SIGN_FILTER, [J_OPEN_ATTACK] = SIGN_ATTACK, [J_OPEN_DECAY] = SIGN_DECAY, [J_OPEN_SUSTAIN] = SIGN_SUSTAIN, [J_PRESS] = SIGN_DEPTH, [J_STRIKE] = SIGN_STRUCK, [J_PUFF] = SIGN_NOISE,
    [J_BEND_TIME] = SIGN_GLIDE, [J_BAND] = SIGN_FILTER, [J_SQUELCH] = SIGN_PEAK, [J_SQUELCH_TIME] = SIGN_PEAK, [J_VARY] = SIGN_SCATTER, [J_WANDER] = SIGN_WOBBLE, [J_WANDER_SPEED] = SIGN_RATE,
    [J_GROW] = SIGN_DEPTH, [J_UNEVEN] = SIGN_LEVEL, [J_VOWEL] = SIGN_FORM, [J_MOUTH_LOW] = SIGN_FORM, [J_MOUTH_HIGH] = SIGN_FORM, [J_MOUTH_TO_LOW] = SIGN_FORM, [J_MOUTH_TO_HIGH] = SIGN_FORM,
    [J_MOUTH_TIME] = SIGN_TIME, [J_MOTION_MOUTH] = SIGN_WOBBLE, [J_BEATS] = SIGN_TEMPO, [J_DIRT] = SIGN_DRIVE, [J_RESTART] = SIGN_START, [J_SUB_DOWN] = SIGN_SUB,
    [SCR_CUTOFF] = SIGN_FILTER, [SCR_FILTER_TYPE] = SIGN_TYPE, [SCR_RUMBLE] = SIGN_WOBBLE, [SCR_TUNE] = SIGN_PITCH,
};

typedef struct { uint8_t sign; int16_t v; char word[8]; } stage_key_t;
static const stage_key_t STAGE_KEYS[PAGE_COUNT][12] = {
    [PAGE_FX] = {{SIGN_REVERB, 1024, ""}, {SIGN_REPEATS, 0, "1"}, {SIGN_ECHO, 1024, ""}, {SIGN_REPEATS, 256, "2"}, {SIGN_LATCH, 1024, ""}, {SIGN_FILTER, 800, ""}, {SIGN_REPEATS, 512, "4"}, {SIGN_SHIMMER, 1024, ""}, {SIGN_REPEATS, 700, "8"}, {SIGN_GATE, 900, ""}, {SIGN_REPEATS, 700, "16"}, {SIGN_STOP, 1024, ""}},
    [PAGE_PARA] = {{SIGN_FILTER, 300, ""}, {SIGN_FORM, 0, ""}, {SIGN_SUB, 100, ""}, {SIGN_FORM, 256, ""}, {SIGN_PITCH, 1024, ""}, {SIGN_LEVEL, 700, ""}, {SIGN_FORM, 512, ""}, {SIGN_PAN, 900, ""}, {SIGN_FORM, 768, ""}, {SIGN_CRUSH, 900, ""}, {SIGN_FORM, 1024, ""}, {SIGN_WIDTH, 900, ""}},
    [PAGE_PATCH] = {{0, 0, "1"}, {0, 0, "2"}, {0, 0, "3"}, {0, 0, "4"}, {0, 0, "5"}, {0, 0, "6"}, {0, 0, "7"}, {0, 0, "8"}, {0, 0, "9"}, {0, 0, "10"}, {SIGN_DECAY, 300, ""}, {SIGN_SHIMMER, 1024, ""}},
    [PAGE_SCALE] = {{0, 0, "C"}, {0, 0, "C#"}, {0, 0, "D"}, {0, 0, "D#"}, {0, 0, "E"}, {0, 0, "F"}, {0, 0, "F#"}, {0, 0, "G"}, {0, 0, "G#"}, {0, 0, "A"}, {0, 0, "A#"}, {0, 0, "B"}},
    [PAGE_CHORD] = {{0, 0, "MIN"}, {0, 0, "MAJ"}, {0, 0, "MIN 7"}, {0, 0, "MAJ 7"}, {0, 0, "MIN 9"}, {0, 0, "SUS 2"}, {0, 0, "SUS 4"}, {0, 0, "DIM"}, {0, 0, "5TH"}, {0, 0, "8VE"}, {0, 0, "4TH"}, {0, 0, "DUB"}},
    [PAGE_GLOBE] = {{SIGN_START, 0, ""}, {SIGN_QUANTISE, 1024, ""}, {SIGN_DECAY, 300, ""}, {SIGN_SKIN, 300, ""}, {0, 0, "1/2"}, {0, 0, "X2"}, {SIGN_BARS, 1024, ""}, {SIGN_KEYS, 0, ""}, {0, 0, "IN1"}, {SIGN_FETCH, 1024, ""}, {0, 0, "IN2"}, {0, 0, ""}},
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

static const uint8_t STAGE_OWN[SIGN_VOLUMES] = {SIGN_LEVEL, SIGN_FILTER, SIGN_ECHO, SIGN_REVERB, SIGN_PITCH, SIGN_DECAY, SIGN_DRIVE, SIGN_START};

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
    stage_put(s, ITEM_KNOBS, 0, 82, 240, 11, ink)->extra = ~(uint32_t)s->extra->own_works & 255u;
    for (uint32_t k = 0; k < SIGN_VOLUMES; k++) if (s->extra->own_works >> k & 1u) { stage_item_t *i = stage_put(s, ITEM_SIGN, (int32_t)k * 27, 32 + (int32_t)(k & 1u) * 62, 48, 48, ink); i->sign = STAGE_OWN[k]; i->v = s->extra->own[k]; }
    if (s->extra->lanes) stage_lane(s, 152, 88, ink);
}

static uint32_t stage_rows(const screen_view_t *v)
{
    uint32_t two = v->next_free >= 8u && v->next_free < 16u;
    for (uint32_t i = 8; i < 16u; i++) two |= v->loop[i].state != SCR_EMPTY;
    return two ? 2u : 1u;
}

static void stage_pads(screen_t *s, const screen_view_t *v, int32_t y, int32_t h, uint32_t rows, int32_t second)
{
    for (uint32_t pad = 0; pad < rows * 8u; pad++) {
        const scr_loop_t *l = &v->loop[pad];
        int32_t high = pad < 8u ? h : second, letter = high < 60 ? 18 : 34;
        stage_item_t *i = stage_put(s, ITEM_PAD, (int32_t)(pad % 8u) * 30, pad < 8u ? y : y + h + 4, 28, high, SCR_SHADE);
        if (l->state == SCR_EMPTY) continue;
        uint32_t state = l->coming != l->state && scr_blink(v) ? l->coming : l->state, bars = l->length / SCR_BAR;
        uint16_t ink = stage_loop_ink(l->sign);
        i->lit = 1;
        i->text[0] = l->sign;
        i->sign = (uint8_t)pad;
        i->align = (uint8_t)letter;
        i->style = state == SCR_MUTED ? PAD_STILL : state == SCR_RECORDS ? PAD_TAKES : PAD_RUNS;
        i->ink = state == SCR_MUTED ? stage_dim(ink, 12) : ink;
        i->paper = state == SCR_RECORDS ? SCR_RED : stage_dim(ink, state == SCR_MUTED ? 3 : 6);
        i->count = (uint8_t)(bars > 1u && bars <= 16u ? bars : 0u);
        int32_t foot = 0;
        if (high >= 120 && bars && l->length % SCR_BAR == 0 && bars < 100u) { foot = 22; if (bars > 9u) { i->text[2] = (char)('0' + bars / 10u); i->text[3] = (char)('0' + bars % 10u); } else i->text[2] = (char)('0' + bars); }
        i->rest = (int16_t)high;
        i->v = (int16_t)(l->length ? SCREEN_PARTS / 4u * (l->length > 16u * SCR_BEAT ? 4u : l->length > 8u * SCR_BEAT ? 2u : 1u) : 0u);
        i->extra = v->shapes ? v->shapes[pad] : 0;
        if (l->length && state != SCR_RECORDS) i->at = (int16_t)(letter + (int32_t)((v->beat - l->start) % l->length * (uint32_t)(high - letter - foot - 2) / l->length));
        if (v->erases == pad || v->erases == 16u) { i->ink = SCR_RED; i->paper = SCR_GROUND; i->count = 0; i->style = PAD_TAKES; i->at = 0; i->rest = (int16_t)(high - v->progress * (high - letter) / 100); i->text[2] = 0; }
    }
}

static void stage_foot(screen_t *s, const screen_view_t *v, int32_t y, int32_t h)
{
    char tempo[12] = "";
    const char *name = v->limits ? "TOO LOUD" : v->sound ? v->sound : "";
    int alone = h > 60, lost = v->link == SCR_LINK_LOST;
    uint32_t face = alone && scr_wide_of(SCR_FACE_HERO, name) <= 232 ? SCR_FACE_HERO : scr_wide_of(SCR_FACE_VALUE, name) <= (alone ? 232 : 166) ? SCR_FACE_VALUE : SCR_FACE_TEXT;
    if (!lost) scr_say_tenths(tempo, sizeof tempo, v->tempo);
    if (alone) {
        stage_word(s, 4, y, 232, h / 2 - 10, name, face, 1, v->limits ? SCR_RED : scr_side_ink(v));
        stage_word(s, 4, y + h / 2 - 10, 232, h / 2 - 20, lost ? "NO LINK" : tempo, SCR_FACE_HERO, 1, lost ? SCR_RED : SCR_INK);
    } else {
        stage_word(s, 0, y, 168, h - 22, name, face, 0, v->limits ? SCR_RED : scr_side_ink(v));
        stage_word(s, 170, y, 69, h - 22, lost ? "NO LINK" : tempo, SCR_FACE_TEXT, 2, lost ? SCR_RED : SCR_INK);
    }
    stage_item_t *i = stage_put(s, ITEM_BEATS, 0, y + h - 20, 243, 20, v->runs ? SCR_INK : SCR_FAINT);
    i->paper = v->runs ? STAGE_CREAM : SCR_FAINT;
    i->at = (int16_t)(v->beat % SCR_BAR * 240u / SCR_BAR);
}

static int stage_no_loops(const screen_view_t *v)
{
    for (uint32_t i = 0; i < 16u; i++) if (v->loop[i].state != SCR_EMPTY) return 0;
    return 1;
}

static void stage_rest(screen_t *s, const screen_view_t *v, uint32_t scene)
{
    uint32_t rows = stage_rows(v);
    if (scene == STAGE_TAKE) {
        char taken[12] = "";
        int ends = v->loop[v->take].coming == SCR_PLAYS;
        scr_say_taken(v, taken, sizeof taken);
        stage_pads(s, v, 0, rows == 2u ? 46 : 96, rows, 46);
        stage_put(s, ITEM_BOX, 0, 100, 240, 140, ends ? SCR_GREEN : SCR_RED);
        stage_word(s, 0, 100, 240, 140, taken, SCR_FACE_HUGE, 1, ends ? SCR_GROUND : SCR_INK);
        return;
    }
    if (stage_no_loops(v) && scene != STAGE_NOTICE) { stage_foot(s, v, 0, 240); return; }
    uint32_t below = 0;
    for (uint32_t pad = 8; pad < 16u; pad++) below += v->loop[pad].state != SCR_EMPTY;
    int32_t second = below > 4u ? 92 : below ? 48 : 20;
    stage_pads(s, v, 0, rows == 2u ? 184 - second : 188, rows, second);
    if (scene != STAGE_NOTICE) { stage_foot(s, v, 192, 48); return; }
    uint16_t ink = v->alarm ? SCR_RED : SCR_INK;
    if (v->notice_value) {
        int32_t wide = scr_wide_of(SCR_FACE_TEXT, v->notice);
        stage_word(s, 0, 192, wide + 4, 48, v->notice, SCR_FACE_TEXT, 0, ink);
        stage_word(s, wide + 8, 192, 230 - wide, 48, v->notice_value, scr_wide_of(SCR_FACE_VALUE, v->notice_value) > 230 - wide ? SCR_FACE_TEXT : SCR_FACE_VALUE, 2, ink);
        return;
    }
    stage_word(s, 0, 192, 240, 48, v->notice, scr_wide_of(SCR_FACE_HERO, v->notice) > 238 ? SCR_FACE_VALUE : SCR_FACE_HERO, 1, ink);
}

static int stage_level(const char *words, int32_t room)
{
    char one[16];
    while (*words) {
        uint32_t n = 0;
        while (n < 15u && *words && *words != ' ') one[n++] = *words++;
        one[n] = 0;
        if (scr_wide_of(SCR_FACE_LABEL, one) > room) return 0;
        while (*words == ' ') words++;
    }
    return 1;
}

static void stage_name(screen_t *s, int32_t y, int32_t h, const char *name, uint16_t ink)
{
    stage_word(s, 0, y, 240, h, name, scr_wide_of(SCR_FACE_HERO, name) <= 238 ? SCR_FACE_HERO : scr_wide_of(SCR_FACE_VALUE, name) <= 238 ? SCR_FACE_VALUE : SCR_FACE_TEXT, 1, ink);
}

static void stage_keys(screen_t *s, const screen_view_t *v, uint32_t page, int32_t y, int32_t h, uint16_t ink)
{
    static const uint8_t AT[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    int32_t step = page == PAGE_GLOBE ? 28 : 34;
    for (uint32_t pass = 0; pass < 2u; pass++) for (uint32_t k = 0; k < 12u; k++) {
        uint32_t black = 0x54Au >> k & 1u, drums = page == PAGE_LOOPS && v->drum && v->drum[k].name[0], words = page == PAGE_LOOPS || page == PAGE_CHORD;
        int32_t deep = words ? h / 2 : h * 5 / 9;
        const stage_key_t *key = &STAGE_KEYS[page][k];
        if (black != pass) continue;
        stage_item_t *i = black ? stage_put(s, ITEM_KEYS, 1 + AT[k] * step - (words ? 15 : step * 2 / 5), y, words ? 30 : step * 4 / 5, deep, ink) : stage_put(s, ITEM_KEYS, 1 + AT[k] * step, y, step - 1, h, ink);
        i->sign = key->sign;
        i->v = key->v;
        i->lit = v->choices >> k & 1u;
        i->count = (uint8_t)(black ? 1 : deep + 2);
        i->paper = i->lit ? ink : stage_dim(ink, page == PAGE_GLOBE && k == 11u ? 2 : black ? 14 : 7);
        if (page == PAGE_PATCH && k < 10u && !i->lit) { i->lit = v->filled >> k & 1u; i->paper = i->lit ? stage_dim(ink, 11) : SCR_GROUND; }
        scr_say(i->text, sizeof i->text, key->word);
        i->style = (uint8_t)(drums ? 3u : words);
        if (drums) { i->text[0] = 0; if (stage_level(v->drum[k].name, i->w - 1)) scr_say(i->text, sizeof i->text, v->drum[k].name); i->sign = (uint8_t)(SIGN_LOW_HIT + v->drum[k].kind % HIT_KINDS); i->v = (int16_t)(v->drum[k].lasts * 4); }
        if (page == PAGE_LOOPS && v->drum && !drums) { i->text[0] = 0; i->sign = 0; i->paper = stage_dim(ink, 2); }
        if (page != PAGE_GLOBE) continue;
        for (uint32_t mode = 0; mode < SCR_MODES; mode++) if (SCR_MODE_KEY[mode] == k && scr_mode_on(v, mode)) { i->lit = 1; i->paper = ink; }
    }
    if (page != PAGE_GLOBE) return;
    stage_item_t *i = stage_put(s, ITEM_KEYS, 206, y, 33, h, SCR_RED);
    i->sign = SIGN_CROSS;
    i->v = 1024;
    i->count = (uint8_t)(h / 2);
    i->paper = stage_dim(SCR_RED, 12);
}

static void stage_low(screen_t *s, const screen_view_t *v, uint32_t page, uint16_t ink)
{
    static const uint8_t AT[12] = {0, 12, 1, 52, 2, 3, 112, 4, 152, 5, 192, 6};
    int32_t many = page == PAGE_GLOBE ? 8 : 7, wide = 240 / many;
    for (uint32_t k = 0; k < 12u + (many == 8); k++) {
        uint32_t black = k < 12u && (0x54Au >> k & 1u), reset = k == 12u;
        const stage_key_t *key = &STAGE_KEYS[page][k % 12u];
        stage_item_t *i = black ? stage_put(s, ITEM_KEYS, AT[k] * (many == 8 ? 7 : 8) / 8, 48, many == 8 ? 34 : 38, 92, ink) : stage_put(s, ITEM_KEYS, (reset ? 7 : AT[k]) * wide, 144, wide - 1, 96, reset ? SCR_RED : ink);
        i->sign = reset ? SIGN_CROSS : key->sign;
        i->v = reset ? SIGN_ONE : key->v;
        i->lit = !reset && (v->choices >> k & 1u);
        i->count = 1;
        i->style = 4;
        if (!reset) scr_say(i->text, sizeof i->text, key->word);
        for (uint32_t mode = 0; mode < SCR_MODES && page == PAGE_GLOBE; mode++) if (SCR_MODE_KEY[mode] == k && scr_mode_on(v, mode)) i->lit = 1;
        i->paper = i->lit ? ink : stage_dim(i->ink, page == PAGE_GLOBE && k == 11u ? 2 : reset ? 12 : black ? 14 : 7);
    }
}

static void stage_eight(screen_t *s, const screen_view_t *v, int32_t y, int32_t h, uint16_t ink)
{
    uint32_t free = 0;
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) if (!scr_of_hold(v, c) || !scr_job(v, c)) free |= 1u << c;
    stage_put(s, ITEM_KNOBS, 0, y + h + 2, 240, 11, ink)->extra = free;
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) if (!(free >> c & 1u)) stage_sign(s, v, c, (int32_t)c * 27, y + (int32_t)(c & 1u) * (h + 14), 48, h, ink);
}

static uint32_t stage_own_faders(screen_t *s, const screen_view_t *v, uint16_t ink)
{
    uint32_t shown = 0;
    for (uint32_t f = 0; f < CONTROL_FADERS; f++) if (scr_of_hold(v, F1 + f) && scr_job(v, F1 + f)) { stage_sign(s, v, F1 + f, (int32_t)f * 61 + 1, 0, 54, 36, ink); shown |= 1u << f; }
    return shown;
}

static void stage_drum(screen_t *s, const screen_view_t *v)
{
    uint16_t ink = stage_loop_ink('D');
    stage_name(s, 0, 56, v->state, ink);
    stage_eight(s, v, 60, 83, ink);
}

static __attribute__((noinline)) void stage_shapes(screen_t *s, const screen_view_t *v, uint32_t scene)
{
    const screen_extra_t *e = s->extra;
    uint32_t which = scene == STAGE_LIVE ? 16u : e->loop & 15u;
    uint16_t ink = scene == STAGE_LIVE ? e->automation == AUTOMATION_LIVE ? STAGE_ORANGE : SCR_FAINT : stage_loop_ink(v->loop[which].sign);
    if (scene == STAGE_SHAPES) {
        uint32_t rows = stage_rows(v);
        int32_t high = rows == 2u ? 32 : 67, letter = rows == 2u ? 12 : 18;
        stage_word(s, 0, 0, 240, 23, SCR_PAGE[PAGE_LOOPS].title, SCR_FACE_TEXT, 0, STAGE_BLUE);
        for (uint32_t pad = 0; pad < rows * 8u; pad++) {
            const scr_loop_t *l = &v->loop[pad];
            int32_t x = (int32_t)(pad % 8u) * 30, y = 25 + (int32_t)(pad / 8u) * (high + 3);
            uint16_t of = l->state == SCR_MUTED ? stage_dim(stage_loop_ink(l->sign), 14) : stage_loop_ink(l->sign);
            if (l->state == SCR_EMPTY) { stage_put(s, ITEM_FRAME, x, y, 28, high, SCR_SHADE)->count = 1; continue; }
            stage_word(s, x, y, 28, letter, "", SCR_FACE_LABEL, 1, of)->text[0] = l->sign;
            stage_item_t *i = stage_put(s, ITEM_SHAPE, x, y + letter, 28, high - letter, of);
            i->sign = (uint8_t)pad;
            i->extra = scr_summed(pad, e->volumes[pad], SIGN_VOLUMES / 2u);
            i->at = -1;
        }
        stage_keys(s, v, PAGE_LOOPS, 96, 144, STAGE_BLUE);
        return;
    }
    int32_t wide = 240;
    stage_item_t *i = stage_put(s, ITEM_SHAPE, 0, scene == STAGE_LIVE ? 46 : 30, wide, scene == STAGE_LIVE ? 88 : 94, ink);
    i->sign = (uint8_t)which;
    i->extra = scr_summed(which, e->volumes[which], SIGN_VOLUMES / 2u);
    i->at = (int16_t)(v->beat % SCR_BAR * (uint32_t)(wide - 2) / SCR_BAR);
    if (scene == STAGE_LIVE) {
        int32_t open = sign_volumes_at(e->volumes[which], (int32_t)(v->beat % SCR_BAR) * SIGN_BAR / SCR_BAR), high = 16 + open * 84 / SIGN_ONE / 6 * 6;
        stage_word(s, 0, 0, 240, 44, "YOU PLAY", SCR_FACE_HERO, 1, ink);
        for (int32_t k = 0; k < 7; k++) stage_put(s, ITEM_BOX, k * 34 + 1, 240 - high, 32, high, ink);
        return;
    }
    stage_title(s, v, which, ink);
    stage_put(s, ITEM_KNOBS, 0, 180, 240, 11, ink)->extra = ~stage_volumes_on(s, which) & 255u;
    stage_volume_signs(s, which, 130, 0, 48, 48, ink);
}

enum { STAGE_PATCH_HIGH = 64 };
static void stage_patches(screen_t *s, const screen_view_t *v)
{
    static const uint16_t FAMILY_INK[6] = {SCR_RGB(176, 255, 64), SCR_RGB(40, 224, 160), SCR_RGB(255, 212, 64), SCR_RGB(244, 124, 88), SCR_RGB(255, 236, 224), SCR_INK};
    static const uint8_t FAMILY_SIGN[6] = {SIGN_PSY, SIGN_PSYDUB, SIGN_ROOTS, SIGN_DEEP, SIGN_SKIN, SIGN_FETCH};
    uint32_t families = v->families < 1u ? 1u : v->families > 6u ? 6u : v->families, now = v->family_now % 6u;
    stage_item_t *of = stage_put(s, ITEM_SIGN, 0, 0, 21, 21, FAMILY_INK[now]);
    of->sign = FAMILY_SIGN[now];
    of->v = 700;
    stage_word(s, 28, 0, 92, 21, v->family_name ? v->family_name : "", SCR_FACE_TEXT, 0, FAMILY_INK[now]);
    for (uint32_t f = 0; f < families; f++) stage_put(s, ITEM_BOX, 122 + (int32_t)f * 20, f == now ? 2 : 7, 17, f == now ? 17 : 7, f == now ? FAMILY_INK[f] : stage_dim(FAMILY_INK[f], 13));
    for (uint32_t p = 0; p < SCREEN_PATCHES; p++) {
        int32_t x = (int32_t)(p % 8u) * 29 + (int32_t)(p % 8u / 4u) * 9, y = 23 + (int32_t)(p / 8u) * (STAGE_PATCH_HIGH + 1);
        if (p >= v->patches || !v->patch[p].name[0]) { stage_put(s, ITEM_FRAME, x, y, 28, STAGE_PATCH_HIGH, SCR_SHADE)->count = 1; continue; }
        stage_item_t *i = stage_put(s, ITEM_PATCH, x, y, 28, STAGE_PATCH_HIGH, v->patch[p].sign == 'D' ? FAMILY_INK[p / 4u] : stage_loop_ink((char)v->patch[p].sign));
        i->lit = p == v->patch_now;
        i->v = (int16_t)(v->patch[p].bright * 4);
        i->rest = (int16_t)(v->patch[p].lasts * 4);
        i->count = v->patch[p].moves;
        if (stage_level(v->patch[p].name, 27)) scr_say(i->text, sizeof i->text, v->patch[p].name);
    }
    if (v->patch_now < v->patches && v->patch_now < SCREEN_PATCHES) stage_name(s, 154, 44, v->patch[v->patch_now].name, SCR_INK);
    for (uint32_t k = 0; k < 12u; k++) {
        const stage_key_t *key = &STAGE_KEYS[PAGE_PATCH][k];
        int lit = v->choices >> k & 1u, full = k >= 10u || v->filled >> k & 1u;
        stage_item_t *i = stage_put(s, ITEM_KEYS, (int32_t)k * 20, 200, 19, 40, STAGE_ORANGE);
        i->count = 1;
        i->style = 2;
        i->sign = key->sign;
        i->v = key->v;
        i->lit = (uint8_t)lit;
        i->paper = lit ? SCR_INK : full ? k < 10u ? STAGE_ORANGE : stage_dim(STAGE_ORANGE, 7) : SCR_GROUND;
        if (k < 10u && full) i->lit = 1;
        scr_say(i->text, sizeof i->text, key->word);
    }
}

static void stage_warned(screen_t *s, const screen_view_t *v)
{
    const scr_warning_t *w = &SCR_WARNING[v->warns % SCR_WARNINGS];
    stage_word(s, 0, 0, 240, 18, w->what, SCR_FACE_LABEL, 0, SCR_RED);
    int keeps = w->cure == SCR_CURE_POWER && v->warns != SCR_WARNS_FLASH && !stage_no_loops(v);
    stage_word(s, 0, 18, 240, 24, !keeps ? w->step : v->warns == SCR_WARNS_START ? "STORE>30S>OFF" : "STORE>OFF>ON", SCR_FACE_TEXT, 0, SCR_INK);
}

static void stage_warns(screen_t *s, const screen_view_t *v)
{
    const scr_warning_t *w = &SCR_WARNING[v->warns % SCR_WARNINGS];
    int32_t wide = w->cure == SCR_CURE_COMPUTER ? 200 : 100;
    stage_name(s, 0, 48, w->what, SCR_RED);
    stage_put(s, ITEM_SIGN, 120 - wide / 2, 54, wide, 100, STAGE_ORANGE)->sign = w->cure == SCR_CURE_COMPUTER ? SIGN_COMPUTER : SIGN_POWER;
    stage_name(s, 158, 44, w->step, SCR_INK);
    stage_word(s, 0, 208, 240, 30, "YOU CAN PLAY ON", SCR_FACE_TEXT, 1, SCR_GREEN);
}

static __attribute__((noinline)) void stage_hold(screen_t *s, const screen_view_t *v)
{
    if (v->page == PAGE_PATCH && v->patch && v->patches) { stage_patches(s, v); return; }
    uint16_t ink = STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]];
    const char *state = v->page == PAGE_CHORD && v->touched != SCR_NOBODY && v->touched >= SCR_LOW_KEY && v->chosen ? v->chosen : v->state;
    int off = !state || !*state || (state[0] == 'O' && state[1] == 'F' && state[2] == 'F'), unlike = v->page == PAGE_BIG || v->page == PAGE_LOOPS;
    const char *word = v->page == PAGE_SEQ ? "" : !off ? state : unlike ? SCR_PAGE[v->page].title : "";
    if (v->page == PAGE_LOOPS && v->picks) {
        stage_name(s, 0, 44, state, ink);
        stage_eight(s, v, 46, 34, ink);
        stage_keys(s, v, PAGE_LOOPS, 132, 108, ink);
        return;
    }
    int warns = v->page == PAGE_GLOBE && v->warns;
    if (v->lower) { if (warns && !v->chosen) stage_warned(s, v); else stage_name(s, 0, 44, v->chosen ? v->chosen : word, ink); stage_low(s, v, v->page, STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]]); return; }
    if (v->page == PAGE_PARA) word = "";
    if (warns) { stage_warned(s, v); word = ""; }
    uint32_t faders = warns ? 0u : stage_own_faders(s, v, ink);
    int32_t top = *word || faders || warns ? 42 : 0, room = faders ? __builtin_ctz(faders) * 61 : 240;
    if (*word && room > 60) stage_word(s, 0, 0, room, 40, word, scr_wide_of(SCR_FACE_HERO, word) <= room ? SCR_FACE_HERO : scr_wide_of(SCR_FACE_VALUE, word) <= room ? SCR_FACE_VALUE : SCR_FACE_TEXT, 0, ink);
    if (v->page == PAGE_LOOPS) { stage_eight(s, v, 42, 20, ink); stage_keys(s, v, PAGE_LOOPS, 100, 140, ink); return; }
    if (v->page == PAGE_SCALE || v->page == PAGE_CHORD || v->page == PAGE_PATCH) { stage_eight(s, v, top + 1, top ? 42 : 62, ink); stage_keys(s, v, v->page, 144, 96, ink); return; }
    if (v->page == PAGE_SEQ) { stage_eight(s, v, 1, 62, ink); stage_pads(s, v, 146, 45, 2, 45); return; }
    stage_eight(s, v, top + 2, top ? 90 : 110, STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]]);
}

static void stage_tells(screen_t *s, const screen_view_t *v)
{
    static const char TO[3][8] = {"SMK-420", "MC-420", "KO"};
    uint32_t tells = s->extra->tells;
    if (tells == TELLS_TAP) {
        char tempo[12] = "";
        scr_say_tenths(tempo, sizeof tempo, v->tempo);
        stage_word(s, 0, 20, 240, 120, tempo, SCR_FACE_GIANT, 1, SCR_INK);
        stage_item_t *i = stage_put(s, ITEM_BEATS, 0, 160, 243, 80, STAGE_CREAM);
        i->paper = STAGE_CREAM;
        i->at = (int16_t)(v->beat % SCR_BAR * 240u / SCR_BAR);
        return;
    }
    if (tells == TELLS_KEYS) {
        for (uint32_t part = 0; part < 2u; part++) {
            uint32_t to = (part ? v->keys_to : v->low_to) % 3u;
            stage_put(s, ITEM_BOX, part ? 82 : 0, 30, part ? 158 : 80, 180, SCR_SIDE_INK[to]);
            stage_word(s, part ? 82 : 0, 30, part ? 158 : 80, 90, TO[to], part || to == SCR_TO_KO ? SCR_FACE_VALUE : SCR_FACE_LABEL, 1, SCR_GROUND);
            for (uint32_t k = 0; k < (part ? 7u : 3u); k++) stage_put(s, ITEM_BOX, (part ? 90 : 7) + (int32_t)k * (part ? 21 : 23), 122, part ? 18 : 20, 80, SCR_GROUND);
        }
        return;
    }
    if (tells == TELLS_FLAT) {
        stage_item_t *i = stage_put(s, ITEM_SIGN, 0, 6, 240, 160, STAGE_BLUE);
        i->sign = SIGN_FLAT;
        stage_word(s, 0, 176, 240, 60, "FLAT", SCR_FACE_HERO, 1, SCR_INK);
        return;
    }
    uint32_t page = tells == TELLS_CLEAN ? PAGE_FX : PAGE_BIG;
    uint16_t ink = tells == TELLS_CLEAN ? STAGE_VIOLET : STAGE_CREAM;
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
        uint32_t job = MAP[page][v->side][c];
        if (!job) continue;
        stage_item_t *i = stage_put(s, ITEM_SIGN, (int32_t)c * 27, 4 + (int32_t)(c & 1u) * 90, 48, 78, ink);
        i->sign = STAGE_SIGN_OF[job];
        i->v = (int16_t)(job == J_GATE_PUMP ? 0 : stage_v(job_base(job)));
    }
    stage_word(s, 0, 184, 240, 56, SCR_TELLS_WORD[tells], SCR_FACE_HERO, 1, ink);
}

static int stage_returns(const screen_t *s, const screen_view_t *v, uint32_t c) { return s->extra && s->extra->returns >> c & 1u && !(v->missing >> c & 1u); }

static void stage_glides(screen_t *s)
{
    stage_item_t *i = &s->item[s->items++];
    *i = s->moved;
    i->v = (int16_t)(s->last + (s->home - s->last) * s->glides / STAGE_GLIDE_STEPS);
    int16_t now = i->v;
    i = stage_put(s, ITEM_BACK, 0, 210, 240, 30, s->moved.ink);
    i->v = now;
    i->rest = s->home;
}

static void stage_moved(screen_t *s, const screen_view_t *v)
{
    uint32_t c = v->touched, job = scr_job(v, c), shows = scr_shows(v, job), own = stage_pad_held(s) && c < CONTROL_KNOBS, lanes = s->extra ? s->extra->lanes : LANE_NONE;
    uint16_t ink = v->held && scr_of_hold(v, c) ? STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]] : s->extra && s->extra->loop < 16u ? stage_loop_ink(v->loop[s->extra->loop].sign) : scr_side_ink(v);
    int back = stage_returns(s, v, c);
    int32_t tall = lanes ? 118 : back ? 136 : 154, foot = tall + 8;
    stage_item_t *i = stage_sign(s, v, c, 0, 0, 240, tall, ink);
    if (own) { i->sign = STAGE_OWN[c]; i->v = s->extra->own[c]; i->count = 0; }
    if (stage_returns(s, v, c)) i->rest = (int16_t)stage_v(v->base[c]);
    s->moved = *i;
    if (back && !lanes) {
        stage_item_t *b = stage_put(s, ITEM_BACK, 0, 210, 240, 30, ink);
        b->v = i->v;
        b->rest = i->rest;
    }
    uint32_t meter = job == J_KEYS ? 0u : job == J_LOOPS ? 1u : job == J_DRUMS ? 2u : 3u;
    if (meter < 3u && v->loud[meter] != SCR_NOBODY) { stage_put(s, ITEM_BOX, 0, tall, 240, 8, SCR_SHADE); if (v->loud[meter]) stage_put(s, ITEM_BOX, 0, tall, v->loud[meter] * 240 / 127, 8, SCR_GREEN); }
    char text[16] = "";
    const char *name = own ? scr_name(MAP[PAGE_STRIP][0][c], s->extra->own[c] * 16) : scr_name_at(v, c, v->value[c]);
    int32_t room = lanes ? 32 : back ? 64 : 76, wide = scr_wide_of(SCR_FACE_VALUE, name), under = foot;
    if (own) scr_say_value(text, sizeof text, SCR_JOB[MAP[PAGE_STRIP][0][c]].shows, scr_places(MAP[PAGE_STRIP][0][c]), s->extra->own[c] * 16, 0);
    else scr_say_value(text, sizeof text, shows, scr_places(job), v->value[c], v->missing >> c & 1u ? "-" : v->given[c]);
    int32_t value_wide = scr_wide_of(SCR_FACE_VALUE, text);
    if (lanes) {
        int fits = wide + value_wide <= 218;
        stage_word(s, 4, foot, fits ? wide + 4 : 104, room, name, fits ? SCR_FACE_VALUE : SCR_FACE_TEXT, 0, ink);
        stage_word(s, fits ? 232 - value_wide : 108, foot, fits ? value_wide + 4 : 128, room, text, fits || value_wide <= 126 ? SCR_FACE_VALUE : SCR_FACE_TEXT, 2, SCR_INK);
        stage_lane(s, 164, 76, ink);
        return;
    }
    stage_word(s, 0, under, 240, 30, name, SCR_FACE_VALUE, 1, ink);
    stage_word(s, 0, under + 30, 240, room - 30, text, back ? SCR_FACE_VALUE : SCR_FACE_HERO, 1, SCR_INK);
}


static __attribute__((noinline)) void stage_empties(screen_t *s, const screen_view_t *v)
{
    int done = v->store == SCR_STORE_EMPTIED, nothing = v->store == SCR_STORE_NOTHING || v->store == SCR_STORE_GONE, holds = v->store == SCR_STORE_EMPTYING;
    stage_name(s, 0, 44, SCR_STORE_WORD[v->store % SCR_STORE_STATES], (done || nothing) && v->store != SCR_STORE_GONE ? SCR_INK : SCR_RED);
    stage_put(s, ITEM_FRAME, 0, 88, 240, 96, done || nothing ? SCR_FAINT : SCR_RED)->count = 3;
    if (done || nothing) { stage_name(s, 88, 96, v->store_where, SCR_INK); return; }
    stage_name(s, 44, 42, v->store_where, SCR_INK);
    int32_t left = v->store == SCR_STORE_EMPTY_WRITES ? 0 : 90 - v->progress * 90 / 100;
    if (left) stage_put(s, ITEM_BOX, 3, 181 - left, 234, left, SCR_DARK_RED);
    for (uint32_t n = 0; n < 3u; n++) if (left > 82 - (int32_t)n * 26) stage_word(s, 6, 97 + (int32_t)n * 26, 228, 26, v->store_there[n], SCR_FACE_TEXT, 1, SCR_INK)->paper = SCR_DARK_RED;
    if (v->store != SCR_STORE_EMPTIES && !holds) return;
    if (!holds) { stage_put(s, ITEM_BOX, 0, 190, 118, 50, SCR_INK); stage_word(s, 0, 190, 118, 50, "DROP", SCR_FACE_VALUE, 1, SCR_GROUND); }
    stage_put(s, ITEM_BOX, 122, 190, 118, 50, SCR_RED);
    stage_word(s, 122, 190, 118, 50, "HOLD", SCR_FACE_VALUE, 1, SCR_INK);
}

static __attribute__((noinline)) void stage_store(screen_t *s, const screen_view_t *v)
{
    if (v->store >= SCR_STORE_EMPTIES) { stage_empties(s, v); return; }
    int offers = v->store == SCR_STORE_EMPTY_PLACE || v->store == SCR_STORE_REPLACES, replaces = v->store == SCR_STORE_REPLACES;
    stage_word(s, 4, 0, 232, 34, SCR_STORE_WORD[v->store % SCR_STORE_STATES], SCR_FACE_VALUE, 0, v->store == SCR_STORE_FAILED ? SCR_RED : SCR_INK);
    if (v->store == SCR_STORE_OPENING) { stage_put(s, ITEM_BOX, 0, 80, 240, 60, SCR_SHADE); if (v->progress) stage_put(s, ITEM_BOX, 0, 80, v->progress * 240 / 100, 60, SCR_INK); return; }
    if (v->store == SCR_STORE_NO_ROOM) {
        int32_t over = v->too_big ? v->too_big * 230 / 100 : 40;
        char much[16] = "";
        if (over < 12) over = 12;
        stage_put(s, ITEM_BOX, 5, 60, 230 - over, 80, SCR_FAINT);
        stage_put(s, ITEM_BOX, 235 - over, 60, over, 80, SCR_RED);
        stage_put(s, ITEM_FRAME, 0, 50, 235 - over, 100, SCR_INK)->count = 4;
        if (v->too_big && v->fewer) { scr_say_number(much, sizeof much, v->too_big); scr_say(much, sizeof much, "% LESS"); }
        stage_name(s, 154, 42, much, SCR_RED);
        stage_name(s, 198, 42, v->fewer ? "FEWER LOOPS" : "EMPTY A PLACE", SCR_INK);
        return;
    }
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
    if (v->touched < CONTROL_COUNT && !(v->touched < CONTROL_KNOBS && s->extra && s->extra->automation == AUTOMATION_HELD && s->extra->loop < 16u) && !(v->touched == K1 && v->page == PAGE_PATCH && v->patches)) return STAGE_MOVED;
    if (s->glides) return STAGE_GLIDES;
    if (s->extra && s->extra->tells) return s->extra->tells == TELLS_VOLUMES ? STAGE_LIVE : STAGE_TELLS;
    if (s->extra && s->extra->automation == AUTOMATION_HELD) return s->extra->loop < 16u ? STAGE_SHAPED : v->picks ? STAGE_HOLD : STAGE_SHAPES;
    if (stage_pad_held(s)) return STAGE_LOOP;
    if (s->extra && s->extra->drum_held && !v->held) return STAGE_DRUM;
    if (v->held && v->page != PAGE_FIXED) return STAGE_HOLD;
    if (v->alarm && v->warns && v->notice == SCR_WARNING[v->warns % SCR_WARNINGS].what) return STAGE_WARNS;
    if (v->notice && *v->notice) return STAGE_NOTICE;
    if (scr_takes(v)) return STAGE_TAKE;
    return STAGE_REST;
}

#include "stage_draw.h"
