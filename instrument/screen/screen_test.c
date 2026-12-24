/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "live.h"
#include "shown.h"

typedef struct { screen_t screen; uint16_t glass[240 * 240]; double wire_us, longest_us; uint32_t pieces; } panel_t;

static uint16_t scratch[SCR_PIXELS];
static const char *folder;
static int failures;

static double wire_time(const screen_rect_t *r) { return (11 + 2.0 * r->w * r->h) * 8 / 12 + 10; }

static int one_piece(panel_t *p, const screen_view_t *v)
{
    screen_rect_t r;
    while (!screen_next(&p->screen, v, &r, scratch)) if (!screen_busy(&p->screen)) return 0;
    if (!r.w || !r.h || r.x + r.w > 240 || r.y + r.h > 240 || r.w * r.h > SCR_PIXELS) { printf("bad piece %d %d %d %d\n", r.x, r.y, r.w, r.h); exit(1); }
    for (int y = 0; y < r.h; y++) for (int x = 0; x < r.w; x++) p->glass[(r.y + y) * 240 + r.x + x] = scratch[y * r.w + x];
    double us = wire_time(&r);
    p->wire_us += us;
    p->pieces++;
    if (us > p->longest_us) p->longest_us = us;
    return 1;
}

static void settle(panel_t *p, const screen_view_t *v)
{
    for (int i = 0; i < 2000; i++) if (!one_piece(p, v)) return;
    printf("never settles\n");
    exit(1);
}

static void fresh(panel_t *p) { memset(p, 0, sizeof *p); screen_start(&p->screen); }

static void picture(const char *name, const screen_view_t *v)
{
    static panel_t p;
    char path[512];
    fresh(&p);
    settle(&p, v);
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = (uint16_t)(p.glass[i] >> 8 | p.glass[i] << 8);
        fputc((c >> 11) * 255 / 31, f);
        fputc((c >> 5 & 63) * 255 / 63, f);
        fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}

static void nothing_plays(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part; (void)note; (void)velocity; (void)pad; }

static screen_view_t playing(void)
{
    screen_view_t v = {.beat = 64 * 34 + 40, .tempo = 1240, .runs = 1, .link = SCR_LINK_THERE, .take = SCR_NOBODY, .picked = 1, .next_free = 5,
        .touched = SCR_NOBODY, .erases = SCR_NOBODY, .sound = "ROUND", .family = "BASS", .flags = "C MINOR", .page = PAGE_FIXED,
        .loud = {80, 95, 110}, .filled = 31, .bars_at = 3, .bars_of = 8};
    static const int32_t VALUES[12] = {4200, 2600, 11400, 5200, 6100, 3000, 8192, 9800, 12288, 12288, 11000, 8192}, BASES[12] = {0, 0, 11400, 8192, 4096, 3000, 8192, 8192, 12288, 12288, 12288, 8192};
    static const uint8_t STATE[16] = {2, 2, 2, 3, 2, 0, 0, 0, 2, 3}, LEVEL[16] = {97, 90, 60, 100, 97, 0, 0, 0, 40, 100}, LOUD[16] = {4, 3, 1, 0, 2, 0, 0, 0, 1, 0};
    static const uint16_t LENGTH[16] = {256, 512, 1024, 512, 2048, 0, 0, 0, 128, 256};
    static const char SIGN[17] = "DBSLP   DB      ";
    memcpy(v.value, VALUES, sizeof VALUES);
    memcpy(v.base, BASES, sizeof BASES);
    for (int i = 0; i < 16; i++) v.loop[i] = (scr_loop_t){.state = STATE[i], .coming = STATE[i], .level = LEVEL[i], .loud = LOUD[i], .length = LENGTH[i], .sign = SIGN[i] == ' ' ? 0 : SIGN[i]};
    v.given[K3] = "1/8.";
    v.moves = 1 << K4;
    v.cutoff = v.value[3];
    v.resonance = v.value[4];
    v.envelope[0] = 1500; v.envelope[1] = 8000; v.envelope[2] = 9000; v.envelope[3] = 6000;
    return v;
}

static screen_view_t holding(screen_view_t v, uint32_t page, uint32_t touched)
{
    v.held = 1;
    v.page = (uint8_t)page;
    v.touched = (uint8_t)touched;
    return v;
}

static uint32_t dice(uint32_t sides) { static uint32_t seed = 7; seed = seed * 1103515245u + 12345u; return (seed >> 16) % sides; }

static void live_loops(void)
{
    static loops_t l;
    static screen_live_t live;
    static panel_t p;
    screen_view_t v = playing();
    uint8_t volume[LOOP_COUNT];
    uint32_t now = 777, wrong = 0, heard = 0;
    memset(volume, 127, sizeof volume);
    memset(v.loop, 0, sizeof v.loop);
    loops_start(&l, nothing_plays, 0);
    l.top = now;
    fresh(&p);
    loops_record(&l, 0, now, 0);
    for (uint32_t step = 0; step < 4000; step++, now += 60) {
        uint32_t pad = dice(LOOP_COUNT);
        if (step % 8u == 0) loops_note(&l, step % 3u ? DRUM_PART : 1u, step % 3u ? step / 8u % 12u : 40u + dice(24), 60u + dice(60), now);
        if (step % 8u == 5) for (uint32_t note = 0; note < 128u && l.take != NO_PAD; note++) for (uint32_t part = 0; part <= DRUM_PART; part++) loops_note(&l, part, note, 0, now);
        if (step % 256u == 255u) { if (l.take != NO_PAD) loops_finish(&l, now, step == 255u); else loops_record(&l, loops_free_pad(&l, pad), now, 0); }
        if (step % 97u == 0) loop_mute_at(&l, pad, now + 3840u);
        if (step % 611u == 0) loops_erase(&l, pad, now);
        if (step % 701u == 0) loops_undo(&l, NO_PAD, now);
        loops_run(&l, now, now + 60u);
        screen_loops(&live, &l, now, step * 30u, 0, volume, &v);
        for (uint32_t i = 0; i < 6; i++) one_piece(&p, &v);
        for (uint32_t i = 0; i < LOOP_COUNT; i++) {
            const loop_t *loop = &l.loop[i];
            const scr_loop_t *seen = &v.loop[i];
            heard += seen->loud > 0;
            if ((loop->state == LOOP_EMPTY) != (seen->state == SCR_EMPTY)) wrong++;
            if (!loop_full(loop) || (int32_t)(loop->origin - now) > 0) continue;
            uint32_t period = loop_period(loop), at = loop_position(loop, now) % period * 100u / period, drawn = (v.beat - seen->start) % seen->length * 100u / seen->length, away = at > drawn ? at - drawn : drawn - at;
            if (away > 7u && away < 93u) wrong++;
        }
    }
    if (wrong || !heard) { printf("the live loops are drawn wrong %u times, a level was seen %u times\n", wrong, heard); failures++; }
    else printf("4000 moments of a running loop player: every place and state is the player's own\n");
    picture("31-from-the-real-loop-player", &v);
}

static loops_t shared;
static volatile int over;

static void *changes_the_loops(void *none)
{
    volatile uint8_t *take = &shared.take, *chain = &shared.loop[3].chain, *state = &shared.loop[3].state;
    volatile uint16_t *next = &shared.note[7].next, *head = &shared.chain[3].head;
    while (!over) {
        *take = 3; *chain = 3; *state = LOOP_WAITING; *next = 7; *head = 7;
        *take = NO_PAD; *chain = NO_CHAIN; *state = LOOP_PLAYING; *next = NO_NOTE; *head = NO_NOTE;
    }
    return none;
}

static void loops_changed_meanwhile(void)
{
    static screen_live_t live;
    screen_view_t v = playing();
    uint8_t volume[LOOP_COUNT];
    pthread_t other;
    memset(volume, 127, sizeof volume);
    loops_start(&shared, nothing_plays, 0);
    shared.loop[3].content = shared.loop[3].copied = 3840;
    pthread_create(&other, 0, changes_the_loops, 0);
    for (uint32_t i = 0; i < 200000; i++) screen_loops(&live, &shared, 5000 + i, i, 3, volume, &v);
    over = 1;
    pthread_join(other, 0);
    printf("200000 looks at loops that change meanwhile: nothing read outside, nothing hangs\n");
}

static int32_t kept[2][BUTTON_COUNT + 1][CONTROL_COUNT];
static uint32_t kept_row(uint32_t hold) { return hold == NO_HOLD ? BUTTON_COUNT : hold; }
static int32_t kept_get(void *self, uint32_t hold, uint32_t control) { return ((int32_t (*)[CONTROL_COUNT])self)[kept_row(hold)][control]; }
static void kept_set(void *self, uint32_t hold, uint32_t control, int32_t value) { ((int32_t (*)[CONTROL_COUNT])self)[kept_row(hold)][control] = value; }
static void kept_hold(void *self, uint32_t button, int on) { (void)self; (void)button; (void)on; }
static void kept_tap(void *self, uint32_t button) { (void)self; (void)button; }

static void live_controls(void)
{
    static const provider_t BOTH[2] = {{kept[0], kept_get, kept_set, kept_hold, kept_tap}, {kept[1], kept_get, kept_set, kept_hold, kept_tap}};
    static screen_live_t live;
    controls_t c;
    screen_view_t v = playing();
    int before = failures;
    for (uint32_t side = 0; side < 2; side++) for (uint32_t row = 0; row <= BUTTON_COUNT; row++) for (uint32_t i = 0; i < CONTROL_COUNT; i++) kept[side][row][i] = (int32_t)(side * 8000u + row * 100u + i);
    controls_start(&c, &BOTH[0], &BOTH[1], 0);
    screen_controls(&live, &c, 10, &v);
    failures += v.held || v.page != PAGE_FIXED || v.touched != SCR_NOBODY || v.value[K1] != 1800 || v.cutoff != 1803;
    controls_button(&c, FX, 1, 20);
    screen_controls(&live, &c, 20, &v);
    failures += v.held || v.page != PAGE_FIXED;
    screen_controls(&live, &c, 20 + SCR_HOLD_MS, &v);
    failures += !v.held || v.page != PAGE_FX || v.value[K2] != 1401;
    controls_knob_in(&c, controls_hold(&c), K2, 50);
    screen_touch(&live, K2, 230);
    screen_controls(&live, &c, 230, &v);
    failures += v.touched != K2 || v.value[K2] != 1451;
    screen_controls(&live, &c, 1730, &v);
    failures += v.touched != SCR_NOBODY;
    screen_touch(&live, K2, 1800);
    controls_button(&c, FX, 0, 1810);
    screen_controls(&live, &c, 1810, &v);
    failures += v.held || v.touched != SCR_NOBODY;
    controls_side(&c, SIDE_MC420);
    controls_button(&c, FX, 1, 1815);
    screen_controls(&live, &c, 1816, &v);
    failures += v.held;
    screen_touch(&live, K2, 1817);
    screen_controls(&live, &c, 1817, &v);
    failures += !v.held || v.touched != K2;
    controls_button(&c, FX, 0, 1818);
    screen_controls(&live, &c, 1820, &v);
    failures += v.side != SIDE_MC420 || v.value[K1] != 9800 || v.cutoff != 9805 || v.envelope[0] != 8000 + 100 * PARA + F1;
    if (failures != before) printf("the live controls are shown wrong %d times\n", failures - before);
}

static void words(void)
{
    screen_view_t v = holding(playing(), PAGE_FX, K2);
    static screen_shown_t shown;
    v.value[K2] = VALUE_TOP;
    screen_shown(&v, &shown);
    if (sizeof shown != 696 || shown.dial[K2].tenths != 1100 || strcmp(shown.dial[K2].name, "FEEDBACK") || strcmp(shown.dial[K2].text, "110") || strcmp(shown.choice[4], "FRZ") || strcmp(shown.line[2], "110"))
        { printf("shown is wrong: %zu bytes, %d, %s, %s, %s, %s\n", sizeof shown, shown.dial[K2].tenths, shown.dial[K2].name, shown.dial[K2].text, shown.choice[4], shown.line[2]); failures++; }
    v = holding(playing(), PAGE_GLOBE, SCR_NOBODY);
    v.modes[SCR_MODE_GATE] = "1/2 BEAT";
    v.modes[SCR_MODE_LENGTHS] = "ANY BEAT";
    v.modes[SCR_MODE_IN1] = "PLAIN";
    v.modes[SCR_MODE_IN2] = "FX";
    screen_shown(&v, &shown);
    if (strcmp(shown.mode[0], "1/2 BEAT") || strcmp(shown.mode[1], "ANY BEAT") || strcmp(shown.mode[2], "PLAIN") || strcmp(shown.mode[3], "FX")) { printf("the modes are shown wrong\n"); failures++; }
}

int main(int count, char **arguments)
{
    folder = count > 1 ? arguments[1] : ".";
    words();
    live_loops();
    live_controls();
    loops_changed_meanwhile();
    return failures != 0;
}
