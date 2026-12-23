/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "screen.h"

typedef struct { screen_t screen; uint16_t glass[240 * 240]; double wire_us, longest_us; uint32_t pieces; } panel_t;

static uint16_t scratch[SCREEN_PIXELS];
static const char *folder;
static int failures;

static double wire_time(const screen_rect_t *r) { return (11 + 2.0 * r->w * r->h) * 8 / 12 + 10; }

static int one_piece(panel_t *p, const screen_view_t *v)
{
    screen_rect_t r;
    if (!screen_next(&p->screen, v, &r, scratch)) return 0;
    if (!r.w || !r.h || r.x + r.w > 240 || r.y + r.h > 240 || r.w * r.h > SCREEN_PIXELS) { printf("bad piece %d %d %d %d\n", r.x, r.y, r.w, r.h); exit(1); }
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

static screen_view_t playing(void)
{
    screen_view_t v = {.beat = 64 * 34 + 40, .tempo = 1240, .runs = 1, .link = LINK_THERE, .drums_low = 1, .take = NOBODY, .picked = NOBODY,
        .touched = NOBODY, .erases = NOBODY, .sound = "BASS", .family = "ROUND", .flags = "", .page = PAGE_FIXED, .place = {-1, -1, -1, -1}};
    static const int32_t VALUES[12] = {4200, 2600, 11400, 5200, 6100, 3000, 8192, 9800, 12288, 12288, 11000, 8192};
    static const uint8_t STATE[16] = {3, 3, 3, 4, 3, 0, 0, 0, 3, 4, 0, 0, 0, 0, 0, 0}, LEVEL[16] = {127, 90, 60, 100, 127, 0, 0, 0, 40, 100};
    static const uint16_t LENGTH[16] = {256, 512, 1024, 512, 2048, 0, 0, 0, 128, 256};
    memcpy(v.value, VALUES, sizeof VALUES);
    for (int i = 0; i < 16; i++) v.loop[i] = (loop_view_t){.state = STATE[i], .level = LEVEL[i], .length = LENGTH[i]};
    v.cutoff = v.value[3];
    v.resonance = v.value[4];
    v.envelope[0] = 1500; v.envelope[1] = 8000; v.envelope[2] = 9000; v.envelope[3] = 6000;
    return v;
}

static screen_view_t on_mc420(screen_view_t v)
{
    v.keys_to = SIDE_MC420;
    v.page = PAGE_FIXED_MC420;
    v.sound = "TWO WAVES"; v.family = "CLASSIC";
    v.value[3] = 0; v.value[5] = FULL_VALUE; v.value[7] = 8192;
    return v;
}

static screen_view_t holding(screen_view_t v, uint32_t page, uint32_t touched)
{
    v.held = 1;
    v.page = (uint8_t)page;
    v.touched = (uint8_t)touched;
    return v;
}

static void pictures(void)
{
    screen_view_t base = playing(), v = base;
    picture("01-smk-playing", &v);
    v.touched = 3; picture("02-filter-turned", &v);
    v = base; v.touched = 3; v.value[3] = 11800; picture("03-filter-other-way", &v);
    v = base; v.loop[5] = (loop_view_t){.state = LOOP_RECORDS, .start = 64 * 24}; v.take = 5; picture("04-recording", &v);
    v = on_mc420(base); picture("05-mc420-playing", &v);
    v.touched = 5; v.value[5] = 9000; v.given = "1.4k"; picture("06-mc420-lowpass", &v);
    v = holding(base, PAGE_FX, NOBODY); picture("07-fx-held", &v);
    v.choices = 1 << 2; v.touched = LOW_KEY_TOUCHED + 2; v.given = "THROW DLY"; picture("08-fx-throw", &v);
    v = holding(base, PAGE_KNOB_BANK, 7); v.value[7] = 13000; picture("09-mix-pump", &v);
    v = holding(base, PAGE_PATCH, NOBODY); picture("10-patch-held", &v);
    v = holding(base, PAGE_FADER_BANK, 1); v.picked = 1; picture("21-levels-and-pick", &v);
    v = holding(base, PAGE_GLOBE, 2); v.value[2] = 6881; picture("22-tempo", &v);
    v = holding(base, PAGE_CHORD, LOW_KEY_TOUCHED + 11); v.choices = 1 << 11; v.given = "DUB MINOR"; picture("23-chord", &v);
    v = holding(on_mc420(base), PAGE_PATCH_MC420, 1); v.given = "TWO WAVES"; picture("24-mc420-sounds", &v);
    v = base; v.touched = 8; v.place[0] = 6000; picture("25-fader-catching-up", &v);
    v = holding(base, PAGE_SOUND, 4); v.value[4] = 7000; picture("11-inside-smk-sound", &v);
    v = holding(on_mc420(base), PAGE_SOUND, 8); v.value[8] = v.envelope[0] = 6000; picture("12-inside-mc420-synth", &v);
    v = on_mc420(base); v.page = PAGE_SYNTH_MC420; v.station = 1; v.one_way = 1; v.touched = 3; v.value[3] = v.cutoff = 9500; v.value[4] = v.resonance = 11000; v.given = "1.2k"; picture("13-mc420-synth-stays", &v);
    v = holding(base, PAGE_SEQ, 0); v.smk_loops = 1; v.value[0] = 9000; v.picked = 1; picture("14-smk-loops", &v);
    v = base; v.erases = 4; v.progress = 62; picture("15-erasing", &v);
    v = base; v.notice = "UNDO <"; picture("16-undo-offered", &v);
    v = base; v.link = LINK_LOST; v.keys_to = SIDE_SMK; picture("17-link-lost", &v);
    v = base; v.keys_to = SIDE_KO; picture("18-drums-play-ko", &v);
    v = base; v.store = STORE_REPLACES; v.store_what = "WHOLE SET"; v.store_where = "2 DUB NIGHT"; picture("19-store-replaces", &v);
    v.store = STORE_EMPTY_PLACE; v.store_where = "3 EMPTY"; picture("20-store-empty", &v);
}

static uint32_t dice(uint32_t sides) { static uint32_t seed = 7; seed = seed * 1103515245u + 12345u; return (seed >> 16) % sides; }

static void stir(screen_view_t *v)
{
    static const char *const SAID[4] = {0, "UNDO <", "FULL", "ALONE"}, *const SOUND[4] = {"BASS", "LEAD", "STAB", "PAD"};
    v->beat += dice(40);
    v->now_ms += dice(300);
    switch (dice(16)) {
    case 0: v->held = (uint8_t)dice(2); v->page = (uint8_t)(v->held ? 3 + dice(PAGE_COUNT - 3) : dice(3)); break;
    case 1: v->touched = (uint8_t)(dice(3) ? dice(24) : NOBODY); break;
    case 2: v->notice = SAID[dice(4)]; break;
    case 3: v->store = (uint8_t)(dice(3) ? 0 : dice(8)); v->store_where = "3 EMPTY"; v->store_what = "WHOLE SET"; break;
    case 4: v->erases = (uint8_t)(dice(3) ? NOBODY : dice(17)); v->progress = (uint8_t)dice(101); break;
    case 5: v->keys_to = (uint8_t)dice(3); break;
    case 6: v->link = (uint8_t)dice(3); break;
    case 7: v->sound = SOUND[dice(4)]; break;
    case 8: v->station = (uint8_t)dice(2); break;
    case 9: { loop_view_t *l = &v->loop[dice(16)]; l->state = (uint8_t)dice(6); l->length = (uint16_t)(64u << dice(5)); l->start = v->beat; l->level = (uint8_t)dice(128); break; }
    case 10: v->take = (uint8_t)(dice(2) ? NOBODY : dice(16)); if (v->take != NOBODY) v->loop[v->take].start = v->beat; break;
    case 11: v->choices = (uint16_t)dice(4096); break;
    case 12: v->envelope[dice(4)] = (int32_t)dice(16384); v->cutoff = (int32_t)dice(16384); v->resonance = (int32_t)dice(16384); break;
    case 13: v->place[dice(4)] = (int32_t)dice(16384); break;
    case 14: v->missing = (uint8_t)dice(256); break;
    default: v->value[dice(12)] = (int32_t)dice(16384); break;
    }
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
    cell_t c;
    v.held = 1;
    for (v.page = 0; v.page < PAGE_COUNT; v.page++) {
        for (uint32_t i = 0; i < 8; i++) {
            describe_label(&v, i, &c);
            if (wide_of(&FACES[FACE_LABEL], c.text) > c.w) { printf("page %d knob %d: %s is %d wide, room %d\n", v.page, i + 1, c.text, wide_of(&FACES[FACE_LABEL], c.text), c.w); failures++; }
        }
        for (uint32_t i = 0; i < 12 && page_of(&v)->low[0]; i++) {
            describe_choice(&v, i, &c);
            if (wide_of(&FACES[FACE_LABEL], c.text) > c.w - 1) { printf("page %d key %d: %s does not fit\n", v.page, i + 1, c.text); failures++; }
        }
    }
}

static double until_shown(panel_t *p, const screen_view_t *v, uint32_t y, uint32_t h)
{
    double from = p->wire_us, last = 0;
    screen_rect_t r;
    while (screen_next(&p->screen, v, &r, scratch)) {
        p->wire_us += wire_time(&r);
        if (r.y + r.h > y && r.y < y + h) last = p->wire_us - from;
    }
    return last;
}

static void timing(void)
{
    static panel_t p;
    screen_view_t v = playing(), before;
    fresh(&p);
    settle(&p, &v);
    printf("full picture %.1f ms in %u pieces, longest piece %.2f ms\n", p.wire_us / 1000, p.pieces, p.longest_us / 1000);
    for (int i = 0; i < 16; i++) v.loop[i] = (loop_view_t){.state = LOOP_PLAYS, .level = 100, .length = (uint16_t)(256u << i % 4)};
    settle(&p, &v);
    p.wire_us = 0; p.pieces = 0;
    uint32_t start = v.beat;
    for (int ms = 0; ms < 10000; ms++) { v.beat = start + (uint32_t)(ms * 1240ll * 64 / 600000); one_piece(&p, &v); }
    printf("16 loops playing at 124: %.2f %% of the wire, %u pieces a second\n", p.wire_us / 100000, p.pieces / 10);
    p.wire_us = 0; p.pieces = 0; v.touched = 3;
    for (int ms = 0; ms < 10000; ms++) {
        v.beat = start + (uint32_t)(ms * 1240ll * 64 / 600000);
        v.value[3] = 8192 + (ms % 2000 < 1000 ? ms % 1000 : 1000 - ms % 1000) * 7;
        v.cutoff = v.value[3];
        if (ms % 33 == 0) for (int i = 0; i < 12; i++) one_piece(&p, &v);
    }
    printf("the same with FILTER turned without a pause, 30 pictures a second: %.1f %% of the wire\n", p.wire_us / 100000);
    p.wire_us = 0; v.station = 1;
    for (int ms = 0; ms < 10000; ms++) {
        v.beat = start + (uint32_t)(ms * 1240ll * 64 / 600000);
        v.value[3] = v.cutoff = 8192 + (ms % 2000 < 1000 ? ms % 1000 : 1000 - ms % 1000) * 7;
        if (ms % 33 == 0) for (int i = 0; i < 12; i++) one_piece(&p, &v);
    }
    printf("the same with the filter drawn as a curve: %.1f %% of the wire\n", p.wire_us / 100000);
    v.station = 0; v.touched = NOBODY; settle(&p, &v);
    before = v;
    v = holding(v, PAGE_FX, NOBODY);
    double names = until_shown(&p, &v, 78, 62);
    settle(&p, &before);
    double all = until_shown(&p, &v, 0, 240);
    printf("FX held: names and arcs after %.1f ms of wire, everything after %.1f ms\n", names / 1000, all / 1000);
    settle(&p, &before);
    v = before; v.touched = 3;
    printf("a knob touched: name and value after %.1f ms of wire\n", until_shown(&p, &v, 142, 44) / 1000);
    settle(&p, &before);
    v = before; v.keys_to = SIDE_MC420; v.page = PAGE_FIXED_MC420;
    printf("BT pressed: the whole other side after %.1f ms of wire\n", until_shown(&p, &v, 0, 240) / 1000);
    printf("memory: %zu bytes of state, %zu for the piece, view %zu\n", sizeof(screen_t), sizeof scratch, sizeof(screen_view_t));
}

int main(int count, char **arguments)
{
    folder = count > 1 ? arguments[1] : ".";
    pictures();
    names_fit();
    same_as_drawn_afresh();
    timing();
    return failures != 0;
}
