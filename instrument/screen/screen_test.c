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

static loops_t loops;
static scr_strip_t bass, drums, taking, sound;

static void put(uint32_t pad, uint32_t state, uint32_t bars, const uint16_t (*notes)[4], uint32_t count)
{
    loop_t *p = &loops.loop[pad];
    p->state = (uint8_t)state;
    p->chain = (uint8_t)chain_new(&loops);
    p->content = p->copied = (uint16_t)(bars * 3840u);
    for (uint32_t i = 0; i < count; i++)
        chain_add(&loops, p->chain, (note_t){.at = (uint16_t)(notes[i][0] * 240u), .length = (uint16_t)(notes[i][1] * 200u), .note = (uint8_t)notes[i][2], .velocity = 100, .part = (uint8_t)notes[i][3]});
}

static void nothing_plays(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part; (void)note; (void)velocity; (void)pad; }

static void strips(void)
{
    static const uint16_t BASS[14][4] = {{0, 2, 36, 0}, {3, 1, 36, 0}, {6, 2, 39, 0}, {10, 1, 34, 0}, {12, 3, 36, 0}, {16, 2, 36, 0}, {19, 1, 48, 0}, {22, 2, 43, 0}, {26, 1, 41, 0}, {28, 4, 34, 0}};
    static const uint8_t OUTLINE[SCR_PARTS_MOST] = {7, 5, 3, 2, 6, 4, 2, 1, 7, 5, 4, 2, 6, 3, 2, 4, 7, 5, 3, 2, 6, 4, 2, 1, 7, 6, 5, 4, 5, 6, 7, 7};
    uint16_t beat[48][4];
    uint32_t hits = 0;
    for (uint32_t step = 0; step < 16; step++) {
        if (step % 4u == 0) memcpy(beat[hits++], (uint16_t[4]){(uint16_t)step, 1, 0, DRUM_PART}, 8);
        if (step % 8u == 4) memcpy(beat[hits++], (uint16_t[4]){(uint16_t)step, 1, 3, DRUM_PART}, 8);
        if (step % 2u) memcpy(beat[hits++], (uint16_t[4]){(uint16_t)step, 1, 6, DRUM_PART}, 8);
        if (step % 4u == 2) memcpy(beat[hits++], (uint16_t[4]){(uint16_t)step, 1, 10, DRUM_PART}, 8);
    }
    loops_start(&loops, nothing_plays, 0);
    put(0, LOOP_PLAYING, 1, beat, hits);
    put(1, LOOP_PLAYING, 2, BASS, 10);
    put(5, LOOP_RECORDING, 4, BASS, 9);
    if (scr_strip_loop(&drums, &loops, 0, 1920) != 120 || drums.count != hits) { printf("the strip of loop 1 is wrong: %d marks\n", drums.count); failures++; }
    if (scr_strip_loop(&bass, &loops, 1, 5760) != 180 || bass.count != 10) { printf("the strip of loop 2 is wrong: %d marks\n", bass.count); failures++; }
    uint8_t part[SCR_PARTS_MOST];
    scr_outline_loop(part, &loops, 0);
    if (!part[0] || !part[8] || part[1] || scr_level(part, 0, 256, 127) < 3 || scr_level(part, 0, 256, 0) || scr_level(part, 0, 256, 30) != 3 || scr_level(part, 0, 256, 4) != 1 || scr_quieter(127) || scr_quieter(64) < 5) { printf("the outline of loop 1 is wrong\n"); failures++; }
    uint16_t before = bass.revision;
    {
        static const scr_window_t WITHOUT_DRUMS = {0, 1920, 40, 50, 0}, WITH_A_KICK = {0, 1920, 40, 50, 1};
        note_t late = {.part = DRUM_PART, .note = 0, .length = 40};
        scr_strip_t few = {0};
        scr_strip_note(&few, &late, 100, &WITHOUT_DRUMS);
        late.note = 5;
        scr_strip_note(&few, &late, 100, &WITH_A_KICK);
        late = (note_t){.part = 0, .note = 90, .length = 40};
        scr_strip_note(&few, &late, 100, &WITH_A_KICK);
        late.note = 20;
        scr_strip_note(&few, &late, 100, &WITH_A_KICK);
        if (few.count) { printf("a note that came between the two walks leaves %d marks\n", few.count); failures++; }
        late.note = 45;
        scr_strip_note(&few, &late, 100, &WITH_A_KICK);
        if (few.count != 1) { printf("a note inside the window leaves no mark\n"); failures++; }
    }
    scr_strip_loop(&bass, &loops, 1, 6000);
    if (bass.revision != before) { printf("a strip changes without a reason\n"); failures++; }
    scr_strip_loop(&taking, &loops, 5, 28 * 240 + 480);
    scr_strip_outline(&sound, OUTLINE, 512, SCR_PLAYS);
}

static screen_view_t playing(void)
{
    screen_view_t v = {.beat = 64 * 34 + 40, .tempo = 1240, .runs = 1, .link = SCR_LINK_THERE, .take = SCR_NOBODY, .picked = 1, .next_free = 5,
        .touched = SCR_NOBODY, .erases = SCR_NOBODY, .sound = "ROUND", .family = "BASS", .flags = "C MINOR", .page = PAGE_FIXED, .strip = &bass, .strip_at = 180,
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

static screen_view_t on_mc420(screen_view_t v)
{
    v.keys_to = v.low_to = SCR_TO_MC420;
    v.side = SIDE_MC420;
    v.sound = "TWO WAVES"; v.family = "CLASSIC"; v.flags = "";
    v.value[3] = v.base[3] = 0; v.value[5] = v.base[5] = VALUE_TOP; v.value[7] = 8192;
    v.cutoff = 9500;
    v.moves = 1 << K2 | 1 << F1 | 1 << F4;
    v.strip = &sound;
    for (int i = 0; i < 16; i++) if (v.loop[i].sign) v.loop[i].sign = i % 3 ? 'K' : 'D';
    return v;
}

static screen_view_t holding(screen_view_t v, uint32_t page, uint32_t touched)
{
    v.held = 1;
    v.page = (uint8_t)page;
    v.touched = (uint8_t)touched;
    return v;
}

static screen_view_t recording(screen_view_t v)
{
    v.loop[5] = (scr_loop_t){.state = SCR_RECORDS, .coming = SCR_RECORDS, .start = 64 * 24, .sign = 'S', .loud = 3};
    v.take = v.picked = 5;
    v.next_free = 6;
    v.strip = &taking;
    v.strip_at = 112;
    v.take_length = 1024;
    return v;
}

static void pictures(void)
{
    screen_view_t base = playing(), v = base;
    picture("01-smk-playing", &v);
    v.touched = K4; picture("02-filter-turned,-its-move-runs", &v);
    v = recording(base); picture("03-recording", &v);
    v.touched = K8; picture("04-recording,-shape-turned", &v);
    v = holding(recording(base), PAGE_FX, SCR_NOBODY); v.state = "CLEAN"; picture("05-recording,-FX-held", &v);
    v = recording(base); v.loop[5].coming = SCR_PLAYS; picture("06-the-take-ends", &v);
    v = base; v.strip = &drums; v.picked = 0; v.strip_at = 150; v.sound = "HOLLOW"; v.family = "LEAD"; v.flags = "ARP 1/16"; v.loop[1].coming = SCR_MUTED; v.beat += 8; picture("07-drums,-loop-2-mutes-next", &v);
    v = on_mc420(base); picture("08-mc420-playing", &v);
    v.touched = K6; v.value[5] = 9000; v.given[5] = "1.4k"; picture("09-mc420-lowpass", &v);
    v = on_mc420(base); v.station = 1; v.touched = K4; v.value[3] = v.cutoff = 9500; v.base[3] = 7000; v.value[4] = v.resonance = 11000; v.given[3] = "1.2k"; picture("10-mc420-synth-stays", &v);
    v = holding(base, PAGE_FX, SCR_NOBODY); v.state = "CLEAN"; picture("11-FX-held", &v);
    v.choices = 1 << 2; v.touched = SCR_LOW_KEY + 2; v.chosen = "THROW DLY"; picture("12-FX-throw", &v);
    v = holding(base, PAGE_BIG, K8); v.value[7] = 13000; picture("13-mix,-pump", &v);
    v = holding(base, PAGE_PATCH, SCR_NOBODY); v.choices = 1; picture("14-PATCH-held", &v);
    v = holding(on_mc420(base), PAGE_PATCH, K2); v.given[1] = "TWO WAVES"; v.value[1] = 5000; picture("15-PATCH-on-the-mc420", &v);
    v = holding(base, PAGE_PARA, SCR_NOBODY); v.state = "ROUND"; v.choices = 3; picture("16-inside-the-sound", &v);
    v = holding(on_mc420(base), PAGE_PARA, F1); v.value[8] = v.envelope[0] = 6000; v.base[8] = 1000; v.missing = 1 << K1 | 1 << K2; picture("17-inside-the-mc420-synth", &v);
    v = holding(base, PAGE_LOOPS, F1); v.value[8] = 9000; v.loop[1].level = 60; picture("18-levels", &v);
    v = holding(base, PAGE_SEQ, K1); v.value[0] = 3300; picture("19-smk-loops", &v);
    v = holding(base, PAGE_CHORD, SCR_LOW_KEY + 11); v.choices = 1 << 11; v.chosen = "DUB MINOR"; picture("20-CHORD", &v);
    v = holding(base, PAGE_GLOBE, K3); v.modes[SCR_MODE_GATE] = "1/8"; v.modes[SCR_MODE_LENGTHS] = "POWERS"; v.modes[SCR_MODE_IN1] = "FX"; v.modes[SCR_MODE_IN2] = "PLAIN"; v.value[2] = 6881; v.base[2] = 6553; v.given[2] = 0; picture("21-tempo", &v);
    v = holding(base, PAGE_REPEAT, SCR_NOBODY); v.state = "NATURAL"; v.strip = &drums; picture("22-REPEAT", &v);
    v = base; v.erases = 4; v.progress = 62; picture("23-erasing", &v);
    v = base; v.notice = "UNDO"; v.notice_small = "2 BARS BASS"; v.notice_value = "LOOP 2"; picture("24-what-came-back", &v);
    v = base; for (int i = 5; i < 14; i++) v.loop[i] = (scr_loop_t){.state = SCR_PLAYS, .coming = SCR_PLAYS, .length = 512, .loud = (uint8_t)(i % 5), .level = 97, .sign = i % 2 ? 'B' : 'D'}; v.next_free = 14; v.limits = 1; picture("29-fourteen-loops,-too-loud", &v);
    v = recording(on_mc420(base)); v.loop[5].sign = 'K'; v.notice = "SMK IN TAKE"; v.alarm = 1; picture("30-smk-loops-sound-into-the-take", &v);
    v = base; v.link = SCR_LINK_LOST; picture("25-link-lost", &v);
    v = base; v.low_to = SCR_TO_KO; v.flags = "DRUMS > KO"; picture("26-left-hand-plays-the-KO", &v);
    v = base; v.store = SCR_STORE_REPLACES; v.store_what = "WHOLE SET"; v.store_where = "2 DUB NIGHT";
    v.store_now[0] = "7 LOOPS"; v.store_now[1] = "TECHNO"; v.store_now[2] = "124.0"; v.store_there[0] = "4 LOOPS"; v.store_there[1] = "DUB"; v.store_there[2] = "72.0"; picture("27-STORE-replaces", &v);
    v.store = SCR_STORE_EMPTY_PLACE; v.store_where = "3 EMPTY"; v.store_there[0] = v.store_there[1] = v.store_there[2] = ""; picture("28-STORE", &v);
}

static uint32_t dice(uint32_t sides) { static uint32_t seed = 7; seed = seed * 1103515245u + 12345u; return (seed >> 16) % sides; }

static void stir(screen_view_t *v)
{
    static const char *const SAID[4] = {0, "UNDO <", "FULL", "ALONE"}, *const SOUND[4] = {"BASS", "LEAD", "STAB", "PAD"};
    static const scr_strip_t *const STRIP[4] = {&bass, &drums, &sound, 0};
    v->beat += dice(40);
    v->now_ms += dice(300);
    v->strip_at = (uint8_t)(v->beat * 2u % 240u);
    switch (dice(20)) {
    case 0: v->held = (uint8_t)dice(2); v->page = (uint8_t)(v->held ? 1 + dice(PAGE_COUNT - 1) : dice(4) ? PAGE_FIXED : PAGE_PARA); break;
    case 1: v->touched = (uint8_t)(dice(3) ? dice(24) : SCR_NOBODY); if (v->touched != SCR_NOBODY && v->touched >= SCR_LOW_KEY && (!v->held || !SCR_PAGE[v->page].low[0][0])) v->touched = SCR_NOBODY; break;
    case 2: v->notice = SAID[dice(4)]; v->notice_value = dice(2) ? "LOOP 2" : 0; v->notice_small = "BASS"; break;
    case 3: v->store = (uint8_t)(dice(3) ? 0 : dice(8)); v->store_where = "3 EMPTY"; v->store_what = "WHOLE SET"; v->store_now[dice(3)] = SOUND[dice(4)]; v->store_there[dice(3)] = SOUND[dice(4)]; break;
    case 4: v->erases = (uint8_t)(dice(3) ? SCR_NOBODY : dice(17)); v->progress = (uint8_t)dice(101); break;
    case 5: v->keys_to = (uint8_t)dice(3); v->low_to = (uint8_t)dice(3); v->side = (uint8_t)dice(2); break;
    case 6: v->link = (uint8_t)dice(3); break;
    case 7: v->sound = SOUND[dice(4)]; break;
    case 8: v->station = (uint8_t)dice(2); break;
    case 9: { scr_loop_t *l = &v->loop[dice(16)]; l->state = (uint8_t)dice(4); l->coming = (uint8_t)(dice(2) ? dice(4) : l->state); l->length = (uint16_t)(64u << dice(5)); l->start = v->beat; l->level = (uint8_t)dice(128); l->sign = SOUND[dice(4)][0]; break; }
    case 10: v->take = (uint8_t)(dice(2) ? SCR_NOBODY : dice(16)); if (v->take != SCR_NOBODY) v->loop[v->take].start = v->beat; break;
    case 11: v->choices = (uint16_t)dice(4096); v->filled = (uint16_t)dice(1024); break;
    case 12: v->envelope[dice(4)] = (int32_t)dice(16384); v->cutoff = (int32_t)dice(16384); v->resonance = (int32_t)dice(16384); break;
    case 13: v->loud[dice(3)] = (uint8_t)dice(128); v->loop[dice(16)].loud = (uint8_t)dice(5); break;
    case 14: v->missing = (uint16_t)(dice(256) & dice(256)); v->moves = (uint16_t)dice(4096); break;
    case 15: v->strip = STRIP[dice(4)]; break;
    case 18: v->limits = (uint8_t)dice(2); v->alarm = (uint8_t)dice(2); v->take_length = (uint16_t)(dice(20) * 64u); v->bars_at = (uint8_t)dice(9); v->bars_of = (uint8_t)dice(9); break;
    case 16: v->next_free = (uint8_t)dice(16); v->picked = (uint8_t)dice(17); break;
    case 17: v->base[dice(12)] = (int32_t)dice(16384); break;
    default: v->value[dice(12)] = (int32_t)dice(16384); break;
    }
    if (v->touched != SCR_NOBODY && v->touched >= SCR_LOW_KEY && (!v->held || !SCR_PAGE[v->page].low[0][0])) v->touched = SCR_NOBODY;
}

static void same_as_drawn_afresh(void)
{
    static panel_t moving, whole;
    screen_view_t v = playing();
    fresh(&moving);
    for (int round = 0; round < 20000; round++) {
        stir(&v);
        for (uint32_t i = dice(4); i; i--) one_piece(&moving, &v);
        if (round % 4) continue;
        settle(&moving, &v);
        fresh(&whole);
        settle(&whole, &v);
        for (int i = 0; i < 240 * 240; i++) if (moving.glass[i] != whole.glass[i]) {
            printf("round %d: %d,%d differs, page %d store %d touched %d held %d\n", round, i % 240, i / 240, v.page, v.store, v.touched, v.held);
            failures++;
            return;
        }
    }
    printf("5000 random states: what small pieces leave equals a full drawing\n");
}

static void names_fit(void)
{
    screen_view_t v = playing();
    scr_cell_t c, value;
    v.held = 1;
    for (v.side = 0; v.side < 2; v.side++) for (v.page = 1; v.page < PAGE_COUNT; v.page++) {
        for (uint32_t i = 0; i < 8; i++) {
            scr_describe_label(&v, i, &c);
            if (!c.text[0]) { printf("page %d knob %d has no name\n", v.page, i + 1); failures++; }
            if (scr_wide_of(SCR_FACE_TEXT, c.text) > c.w || c.inset + c.key > c.w) { printf("page %d knob %d: %s is %d wide, room %d\n", v.page, i + 1, c.text, scr_wide_of(SCR_FACE_TEXT, c.text), c.w); failures++; }
        }
        for (uint32_t i = 0; i < 12; i++) for (int32_t at = 0; at <= VALUE_TOP; at += 1489) {
            v.touched = (uint8_t)i;
            v.value[i] = at;
            scr_describe_focus(&v, &c, &value);
            if (scr_wide_of(SCR_FACE_LABEL, c.text) > c.w || scr_wide_of(SCR_FACE_TEXT, value.text) > value.w) { printf("%s %s does not fit\n", c.text, value.text); failures++; }
        }
        v.touched = SCR_NOBODY;
        for (uint32_t i = 0; i < 12 && SCR_PAGE[v.page].low[0][0]; i++) {
            scr_describe_choice(&v, i, &c);
            if (scr_wide_of(SCR_FACE_LABEL, c.text) > c.w - 1) { printf("page %d key %d: %s does not fit\n", v.page, i + 1, c.text); failures++; }
        }
    }
}

static double until_shown(panel_t *p, const screen_view_t *v, uint32_t y, uint32_t h)
{
    double from = p->wire_us, last = 0;
    screen_rect_t r;
    for (int drew; (drew = screen_next(&p->screen, v, &r, scratch)) || screen_busy(&p->screen);) {
        if (!drew) continue;
        p->wire_us += wire_time(&r);
        if (r.y + r.h > y && r.y < y + h) last = p->wire_us - from;
    }
    return last;
}

static uint8_t outline[16][SCR_PARTS_MOST];

static uint32_t loops_heard(screen_view_t *v, scr_levels_t *levels)
{
    uint32_t changed = 0;
    for (uint32_t i = 0; i < 16; i++) {
        scr_loop_t *l = &v->loop[i];
        uint8_t before = l->loud;
        l->loud = (uint8_t)scr_level_turn(levels, i, l->state == SCR_PLAYS ? scr_level(outline[i], v->beat - l->start, l->length, l->level) : 0u);
        changed += before != l->loud;
    }
    return changed;
}

static void run(panel_t *p, screen_view_t *v, int turns, const char *what)
{
    static scr_levels_t levels;
    uint32_t start = v->beat;
    p->wire_us = 0; p->pieces = 0;
    for (int ms = 0; ms < 10000; ms++) {
        v->beat = start + (uint32_t)(ms * 1240ll * 64 / 600000);
        v->strip_at = (uint8_t)(v->beat % 512u * 240u / 512u);
        if (ms % 50 == 0) {
            uint32_t fall = 127u - v->beat % 64u * 2u;
            loops_heard(v, &levels);
            for (int i = 0; i < 3; i++) v->loud[i] = (uint8_t)(fall * (uint32_t)(9 - i) / 9u);
        }
        if (turns && ms % 33 == 0) v->value[K4] = v->cutoff = 8192 + (ms % 2000 < 1000 ? ms % 1000 : 1000 - ms % 1000) * 7;
        one_piece(p, v);
    }
    printf("%s: %.1f %% of the wire, %u pieces a second\n", what, p->wire_us / 100000, p->pieces / 10);
}

static void level_costs(panel_t *p, screen_view_t v)
{
    static scr_levels_t levels;
    uint32_t start = v.beat, frames = 0, steps = 0, pieces = 0;
    double pads = 0, bars = 0, frame = 634 * 8 / 6.6667 + 10, longest = 0;
    for (int ms = 0; ms < 60000; ms++) {
        v.beat = start + (uint32_t)(ms * 1240ll * 64 / 600000);
        if (ms % SCR_LEVEL_MS) continue;
        uint32_t changed = loops_heard(&v, &levels);
        steps += changed;
        if (changed) { frames++; pads += frame; }
        screen_rect_t r;
        while (screen_next(&p->screen, &v, &r, scratch)) {
            if (r.y >= 64 || r.x % 30 != 22 || r.w != 8) continue;
            double us = wire_time(&r);
            bars += us;
            pieces++;
            if (us > longest) longest = us;
        }
    }
    printf("levels of 16 loops, %.1f steps a second: on the pads %.1f sendings a second, %.2f %% of the wire, %.2f ms each; on the screen %.1f pieces a second, %.2f %%, %.2f ms at most\n",
        steps / 60.0, frames / 60.0, pads / 600000, frame / 1000, pieces / 60.0, bars / 600000, longest / 1000);
}

static void timing(void)
{
    static panel_t p;
    screen_view_t v = playing(), before;
    fresh(&p);
    settle(&p, &v);
    printf("full picture %.1f ms in %u pieces, longest piece %.2f ms\n", p.wire_us / 1000, p.pieces, p.longest_us / 1000);
    for (int i = 0; i < 16; i++) v.loop[i] = (scr_loop_t){.state = SCR_PLAYS, .coming = SCR_PLAYS, .level = 100, .length = (uint16_t)(256u << i % 4), .sign = 'B'};
    for (uint32_t i = 0; i < 16; i++) for (uint32_t part = 0; part < SCR_PARTS_MOST; part++) outline[i][part] = (uint8_t)(i % 4 == 0 ? part % 8 ? 0 : 7 : i % 4 == 1 ? part % 4 == 2 ? 5 : 1 : i % 4 == 2 ? 7 - part % 8 : 3 + dice(5));
    settle(&p, &v);
    if (SCR_LEVEL_BARS) level_costs(&p, v);
    settle(&p, &v);
    run(&p, &v, 0, SCR_LEVEL_BARS ? "16 loops at 124 with level bars, places and meters" : "16 loops at 124 with places and meters");
    v.touched = K4;
    run(&p, &v, 1, "the same, FILTER turned without a pause");
    v.touched = SCR_NOBODY; settle(&p, &v);
    before = v;
    v = holding(v, PAGE_FX, SCR_NOBODY);
    double names = until_shown(&p, &v, 84, 70);
    settle(&p, &before);
    double all = until_shown(&p, &v, 0, 240);
    printf("FX held: names and arcs after %.1f ms of wire, everything after %.1f ms\n", names / 1000, all / 1000);
    settle(&p, &before);
    v = before; v.touched = K4;
    printf("a knob touched: name and value after %.1f ms of wire\n", until_shown(&p, &v, 154, 40) / 1000);
    settle(&p, &before);
    v = recording(before);
    printf("a pad starts a take: its cell and the red field after %.1f ms of wire\n", until_shown(&p, &v, 0, 240) / 1000);
    run(&p, &v, 0, "while it records");
    settle(&p, &before);
    v = before; v.keys_to = v.low_to = SCR_TO_MC420; v.side = SIDE_MC420;
    printf("BT pressed: the whole other side after %.1f ms of wire\n", until_shown(&p, &v, 0, 240) / 1000);
    printf("memory: %zu bytes of state, %zu for the piece, view %zu, one strip %zu\n", sizeof(screen_t), sizeof scratch, sizeof(screen_view_t), sizeof(scr_strip_t));
}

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
    failures += !v.held || v.page != PAGE_FX || v.value[K2] != 1401;
    controls_knob(&c, K2, 50);
    screen_touch(&live, K2, 30);
    screen_controls(&live, &c, 30, &v);
    failures += v.touched != K2 || v.value[K2] != 1451;
    screen_controls(&live, &c, 1530, &v);
    failures += v.touched != SCR_NOBODY;
    screen_touch(&live, K2, 1600);
    controls_button(&c, FX, 0, 1610);
    screen_controls(&live, &c, 1610, &v);
    failures += v.held || v.touched != SCR_NOBODY;
    controls_side(&c, SIDE_MC420);
    screen_controls(&live, &c, 1620, &v);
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
    strips();
    pictures();
    names_fit();
    words();
    live_loops();
    live_controls();
    loops_changed_meanwhile();
    same_as_drawn_afresh();
    timing();
    return failures != 0;
}
