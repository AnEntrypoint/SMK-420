/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "far.h"

static screen_far_t far;
static screen_view_t view;
static screen_t glass;
static uint16_t piece[SCR_PIXELS];
static uint32_t bad, checks, now64, now_ms, frames, side;
static struct { int state[FAR_LOOPS], volume[FAR_LOOPS], holds[FAR_LOOPS], undo, undo_loop, limits, value[FAR_DIALS]; char name[3][12]; } told;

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
    screen_far(&far, now64, now_ms, 0, &view);
    for (uint32_t i = 0; i < 3000 && (screen_next(&glass, &view, &r, piece) || screen_busy(&glass)); i++) ;
    if (screen_busy(&glass)) { bad++; printf("the glass never settles\n"); }
}

static void compare(uint32_t line)
{
    static const uint8_t SHOWN[5] = {SCR_EMPTY, SCR_RECORDS, SCR_RECORDS, SCR_PLAYS, SCR_MUTED};
    for (uint32_t i = 0; i < 16u; i++) {
        same(line, "a state", view.loop[i].state, SHOWN[told.state[i]]);
        if (told.state[i]) same(line, "a volume", view.loop[i].level, told.volume[i]);
        if (told.state[i] >= FAR_PLAYS) same(line, "what a loop holds", far.holds[i], told.holds[i]);
    }
    same(line, "undo", far.undo, told.undo);
    same(line, "the loop of undo", far.undo_loop, told.undo_loop);
    same(line, "limiting", view.limits, told.limits);
    for (uint32_t i = 0; i < 8u && side; i++) same(line, "a value", far.dial[i], told.value[i]);
    same(line, "the names", strcmp(far.name[0], told.name[0]) || strcmp(far.name[2], told.name[1]) || strcmp(far.name[1], told.name[2]), 0);
}

static void state_told(char *words)
{
    int a, b, c, d, e;
    char text[12];
    if (sscanf(words, "loop %d %d %d %d %d", &a, &b, &c, &d, &e) == 5) { told.state[a] = b; told.volume[a] = c; if (!b) told.holds[a] = 0; }
    else if (sscanf(words, "holds %d %d", &a, &b) == 2) told.holds[a] = b;
    else if (sscanf(words, "undo %d %d", &a, &b) == 2) { told.undo = a; told.undo_loop = b; }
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
        if (words[0] != 'd' && came && waited >= 300u) { draws(); if (words[0] != 't') compare(line); waited = came = 0; }
        if (words[0] == 's') state_told(words + 2);
        unsigned type, first, second, third, fourth;
        if (sscanf(words, "u F0 7D 4D 34 01 %x %x %x %x %x", &type, &first, &second, &third, &fourth) == 5 && (type == 0x41 || type == 0x42)) side = (type == 0x41 ? fourth : first) & 1u;
        if (words[0] == 't') { waited = (uint32_t)atoi(words + 2); now_ms += waited; now64 += waited * 128u / 1000u; }
        if (words[0] != 'd') continue;
        uint8_t frame[64];
        uint32_t bytes = 0;
        for (char *at = words + 2, *end; bytes < sizeof frame; at = end) { unsigned long byte = strtoul(at, &end, 16); if (end == at) break; frame[bytes++] = (uint8_t)byte; }
        frames++;
        came = 1;
        if (!screen_far_message(&far, frame, bytes, now64)) { bad++; printf("line %u: a message is not understood\n", line); }
    }
    fclose(f);
    draws();
    same(line, "the link after BYE", view.link, SCR_LINK_LOST);
}

static void a_loud_loop_at_half_speed(void)
{
    uint8_t outline[25] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, FAR_OUTLINE, 2, 0, 7}, loop[14] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, FAR_LOOP, 2, FAR_PLAYS, 127, 0, 8, 0, 0, 0xF7};
    outline[24] = 0xF7;
    checks += 3;
    if (!screen_far_message(&far, loop, sizeof loop, now64) || !screen_far_message(&far, outline, sizeof outline, now64)) { bad++; printf("a loop's outline is refused\n"); }
    uint32_t first = scr_level_of(far.outline[2], far.groups[2] * 32u, 0, far.length[2], 127), later = scr_level_of(far.outline[2], far.groups[2] * 32u, 32, far.length[2], 127);
    if (far.length[2] != 1024 || first != SCR_STEPS || later) { bad++; printf("a loop of 16 beats with one group: length %d, first %u, later %u\n", far.length[2], first, later); }
}

static void rubbish(void)
{
    uint8_t frame[40];
    srand(7);
    for (uint32_t i = 0; i < 400000; i++) {
        uint32_t bytes = 1u + (uint32_t)rand() % sizeof frame;
        for (uint32_t k = 0; k < bytes; k++) frame[k] = (uint8_t)(rand() & (rand() % 50 ? 127 : 255));
        static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
        for (uint32_t k = 0; k < 5u && k < bytes; k++) frame[k] = HEAD[k];
        if (bytes > 5u) frame[5] = (uint8_t)(rand() % 0x24);
        frame[bytes - 1u] = 0xF7;
        (void)screen_far_message(&far, frame, bytes, now64);
        now64 += 3; now_ms += 20;
        view.held = (uint8_t)(rand() & 1);
        view.page = view.held ? PAGE_FX : PAGE_FIXED;
        screen_far(&far, now64, now_ms, (uint32_t)rand() % 16u, &view);
        screen_rect_t r;
        (void)screen_next(&glass, &view, &r, piece);
    }
}

int main(int count, char **words)
{
    memset(&view, 0, sizeof view);
    view.touched = view.erases = SCR_NOBODY;
    view.side = SIDE_MC420;
    view.keys_to = view.low_to = SCR_TO_MC420;
    view.flags = "";
    screen_start(&glass);
    replay(count > 1 ? words[1] : "messages.txt");
    a_loud_loop_at_half_speed();
    rubbish();
    printf("the MC-420's side from the recorded conversation: %u messages, %u checks, %u wrong; 400000 broken messages read nothing outside; %zu bytes\n", frames, checks, bad, sizeof far);
    return bad != 0;
}
