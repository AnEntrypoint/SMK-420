/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdlib.h>
#include "agree.h"
#include "far.h"

static instrument_t instrument;
static screen_live_t live;
static screen_far_t far_shown;
static screen_t screen;
static uint16_t wire[READ_DOTS];
static uint8_t pixels[READ_DOTS * 2], lights[PAD_COUNT * 4];
static agree_t all;
static const struct { char name[12]; void *at; uint32_t size; } WANTS[] = {{"instrument", &instrument, sizeof instrument}, {"live", &live, sizeof live}, {"far_shown", &far_shown, sizeof far_shown}, {"screen", &screen, sizeof screen}};
enum { WANTED = sizeof WANTS / sizeof *WANTS };

static void take(void *to, size_t bytes) { if (fread(to, 1, bytes, stdin) != bytes) { fprintf(stderr, "a record ends in its middle\n"); exit(2); } }
static uint32_t number(uint32_t bytes) { uint8_t b[4] = {0}; take(b, bytes); return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

int main(int count, char **words)
{
    if (count > 1 && !strcmp(words[1], "--wants")) { for (uint32_t n = 0; n < WANTED; n++) printf("%s\n", WANTS[n].name); return 0; }
    if (count > 1 && !strcmp(words[1], "--sizes")) { for (uint32_t n = 0; n < WANTED; n++) printf("%s %u\n", WANTS[n].name, WANTS[n].size); return 0; }
    uint32_t turns = 0, touched = 0;
    char head[4];
    all.patient_ms = 100;
    while (fread(head, 1, 4, stdin) == 4) {
        uint32_t found = 0;
        if (memcmp(head, "GLS1", 4)) { fprintf(stderr, "not a record\n"); return 2; }
        (void)number(4); (void)number(4);
        for (uint32_t left = number(2); left--;) {
            char name[256] = "";
            take(name, number(1));
            uint32_t size = number(4), n = 0;
            while (n < WANTED && strcmp(name, WANTS[n].name)) n++;
            if (n == WANTED || size != WANTS[n].size) { fprintf(stderr, "%s has %u bytes in the package and %u here: glass_read is of another commit\n", name, size, n < WANTED ? WANTS[n].size : 0u); return 2; }
            take(WANTS[n].at, size);
            found |= 1u << n;
        }
        if (found != (1u << WANTED) - 1u) { fprintf(stderr, "a variable is missing\n"); return 2; }
        take(pixels, sizeof pixels);
        take(lights, sizeof lights);
        for (uint32_t n = 0; n < READ_DOTS; n++) wire[n] = (uint16_t)(pixels[2u * n] << 8 | pixels[2u * n + 1u]);
        colour_t light[PAD_COUNT];
        for (uint32_t n = 0; n < PAD_COUNT; n++) light[n] = (colour_t){lights[4u * n + 2u], lights[4u * n + 1u], lights[4u * n]};
        uintptr_t apart = (uintptr_t)screen.extra - (uintptr_t)screen.notes, together = __builtin_offsetof(screen_live_t, extra) - __builtin_offsetof(screen_live_t, outline);
        screen.extra = screen.extra && apart != together ? &far_shown.extra : &live.extra;
        if (screen.notes) screen.notes = (const uint8_t (*)[SCREEN_PARTS])live.outline;
        if (instrument.turns != turns) { turns = instrument.turns; touched = instrument.touched_ms; agree_turned(&all, instrument.turned, instrument.ms); if (instrument.turned < CONTROL_KNOBS && (int32_t)(instrument.touched_ms - instrument.knob_ms[instrument.turned]) > 0) agree_touch(&all, instrument.ms); }
        else if (instrument.touched_ms != touched) { touched = instrument.touched_ms; agree_touch(&all, instrument.ms); }
        if (screen.scene >= (uint32_t)STAGE_SCENES || screen_busy(&screen)) { (void)agree_travels(&all, &screen, wire, instrument.ms); printf("{\"wrong\":[],\"drawing\":true}\n"); fflush(stdout); continue; }
        agree(&all, &screen, wire, &instrument, light, instrument.ms);
        printf("{\"wrong\":[%s],\"drawing\":false,\"reading\":", all.list);
        read_tell_open(stdout, instrument.ms, &screen, wire);
        printf("}\n");
        fflush(stdout);
    }
    return 0;
}
