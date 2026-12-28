/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "far.h"
#include "picture.h"

static instrument_t instrument;
static screen_live_t live;
static far_t far;
static screen_far_t shown;
static screen_view_t view;
static screen_t glass;
static uint16_t piece[SCR_PIXELS];
static uint32_t bad, checks, now_ms = 1000, frames, side, hold = NO_HOLD;
static struct { int moves, moves_synth, state[FAR_LOOPS], volume[FAR_LOOPS], holds[FAR_LOOPS], undo, undo_loop, limits, value[FAR_DIALS]; char name[3][12]; } told;

static void same(uint32_t line, const char *what, int got, int wanted)
{
    checks++;
    if (got == wanted) return;
    bad++;
    printf("line %u: %s is %d instead of %d\n", line, what, got, wanted);
}

static void draws(void)
{
    screen_rect_t r;
    screen_player(&live, &instrument, now_ms, &view);
    screen_far(&shown, &far, hold, now_ms, &view);
    for (uint32_t i = 0; i < 3000 && (screen_next(&glass, &view, &r, piece) ? 1 : (r.w = 0, screen_busy(&glass))); i++)
        for (uint32_t k = 0; r.w && k < (uint32_t)r.w * r.h; k++) dots[(r.y + k / r.w) * 240u + r.x + k % r.w] = piece[k];
    if (screen_busy(&glass)) { bad++; printf("the glass never settles\n"); }
}

static uint32_t greets;
static void greeted(void)
{
    uint8_t frame[] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, FAR_ANNOUNCE, 0, 12, 1, far.frames, 0, 0xF7};
    if (!far_message(&far, frame, sizeof frame, now_ms) || far.lost) { bad++; printf("the greeting is refused\n"); }
}

static void waits(uint32_t ms) { for (uint32_t i = 0; i < ms; i += 10) { now_ms += 10; if (greets && now_ms % 1000u < 10u) greeted(); far_turn(&far, now_ms); instrument.ms = now_ms; } }

static void compare(uint32_t line)
{
    static const uint8_t SHOWN[5] = {SCR_EMPTY, SCR_RECORDS, SCR_RECORDS, SCR_PLAYS, SCR_MUTED};
    for (uint32_t i = 0; i < 16u; i++) {
        same(line, "a state", view.loop[i].state, SHOWN[told.state[i]]);
        if (told.state[i]) same(line, "a volume", view.loop[i].level, told.volume[i]);
        if (told.state[i] >= FAR_PLAYS) same(line, "what a loop holds", far.holds[i], told.holds[i]);
        if (told.state[i] >= FAR_PLAYS) same(line, "the sign of what a loop holds", view.loop[i].sign, told.holds[i] & FAR_HOLDS_DRUMS ? 'D' : told.holds[i] & FAR_HOLDS_KEYS ? 'K' : told.holds[i] & FAR_HOLDS_INPUT ? 'I' : 0);
    }
    same(line, "undo", far.undo, told.undo);
    same(line, "the loop of undo", far.undo_loop, told.undo_loop);
    for (uint32_t i = 0; i < 8u; i++) same(line, "a move of the knobs", far.moves_dials >> i & 1, told.moves >> i & 1);
    for (uint32_t i = 0; i < FAR_MOVING; i++) same(line, "a move of the synth", far.moves_synth[i / 7u] >> i % 7u & 1, i < 31u ? told.moves_synth >> i & 1 : 0);
    same(line, "limiting", view.limits, told.limits);
    for (uint32_t i = 0; i < 8u && side; i++) same(line, "a value", (far_value(&far, NO_HOLD, i) * 127 + VALUE_TOP / 2) / VALUE_TOP, told.value[i]);
    same(line, "the names", strcmp(far.name, told.name[0]) || strcmp(view.sound, told.name[1]) || strcmp(view.family, told.name[2]), 0);
}

static void state_told(char *words)
{
    int a, b, c, d, e;
    char text[12];
    if (sscanf(words, "loop %d %d %d %d %d", &a, &b, &c, &d, &e) == 5) { told.state[a] = b; told.volume[a] = c; if (!b) told.holds[a] = 0; }
    else if (sscanf(words, "holds %d %d", &a, &b) == 2) told.holds[a] = b;
    else if (sscanf(words, "undo %d %d", &a, &b) == 2) { told.undo = a; told.undo_loop = b; }
    else if (sscanf(words, "moves %d %d", &a, &b) == 2) { told.moves = a; told.moves_synth = b; }
    else if (sscanf(words, "limits %d", &a) == 1) told.limits = a;
    else if (sscanf(words, "value %d %d", &a, &b) == 2) told.value[a] = b;
    else if (sscanf(words, "name %d %11s", &a, text) == 2 && a < 3) snprintf(told.name[a], sizeof told.name[a], "%s", text);
}

static void replay(const char *path)
{
    char words[512];
    uint32_t line = 0, waited = 0, came = 0;
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(1); }
    while (fgets(words, sizeof words, f)) {
        line++;
        if (words[0] != 'd' && came && waited >= 300u) { waits(60); draws(); if (words[0] != 't') compare(line); waited = came = 0; }
        if (words[0] == 's') state_told(words + 2);
        unsigned type, first, second, third, fourth;
        if (sscanf(words, "u F0 7D 4D 34 01 %x %x %x %x %x", &type, &first, &second, &third, &fourth) == 5 && (type == 0x41 || type == 0x42)) side = (type == 0x41 ? fourth : first) & 1u;
        if (words[0] == 't') { waited = (uint32_t)atoi(words + 2); waits(waited); }
        if (words[0] != 'd') continue;
        uint8_t frame[64];
        uint32_t bytes = 0;
        for (char *at = words + 2, *end; bytes < sizeof frame; at = end) { unsigned long byte = strtoul(at, &end, 16); if (end == at) break; frame[bytes++] = (uint8_t)byte; }
        frames++;
        came = 1;
        same(line, "frames lost", far.lost, 0);
        if (!far_message(&far, frame, bytes, now_ms)) { bad++; printf("line %u: a message is not understood\n", line); }
    }
    fclose(f);
    draws();
    same(line, "the link after BYE", view.link, SCR_LINK_LOST);
}

static void arrives(uint32_t type, const uint8_t *payload, uint32_t count)
{
    uint8_t frame[48] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, (uint8_t)type};
    memcpy(frame + 6, payload, count);
    frame[6 + count] = 0xF7;
    if (!far_message(&far, frame, 7 + count, now_ms)) { bad++; printf("message %02x is refused\n", type); }
}
#define ARRIVES(type, ...) arrives(type, (const uint8_t[]){__VA_ARGS__}, sizeof (const uint8_t[]){__VA_ARGS__})

static void a_loop_moves(void)
{
    uint8_t outline[18] = {2, 0, 7};
    waits(100);
    ARRIVES(FAR_ANNOUNCE, 0, 9, 1, 0, 0);
    ARRIVES(FAR_STATES, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0);
    ARRIVES(FAR_TIME, 1, 1200 & 127, 1200 >> 7, 16, 0, 0, 0);
    ARRIVES(FAR_LOOP, 2, FAR_PLAYS, 127, 0, 8, 0, 0);
    arrives(FAR_OUTLINE, outline, sizeof outline);
    draws();
    same(0, "the level at the top of the loop", view.loop[2].loud, SCR_STEPS);
    waits(1000);
    draws();
    same(0, "the place after a second at 120", (int)(view.beat - view.loop[2].start), 128);
    same(0, "the length", view.loop[2].length, 1024);
    waits(6000);
    same(0, "a silent MC-420 is there", far.there, 0);
    ARRIVES(FAR_ANNOUNCE, 0, 10, 1, 0, 0);
    ARRIVES(FAR_TIME, 1, 1200 & 127, 1200 >> 7, 16, 0, 0, 0);
    ARRIVES(FAR_ANNOUNCE, 0, 10, 1, 3, 0);
    same(0, "two frames that never came", far.lost, 1);
}

static void pages_keep_their_values(void)
{
    ARRIVES(FAR_ANNOUNCE, 0, 11, 1, 0, 0);
    ARRIVES(FAR_VALUES, 0, 10, 20, 30, 40, 50, 60, 64, 64, 0, 127, 0, 70);
    ARRIVES(FAR_SYNTH, 45, 64);
    ARRIVES(FAR_NAME, 32, 'D', 'U', 'B');
    waits(100);
    same(0, "REVERB", far_value(&far, NO_HOLD, K1), 1280);
    same(0, "PITCH in the middle", far_value(&far, NO_HOLD, K7), VALUE_MIDDLE);
    same(0, "all loops", far_value(&far, NO_HOLD, F2), VALUE_TOP);
    same(0, "the drums", far_value(&far, NO_HOLD, F3), far_wide(70));
    same(0, "the synth's length", far_value(&far, NO_HOLD, F4), VALUE_MIDDLE);
    hold = FX;
    far_held(&far, FX, now_ms);
    waits(20);
    ARRIVES(FAR_VALUES, 0, 90, 91, 92, 93, 94, 95, 96, 0);
    waits(20);
    ARRIVES(FAR_NAME, 32, 'F', 'X');
    waits(100);
    same(0, "TAIL", far_value(&far, FX, K1), far_wide(90));
    same(0, "REVERB while FX is held", far_value(&far, NO_HOLD, K1), 1280);
    far_turned(&far, FX, K1, 9000, now_ms);
    ARRIVES(FAR_VALUES, 0, 80);
    waits(100);
    same(0, "TAIL while it is turned", far_value(&far, FX, K1), 9000);
    ARRIVES(FAR_VALUES, 0, 70);
    waits(700);
    same(0, "TAIL after the turn keeps its fine place", far_value(&far, FX, K1), 9000);
    ARRIVES(FAR_VALUES, 0, 20);
    waits(100);
    same(0, "TAIL moved by somebody else", far_value(&far, FX, K1), 2560);
    hold = NO_HOLD;
    far_held(&far, NO_HOLD, now_ms);
    ARRIVES(FAR_VALUES, 0, 11, 20, 30, 40, 50, 60, 64, 64);
    waits(20);
    ARRIVES(FAR_NAME, 32, 'D', 'U', 'B');
    waits(100);
    same(0, "REVERB after FX", far_value(&far, NO_HOLD, K1), 1408);
    ARRIVES(FAR_VALUES, 0, 99, 99, 99, 99, 99, 99, 99, 99);
    waits(20);
    ARRIVES(FAR_NAME, 32, 'A', '1');
    waits(200);
    same(0, "REVERB while a pad is held", far_value(&far, NO_HOLD, K1), 1408);
}

static void rubbish(void)
{
    static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
    static const uint8_t HOLDS[5] = {NO_HOLD, FX, KNOB_BANK, PARA, FADER_BANK};
    uint8_t frame[48];
    srand(7);
    for (uint32_t i = 0; i < 300000; i++) {
        uint32_t bytes = 1u + (uint32_t)rand() % sizeof frame;
        for (uint32_t k = 0; k < bytes; k++) frame[k] = (uint8_t)(rand() & (rand() % 50 ? 127 : 255));
        for (uint32_t k = 0; k < 5u && k < bytes; k++) frame[k] = HEAD[k];
        if (bytes > 5u) frame[5] = (uint8_t)(rand() % 0x24);
        frame[bytes - 1u] = 0xF7;
        (void)far_message(&far, frame, bytes, now_ms);
        waits(20);
        if (i % 50 == 0) { hold = HOLDS[rand() % 5]; far_held(&far, hold, now_ms); far.picked = (uint8_t)rand(); }
        far_turned(&far, hold, (uint32_t)rand() % CONTROL_COUNT, rand() % 20000 - 1000, now_ms);
        screen_rect_t r;
        view.side = SIDE_MC420;
        if (i % 3u) view.take = SCR_NOBODY;
        view.page = (uint8_t)far_page_of(hold);
        view.held = hold != NO_HOLD;
        view.picked = (uint8_t)rand();
        screen_far(&shown, &far, hold, now_ms, &view);
        for (uint32_t k = 0; k < 4; k++) (void)screen_next(&glass, &view, &r, piece);
    }
}

static int32_t get(void *self, uint32_t at, uint32_t control) { return far_value(self, at, control); }
static void set(void *self, uint32_t at, uint32_t control, int32_t value) { far_turned(self, at, control, value, now_ms); }
static void holds(void *self, uint32_t button, int on) { (void)button; (void)on; far_held(self, controls_hold(&instrument.controls), now_ms); }
static void taps(void *self, uint32_t button) { (void)self; (void)button; }
static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }

static void presses(uint32_t button, int down)
{
    controls_button(&instrument.controls, button, down, now_ms);
    hold = controls_hold(&instrument.controls);
}

static void turns(uint32_t knob, int32_t by) { controls_knob_in(&instrument.controls, controls_hold(&instrument.controls), knob, by); screen_touch(&live, knob, now_ms); }

static uint32_t signs(uint32_t held)
{
    presses(held, 1);
    far_held(&far, held, now_ms);
    draws();
    waits(400);
    draws();
    return view.moves;
}

static void lets_go(uint32_t held)
{
    presses(held, 0);
    far_held(&far, NO_HOLD, now_ms);
    waits(20);
    ARRIVES(FAR_NAME, 32, 'D', 'U', 'B');
    waits(1600);
    draws();
}

static void moves_have_their_sign(void)
{
    ARRIVES(FAR_ANNOUNCE, 0, 12, 1, 0, 0);
    ARRIVES(FAR_TIME, 1, 1240 & 127, 1240 >> 7, 16, 0, 0, 0);
    ARRIVES(FAR_VALUES, 0, 40, 25, 60, 0, 30, 127, 64, 64, 0, 100, 0, 95);
    ARRIVES(FAR_NAME, 32, 'D', 'U', 'B');
    greets = 1;
    waits(200);
    draws();
    same(0, "no sign before one is told", view.moves, 0);
    ARRIVES(FAR_MOVES, 1 | 1 << 5, 1, 1 << 1, 1 << 1 | 1 << 2, 1 << 2, 0, 1 << 6);
    draws();
    same(0, "K1, K6, K8 and the synth's level", view.moves, 1 << K1 | 1 << K6 | 1 << K8 | 1 << F1);
    picture("moves-run-there");
    same(0, "PARA by the synth's numbers", (int)signs(PARA), 1 << K2 | 1 << F1 | 1 << F2);
    picture("moves-inside-the-synth");
    lets_go(PARA);
    same(0, "TYPE under PATCH", (int)signs(PATCH) >> K4 & 1, 1);
    lets_go(PATCH);
    same(0, "FX before its page is told", (int)signs(FX) & 255, 0);
    ARRIVES(FAR_MOVES, 1 << 1, 0, 0, 0, 0, 0, 0);
    ARRIVES(FAR_NAME, 32, 'F', 'X');
    draws();
    same(0, "FEEDBACK under FX", view.moves, 1 << K2);
    lets_go(FX);
    ARRIVES(FAR_MOVES, 0, 0, 0, 0, 0, 0, 0);
    draws();
    same(0, "no sign when all have ended", view.moves, 0);
    ARRIVES(FAR_MOVES, 127, 1, 127, 127, 127, 127, 127);
    draws();
    ARRIVES(FAR_ANNOUNCE, 0, 14, 1, 0, 0);
    draws();
    same(0, "no sign in a new session", view.moves, 0);
    for (int32_t dial = 0; dial < 128; dial++) {
        char text[16] = "";
        int32_t wanted = (dial * 24 + 63) / 127 - 12;
        scr_say_value(text, sizeof text, SCR_SEMITONES, 0, far_wide((uint32_t)dial), 0);
        same(0, "PITCH in whole semitones", atoi(text), wanted);
    }
    greets = 0;
}

static void volume_effects_of_its_loops(void)
{
    ARRIVES(FAR_ANNOUNCE, 0, 12, 1, 0, 0);
    ARRIVES(FAR_STATES, 3 | 3 << 3, 3, 3, 0, 0, 0, 0, 0, 0, 0);
    hold = FADER_BANK;
    instrument.far_means = 1u << 4;
    far.shapes = 1;
    far_held(&far, FADER_BANK, now_ms);
    ARRIVES(FAR_VALUES, 0, 0, 127, 0, 64, 0, 0, 0, 20);
    waits(100);
    draws();
    same(0, "a loop of the MC-420 has its volume page", view.extra->automation, AUTOMATION_HELD);
    same(0, "the loop meant", view.extra->loop, 4);
    same(0, "PUMP is off", view.extra->volumes[4][0], 0);
    same(0, "GATE is full", view.extra->volumes[4][1], 1024);
    same(0, "DROPS as told", view.extra->volumes[4][7], far_wide(20) * 1024 / VALUE_TOP);
    same(0, "K2 is GATE", scr_job(&view, K2), J_GATE);
    far_turned(&far, FADER_BANK, K1, 9000, now_ms);
    draws();
    same(0, "PUMP follows the hand at once", view.value[K1], 9000);
    waits(700);
    draws();
    same(0, "the MC-420 has the last word", view.value[K1], 0);
    picture("its-loop-and-volume-effects");
    instrument.far_means = 0;
    far.shapes = 0;
    draws();
    same(0, "no loop held, no such page", view.extra->automation, AUTOMATION_OFF);
    hold = NO_HOLD;
    far_held(&far, NO_HOLD, now_ms);
}

static void live_automation_shows(void)
{
    ARRIVES(FAR_ANNOUNCE, 0, 12, 1, 0, 0);
    ARRIVES(FAR_MODES, 0, 2);
    draws();
    same(0, "no live automation, no live page", view.extra->automation == AUTOMATION_LIVE, 0);
    ARRIVES(FAR_MODES, 1, 2);
    draws();
    same(0, "the MC-420's live automation shows its curves", view.extra->automation, AUTOMATION_LIVE);
    ARRIVES(FAR_MODES, 0, 2);
    draws();
    same(0, "the live page goes when the MC-420 stops", view.extra->automation == AUTOMATION_LIVE, 0);
    hold = NO_HOLD;
    far_held(&far, NO_HOLD, now_ms);
}

static void scenes(void)
{
    uint8_t drums[18] = {0, 0}, chords[18] = {1, 0}, bass[18] = {4, 0};
    for (uint32_t i = 0; i < 16; i++) { drums[2 + i] = i % 2 ? 5 | 2 << 3 : 7 | 3 << 3; chords[2 + i] = i % 8 < 3 ? 6 | 5 << 3 : 2; bass[2 + i] = 4 | 6 << 3; }
    ARRIVES(FAR_ANNOUNCE, 0, 12, 1, 0, 0);
    ARRIVES(FAR_STATES, 3 | 3 << 3, 4, 3, 0, 0, 0, 0, 0, 0, 0);
    ARRIVES(FAR_TIME, 1, 1240 & 127, 1240 >> 7, 16, 40, 0, 0);
    ARRIVES(FAR_LOOP, 0, FAR_PLAYS, 110, 0, 4, 40, 0);
    ARRIVES(FAR_LOOP, 1, FAR_PLAYS, 90, 0, 8, 40, 0);
    ARRIVES(FAR_LOOP, 2, FAR_MUTED, 90, 0, 2, 40, 0);
    ARRIVES(FAR_LOOP, 4, FAR_PLAYS, 100, 0, 2, 40, 0);
    ARRIVES(FAR_PLACES, 5, 0);
    ARRIVES(FAR_MODES, 3, 2);
    ARRIVES(FAR_NOT_THERE, 0, 0, 0, 1, 0);
    ARRIVES(FAR_VALUES, 0, 40, 25, 60, 0, 30, 127, 64, 64, 0, 100, 0, 95);
    ARRIVES(FAR_SYNTH, 45, 64);
    ARRIVES(FAR_SYNTH, 0, 40, 70, 30, 80, 20, 50, 64, 64, 10, 60, 90, 50, 100, 30, 9, 0, 100);
    ARRIVES(FAR_NAME, 32, 'D', 'U', 'B');
    ARRIVES(FAR_NAME, 34, 'G', 'L', 'A', 'S', 'S');
    ARRIVES(FAR_NAME, 35, 'P', 'A', 'D');
    ARRIVES(FAR_HOLDS, 1 | 2 << 3, 2, 2, 0, 0, 0, 0, 0, 0, 0);
    arrives(FAR_OUTLINE, drums, sizeof drums);
    arrives(FAR_OUTLINE, chords, sizeof chords);
    arrives(FAR_OUTLINE, bass, sizeof bass);
    greets = 1;
    far.picked = 1;
    draws();
    same(0, "keys alone give their sign", view.loop[4].sign, 'K');
    waits(1200);
    draws();
    picture("the-MC-420's-loops");
    turns(K6, -5200);
    draws();
    picture("LOWPASS-turned");
    waits(2000);
    presses(FX, 1);
    draws();
    waits(20);
    ARRIVES(FAR_VALUES, 0, 64, 52, 40, 44, 64, 0, 40, 0);
    ARRIVES(FAR_NAME, 32, 'F', 'X');
    waits(400);
    draws();
    same(0, "TAIL under FX", view.value[K1], VALUE_MIDDLE);
    same(0, "knob 8 is not there", view.missing, 128);
    picture("FX-held-there");
    presses(FX, 0);
    waits(20);
    ARRIVES(FAR_VALUES, 0, 40, 25, 60, 0, 30, 87, 64, 64);
    ARRIVES(FAR_NAME, 32, 'D', 'U', 'B');
    waits(200);
    same(0, "REVERB again", far_value(&far, NO_HOLD, K1), far_wide(40));
    presses(PARA, 1);
    waits(400);
    draws();
    turns(K2, 1500);
    ARRIVES(FAR_SYNTH_TEXT, 1, '6', '6', ' ', '%');
    draws();
    same(0, "its text", view.given[K2] && !strcmp(view.given[K2], "66 %"), 1);
    picture("MOTION-turned-there");
    presses(PARA, 0);
    waits(1600);
    ARRIVES(FAR_SYNTH, 1, 10);
    draws();
    same(0, "a control without a number takes no text", view.given[K1] != 0, 0);
    presses(GLOBE, 1);
    waits(400);
    ARRIVES(FAR_TIME, 1, 1240 & 127, 1240 >> 7, 16, 0, 0, 0);
    draws();
    same(0, "the saved places", view.filled, 5);
    picture("GLOBE-held-there");
    presses(GLOBE, 0);
    waits(1600);
    ARRIVES(FAR_HOLD, 1, 1, 25, 0, 72, 1);
    waits(900);
    ARRIVES(FAR_TIME, 1, 1240 & 127, 1240 >> 7, 16, 0, 0, 0);
    draws();
    same(0, "erasing loop 2", view.erases, 1);
    same(0, "after 1.15 of 2 seconds", view.progress, 57);
    picture("erasing-there");
    ARRIVES(FAR_HOLD, 0, 0, 0, 0, 0, 0);
    ARRIVES(FAR_STATES, 3 | 3 << 3, 4 | 1 << 3, 3, 0, 0, 0, 0, 0, 0, 0);
    ARRIVES(FAR_LOOP, 3, FAR_RECORDS, 127, 0, 0, 0, 0);
    waits(1300);
    draws();
    same(0, "the take", view.take, 3);
    picture("a-take-runs-there");
    greets = 0;
    arrives(FAR_BYE, drums, 0);
    draws();
    same(0, "the link", view.link, SCR_LINK_LOST);
    same(0, "a take nobody hears of", view.take, SCR_NOBODY);
    picture("the-link-is-lost");
}

int main(int count, char **words)
{
    static snd_rig_t rig;
    static uint8_t tape[66400];
    static int16_t room[SND_REVERB_WORDS];
    const provider_t other = {&far, get, set, holds, taps};
    folder = count > 2 ? words[2] : ".";
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&instrument, &rig, sent, 0);
    far_start(&far);
    instrument.controls.provider[SIDE_MC420] = &other;
    controls_side(&instrument.controls, SIDE_MC420);
    route_far(&instrument.route, 1);
    setvbuf(stdout, 0, _IOLBF, 0);
    screen_start(&glass);
    replay(count > 1 ? words[1] : "messages.txt");
    far_start(&far);
    a_loop_moves();
    far_start(&far);
    pages_keep_their_values();
    far_start(&far);
    moves_have_their_sign();
    far_start(&far);
    volume_effects_of_its_loops();
    far_start(&far);
    live_automation_shows();
    far_start(&far);
    scenes();
    rubbish();
    printf("the MC-420's side: %u recorded messages, %u checks, %u wrong; 300000 broken messages read nothing outside; %zu bytes for its state, %zu for its view\n", frames, checks, bad, sizeof far, sizeof shown);
    return bad != 0;
}
