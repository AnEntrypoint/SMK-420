/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "player.h"
#include "read.h"
#include "../controls/lights.h"
#include <stdarg.h>

enum { AGREE_GLASS, AGREE_WORDS, AGREE_LOOPS, AGREE_LETTER, AGREE_BARS, AGREE_LINE, AGREE_LIGHTS, AGREE_HOLD, AGREE_FREE, AGREE_VALUE, AGREE_NAME, AGREE_TEMPO, AGREE_SOUND, AGREE_TAKE, AGREE_KEYS, AGREE_MUTED, AGREE_HEARD, AGREE_BEAT, AGREE_RULES };
static const char *const AGREE_RULE[AGREE_RULES] = {
    "the glass is what was drawn", "a word on the glass is the word meant", "a column is the state of its loop", "a column has the letter of what sounds in it", "a column has the bars of its loop", "the line is where the loop is",
    "a pad's light is what its column says", "a held button shows its page", "a button let go is gone from the glass", "a turned control shows its value", "a turned control shows its name", "the tempo", "the sound", "how long the take is",
    "the lit key is the one chosen", "a loop shown as muted does not sound", "a loop shown as running sounds", "the beat"};
enum { AGREE_SETTLES_MS = 350, AGREE_TOUCH_MS = 1700, AGREE_WIRE_MS = 2000, AGREE_WIRE_COLUMNS = 2, AGREE_GAP_MS = 250 };
typedef struct {
    uint32_t looked[AGREE_RULES], wrong[AGREE_RULES], told, hold, hold_ms, knob, knob_ms, touched_ms, still_ms[READ_PADS], runs_ms[READ_PADS], heard_ms[READ_PADS], latest[READ_PADS], period[READ_PADS];
    uint8_t still[READ_PADS], runs[READ_PADS], began;
    uint32_t patient_ms, slot, wire_ms[STAGE_ROWS][STAGE_COLUMNS], failing[AGREE_RULES][READ_PADS], failed[AGREE_RULES][READ_PADS];
    char list[4096];
} agree_t;

static void agree_on(agree_t *a, uint32_t rule, int right, uint32_t ms, const char *how, ...)
{
    uint32_t *failing = &a->failing[rule][a->slot % READ_PADS], *failed = &a->failed[rule][a->slot % READ_PADS];
    a->looked[rule]++;
    if (right) { *failing = 0; return; }
    if (a->patient_ms) {
        if (!*failing || ms - *failed > AGREE_GAP_MS) *failing = ms ? ms : 1u;
        *failed = ms;
        if (ms - *failing < a->patient_ms) return;
    }
    a->wrong[rule]++;
    va_list with;
    char line[256];
    va_start(with, how);
    vsnprintf(line, sizeof line, how, with);
    va_end(with);
    uint32_t used = (uint32_t)strlen(a->list);
    if (a->patient_ms) { for (char *c = line; *c; c++) if (*c == '"' || *c == '\\' || (uint8_t)*c < 32u) *c = '\''; if (used + 400u < sizeof a->list) snprintf(a->list + used, sizeof a->list - used, "%s{\"what\":\"%s\",\"shown\":\"%s\",\"is\":\"\"}", used ? "," : "", AGREE_RULE[rule], line); return; }
    if (a->wrong[rule] > 4u || a->told++ > 40u) return;
    printf("%u ms, %s: %s\n", ms, AGREE_RULE[rule], line);
}

static uint32_t agree_late(const agree_t *a, const instrument_t *i) { return a->patient_ms ? (uint32_t)((uint64_t)i->beat.bpm * 150u * 960u / 60000000u) : 0u; }

static int agree_says(const screen_t *s, const char *wanted)
{
    char want[READ_ROOM], has[READ_ROOM];
    read_wanted(wanted, want);
    for (uint32_t n = 0; n < s->items; n++) {
        if (s->item[n].kind != ITEM_TEXT) continue;
        read_wanted(s->item[n].text, has);
        if (!strcmp(want, has)) return 1;
    }
    return 0;
}

static int agree_arrives(const screen_t *s, const uint16_t *glass, const stage_item_t *i)
{
    for (uint32_t row = i->y / STAGE_BAND; row < STAGE_ROWS && row * STAGE_BAND < (uint32_t)i->y + i->h; row++)
        for (uint32_t column = i->x / STAGE_COLUMN; column < STAGE_COLUMNS && column * STAGE_COLUMN < (uint32_t)i->x + i->w; column++) if (read_travels(s, glass, row, column)) return 1;
    return 0;
}

static void agree_words(agree_t *a, const screen_t *s, const uint16_t *glass, uint32_t ms)
{
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *i = &s->item[n];
        char want[READ_ROOM], has[READ_ROOM], plain[READ_ROOM];
        if (i->kind != ITEM_TEXT) continue;
        read_plain(want, i->text);
        if (!want[0]) continue;
        if (agree_arrives(s, glass, i)) continue;
        a->slot = n;
        int right = read_word(glass, i, has) && (read_plain(plain, has), !strcmp(want, plain));
        agree_on(a, AGREE_WORDS, right, ms, "\"%s\" reads \"%s\" at %u, %u, scene %s", want, has, i->x, i->y, READ_SCENE[s->scene]);
    }
}

static char agree_letter(const loops_t *l, const loop_t *p)
{
    uint32_t many[5] = {0}, steps = 0, best = 4;
    if (p->chain >= CHAIN_COUNT || !l->chain[p->chain].count) return 0;
    for (uint32_t n = l->chain[p->chain].head; n < NOTE_COUNT && steps < NOTE_COUNT; n = l->note[n].next, steps++) if (l->note[n].part < 5u) many[l->note[n].part]++;
    for (uint32_t part = 4; part--;) if (many[part] && (best == 4u || many[part] >= many[best])) best = part;
    return "BLSPD"[best];
}

static uint32_t agree_ticks(const loop_t *p)
{
    uint32_t inside = (uint32_t)p->copied + p->room;
    return p->speed >= 0 ? inside >> p->speed : inside << -p->speed;
}

static int agree_erases(const instrument_t *i, uint32_t pad) { return i->pads >> pad & 1u && !(i->pads_took >> pad & 1u) && i->ms - i->pad_ms[pad] > LOOP_WARNS_MS; }

static void agree_loops(agree_t *a, const screen_t *s, const uint16_t *glass, const instrument_t *i, const colour_t *light, uint32_t ms)
{
    const loops_t *l = &i->loops;
    uint32_t hold = controls_hold(&i->controls), seen = 0, now = instrument_tick(i), nth = 0;
    int far = mc_there(i) && hold != SEQ && l->take >= LOOP_COUNT, plain = hold == NO_HOLD && !i->pads && l->take >= LOOP_COUNT && !l->waits && !i->dead;
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *at = &s->item[n];
        if (at->kind != ITEM_PAD) continue;
        uint32_t pad = nth++ % LOOP_COUNT;
        if (agree_arrives(s, glass, at)) { seen |= 1u << pad; continue; }
        const loop_t *p = &l->loop[pad];
        read_pad_t r = read_pad(glass, at);
        int waits = l->waits >> pad & 1u, takes = l->take == pad || p->state == LOOP_WAITING || p->state == LOOP_RECORDING, full = p->state == LOOP_PLAYING || p->state == LOOP_MUTED;
        uint32_t wanted = takes ? READ_TAKES : p->state == LOOP_PLAYING ? READ_RUNS : p->state == LOOP_MUTED ? READ_STILL : READ_NO_LOOP;
        seen |= 1u << pad;
        a->slot = pad;
        if (far) {
            uint32_t told = i->far.state[pad], want = told == FAR_RECORDS || told == FAR_FINISHING ? READ_TAKES : told == FAR_PLAYS ? READ_RUNS : told == FAR_MUTED ? READ_STILL : READ_NO_LOOP;
            agree_on(a, AGREE_LOOPS, r.state == want || r.state == READ_ERASES || (told == FAR_FINISHING && r.state == READ_RUNS), ms, "loop %u of the MC-420 is %s and shown as %s, scene %s", pad + 1u, READ_STATE[want], READ_STATE[r.state], READ_SCENE[s->scene]);
            if (r.state != want || (want != READ_RUNS && want != READ_STILL)) continue;
            uint32_t holds = i->far.holds[pad], length = i->far.length[pad], high = at->h;
            char letter = holds & FAR_HOLDS_DRUMS ? 'D' : holds & FAR_HOLDS_KEYS ? 'K' : holds & FAR_HOLDS_INPUT ? 'I' : 0;
            if (letter && at->at > at->align + 1) agree_on(a, AGREE_LETTER, r.letter == (uint8_t)letter, ms, "loop %u of the MC-420 holds %c and shows %c", pad + 1u, letter, r.letter ? r.letter : '?');
            if (!length || r.line < 0) continue;
            int32_t letters = high < 60u ? 18 : 34, room = (int32_t)high - letters - (high >= 120u && length >= 256u && length % 256u == 0 ? 22 : 0) - 2;
            uint32_t place = (far_count(&i->far, i->ms) - i->far.start[pad]) % length;
            int32_t wanted_row = letters - 1 + (int32_t)(place * (uint32_t)room / length), away = r.line - wanted_row, off = 2 + room * (int32_t)(2u + agree_late(a, i) / 15u) / (int32_t)length;
            agree_on(a, AGREE_LINE, (away >= -off && away <= off) || away >= room - off || away <= off - room, ms, "loop %u of the MC-420 is at %u of %u, the line at row %d instead of %d", pad + 1u, place, length, r.line, wanted_row);
            continue;
        }
        if (s->scene == STAGE_ERASE) { if (!agree_erases(i, pad) && !waits && r.state != READ_ERASES) agree_on(a, AGREE_LOOPS, r.state == wanted, ms, "pad %u is %s and shown as %s while another is erased", pad + 1u, READ_STATE[wanted], READ_STATE[r.state]); continue; }
        agree_on(a, AGREE_LOOPS, r.state == wanted || (waits && full && !takes && (r.state == READ_RUNS || r.state == READ_STILL)), ms, "pad %u is %s and shown as %s, scene %s", pad + 1u, READ_STATE[wanted], READ_STATE[r.state], READ_SCENE[s->scene]);
        if (r.state != wanted) continue;
        char letter = agree_letter(l, p);
        if (wanted != READ_NO_LOOP && letter && !takes && at->at > at->align + 1) agree_on(a, AGREE_LETTER, r.letter == (uint8_t)letter, ms, "pad %u holds %c and shows %c", pad + 1u, letter, r.letter ? r.letter : '?');
        uint32_t ticks = full ? agree_ticks(p) : 0u, whole = ticks >= BAR_TICKS && ticks % BAR_TICKS < TICKS_A_BEAT / 64u, bars = whole ? ticks / BAR_TICKS : 0u, high = at->h;
        if (full && !takes && high >= 120u && bars < 100u) agree_on(a, AGREE_BARS, r.bars == bars, ms, "pad %u is %u bars and shows %u", pad + 1u, bars, r.bars);
        if (full && !takes && ticks && r.line >= 0) {
            int32_t letters = high < 60u ? 18 : 34, room = (int32_t)high - letters - (high >= 120u && whole && bars < 100u ? 22 : 0) - 2;
            int32_t since = (int32_t)(now - p->origin);
            uint32_t place = since < 0 ? ticks - (uint32_t)(-since) % ticks : (uint32_t)since % ticks;
            int32_t want = letters - 1 + (int32_t)((uint64_t)place * (uint32_t)room / ticks), away = r.line - want, off = 2 + room * (int32_t)(TICKS_A_BEAT / 32u + agree_late(a, i)) / (int32_t)ticks;
            agree_on(a, AGREE_LINE, (away >= -off && away <= off) || away >= room - off || away <= off - room, ms, "pad %u is at %u of %u ticks, the line at row %d instead of %d", pad + 1u, place, ticks, r.line, want);
        }
        if (plain && s->scene != STAGE_HOLD) {
            colour_t c = light[pad];
            int right = r.state == READ_NO_LOOP ? !c.green && !c.blue : r.state == READ_RUNS ? c.green > c.red && c.green > c.blue : r.state == READ_STILL ? c.red >= c.green && c.green > c.blue : 1;
            agree_on(a, AGREE_LIGHTS, right, ms, "pad %u is shown as %s and lit %u %u %u", pad + 1u, READ_STATE[r.state], c.red, c.green, c.blue);
        }
        int still = r.state == READ_STILL && !waits, runs = r.state == READ_RUNS && !waits && !l->stopped && l->take >= LOOP_COUNT && p->chain < CHAIN_COUNT && l->chain[p->chain].count && a->period[pad] == ticks;
        a->period[pad] = ticks;
        if (!still) a->still_ms[pad] = ms;
        if (!runs) a->runs_ms[pad] = ms;
        a->still[pad] = (uint8_t)still;
        a->runs[pad] = (uint8_t)runs;
    }
    for (uint32_t pad = 8; pad < 16u && seen && !(seen >> 8) && !far; pad++) agree_on(a, AGREE_LOOPS, l->loop[pad].state == LOOP_EMPTY, ms, "loop %u exists and is not on the glass", pad + 1u);
    a->slot = 0;
    if (!seen || far) for (uint32_t pad = 0; pad < 16u; pad++) { a->still_ms[pad] = a->runs_ms[pad] = ms; a->still[pad] = a->runs[pad] = 0; }
}

static void agree_heard(agree_t *a, const instrument_t *i, uint32_t ms)
{
    const loops_t *l = &i->loops;
    uint32_t bpm = i->beat.bpm ? i->beat.bpm : 120000u;
    for (uint32_t n = 0; n < l->soundings && n < SOUNDING_COUNT; n++) {
        uint32_t pad = l->sounding[n].pad;
        if (pad >= READ_PADS) continue;
        if (a->heard_ms[pad] && (int32_t)(l->sounding[n].off - a->latest[pad]) <= 0) continue;
        a->latest[pad] = l->sounding[n].off;
        a->heard_ms[pad] = ms;
        if (a->still[pad]) agree_on(a, AGREE_MUTED, ms - a->still_ms[pad] < 200u + 2u * a->patient_ms, ms, "loop %u plays part %u note %u", pad + 1u, l->sounding[n].part & ~GATED, l->sounding[n].note);
    }
    for (uint32_t pad = 0; pad < READ_PADS; pad++) {
        if (a->still[pad] && ms - a->still_ms[pad] > 1000u) a->looked[AGREE_MUTED]++;
        if (!a->runs[pad] || !a->period[pad] || a->patient_ms) continue;
        uint32_t lasts = (uint32_t)((uint64_t)a->period[pad] * 60000000u / 960u / bpm), since = ms - a->runs_ms[pad];
        if (since < lasts * 2u + 500u) continue;
        agree_on(a, AGREE_HEARD, ms - a->heard_ms[pad] < lasts * 2u + 500u, ms, "loop %u runs since %u ms, one round is %u ms, nothing heard of it", pad + 1u, since, lasts);
        a->runs_ms[pad] = ms - lasts;
    }
}

static int agree_far(const instrument_t *i) { return mc_there(i) && controls_hold(&i->controls) != SEQ && i->loops.take >= LOOP_COUNT; }

static void agree_beat(agree_t *a, const screen_t *s, const uint16_t *glass, const instrument_t *i, uint32_t ms)
{
    for (uint32_t n = 0; n < s->items; n++) {
        const stage_item_t *at = &s->item[n];
        if (at->kind != ITEM_BEATS) continue;
        int32_t last = -1, y = at->y + at->h / 2, want = (int32_t)((instrument_tick(i) - i->loops.top) % BAR_TICKS * 240u / BAR_TICKS), stands = 0;
        for (int32_t x = 0; x < READ_SIDE; x++) {
            uint16_t c = read_dot(glass, x, y);
            if (c == SCR_SHADE || c == SCR_GROUND) continue;
            last = x;
            stands |= c == SCR_FAINT;
        }
        if (agree_far(i)) want = (int32_t)((far_count(&i->far, i->ms) - i->far.origin) % 256u * 240u / 256u);
        agree_on(a, AGREE_BEAT, (last + 1 >= want - 4 - (int32_t)agree_late(a, i) / 16 && last + 1 <= want + 1) || (a->patient_ms && last + 1 > want + 200), ms, "the bar is filled to %d instead of %d", last + 1, want);
        if (last >= 0 && s->scene != STAGE_TELLS) agree_on(a, AGREE_BEAT, stands == (agree_far(i) ? !i->far.tempo : i->loops.stopped), ms, "the loops %s, the beat is %s", i->loops.stopped ? "stand" : "run", stands ? "dark" : "bright");
    }
}

static void agree_keys(agree_t *a, const screen_t *s, const uint16_t *glass, const instrument_t *i, uint32_t hold, uint32_t ms)
{
    static const uint8_t KEY[12] = {0, 2, 4, 5, 7, 9, 11, 1, 3, 6, 8, 10};
    uint32_t sound = i->now.sound % SOUND_COUNT, lit = 0, many = 0, want = hold == SCALE ? i->now.scales ? 1u << i->now.root % 12u : 0u : i->now.chords >> sound & 1u ? 1u << i->now.chord[sound] % 12u : 0u;
    for (uint32_t n = 0; n < s->items; n++) if (s->item[n].kind == ITEM_KEYS && many < 12u) lit |= (uint32_t)read_lit(glass, &s->item[n]) << KEY[many++];
    if (many == 12u) agree_on(a, AGREE_KEYS, lit == want, ms, "%s shows %03x lit instead of %03x", hold == SCALE ? "SCALE" : "CHORD", lit, want);
}

static void agree_touch(agree_t *a, uint32_t ms) { a->touched_ms = ms; a->knob = SCR_NOBODY; }
static void agree_turned(agree_t *a, uint32_t control, uint32_t ms) { a->touched_ms = a->knob_ms = ms; a->knob = control; }

static const char *agree_name(const what_t *w, int32_t value)
{
    int32_t away = value - VALUE_MIDDLE;
    if (w->kind != WHAT_VALUE && w->kind != WHAT_PADS) return 0;
    if (w->job == J_FILTER || w->job == J_ALL_FILTER) return away < -400 ? "LOWPASS" : away > 400 ? "HIGHPASS" : 0;
    if (w->job == J_GATE_PUMP) return away < -400 ? "GATE" : away > 400 ? "PUMP" : 0;
    if (w->job == J_SUB_NOISE) return away < -400 ? "SUB" : away > 400 ? "NOISE" : 0;
    if (w->job == J_PHASER) return away < -400 ? "PHASER" : away > 400 ? "FLANGER" : 0;
    if (w->job == J_GLIDE || !w->job || (w->job >= J_LEVEL_1 && w->job <= J_LEVEL_4)) return 0;
    return JOB[w->job].name;
}

static void agree_moved(agree_t *a, const screen_t *s, const instrument_t *i, uint32_t hold, uint32_t ms)
{
    if (a->knob >= CONTROL_COUNT || ms - a->knob_ms > 300u || (a->knob < CONTROL_KNOBS && i->turned != a->knob)) return;
    if (hold == FADER_BANK || hold == PATCH || mc_there(i) || ms - a->knob_ms < a->patient_ms) return;
    what_t w = what_at(i, hold, a->knob);
    if (w.kind == WHAT_VALUE && !w.job) return;
    int32_t value = own_get((void *)(uintptr_t)i, hold, a->knob);
    agree_on(a, AGREE_VALUE, s->scene == STAGE_MOVED, ms, "control %u turned under hold %u, the glass shows %s", a->knob, hold, READ_SCENE[s->scene]);
    if (s->scene != STAGE_MOVED) return;
    int32_t want = value * 1024 / VALUE_TOP, away = s->item[0].v - want;
    if (w.job != J_GATE_PUMP || w.kind != WHAT_VALUE) agree_on(a, AGREE_VALUE, away >= -1 && away <= 1, ms, "control %u, job %s, is %d and drawn as %d", a->knob, JOB[w.kind == WHAT_DRUM ? 0 : w.job].name, want, s->item[0].v);
    const char *name = agree_name(&w, value);
    if (name) agree_on(a, AGREE_NAME, agree_says(s, name), ms, "control %u is %s, the glass says \"%s\"", a->knob, name, s->item[s->items > 2u ? s->items - 2u : 0u].text);
}

static uint32_t agree_travels(agree_t *a, const screen_t *s, const uint16_t *glass, uint32_t ms)
{
    uint32_t longest = 0;
    for (uint32_t row = 0; row < STAGE_ROWS; row++) for (uint32_t column = 0; column < STAGE_COLUMNS; column++) {
        uint32_t *since = &a->wire_ms[row][column];
        if (!read_travels(s, glass, row, column)) { *since = 0; continue; }
        if (!*since) *since = ms | 1u;
        if ((int32_t)(ms - *since) > (int32_t)longest) longest = ms - *since;
    }
    return longest;
}

static void agree(agree_t *a, const screen_t *s, const uint16_t *glass, const instrument_t *i, const colour_t *light, uint32_t ms)
{
    uint32_t hold = controls_hold(&i->controls), said = i->notice && i->ms - i->notice_ms < NOTICE_MS + 50u, taps = i->tapped && i->ms - i->taps_ms[(i->tapped - 1u) & 3u] < 1600u, erases = 0;
    int32_t x = 0, y = 0;
    char word[READ_ROOM] = "";
    if (!a->began || hold != a->hold) { a->hold = hold; a->hold_ms = ms; a->began = 1; }
    a->list[0] = 0;
    a->slot = 0;
    for (uint32_t pad = 0; pad < PAD_COUNT; pad++) erases |= (uint32_t)agree_erases(i, pad);
    uint32_t unlike = read_again(s, glass, &x, &y), on_wire = read_wire(s, glass), travels = agree_travels(a, s, glass, ms);
    int on_the_wire = on_wire && ((unlike <= AGREE_WIRE_COLUMNS * STAGE_BAND && on_wire <= AGREE_WIRE_COLUMNS) || travels < AGREE_WIRE_MS);
    agree_on(a, AGREE_GLASS, !unlike || on_the_wire, ms, "%u dots differ, the first at %d, %d, scene %s, %u columns on the wire", unlike, x, y, READ_SCENE[s->scene], on_wire);
    agree_words(a, s, glass, ms);
    a->slot = 0;
    int between = mc_there(i) && ms - a->hold_ms < AGREE_SETTLES_MS;
    if (!between) agree_loops(a, s, glass, i, light, ms);
    agree_heard(a, i, ms);
    if (!between) agree_beat(a, s, glass, i, ms);
    int stores = i->store.state != STORE_CLOSED || i->store.both_ms, calm = !stores && !(i->controls.side && !mc_there(i)) && !erases && !said && !taps && !controls_pair(&i->controls) && ms - a->hold_ms >= AGREE_SETTLES_MS && ms > 2000u;
    if (!calm) return;
    if (hold != NO_HOLD && PAGE_OF[hold] == PAGE_FIXED) return;
    agree_moved(a, s, i, hold, ms);
    if (ms - a->touched_ms < AGREE_TOUCH_MS) return;
    if (hold == NO_HOLD) {
        agree_on(a, AGREE_FREE, s->scene != STAGE_HOLD && s->scene != STAGE_SHAPES && s->scene != STAGE_SHAPED && s->scene != STAGE_MOVED && s->scene != STAGE_STORE, ms, "nothing is held or touched, the glass shows %s", READ_SCENE[s->scene]);
        if (s->scene == STAGE_REST) {
            uint32_t tenths = mc_there(i) ? i->far.tempo : (i->beat.follows ? i->beat.far_bpm : i->beat.bpm) / 100u;
            snprintf(word, sizeof word, "%u.%u", tenths / 10u, tenths % 10u);
            agree_on(a, AGREE_TEMPO, agree_says(s, word), ms, "%s is not on the glass", word);
            if (!i->controls.side) agree_on(a, AGREE_SOUND, agree_says(s, set_sound(&i->now, i->now.sound % SOUND_COUNT)->name), ms, "%s is not on the glass", set_sound(&i->now, i->now.sound % SOUND_COUNT)->name);
        }
        if (i->loops.take < LOOP_COUNT && s->scene == STAGE_TAKE) {
            const loop_t *p = &i->loops.loop[i->loops.take];
            uint32_t full = p->state == LOOP_PLAYING || p->state == LOOP_MUTED, ticks = full ? agree_ticks(p) : 0u, since = p->state == LOOP_WAITING ? 0u : instrument_tick(i) - p->origin;
            if (ticks) since %= ticks;
            if (since % TICKS_A_BEAT > 20u + agree_late(a, i) && since % TICKS_A_BEAT < TICKS_A_BEAT - 20u) {
                snprintf(word, sizeof word, "%u.%u", since / BAR_TICKS + 1u, since % BAR_TICKS / TICKS_A_BEAT + 1u);
                agree_on(a, AGREE_TAKE, agree_says(s, word), ms, "%s, the glass says \"%s\"", word, s->item[s->items - 1u].text);
            }
        }
        return;
    }
    int right = hold == FADER_BANK ? s->scene == STAGE_SHAPES || s->scene == STAGE_SHAPED || s->scene == STAGE_HOLD || s->scene == STAGE_LOOP : s->scene == STAGE_HOLD;
    agree_on(a, AGREE_HOLD, right, ms, "button %u is held, the glass shows %s", hold, READ_SCENE[s->scene]);
    if (s->scene != STAGE_HOLD || hold == FADER_BANK || hold == PATCH) return;
    for (uint32_t n = 0; n < s->items; n++) if (s->item[n].kind == ITEM_KNOBS) agree_on(a, AGREE_HOLD, s->item[n].ink == STAGE_DOOR_INK[hold], ms, "button %u is held, the page is drawn in the colour of another", hold);
    if (hold == SCALE || hold == CHORD) agree_keys(a, s, glass, i, hold, ms);
}

static uint32_t agree_tells(const agree_t *a)
{
    uint32_t wrong = 0;
    for (uint32_t r = 0; r < AGREE_RULES; r++) { printf("%-52s %7u looks, %u wrong\n", AGREE_RULE[r], a->looked[r], a->wrong[r]); wrong += a->wrong[r]; }
    return wrong;
}
