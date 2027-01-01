/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "screen.h"
#include "words.h"

enum { STAGE_ITEMS = 48, STAGE_ROWS = 10, STAGE_COLUMNS = 30, STAGE_BAND = 24, STAGE_COLUMN = 8, STAGE_WIDE = 15, STAGE_FULL = 0x3FFFFFFF };
enum { STAGE_ONE = 1024, STAGE_HEAD = 30, STAGE_ROW = 17, STAGE_SAID = 24, STAGE_MARK = 2, STAGE_GAP = 6, STAGE_SECOND = 118, STAGE_ESSENTIALS_END = 11, STAGE_LINE = 16, STAGE_APART = 12, STAGE_TOP_C = 88 };
enum { STAGE_REST, STAGE_TAKE, STAGE_HOLD, STAGE_LOOP, STAGE_MOVED, STAGE_SHAPED, STAGE_LIVE, STAGE_STORE, STAGE_ERASE, STAGE_NOTICE, STAGE_DRUM, STAGE_TELLS, STAGE_WARNS, STAGE_UNDO, STAGE_KEPT, STAGE_SCENES };
enum { PAD_RUNS, PAD_STILL, PAD_TAKES };
enum { ITEM_BOX, ITEM_TEXT, ITEM_PAD, ITEM_BEATS, ITEM_LANE, ITEM_BACK };

typedef struct {
    uint8_t kind, x, y, w, h, sign, style, align, lit, count;
    uint16_t ink, paper;
    int16_t v, rest, at;
    uint32_t extra;
    char text[STAGE_SAID];
} __attribute__((aligned(4))) stage_item_t;
_Static_assert(sizeof(stage_item_t) == 48, "items are compared by their bytes");

typedef struct { uint32_t print; int16_t at; uint8_t x, y, w, h, kind; } stage_known_t;

typedef struct {
    uint32_t seen, scene, dirty[STAGE_ROWS], glass[STAGE_ROWS][STAGE_COLUMNS];
    stage_item_t item[STAGE_ITEMS];
    stage_known_t known[STAGE_ITEMS];
    uint8_t items, many, row;
    const screen_extra_t *extra;
    const uint8_t (*notes)[SCREEN_PARTS];
} screen_t;

#define STAGE_VIOLET SCR_RGB(178, 112, 255)
#define STAGE_SWEET SCR_RGB(88, 214, 96)
#define STAGE_TEAL SCR_RGB(64, 220, 190)
#define STAGE_PINK SCR_RGB(255, 96, 180)
#define STAGE_ORANGE SCR_RGB(255, 168, 56)
#define STAGE_BLUE SCR_RGB(84, 164, 255)
#define STAGE_SKY SCR_RGB(120, 220, 255)
#define STAGE_CREAM SCR_RGB(255, 236, 190)

static const uint16_t STAGE_DOOR_INK[18] = {STAGE_CREAM, STAGE_BLUE, SCR_INK, SCR_INK, SCR_FAINT, SCR_FAINT, STAGE_SKY, STAGE_SKY, STAGE_PINK, STAGE_PINK, STAGE_CREAM, STAGE_BLUE, STAGE_ORANGE, STAGE_ORANGE, STAGE_VIOLET, STAGE_TEAL, SCR_GREEN, SCR_RED};
static const uint8_t STAGE_BUTTON_OF[PAGE_COUNT] = {[PAGE_BIG] = KNOB_BANK, [PAGE_LOOPS] = FADER_BANK, [PAGE_PATCH] = PATCH, [PAGE_PARA] = PARA, [PAGE_FX] = FX, [PAGE_SEQ] = SEQ, [PAGE_ARP] = ARP, [PAGE_REPEAT] = NOTE_REPEAT, [PAGE_SCALE] = SCALE, [PAGE_CHORD] = CHORD, [PAGE_GLOBE] = GLOBE, [PAGE_STRIP] = FADER_BANK, [PAGE_SHAPES] = FADER_BANK};

static uint16_t stage_loop_ink(char sign)
{
    static const struct { char sign; uint16_t ink; } INKS[7] = {{'D', SCR_RGB(255, 236, 224)}, {'B', SCR_RGB(84, 140, 255)}, {'L', SCR_RGB(255, 88, 176)}, {'S', SCR_RGB(64, 224, 240)}, {'P', SCR_RGB(178, 112, 255)}, {'K', SCR_RGB(84, 140, 255)}, {'I', SCR_RGB(255, 88, 176)}};
    uint32_t i = 0;
    while (i < 6u && INKS[i].sign != sign) i++;
    return INKS[i].ink;
}

static uint16_t stage_dim(uint16_t ink, uint32_t of32) { return scr_mixed(0, ink, of32); }

static int32_t stage_v(int32_t value) { return value * STAGE_ONE / VALUE_TOP; }

static stage_item_t *stage_put(screen_t *s, uint32_t kind, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    stage_item_t *i = &s->item[s->items < STAGE_ITEMS ? s->items++ : STAGE_ITEMS - 1u];
    *i = (stage_item_t){.kind = (uint8_t)kind, .x = (uint8_t)x, .y = (uint8_t)y, .w = (uint8_t)w, .h = (uint8_t)h, .ink = ink, .rest = -1};
    return i;
}

#ifndef STAGE_CUT
#define STAGE_CUT(text)
#endif

static stage_item_t *stage_word(screen_t *s, int32_t x, int32_t y, int32_t w, int32_t h, const char *text, uint32_t style, uint32_t align, uint16_t ink)
{
    stage_item_t *i = stage_put(s, ITEM_TEXT, x, y, w, h, ink);
    while (style && scr_wide_of(style, text) > w - (align == 2 ? 2 : 0)) style--;
    i->style = (uint8_t)style;
    i->align = (uint8_t)align;
    scr_say(i->text, sizeof i->text, text);
    for (uint32_t n = 0; n < sizeof i->text; n++) if (!text[n]) return i;
    STAGE_CUT(text);
    return i;
}

typedef struct { char text[STAGE_SAID + 8]; } stage_said_t;
static const char *stage_join(stage_said_t *to, const char *a, const char *b, const char *c)
{
    to->text[0] = 0;
    scr_say(to->text, sizeof to->text, a);
    scr_say(to->text, sizeof to->text, b);
    scr_say(to->text, sizeof to->text, c);
    return to->text;
}

static const char *stage_counted(stage_said_t *to, const char *a, int32_t number, const char *c)
{
    char digits[12] = "";
    scr_say_number(digits, sizeof digits, number);
    return stage_join(to, a, digits, c);
}

static int32_t stage_top(uint32_t row) { return STAGE_HEAD + 2 + (int32_t)row * STAGE_ROW; }

static stage_item_t *stage_row(screen_t *s, uint32_t row, const char *text, uint16_t ink)
{
    return stage_word(s, 2, stage_top(row), 236, STAGE_ROW, text, SCR_FACE_TEXT, 0, ink);
}

static stage_item_t *stage_half(screen_t *s, uint32_t row, uint32_t side, const char *text, uint16_t ink)
{
    return stage_word(s, side ? 118 : 1, stage_top(row), side ? 122 : 117, STAGE_ROW, text, SCR_FACE_TEXT, 0, ink);
}

static void stage_head(screen_t *s, const char *title, uint16_t paper, const char *first, const char *second)
{
    stage_put(s, ITEM_BOX, 0, 0, 240, STAGE_HEAD, paper);
    int32_t side = 0;
    if (first) { int32_t a = scr_wide_of(SCR_FACE_TEXT, first), b = second ? scr_wide_of(SCR_FACE_TEXT, second) : 0; side = (a > b ? a : b) + 6; }
    int32_t room = 232 - side;
    stage_word(s, 4, 0, room, STAGE_HEAD, title, scr_wide_of(SCR_FACE_HERO, title) <= room && !side ? SCR_FACE_HERO : SCR_FACE_VALUE, 0, SCR_GROUND);
    if (!first) return;
    stage_word(s, 236 - side, 0, side, second ? STAGE_HEAD / 2 : STAGE_HEAD, first, SCR_FACE_TEXT, 2, SCR_GROUND);
    if (second) stage_word(s, 236 - side, STAGE_HEAD / 2, side, STAGE_HEAD / 2, second, SCR_FACE_TEXT, 2, SCR_GROUND);
}

static int stage_pad_held(const screen_t *s) { return s->extra && s->extra->pad_held && s->extra->loop < 16u && s->extra->automation != AUTOMATION_HELD; }
static int stage_returns(const screen_t *s, const screen_view_t *v, uint32_t c) { return s->extra && s->extra->returns >> c & 1u && !(v->missing >> c & 1u); }

static const char STAGE_IDLE[] = "NOT USED";

static const char *stage_control_word(const screen_t *s, const screen_view_t *v, uint32_t c)
{
    if (stage_pad_held(s) && c < CONTROL_KNOBS) return s->extra->own_works >> c & 1u ? stage_job_word(MAP[PAGE_STRIP][0][c]) : STAGE_IDLE;
    uint32_t job = scr_job(v, c);
    if (v->missing >> c & 1u || !job) return STAGE_IDLE;
    return job >= J_LEVEL_1 && job <= J_LEVEL_4 ? scr_name_at(v, c, VALUE_MIDDLE) : stage_job_word(job);
}

static const char *stage_control(const screen_t *s, const screen_view_t *v, uint32_t c, stage_said_t *to)
{
    stage_said_t number;
    stage_counted(&number, c < CONTROL_KNOBS ? "" : "F", (int32_t)(c < CONTROL_KNOBS ? c : c - F1) + 1, " ");
    return stage_join(to, number.text, stage_control_word(s, v, c), "");
}

static uint16_t stage_kept_ink(const screen_view_t *v, uint32_t n)
{
    uint8_t sign = v->kept_sign[n];
    return sign == 'A' ? STAGE_TEAL : sign == 'M' ? SCR_SIDE_INK[SCR_TO_MC420] : sign == 'O' ? stage_loop_ink(v->loop[v->kept_of[n] & 15u].sign) : stage_loop_ink(sign == 'K' ? 'D' : (char)sign);
}

static const char *stage_kept_owner(const screen_view_t *v, uint32_t n, stage_said_t *to)
{
    switch (v->kept_sign[n]) {
    case 'B': return "BASS";
    case 'L': return "LEAD";
    case 'S': return "STAB";
    case 'P': return "PAD";
    case 'D': return "DRUMS";
    case 'M': return "MC-420";
    case 'O': return stage_counted(to, "LOOP ", v->kept_of[n] + 1, "");
    case 'K': return v->drum && v->kept_of[n] < 12u && v->drum[v->kept_of[n]].name[0] ? v->drum[v->kept_of[n]].name : stage_counted(to, "DRUM ", v->kept_of[n] + 1, "");
    default: return "ALL";
    }
}

static uint16_t stage_control_ink(const screen_t *s, const screen_view_t *v, uint32_t c)
{
    if (scr_kept(v, c)) return stage_kept_ink(v, c - K5);
    if (stage_returns(s, v, c) || stage_control_word(s, v, c) == STAGE_IDLE) return SCR_FAINT;
    return c < CONTROL_KNOBS ? SCR_INK : STAGE_SKY;
}

static const char *stage_closed(const char *text, stage_said_t *to)
{
    if (text[0] < '1' || text[0] > '8' || text[1] != ' ') return text;
    const char number[2] = {text[0], 0};
    return stage_join(to, number, text + 2, "");
}

static void stage_pair(screen_t *s, uint32_t row, const char *left, uint16_t left_ink, const char *right, uint16_t right_ink)
{
    stage_said_t close[2];
    if (scr_wide_of(SCR_FACE_TEXT, left) + scr_wide_of(SCR_FACE_TEXT, right) + STAGE_GAP > 239) { left = stage_closed(left, &close[0]); right = stage_closed(right, &close[1]); }
    int32_t a = scr_wide_of(SCR_FACE_TEXT, left), b = scr_wide_of(SCR_FACE_TEXT, right), at = a + 1 + STAGE_GAP;
    at = at < STAGE_SECOND ? STAGE_SECOND : at;
    at = at > 240 - b ? 240 - b : at;
    stage_word(s, 1, stage_top(row), at - 1, STAGE_ROW, left, SCR_FACE_TEXT, 0, left_ink);
    stage_word(s, at, stage_top(row), 240 - at, STAGE_ROW, right, SCR_FACE_TEXT, 0, right_ink);
}

static void stage_controls(screen_t *s, const screen_view_t *v, uint32_t row, uint32_t left, uint32_t right)
{
    stage_said_t a, b;
    stage_pair(s, row, stage_control(s, v, left, &a), stage_control_ink(s, v, left), stage_control(s, v, right, &b), stage_control_ink(s, v, right));
}

static void stage_knobs(screen_t *s, const screen_view_t *v, uint32_t row)
{
    for (uint32_t n = 0; n < 4u; n++) stage_controls(s, v, row + n, n, n + 4u);
}

static uint32_t stage_faders(screen_t *s, const screen_view_t *v, uint32_t row)
{
    stage_said_t said;
    uint32_t back = 0;
    for (uint32_t f = 0; f < CONTROL_FADERS; f++) back |= (uint32_t)stage_returns(s, v, F1 + f) << f;
    if (back == 15u) { stage_row(s, row, "F1-F4: AS NORMAL", SCR_FAINT); return 1; }
    if (back == 7u) {
        stage_word(s, 2, stage_top(row), 134, STAGE_ROW, "F1-3: NORMAL", SCR_FACE_TEXT, 0, SCR_FAINT);
        stage_word(s, 138, stage_top(row), 102, STAGE_ROW, stage_control(s, v, F4, &said), SCR_FACE_TEXT, 0, stage_control_ink(s, v, F4));
        return 1;
    }
    for (uint32_t f = 0; f < CONTROL_FADERS; f += 2u) stage_controls(s, v, row + f / 2u, F1 + f, F1 + f + 1u);
    return 2;
}

static void stage_choice(screen_t *s, uint32_t row, uint32_t side, const char *text, int lit, uint16_t ink, int32_t room)
{
    if (lit) stage_put(s, ITEM_BOX, side ? 116 : 0, stage_top(row), side ? 124 : room, STAGE_ROW, ink)->lit = 1;
    stage_word(s, side ? 118 : 1, stage_top(row), side ? 122 : room - 1, STAGE_ROW, text, SCR_FACE_TEXT, 0, lit ? SCR_GROUND : ink);
}

static void stage_keys(screen_t *s, const screen_view_t *v, uint32_t page, uint32_t row, uint16_t ink)
{
    for (uint32_t k = 0; k < 12u; k++) {
        const char *word = STAGE_KEY_WORD[page][k];
        int lit = v->choices >> k & 1u;
        for (uint32_t mode = 0; mode < SCR_MODES && page == PAGE_GLOBE; mode++) if (SCR_MODE_KEY[mode] == k && scr_mode_on(v, mode)) lit = 1;
        if (page == PAGE_GLOBE && k == 1u && scr_mode_on(v, SCR_MODE_LENGTHS)) word = "C# EVEN BAR";
        if (page == PAGE_GLOBE && k == 3u) lit = 0;
        if (page == PAGE_GLOBE && k == 3u && !scr_mode_on(v, SCR_MODE_LOW_KEYS)) word = "D# DRUMS";
        stage_choice(s, row + k % 6u, k / 6u, word, lit, ink, page == PAGE_GLOBE && k == 5u ? STAGE_TOP_C - 2 : 118);
    }
}

static void stage_fx_keys(screen_t *s, const screen_view_t *v, uint32_t row, uint16_t ink)
{
    for (uint32_t n = 0; n < STAGE_FX_WORDS; n++) {
        const stage_fx_t *fx = &STAGE_FX[n];
        int lit = (v->choices & fx->keys) != 0u;
        if (fx->side != STAGE_ACROSS) { stage_choice(s, row + fx->row, fx->side, fx->text, lit, ink, 118); continue; }
        if (lit) stage_put(s, ITEM_BOX, 0, stage_top(row + fx->row), 240, STAGE_ROW, ink)->lit = 1;
        stage_row(s, row + fx->row, fx->text, lit ? SCR_GROUND : ink);
    }
}

static uint32_t stage_loop_rows(const screen_view_t *v)
{
    uint32_t two = v->next_free >= 8u && v->next_free < 16u;
    for (uint32_t i = 8; i < 16u; i++) two |= v->loop[i].state != SCR_EMPTY;
    return two ? 2u : 1u;
}

static void stage_pads(screen_t *s, const screen_view_t *v, int32_t y, int32_t h, uint32_t rows)
{
    int32_t high = rows == 2u ? (h - 2) / 2 : h;
    for (uint32_t pad = 0; pad < rows * 8u; pad++) {
        const scr_loop_t *l = &v->loop[pad];
        stage_item_t *i = stage_put(s, ITEM_PAD, (int32_t)(pad % 8u) * 30, y + (pad < 8u ? 0 : high + 2), 28, high, SCR_SHADE);
        if (l->state == SCR_EMPTY) continue;
        uint32_t state = l->coming != l->state && scr_blink(v) ? l->coming : l->state, bars = l->length / SCR_BAR;
        uint16_t ink = stage_loop_ink(l->sign);
        i->lit = 1;
        i->sign = (uint8_t)pad;
        i->style = state == SCR_MUTED ? PAD_STILL : state == SCR_RECORDS ? PAD_TAKES : PAD_RUNS;
        i->ink = state == SCR_MUTED ? stage_dim(ink, 12) : ink;
        i->paper = state == SCR_RECORDS ? SCR_RED : stage_dim(ink, state == SCR_MUTED ? 3 : 6);
        i->count = (uint8_t)(bars > 1u && bars <= 16u && (uint32_t)high / bars > 3u ? bars : 0u);
        i->rest = (int16_t)high;
        i->v = (int16_t)(l->length ? SCREEN_PARTS / 4u * (l->length > 16u * SCR_BEAT ? 4u : l->length > 8u * SCR_BEAT ? 2u : 1u) : 0u);
        i->extra = v->shapes ? v->shapes[pad] : 0;
        if (l->length && state != SCR_RECORDS) i->at = (int16_t)(2 + (int32_t)((v->beat - l->start) % l->length * (uint32_t)(high - 5) / l->length));
        if (v->erases == pad || v->erases == 16u) { i->ink = SCR_RED; i->paper = SCR_GROUND; i->count = 0; i->style = PAD_TAKES; i->at = 0; i->rest = (int16_t)(high - v->progress * high / 100); }
    }
}

static void stage_beats(screen_t *s, const screen_view_t *v, int32_t y, int32_t h)
{
    stage_item_t *i = stage_put(s, ITEM_BEATS, 0, y, 243, h, v->runs ? SCR_INK : SCR_FAINT);
    i->paper = v->runs ? STAGE_CREAM : SCR_FAINT;
    i->at = (int16_t)(v->beat % SCR_BAR * 240u / SCR_BAR);
}


static int stage_no_loops(const screen_view_t *v)
{
    for (uint32_t i = 0; i < 16u; i++) if (v->loop[i].state != SCR_EMPTY) return 0;
    return 1;
}

static const char *stage_to(const screen_view_t *v, uint32_t to) { return to == SCR_TO_KO ? "KO" : to == SCR_TO_MC420 ? "MC-420" : v->family ? v->family : "SYNTH"; }

static int stage_takes(const char **from, const char *word)
{
    const char *at = *from;
    while (*word && *at == *word) at++, word++;
    if (*word) return 0;
    while (*at == ' ') at++;
    *from = at;
    return 1;
}

static const char STAGE_KEY_NOTE[10][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A"};

static const char *stage_plain(const char *said)
{
    static const struct { const char *said, *plain; } PLAIN[] = {{"KEPT", "SAVED"}, {"CALLED", "RECALLED"}, {" ", "SCALE:"}, {"NO WATCHDOG", "NO SAFETY TIMER"}, {"PADS UNEVEN", "PADS NOT EVEN"}, {"BACK", "RESTORED"}, {"PHRASE", "TUNE SAVED:"}, {"NO PHRASE", "NO TUNE PLAYED"}, {"DRUM <", "DRUM IS NOW"}, {"PADS", "PADS PLAY"}, {"FULL", "NO ROOM LEFT"}, {"DROPPED", "NOT SAVED"}, {"SOUND GONE", "NO SOUND:"}, {"ALONE", "NO MC-420"}, {"SMK IN TAKE", "SMK SOUND IN TAKE"}, {"NOTHING", "NOTHING THERE"}, {"LATCHED", "STAYS ON"}, {"THROWN", "THROWN AWAY"}, {"PLAIN TAKE", "PLAIN RECORDING"}, {"RESAMPLE", "RESAMPLE ON"}, {"STAYS FLAT", "NOTHING MOVES:"}};
    for (uint32_t n = 0; n < sizeof PLAIN / sizeof *PLAIN; n++) {
        uint32_t k = 0;
        while (said[k] && said[k] == PLAIN[n].said[k]) k++;
        if (said[k] == PLAIN[n].said[k]) return PLAIN[n].plain;
    }
    return said;
}

static const char *stage_notice(const screen_view_t *v, stage_said_t *to)
{
    const char *said = stage_plain(v->notice), *value = v->notice_value ? v->notice_value : "";
    uint32_t key = 0;
    if (value[0] == 'A') for (const char *digit = value + 1; *digit >= '0' && *digit <= '9'; digit++) key = key * 10u + (uint32_t)(*digit - '0');
    if (!key || key > 10u) return stage_join(to, said, *value ? " " : "", value);
    said = v->notice[0] == 'K' ? "SAVED ON KEY " : v->notice[0] == 'C' ? "RECALLED KEY " : "EMPTIED KEY ";
    return stage_join(to, said, STAGE_KEY_NOTE[key - 1u], "");
}

static void stage_strip(screen_t *s, const screen_view_t *v)
{
    stage_pads(s, v, 202, 30, stage_loop_rows(v));
    stage_beats(s, v, 234, 6);
}

static int stage_keeps(const screen_view_t *v);
static uint32_t stage_rest_controls(screen_t *s, const screen_view_t *v)
{
    stage_row(s, 0, stage_keeps(v) ? "YOUR KNOBS IN COLOR:" : "KNOBS 1 TO 8:", stage_keeps(v) ? STAGE_TEAL : SCR_FAINT);
    stage_knobs(s, v, 1);
    stage_row(s, 5, "FADERS F1 TO F4:", STAGE_SKY);
    return 6u + stage_faders(s, v, 6);
}

static void stage_essential(screen_t *s, uint32_t *row, const char *text, uint16_t ink)
{
    if (*row < STAGE_ESSENTIALS_END) stage_row(s, (*row)++, text, ink);
}

static const char *stage_seq_tap(const screen_view_t *v)
{
    uint32_t sounding = 0, muted = 0;
    for (uint32_t i = 0; i < 16u; i++) {
        sounding += v->loop[i].state == SCR_PLAYS || v->loop[i].state == SCR_RECORDS;
        muted += v->loop[i].state == SCR_MUTED;
    }
    return muted && !sounding ? "SEQ: PLAY THE LOOPS" : "SEQ: STOP THE LOOPS";
}

static int stage_keeps(const screen_view_t *v) { return v->kept[0] || v->kept[1] || v->kept[2] || v->kept[3]; }

static void stage_rest_needs(screen_t *s, const screen_view_t *v, uint32_t row)
{
    const char *flags = v->flags ? v->flags : "";
    (void)stage_takes(&flags, "LIVE ");
    int arp = stage_takes(&flags, "ARP "), chord = stage_takes(&flags, "CHORD "), out = v->keys_to == SCR_TO_KO || v->low_to == SCR_TO_KO, linked = v->link == SCR_LINK_THERE, loops = !stage_no_loops(v);
    if (v->octave) stage_essential(s, &row, "HOLD BOTH OCTAVE: SAVE", STAGE_CREAM);
    if (s->extra && s->extra->automation == AUTOMATION_LIVE) stage_essential(s, &row, "TAP FADER BANK: FX OFF", STAGE_ORANGE);
    if (v->station) stage_essential(s, &row, "TAP PARA: NORMAL KNOBS", STAGE_PINK);
    if (out) stage_essential(s, &row, "TAP >: KEYS COME BACK", scr_side_ink(v));
    if (v->keys_to == SCR_TO_KO || (v->keys_to == SCR_TO_MC420 && !v->side)) stage_essential(s, &row, v->keys_to == SCR_TO_KO ? "KEYS PLAY THE KO" : "KEYS PLAY THE MC-420", scr_side_ink(v));
    if (v->modes[SCR_MODE_LOW_KEYS] && v->modes[SCR_MODE_LOW_KEYS][0] == 'D') {
        stage_said_t drums;
        stage_essential(s, &row, stage_join(&drums, "LOW 12 KEYS: ", v->low_to == SCR_TO_SMK ? "DRUMS" : v->low_to == SCR_TO_KO ? "KO DRUMS" : "MC DRUMS", ""), SCR_INK);
    }
    if (arp || chord) stage_essential(s, &row, arp && chord ? "ARPEGGIO AND CHORD ON" : arp ? "ARPEGGIO ON" : "CHORD ON", STAGE_CREAM);
    if (linked && v->side) stage_essential(s, &row, "TAP OR HOLD BT: SYNTH", scr_side_ink(v));
    stage_essential(s, &row, loops ? "PAD: RECORD OR MUTE" : "PAD: RECORD A LOOP", STAGE_CREAM);
    if (linked && !v->side) stage_essential(s, &row, "TAP OR HOLD BT: MC-420", SCR_INK);
    stage_essential(s, &row, loops ? stage_seq_tap(v) : "PATCH: NEXT SOUND", STAGE_CREAM);
    stage_essential(s, &row, "<: UNDO LAST CHANGE", SCR_INK);
    if (loops) stage_essential(s, &row, "PATCH: NEXT SOUND", STAGE_CREAM);
}

static void stage_rest(screen_t *s, const screen_view_t *v, uint32_t scene)
{
    stage_said_t tempo, now = {""};
    if (scene == STAGE_NOTICE) {
        stage_said_t whole;
        stage_head(s, stage_notice(v, &whole), v->alarm ? SCR_RED : SCR_INK, 0, 0);
    } else {
        const char *name = v->limits ? "TOO LOUD" : v->sound && *v->sound ? v->sound : v->side ? "MC-420" : "";
        tempo.text[0] = 0;
        if (v->link == SCR_LINK_LOST) scr_say(tempo.text, sizeof tempo.text, "NO LINK"); else scr_say_tenths(tempo.text, sizeof tempo.text, v->tempo);
        const char *flags = v->flags ? v->flags : "";
        int live = stage_takes(&flags, "LIVE ");
        (void)stage_takes(&flags, "ARP ");
        (void)stage_takes(&flags, "CHORD ");
        if (v->keys_to == SCR_TO_KO || v->low_to == SCR_TO_KO) flags = "";
        stage_join(&now, live ? "LIVE " : "", flags, "");
        int32_t a = scr_wide_of(SCR_FACE_TEXT, tempo.text), b = *now.text ? scr_wide_of(SCR_FACE_TEXT, now.text) : 0, side = a > b ? a : b;
        int over = scr_wide_of(SCR_FACE_TEXT, name) > 230 - side;
        int32_t beside = over ? a : side;
        stage_word(s, 2, 0, 230 - beside, over ? STAGE_HEAD / 2 : STAGE_HEAD, name, over ? SCR_FACE_TEXT : SCR_FACE_VALUE, 0, v->limits ? SCR_RED : scr_side_ink(v));
        stage_word(s, 238 - beside, 0, beside + 2, *now.text ? STAGE_HEAD / 2 : STAGE_HEAD, tempo.text, SCR_FACE_TEXT, 2, v->link == SCR_LINK_LOST ? SCR_RED : SCR_INK);
        if (*now.text) stage_word(s, 238 - side, STAGE_HEAD / 2, side + 2, STAGE_HEAD / 2, now.text, SCR_FACE_TEXT, 2, STAGE_CREAM);
    }
    stage_rest_needs(s, v, stage_rest_controls(s, v));
    stage_row(s, 11, "HOLD A BUTTON: HELP", STAGE_SKY);
}

static void stage_take(screen_t *s, const screen_view_t *v)
{
    stage_said_t said;
    char taken[12] = "";
    int ends = v->loop[v->take].coming == SCR_PLAYS;
    scr_say_taken(v, taken, sizeof taken);
    stage_head(s, stage_counted(&said, ends ? "PLAYS LOOP " : "REC LOOP ", v->take + 1, ""), ends ? SCR_GREEN : SCR_RED, 0, 0);
    stage_word(s, 0, 34, 240, 96, taken, SCR_FACE_HUGE, 1, SCR_INK);
    stage_row(s, 6, stage_counted(&said, "TAP PAD ", v->take + 1, ": PLAY IT"), SCR_INK);
    stage_row(s, 7, "SEQ REC: FINISH IT", SCR_INK);
    stage_row(s, 8, "<: THROW IT AWAY", SCR_INK);
    stage_strip(s, v);
}

static void stage_lane(screen_t *s, int32_t y, int32_t h, uint16_t ink)
{
    stage_item_t *i = stage_put(s, ITEM_LANE, 0, y, 240, h, ink);
    i->extra = scr_summed(s->extra->lane_from * 64u + s->extra->lane_written, s->extra->lane, SCREEN_LANE / 2u);
    i->at = s->extra->lane_at;
}

static void stage_loop(screen_t *s, const screen_view_t *v)
{
    stage_said_t said;
    uint32_t loop = s->extra->loop;
    uint16_t ink = stage_loop_ink(v->loop[loop].sign);
    stage_head(s, stage_counted(&said, "PAD ", (int32_t)loop + 1, " HELD"), ink, 0, 0);
    stage_knobs(s, v, 0);
    uint32_t row = 4u + stage_faders(s, v, 4);
    stage_row(s, row, "KEEP HOLDING: ERASE", SCR_INK);
    stage_row(s, row + 1u, "TURN A KNOB: NOT ERASED", SCR_INK);
    if (s->extra->lanes) stage_lane(s, 176, 62, ink);
}

static void stage_shaped(screen_t *s, const screen_view_t *v, uint32_t scene)
{
    const screen_extra_t *e = s->extra;
    uint32_t which = scene == STAGE_LIVE ? 16u : e->loop & 15u;
    stage_said_t said;
    uint16_t ink = scene == STAGE_LIVE ? e->automation == AUTOMATION_LIVE ? STAGE_ORANGE : SCR_FAINT : stage_loop_ink(v->loop[which].sign);
    if (scene == STAGE_LIVE) stage_head(s, e->automation == AUTOMATION_LIVE ? "VOLUME FX ON" : "VOLUME FX OFF", ink, 0, 0);
    else stage_head(s, stage_counted(&said, "LOOP ", (int32_t)which + 1, " VOLUME"), ink, 0, 0);
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
        stage_said_t number;
        stage_counted(&number, "", (int32_t)c + 1, " ");
        stage_half(s, c % 4u, c / 4u, stage_join(&said, number.text, stage_job_word(J_PUMP + c), ""), e->volumes[which][c] >= 8 ? ink : SCR_INK);
    }
    if (scene == STAGE_LIVE) {
        stage_row(s, 5, "KNOBS: ON YOUR PLAYING", SCR_INK);
        stage_row(s, 6, "TAP FADER BANK: OFF", SCR_INK);
        return;
    }
    (void)stage_faders(s, v, 4);
    stage_row(s, 7, "TURN: THIS LOOP ONLY", SCR_INK);
    stage_row(s, 8, "+ KNOB BANK AND TURN:", SCR_INK);
    stage_row(s, 9, "ONE VALUE FOR THE LOOP", SCR_INK);
}

static uint32_t stage_of_pad(screen_t *s, const screen_view_t *v, int32_t line)
{
    uint32_t row = 0;
    for (uint32_t n = 0; n < 4u; row++) {
        int32_t wide[2] = {scr_wide_of(SCR_FACE_TEXT, v->of_pad[n]) + 2, n < 3u ? scr_wide_of(SCR_FACE_TEXT, v->of_pad[n + 1u]) + 2 : 240};
        uint32_t two = wide[0] + wide[1] <= 240;
        for (uint32_t side = 0; side < 2u && wide[0] + wide[1] <= 236; side++) wide[side] += 2;
        for (uint32_t side = 0; side <= two; side++, n++) {
            int32_t x = side ? 240 - wide[1] : 0, y = STAGE_HEAD + line * (int32_t)row;
            int lit = n == v->version;
            if (lit) stage_put(s, ITEM_BOX, x, y, wide[side], line, SCR_INK)->lit = 1;
            stage_word(s, x, y, wide[side], line, v->of_pad[n], SCR_FACE_TEXT, 1, lit ? SCR_GROUND : STAGE_TEAL);
        }
    }
    return row;
}

static void stage_patches(screen_t *s, const screen_view_t *v)
{
    int others = v->of_pad && v->version;
    stage_put(s, ITEM_BOX, 0, 0, 240, STAGE_HEAD, STAGE_ORANGE);
    stage_word(s, 4, 0, 76, STAGE_HEAD / 2, v->family_name ? v->family_name : "SOUNDS", SCR_FACE_TEXT, 0, SCR_GROUND);
    stage_word(s, 4, STAGE_HEAD / 2, v->side ? 136 : others ? 100 : 124, STAGE_HEAD / 2, v->side ? "KNOB 1+4: MORE" : others ? "1: MORE" : "KNOB 1: MORE", SCR_FACE_TEXT, 0, SCR_GROUND);
    stage_word(s, 80, 0, 158, STAGE_HEAD / 2, "TAP: NEXT SOUND", SCR_FACE_TEXT, 2, SCR_GROUND);
    stage_word(s, others ? 106 : 129, STAGE_HEAD / 2, others ? 132 : 109, STAGE_HEAD / 2, !v->of_pad ? v->side ? "" : "TAP A PAD" : others ? "2+3: ENERGY" : "PAD AGAIN:", SCR_FACE_TEXT, 2, SCR_GROUND);
    int32_t line = v->of_pad ? STAGE_LINE - 1 : STAGE_LINE;
    uint32_t rows = v->of_pad ? stage_of_pad(s, v, line) : 0u, titled = rows < 4u, kept = rows < 3u;
    int32_t top = rows ? STAGE_HEAD + (int32_t)rows * line : stage_top(0);
    if (titled) stage_word(s, 0, top, 112, line, "PADS 1-8", SCR_FACE_TEXT, 2, SCR_FAINT);
    if (titled) stage_word(s, 128, top, 112, line, "PADS 9-16", SCR_FACE_TEXT, 0, SCR_FAINT);
    for (uint32_t row = 0; row < 8u; row++) {
        const char *name[2];
        int32_t wide[2], y = top + line * (int32_t)(row + titled);
        for (uint32_t side = 0; side < 2u; side++) {
            uint32_t p = row + side * 8u;
            name[side] = p < v->patches && v->patch[p].name[0] ? v->patch[p].name : "EMPTY";
            wide[side] = scr_wide_of(SCR_FACE_TEXT, name[side]);
        }
        for (uint32_t side = 0; side < 2u && v->of_pad; side++) if (row + side * 8u == v->patch_now && scr_wide_of(SCR_FACE_TEXT, v->of_pad[v->version & 3u]) + wide[side ^ 1u] <= 236) { name[side] = v->of_pad[v->version & 3u]; wide[side] = scr_wide_of(SCR_FACE_TEXT, name[side]); }
        int32_t apart = 238 - wide[0] - wide[1], at = 112;
        apart = apart > STAGE_APART ? STAGE_APART : apart < 2 ? 2 : apart;
        at = at < wide[0] + 2 ? wide[0] + 2 : at;
        at = at > 240 - apart - wide[1] ? 240 - apart - wide[1] : at;
        for (uint32_t side = 0; side < 2u; side++) {
            uint32_t p = row + side * 8u;
            int32_t x = side ? at + apart : 0, w = side ? 240 - at - apart : at;
            int lit = p == v->patch_now;
            if (lit) stage_put(s, ITEM_BOX, x, y, w, line, SCR_INK)->lit = 1;
            stage_word(s, x, y, w, line, name[side], SCR_FACE_TEXT, side ? 0 : 2, lit ? SCR_GROUND : p < v->patches ? stage_loop_ink((char)v->patch[p].sign) : SCR_FAINT);
        }
    }
    uint32_t many = 0, filled = v->filled & 0x3FFu;
    for (uint32_t k = 0; k < 10u; k++) many += filled >> k & 1u;
    stage_said_t slots = {""};
    scr_say(slots.text, sizeof slots.text, !many ? "NOTHING SAVED YET" : many <= 5u ? "SAVED ON:" : many == 10u ? "ALL KEYS C-A ARE SAVED" : "NOT YET SAVED:");
    for (uint32_t k = 0; k < 10u && many && many < 10u; k++) if ((filled >> k & 1u) == (many <= 5u)) { scr_say(slots.text, sizeof slots.text, " "); scr_say(slots.text, sizeof slots.text, STAGE_KEY_NOTE[k]); }
    const char *foot[4] = {v->of_pad ? "" : "KEYS C-A: SAVE/RECALL", !kept ? "" : v->of_pad && !many ? "KEYS C-A: SAVE/RECALL" : slots.text, v->side ? "HOLD A#: RECORD A DRUM" : "HOLD A#: SOUND TO DRUM", v->side ? "HOLD B: RECORD A SOUND" : "HOLD B: RECORD A TUNE"};
    for (uint32_t n = 0; n < 4u; n++) if (*foot[n]) stage_word(s, 2, top + line * (int32_t)(8u + titled + n - !kept - (v->of_pad != 0)), 236, line, foot[n], SCR_FACE_TEXT, 0, n < 2u ? STAGE_CREAM : SCR_INK);
}

static const char *stage_cure(const screen_view_t *v)
{
    static const char STEP[SCR_WARNINGS][22] = {[SCR_WARNS_FLASH] = "SWITCH OFF THEN ON", [SCR_WARNS_PADS] = "RESTORE ON A PC", [SCR_WARNS_WATCHDOG] = "SWITCH OFF THEN ON", [SCR_WARNS_START] = "WAIT 30S THEN RESTART"};
    uint32_t warns = v->warns % SCR_WARNINGS;
    int keeps = SCR_WARNING[warns].cure == SCR_CURE_POWER && warns != SCR_WARNS_FLASH && !stage_no_loops(v);
    return !keeps ? STEP[warns] : warns == SCR_WARNS_START ? "SAVE WAIT 30S RESTART" : "SAVE THEN OFF ON";
}

static void stage_warned(screen_t *s, const screen_view_t *v)
{
    stage_put(s, ITEM_BOX, 0, 0, 240, STAGE_HEAD, SCR_RED);
    stage_word(s, 4, 0, 232, STAGE_HEAD / 2, stage_plain(SCR_WARNING[v->warns % SCR_WARNINGS].what), SCR_FACE_TEXT, 0, SCR_GROUND);
    stage_word(s, 4, STAGE_HEAD / 2, 232, STAGE_HEAD / 2, stage_cure(v), SCR_FACE_TEXT, 0, SCR_GROUND);
}

static void stage_hold(screen_t *s, const screen_view_t *v)
{
    if (v->page == PAGE_PATCH && v->patch && v->patches) { stage_patches(s, v); return; }
    uint32_t page = v->page, button = STAGE_BUTTON_OF[page];
    uint16_t ink = STAGE_DOOR_INK[button];
    const stage_door_t *door = &STAGE_DOOR[page];
    const char *title = door->title, *tap = door->tap, *first = 0, *second = 0;
    stage_said_t said;
    if (page == PAGE_LOOPS && v->picks && v->state && *v->state) title = v->state;
    if (page == PAGE_CHORD) { first = "KEYS PICK CHORD"; tap = ""; }
    if (page == PAGE_FX) { first = "TAP: FX OFF"; tap = ""; }
    if (page == PAGE_PARA) { first = v->side ? "TAP: SYNTH KNOBS" : "TAP: STAYS ON"; second = v->side ? 0 : "KEYS EDIT SOUND"; }
    if (page == PAGE_GLOBE) { first = stage_join(&said, "TEMPO ", v->state ? v->state : "", ""); second = "TAP 4 TIMES"; }
    if (page == PAGE_GLOBE && v->warns) stage_warned(s, v);
    else stage_head(s, title, ink, first, second);
    stage_knobs(s, v, 0);
    uint32_t row = 4u + stage_faders(s, v, 4);
    switch (page) {
    case PAGE_FX: stage_fx_keys(s, v, row, SCR_INK); break;
    case PAGE_PATCH:
        stage_row(s, row, "TAP A PAD: PICK SOUND", SCR_INK);
        stage_row(s, row + 1u, "KEYS C-A: SAVE/RECALL", STAGE_CREAM);
        stage_row(s, row + 2u, v->side ? "HOLD A#: RECORD A DRUM" : "HOLD A#: SOUND TO DRUM", SCR_INK);
        stage_row(s, row + 3u, v->side ? "HOLD B: RECORD A SOUND" : "HOLD B: RECORD A TUNE", SCR_INK);
        break;
    case PAGE_PARA: if (!v->side) stage_keys(s, v, page, row, SCR_INK); break;
    case PAGE_CHORD: stage_keys(s, v, page, row, SCR_INK); break;
    case PAGE_GLOBE:
        stage_keys(s, v, page, row, SCR_INK);
        stage_word(s, STAGE_TOP_C, stage_top(row + 5u), 240 - STAGE_TOP_C, STAGE_ROW, "TOP C: ERASE ALL", SCR_FACE_TEXT, 0, SCR_RED);
        break;
    case PAGE_SEQ:
        stage_row(s, row, "EMPTY PAD: LOOPS WHAT", SCR_INK);
        stage_row(s, row + 1u, "YOU JUST PLAYED", SCR_INK);
        stage_row(s, row + 2u, "LOOP PAD: PICK OR MUTE", SCR_INK);
        stage_row(s, row + 3u, v->state && *v->state ? stage_join(&said, "KEYS: ADD TO LOOP ", v->state, "") : "KEYS: ADD NOTES", SCR_INK);
        stage_pads(s, v, stage_top(row + 4u), 15, 2);
        break;
    case PAGE_ARP:
        stage_row(s, row, stage_join(&said, "ARPEGGIO: ", v->state ? v->state : "", ""), STAGE_CREAM);
        stage_row(s, row + 1u, "KEYS PLAY ARPEGGIOS", SCR_INK);
        break;
    case PAGE_REPEAT:
        stage_row(s, row, stage_join(&said, "REPEATS: ", v->state ? v->state : "", ""), STAGE_CREAM);
        stage_row(s, row + 1u, "LIT KEYS SET SPEED", SCR_INK);
        stage_row(s, row + 2u, "HOLD A DRUM: IT REPEATS", SCR_INK);
        break;
    case PAGE_SCALE:
        stage_row(s, row, stage_join(&said, "SCALE: ", v->state ? v->state : "", ""), STAGE_CREAM);
        stage_row(s, row + 1u, "LOW KEYS: PICK THE KEY", SCR_INK);
        break;
    case PAGE_BIG:
        stage_row(s, row, "LOW KEYS: DRUMS", SCR_INK);
        stage_row(s, row + 1u, "+ FADER BANK AND TURN:", SCR_INK);
        stage_row(s, row + 2u, "ONE VALUE FOR THE LOOP", SCR_INK);
        stage_row(s, row + 3u, v->side ? "" : "LET GO: FADERS RETURN", SCR_FAINT);
        break;
    case PAGE_LOOPS:
        stage_row(s, row, "HOLD PAD + TURN:", SCR_INK);
        stage_row(s, row + 1u, "ITS VOLUME FX", SCR_INK);
        stage_row(s, row + 2u, "TAP PAD OR DRUM: PICK", SCR_INK);
        stage_row(s, row + 3u, "+ KNOB BANK AND TURN:", SCR_INK);
        stage_row(s, row + 4u, "ONE VALUE FOR THE LOOP", SCR_INK);
        break;
    default: break;
    }
    if (*tap) stage_row(s, 11, tap, ink);
}

static void stage_undo(screen_t *s, int keeps)
{
    static const char LINE[12][STAGE_SAID] = {"+ PAD: UNDO THAT PAD", "+ TURN KNOB: RESET IT", "+ DRUM KEY: RESET IT", "+ PATCH: RESET SOUND", "+ PARA: RESET SYNTH", "+ FX: ALL EFFECTS OFF", "+ KNOB BANK: FX OFF", "+ SEQ: STOP KNOB MOVES", "+ OCTAVE: NORMAL", "+ GLOBE: TEMPO 120", "+ PLAY: ALL NOTES OFF", "JUST LET GO: UNDO"};
    stage_head(s, "< IS HELD", SCR_INK, 0, 0);
    for (uint32_t n = 0; n < 12u; n++) stage_row(s, n, n == 6u && keeps ? "+ KNOB BANK: FREE 5-8" : LINE[n], n == 11u ? SCR_FAINT : n == 6u && keeps ? STAGE_TEAL : SCR_INK);
}

static void stage_kept_names(screen_t *s, const screen_view_t *v, uint32_t row, int freed)
{
    for (uint32_t n = 0; n < SCREEN_KEPT; n++) {
        stage_said_t number;
        uint32_t job = freed || !v->kept[n] ? v->kept_rests[n] : v->kept[n];
        (void)stage_counted(&number, "", (int32_t)n + 5, " ");
        scr_say(number.text, sizeof number.text, stage_job_word(job));
        stage_row(s, row + n, number.text, freed || !v->kept[n] ? SCR_INK : stage_kept_ink(v, n));
    }
}

static void stage_kept(screen_t *s, const screen_view_t *v)
{
    uint32_t n = v->kept_knob % SCREEN_KEPT, tells = v->kept_tells;
    stage_said_t said;
    if (tells == KEPT_TELLS_FULL) {
        stage_head(s, "ALL FOUR IN USE", STAGE_TEAL, 0, 0);
        stage_row(s, 1, "KEEP HOLDING AND TURN", SCR_INK);
        stage_row(s, 2, "THE ONE TO REPLACE:", SCR_INK);
        stage_kept_names(s, v, 4, 0);
        stage_row(s, 9, "LET GO: NO CHANGE", SCR_FAINT);
        return;
    }
    if (tells == KEPT_TELLS_ALL_FREED) {
        stage_head(s, "KNOBS 5-8 FREE", STAGE_TEAL, 0, 0);
        stage_row(s, 1, "THEY ARE NORMAL AGAIN:", SCR_INK);
        stage_kept_names(s, v, 3, 1);
        stage_row(s, 9, "TAP <: BRINGS THEM BACK", SCR_INK);
        return;
    }
    if (tells == KEPT_TELLS_FREED) {
        stage_head(s, stage_counted(&said, "KNOB ", (int32_t)n + 5, " IS FREE"), STAGE_TEAL, 0, 0);
        stage_row(s, 1, "IT IS NORMAL AGAIN:", SCR_INK);
        stage_word(s, 0, stage_top(3), 240, 44, stage_job_word(v->kept_rests[n]), SCR_FACE_HERO, 1, SCR_INK);
        stage_row(s, 9, "TAP <: BRINGS IT BACK", SCR_INK);
        return;
    }
    stage_head(s, stage_counted(&said, "KNOB ", (int32_t)n + 5, " IS NOW"), STAGE_TEAL, 0, 0);
    if (v->kept_sign[n] != 'A') stage_word(s, 0, stage_top(0), 240, STAGE_ROW, stage_kept_owner(v, n, &said), SCR_FACE_TEXT, 1, stage_kept_ink(v, n));
    stage_word(s, 0, stage_top(1), 240, 44, stage_job_word(v->kept[n]), SCR_FACE_HERO, 1, SCR_INK);
    stage_row(s, 4, "WITH NO BUTTON HELD", SCR_INK);
    stage_row(s, 5, "UNTIL YOU FREE IT", SCR_INK);
    stage_row(s, 7, "ANOTHER KNOB INSTEAD:", SCR_FAINT);
    stage_row(s, 8, "HOLD ON AND TURN 5-8", SCR_FAINT);
    stage_row(s, 10, "TO FREE ALL FOUR:", SCR_FAINT);
    stage_row(s, 11, "HOLD < + TAP KNOB BANK", SCR_FAINT);
}

static void stage_drum(screen_t *s, const screen_view_t *v)
{
    stage_head(s, v->state && *v->state ? v->state : "DRUM", stage_loop_ink('D'), 0, 0);
    stage_knobs(s, v, 0);
    uint32_t row = 4u + stage_faders(s, v, 4);
    stage_row(s, row, "TURN: THIS DRUM ONLY", SCR_INK);
    stage_row(s, row + 1u, "LET GO: BACK TO NORMAL", SCR_INK);
}

static void stage_tells(screen_t *s, const screen_view_t *v)
{
    uint32_t tells = s->extra->tells;
    stage_said_t said;
    if (tells == TELLS_TAP) {
        char tempo[12] = "";
        scr_say_tenths(tempo, sizeof tempo, v->tempo);
        stage_head(s, "TAP TEMPO", STAGE_CREAM, 0, 0);
        stage_word(s, 0, 34, 240, 96, tempo, SCR_FACE_GIANT, 1, SCR_INK);
        stage_row(s, 6, "TAP GLOBE TO THE BEAT", SCR_INK);
        stage_beats(s, v, 160, 60);
        return;
    }
    if (tells == TELLS_KEYS) {
        stage_head(s, "KEYS NOW PLAY", SCR_SIDE_INK[v->keys_to % 3u], 0, 0);
        stage_row(s, 1, "LOW 12 KEYS:", SCR_FAINT);
        stage_word(s, 0, stage_top(2), 240, 44, stage_to(v, v->low_to % 3u), SCR_FACE_HERO, 1, SCR_SIDE_INK[v->low_to % 3u]);
        stage_row(s, 5, "KEYS ABOVE:", SCR_FAINT);
        stage_word(s, 0, stage_top(6), 240, 44, stage_to(v, v->keys_to % 3u), SCR_FACE_HERO, 1, SCR_SIDE_INK[v->keys_to % 3u]);
        stage_row(s, 10, "TAP >: KEYS STAY THERE", SCR_INK);
        stage_row(s, 11, "HOLD >: ONLY WHILE HELD", SCR_INK);
        return;
    }
    if (tells == TELLS_FLAT) {
        stage_head(s, "SET WHOLE LOOP", STAGE_BLUE, 0, 0);
        stage_row(s, 1, "TURN KNOB 4 TO 8 OR", SCR_INK);
        stage_row(s, 2, "FADER 4: THE WHOLE", SCR_INK);
        stage_row(s, 3, "LOOP STAYS AT THAT", SCR_INK);
        stage_row(s, 4, "SETTING ALL THE TIME", SCR_INK);
        return;
    }
    int clean = tells == TELLS_CLEAN;
    stage_head(s, clean ? "FX: ALL CLEAN" : "FX REMOVED", clean ? STAGE_VIOLET : STAGE_CREAM, 0, 0);
    stage_row(s, 1, stage_join(&said, clean ? "ALL EFFECTS" : "KNOB BANK FX", " OFF", ""), SCR_INK);
    stage_row(s, 3, "TAP <: BRINGS IT BACK", SCR_INK);
}

static void stage_warns(screen_t *s, const screen_view_t *v)
{
    const scr_warning_t *w = &SCR_WARNING[v->warns % SCR_WARNINGS];
    stage_head(s, stage_plain(w->what), SCR_RED, 0, 0);
    stage_row(s, 1, "DO THIS:", SCR_FAINT);
    stage_word(s, 0, stage_top(2), 240, 44, stage_cure(v), SCR_FACE_VALUE, 1, SCR_INK);
    stage_row(s, 6, w->cure == SCR_CURE_COMPUTER ? "ON A COMPUTER" : "WITH THE SWITCH", SCR_INK);
    stage_row(s, 8, "YOU CAN PLAY ON", SCR_GREEN);
}

static void stage_moved(screen_t *s, const screen_view_t *v)
{
    uint32_t c = v->touched, job = scr_job(v, c), own = stage_pad_held(s) && c < CONTROL_KNOBS, lanes = s->extra ? s->extra->lanes : LANE_NONE;
    if (own) job = MAP[PAGE_STRIP][0][c];
    uint16_t ink = !own && scr_kept(v, c) ? stage_kept_ink(v, c - K5) : v->held && scr_of_hold(v, c) ? STAGE_DOOR_INK[STAGE_BUTTON_OF[v->page]] : s->extra && s->extra->loop < 16u ? stage_loop_ink(v->loop[s->extra->loop].sign) : scr_side_ink(v);
    int32_t value = own ? s->extra->own[c] * 16 : v->value[c];
    int back = stage_returns(s, v, c);
    stage_item_t *bar = stage_put(s, ITEM_BACK, 0, 86, 240, 28, ink);
    bar->v = (int16_t)stage_v(value > VALUE_TOP ? VALUE_TOP : value);
    bar->rest = (int16_t)(back ? stage_v(v->base[c]) : -1);
    int sweet = !own && v->sweet_to;
    if (sweet) bar->lit = (uint8_t)(9 + v->sweet_from * 221 / 16), bar->count = (uint8_t)(9 + v->sweet_to * 221 / 16);
    stage_said_t title, number;
    const char *name = own ? scr_name(job, value) : scr_name_at(v, c, value);
    if (job >= J_REVERB && !(job >= J_LEVEL_1 && job <= J_LEVEL_4) && job != J_GATE_PUMP && job != J_PHASER && job != J_SUB_NOISE && job != J_GLIDE && job != J_FILTER && job != J_ALL_FILTER) name = stage_job_word(job);
    stage_counted(&number, c < CONTROL_KNOBS ? "KNOB " : "FADER ", (int32_t)(c < CONTROL_KNOBS ? c : c - F1) + 1, "");
    stage_said_t owner;
    stage_head(s, stage_join(&title, name, "", ""), ink, number.text, !own && scr_kept(v, c) && v->kept_sign[c - K5] != 'A' ? stage_kept_owner(v, c - K5, &owner) : 0);
    char text[16] = "";
    if (own) scr_say_value(text, sizeof text, SCR_JOB[job].shows, scr_places(job), value, 0);
    else scr_say_value(text, sizeof text, scr_shows_at(v, c), scr_places(job), value, v->missing >> c & 1u ? "-" : v->given[c]);
    stage_word(s, 0, 34, 240, 48, text, SCR_FACE_HERO, 1, SCR_INK);
    stage_said_t way;
    uint32_t which = stage_way(job);
    stage_row(s, 5, stage_join(&way, "LEFT: ", STAGE_WAY[which][0], ""), SCR_INK);
    stage_row(s, 6, stage_join(&way, "RIGHT: ", STAGE_WAY[which][1], ""), SCR_INK);
    stage_row(s, 7, back ? "LET GO: BACK AS BEFORE" : lanes || v->moves >> c & 1u ? "THE LOOP REPEATS IT" : "IT KEEPS THIS SETTING", STAGE_CREAM);
    const char *other = v->page == PAGE_BIG ? "TAP FADER BANK: " : "TAP KNOB BANK: ", *what = v->offers == KEPT_OFFERS_FREEDOM ? "FREE IT" : v->offers == KEPT_OFFERS_SWAP ? "SWAP IT" : "KNOB ";
    stage_said_t offer;
    if (v->offers == KEPT_OFFERS_KNOB) { stage_said_t to; (void)stage_join(&to, other, what, ""); (void)stage_counted(&offer, to.text, (int32_t)v->offers_knob + 5, ""); }
    else (void)stage_join(&offer, other, what, "");
    stage_row(s, 8, v->offers && lanes ? offer.text : "HOLD < + TURN: RESET", v->offers && lanes ? STAGE_TEAL : SCR_FAINT);
    if (lanes) stage_lane(s, 186, 52, ink);
    else if (sweet) stage_row(s, 9, "GREEN: BEST RANGE", STAGE_SWEET);
    if (!v->offers || lanes) return;
    stage_row(s, 10, v->offers == KEPT_OFFERS_FREEDOM ? stage_counted(&way, "IT IS ON KNOB ", (int32_t)v->offers_knob + 5, " TOO") : "KEEP IT ON HAND:", STAGE_TEAL);
    stage_row(s, 11, offer.text, STAGE_TEAL);
}

static const char *stage_place(const char *where, stage_said_t *to)
{
    const char *rest = where;
    if (where[0] >= '0' && where[0] <= '9') return stage_join(to, "PLACE ", where, "");
    if (stage_takes(&rest, "IN ")) return stage_join(to, "SAVED IN ", rest, "");
    if (stage_takes(&rest, "OURS AGAIN")) return "FACTORY AGAIN";
    if (stage_takes(&rest, "MINE")) return "MY SETUP";
    if (stage_takes(&rest, "FULL")) return "ALL PLACES FULL";
    return where;
}

static const char *stage_stored(stage_said_t *to, const char *const said[3], uint32_t n)
{
    const char *rest = said[0];
    int loops = stage_takes(&rest, "0 LOOPS") || stage_takes(&rest, "1 LOOPS");
    if (n == 0u && loops) return said[0][0] == '0' ? "NO LOOPS" : "1 LOOP";
    rest = said[0];
    while (*rest && *rest != ' ') rest++;
    if (n == 1u && *said[1] && stage_takes(&rest, " LOOPS")) return stage_join(to, "DRUMS: ", said[1], "");
    if (n == 2u && *said[2]) return stage_join(to, "TEMPO ", said[2], "");
    return said[n];
}

static void stage_empties(screen_t *s, const screen_view_t *v)
{
    int done = v->store == SCR_STORE_EMPTIED, nothing = v->store == SCR_STORE_NOTHING || v->store == SCR_STORE_GONE, holds = v->store == SCR_STORE_EMPTYING;
    stage_head(s, SCR_STORE_WORD[v->store % SCR_STORE_STATES], (done || nothing) && v->store != SCR_STORE_GONE ? SCR_INK : SCR_RED, 0, 0);
    stage_said_t said;
    stage_word(s, 0, stage_top(0), 240, 40, stage_place(v->store_where, &said), SCR_FACE_HERO, 1, SCR_INK);
    if (done || nothing) return;
    for (uint32_t n = 0; n < 3u; n++) stage_word(s, 0, stage_top(3u + n), 240, STAGE_ROW, stage_stored(&said, v->store_there, n), SCR_FACE_TEXT, 1, SCR_FAINT);
    if (v->store != SCR_STORE_EMPTY_WRITES && v->progress) { stage_put(s, ITEM_BOX, 0, stage_top(7), 240, 12, SCR_SHADE); stage_put(s, ITEM_BOX, 0, stage_top(7), v->progress * 240 / 100, 12, SCR_RED); }
    if (v->store != SCR_STORE_EMPTIES && !holds) return;
    stage_row(s, 9, holds ? "LET GO: NOT EMPTIED" : "OCTAVE -: CANCEL", SCR_INK);
    stage_row(s, 10, "HOLD OCTAVE +: EMPTY", SCR_RED);
}

static void stage_store(screen_t *s, const screen_view_t *v)
{
    if (v->store >= SCR_STORE_EMPTIES) { stage_empties(s, v); return; }
    int offers = v->store == SCR_STORE_EMPTY_PLACE || v->store == SCR_STORE_REPLACES, replaces = v->store == SCR_STORE_REPLACES;
    stage_said_t said;
    stage_head(s, SCR_STORE_WORD[v->store % SCR_STORE_STATES], v->store == SCR_STORE_FAILED ? SCR_RED : SCR_INK, 0, 0);
    if (v->store == SCR_STORE_OPENING) {
        stage_row(s, 1, "KEEP HOLDING BOTH", SCR_INK);
        stage_row(s, 2, "OCTAVE BUTTONS", SCR_INK);
        stage_put(s, ITEM_BOX, 0, 110, 240, 40, SCR_SHADE);
        if (v->progress) stage_put(s, ITEM_BOX, 0, 110, v->progress * 240 / 100, 40, SCR_INK);
        return;
    }
    if (v->store == SCR_STORE_NO_ROOM) {
        int much = v->too_big && v->fewer;
        stage_row(s, 1, much ? stage_counted(&said, "", v->too_big, "% TOO BIG") : "NO ROOM FOR IT", SCR_RED);
        stage_row(s, 3, v->fewer ? "SAVE FEWER LOOPS" : "EMPTY A PLACE", SCR_INK);
        stage_row(s, 9, "OCTAVE -: CANCEL", SCR_INK);
        return;
    }
    stage_row(s, 0, "KNOB 1: WHAT TO SAVE", SCR_FAINT);
    stage_word(s, 0, stage_top(1), 240, 26, v->store_what, SCR_FACE_VALUE, 1, STAGE_ORANGE);
    stage_pair(s, 3, "SAVING:", SCR_FAINT, "IN PLACE:", SCR_FAINT);
    for (uint32_t n = 0; n < 3u; n++) {
        stage_said_t now, there;
        stage_pair(s, 4u + n, stage_stored(&now, v->store_now, n), SCR_INK, stage_stored(&there, v->store_there, n), SCR_FAINT);
    }
    stage_row(s, 7, "KNOB 8: WHICH PLACE", SCR_FAINT);
    stage_word(s, 0, stage_top(8), 240, 30, stage_place(v->store_where, &said), SCR_FACE_VALUE, 1, replaces || v->store == SCR_STORE_FAILED ? SCR_RED : SCR_INK);
    if (offers || v->store == SCR_STORE_PLAYS || v->store == SCR_STORE_FULL) stage_row(s, 10, "OCTAVE -: CANCEL", SCR_INK);
    if (v->store == SCR_STORE_PLAYS) stage_row(s, 11, "SEQ PLAY: STOP ALL", SCR_INK);
    if (offers) stage_row(s, 11, replaces ? "OCTAVE +: REPLACE" : "OCTAVE +: STORE", replaces ? SCR_RED : SCR_GREEN);
}

static uint32_t stage_scene(const screen_t *s, const screen_view_t *v)
{
    if (v->store) return STAGE_STORE;
    if (v->erases != SCR_NOBODY) return STAGE_ERASE;
    if (v->kept_tells) return STAGE_KEPT;
    if (v->touched < CONTROL_COUNT && !(v->touched < CONTROL_KNOBS && s->extra && s->extra->automation == AUTOMATION_HELD && s->extra->loop < 16u) && !(v->touched == K1 && v->page == PAGE_PATCH && v->patches)) return STAGE_MOVED;
    if (s->extra && s->extra->tells) return s->extra->tells == TELLS_VOLUMES ? STAGE_LIVE : STAGE_TELLS;
    if (s->extra && s->extra->automation == AUTOMATION_HELD && s->extra->loop < 16u) return STAGE_SHAPED;
    if (stage_pad_held(s)) return STAGE_LOOP;
    if (s->extra && s->extra->drum_held && !v->held) return STAGE_DRUM;
    if (v->held && v->page != PAGE_FIXED) return STAGE_HOLD;
    if (s->extra && s->extra->undoing) return STAGE_UNDO;
    if (v->alarm && v->warns && v->notice == SCR_WARNING[v->warns % SCR_WARNINGS].what) return STAGE_WARNS;
    if (v->notice && *v->notice) return STAGE_NOTICE;
    if (scr_takes(v)) return STAGE_TAKE;
    return STAGE_REST;
}

static void stage_erase(screen_t *s, const screen_view_t *v)
{
    stage_said_t said;
    stage_head(s, v->erases < 16u ? stage_counted(&said, "ERASE LOOP ", v->erases + 1, "") : "CLEAR ALL", SCR_RED, 0, 0);
    stage_row(s, 1, "KEEP HOLDING: ERASED", SCR_INK);
    stage_row(s, 2, "LET GO NOW: NOT ERASED", SCR_INK);
    stage_put(s, ITEM_BOX, 0, stage_top(4), 240, 24, SCR_SHADE);
    if (v->progress) stage_put(s, ITEM_BOX, 0, stage_top(4), v->progress * 240 / 100, 24, SCR_RED);
    stage_row(s, 7, "TAP <: BRINGS IT BACK", SCR_FAINT);
    stage_strip(s, v);
}

#include "stage_draw.h"
