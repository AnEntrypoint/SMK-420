/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "player.h"
#include "shown.h"

enum { TAPE = 66400, FRAMES = 32 };
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static screen_live_t live;
static screen_view_t view;
static screen_t glass;
static uint16_t dots[240 * 240], piece[SCR_PIXELS];
static screen_shown_t shown;
static uint64_t frames;
static uint32_t bad, checks, pictures;
static const char *folder;

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static uint32_t ms(void) { return (uint32_t)(frames * 10u / 441u); }

static void look(void)
{
    screen_rect_t r;
    screen_player(&live, &in, ms(), &view);
    for (uint32_t turns = 0; turns < 2000 && (screen_next(&glass, &view, &r, piece) ? 1 : (r.w = 0, screen_busy(&glass))); turns++)
        for (uint32_t i = 0; r.w && i < (uint32_t)r.w * r.h; i++) dots[(r.y + i / r.w) * 240u + r.x + i % r.w] = piece[i];
    screen_shown(&view, &shown);
}

static void pass(uint32_t for_ms)
{
    for (uint32_t until = ms() + for_ms; ms() < until;) { instrument_run(&in, ms(), FRAMES); frames += FRAMES; if (frames / FRAMES % 14u == 0) look(); }
    look();
}

static void reads(const char *what, const char *where, const char *wanted)
{
    checks++;
    if (!strcmp(where, wanted)) return;
    bad++;
    printf("%s: \"%s\" instead of \"%s\"\n", what, where, wanted);
}

static void picture(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%02u-%s.ppm", folder, ++pictures, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6 240 240 255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint32_t c = (uint32_t)(dots[i] >> 8 | (dots[i] & 255u) << 8);
        fputc((int)((c >> 11) * 255u / 31u), f);
        fputc((int)((c >> 5 & 63u) * 255u / 63u), f);
        fputc((int)((c & 31u) * 255u / 31u), f);
    }
    fclose(f);
}

static void key(uint32_t at, uint32_t for_ms) { instrument_key(&in, at, 100); pass(for_ms); instrument_key(&in, at, 0); }
static void hold(uint32_t button, uint32_t for_ms) { instrument_button(&in, button, 1); pass(for_ms); }
static void let_go(uint32_t button) { instrument_button(&in, button, 0); pass(20); }
static void turn(uint32_t knob, int32_t by) { instrument_turn(&in, knob, by); screen_touch(&live, knob, ms()); pass(20); }

static void take(uint32_t drums)
{
    instrument_button(&in, REC, 1);
    instrument_button(&in, REC, 0);
    for (uint32_t step = 0; step < 16u; step++) {
        uint32_t at = drums ? step % 4u ? 6u : 0u : 14u + step * 5u % 9u;
        key(at, 60);
        pass(65);
    }
    instrument_button(&in, REC, 1);
    instrument_button(&in, REC, 0);
    pass(20);
}

int main(int count, char **words)
{
    folder = count > 1 ? words[1] : ".";
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    memset(&view, 0, sizeof view);
    screen_start(&glass);
    pass(50);
    reads("sound", shown.line[2], "ROUND");
    reads("family", shown.line[4], "BASS");
    picture("switched-on");
    hold(REC, 30); let_go(REC);
    checks++;
    if (view.take != 0) { bad++; printf("no take\n"); }
    hold(BACK, 30); let_go(BACK); pass(1600);
    take(1);
    take(0);
    pass(1600);
    picture("two-loops-of-its-own");
    turn(K4, -5000);
    reads("the knob", shown.line[4], "LOWPASS");
    checks++;
    if (!(view.moves >> K4 & 1u)) { bad++; printf("the move is not shown\n"); }
    picture("the-filter-turned");
    pass(1600);
    hold(FX, 400);
    turn(K3, 3000);
    reads("mod rate", shown.dial[K3].text, SCR_MOD_NAME[job_place(J_MOD_RATE, in.now.value[0][J_MOD_RATE])]);
    pass(1600);
    picture("FX-held");
    instrument_key(&in, LOW_D, 100); pass(30);
    reads("a throw", shown.line[2], "THROW DLY");
    picture("FX,-a-throw");
    instrument_key(&in, LOW_D, 0);
    let_go(FX); pass(300);
    hold(PARA, 400);
    picture("PARA-held");
    turn(F1, 0);
    let_go(PARA); pass(1600);
    hold(GLOBE, 400);
    key(LOW_DS, 30); key(LOW_CS, 30);
    reads("the gate", shown.mode[0], "1/2 BEAT");
    reads("lengths", shown.mode[1], "ANY BEAT");
    picture("GLOBE-held");
    let_go(GLOBE); pass(1600);
    hold(CHORD, 400); key(LOW_B, 30);
    reads("the chord", shown.line[2], "DUB MINOR");
    let_go(CHORD);
    hold(SCALE, 400); key(LOW_D, 30); let_go(SCALE); pass(1600);
    reads("what is on", shown.line[5], "CHORD D MINOR");
    picture("chord-and-scale-on");
    hold(FADER_BANK, 400); key(LOW_C, 30);
    reads("the drum", shown.line[2], "KICK");
    picture("a-drum-picked");
    instrument_pad(&in, 1, 100); instrument_pad(&in, 1, 0); pass(30);
    reads("the loop", shown.line[2], "LOOP 2");
    reads("its level", shown.dial[F2].name, "LOOP 2");
    picture("a-loop-picked");
    let_go(FADER_BANK); pass(1600);
    hold(SEQ, 400);
    picture("SEQ-held");
    let_go(SEQ); pass(100);
    instrument_pad(&in, 1, 100); pass(500);
    reads("erasing", shown.line[4], "ERASE 2");
    picture("erasing");
    pass(700); instrument_pad(&in, 1, 0); pass(100);
    hold(BACK, 30); let_go(BACK);
    reads("undo", shown.line[2], "LOOP 2");
    picture("undo");
    pass(1600);
    hold(REC, 30); let_go(REC);
    key(16, 300); pass(1300);
    picture("a-take-runs");
    printf("the real instrument on the screen: %u checks, %u wrong; view with live %zu bytes\n", checks, bad, sizeof live + sizeof view);
    return bad != 0;
}
