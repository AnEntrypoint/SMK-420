/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stage.h"

enum { GUARD = 64 };
typedef struct { screen_t stage; uint16_t glass[240 * 240]; double wire_us; uint32_t pieces; } panel_t;
static uint16_t scratch[SCR_PIXELS + GUARD];
static const char *folder = ".";
static uint32_t wrong, checks;

static void check(int right, const char *what) { checks++; if (right) return; wrong++; printf("WRONG: %s\n", what); }

static void settles(panel_t *p, const screen_view_t *v)
{
    screen_rect_t r;
    uint32_t turns = 0;
    do {
        if (++turns > 200u) { check(0, "the picture never settles"); return; }
        if (!screen_next(&p->stage, v, &r, scratch)) continue;
        if (!r.w || r.x + r.w > 240 || r.y + r.h > 240 || r.w * r.h > SCR_PIXELS) { check(0, "a piece off the glass"); return; }
        for (uint32_t y = 0; y < r.h; y++) memcpy(p->glass + (r.y + y) * 240u + r.x, scratch + y * r.w, r.w * sizeof *scratch);
        p->wire_us += (11 + 2.0 * r.w * r.h) * 8 / 12 + 10;
        p->pieces++;
    } while (screen_busy(&p->stage) && !p->stage.glides);
}

static void picture(const panel_t *p, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n240 240\n255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint32_t c = (uint32_t)(p->glass[i] >> 8 | (p->glass[i] & 255u) << 8);
        fputc((int)((c >> 11) * 255u / 31u), f);
        fputc((int)((c >> 5 & 63u) * 255u / 63u), f);
        fputc((int)((c & 31u) * 255u / 31u), f);
    }
    fclose(f);
}

static screen_view_t view;
static screen_extra_t extra;

static void bases(void) { for (uint32_t c = 0; c < CONTROL_COUNT; c++) view.value[c] = view.base[c] = job_base(job_at(view.page, view.side, c)); }

static uint8_t beaten[16][SCREEN_PARTS];
static uint32_t shapes[16];
static void plays(uint32_t pad, uint32_t from, uint32_t many, uint32_t loud) { for (uint32_t n = 0; n < many; n++) beaten[pad][(from + n) % SCREEN_PARTS] = (uint8_t)loud; }

static void plays_all(void)
{
    static const uint8_t SUNG[8][3] = {{0, 10, 6}, {12, 3, 4}, {20, 8, 5}, {36, 14, 7}, {56, 2, 3}, {64, 12, 6}, {84, 6, 4}, {100, 20, 6}};
    memset(beaten, 0, sizeof beaten);
    for (uint32_t pad = 0; pad < 10u; pad += 5u) {
        for (uint32_t n = 0; n < 32u; n += 4u) plays(pad, n, 1, n % 8u ? 3 : 7);
        for (uint32_t n = 0; n < 32u; n++) plays(pad + 1u, n, 1, n % 4u ? 5 : 0);
        for (uint32_t n = 0; n < 64u; n += 8u) plays(pad + 2u, n + 4u, 2, n % 32u ? 6 : 4);
        for (uint32_t n = 0; n < 8u; n++) plays(pad + 3u, SUNG[n][0] / 2u, SUNG[n][1] / 2u, SUNG[n][2]);
        for (uint32_t n = 0; n < 128u; n++) plays(pad + 4u, n, 1, n < 60u ? 2u + n / 12u : n < 66u ? 0u : 6u - (n - 66u) / 14u);
    }
    for (uint32_t pad = 0; pad < 16u; pad++) shapes[pad] = scr_summed(pad, beaten[pad], SCREEN_PARTS / 4u);
    view.notes = (const uint8_t (*)[SCREEN_PARTS])beaten;
    view.shapes = shapes;
}

static void rests(void)
{
    static const struct { uint8_t state, bars; char sign; } LOOPS[16] = {{SCR_PLAYS, 1, 'D'}, {SCR_PLAYS, 2, 'B'}, {SCR_PLAYS, 4, 'S'}, {SCR_MUTED, 4, 'L'}, {SCR_PLAYS, 8, 'P'}};
    static const int16_t PUMPED[SIGN_VOLUMES] = {620, 0, 0, 0, 0, 330, 0, 240};
    memset(&view, 0, sizeof view);
    static const int16_t OWN[SIGN_VOLUMES] = {800, 330, 0, 420, 724, 700, 512, 0};
    memset(&extra, 0, sizeof extra);
    memcpy(extra.own, OWN, sizeof OWN);
    extra.own_works = 255;
    view.extra = &extra;
    view.beat = 700;
    view.runs = 1;
    view.tempo = 1240;
    view.take = view.touched = view.erases = view.picked = SCR_NOBODY;
    view.next_free = 5;
    view.link = SCR_LINK_THERE;
    view.filters = SCR_FILTER;
    view.sound = "ROUND";
    view.family = "BASS";
    view.flags = view.state = "";
    for (uint32_t m = 0; m < SCR_MODES; m++) view.modes[m] = "";
    for (uint32_t l = 0; l < 16u; l++) { view.loop[l].state = view.loop[l].coming = LOOPS[l].state; view.loop[l].length = (uint16_t)(LOOPS[l].bars * SCR_BAR); view.loop[l].sign = LOOPS[l].sign; }
    plays_all();
    extra.loop = SCR_NOBODY;
    view.modes[SCR_MODE_LOW_KEYS] = "DRUMS";
    for (uint32_t m = 0; m < 3u; m++) view.loud[m] = SCR_NOBODY;
    memcpy(extra.volumes[1], PUMPED, sizeof PUMPED);
    extra.volumes[2][2] = 1000;
    extra.volumes[4][4] = 500;
    extra.volumes[16][1] = 900;
    for (uint32_t i = 0; i < SIGN_LANE; i++) extra.lane[i] = (int16_t)(i < 5 ? 620 : i < 14 ? 620 - (int)(i - 5) * 55 : i < 24 ? 130 + (int)(i - 14) * 75 : 880 - (int)(i - 24) * 32);
    extra.lane_written = SIGN_LANE;
    extra.lane_at = 164;
    bases();
}

static const screen_drum_t BEATEN[3][12] = {
    {{"KICK", HIT_LOW, 60}, {"RIM", HIT_WOOD, 10}, {"DRY SNARE", HIT_NOISE, 40}, {"STICK", HIT_WOOD, 12}, {"SHORT KICK", HIT_LOW, 30}, {"CONGA", HIT_SKIN, 70}, {"HAT", HIT_METAL, 15}, {"BONGO", HIT_SKIN, 40}, {"SHAKER", HIT_NOISE, 20}, {"LOW TOM", HIT_SKIN, 120}, {"OPEN HAT", HIT_METAL, 110}, {"RIDE", HIT_METAL, 230}},
    {{"KICK", HIT_LOW, 90}, {"CROSS STICK", HIT_WOOD, 14}, {"SPRING SNARE", HIT_NOISE, 120}, {"BLOCK", HIT_WOOD, 20}, {"SOFT KICK", HIT_LOW, 70}, {"TIMBAL", HIT_SKIN, 90}, {"HAT", HIT_METAL, 15}, {"HIGH TOM", HIT_SKIN, 60}, {"BRUSH", HIT_NOISE, 60}, {"LOW TOM", HIT_SKIN, 120}, {"BELL", HIT_METAL, 200}, {"RIDE", HIT_METAL, 230}},
};
static const char *const FAMILY[5] = {"PSY", "PSYDUB", "ROOTS", "DEEP", "KITS"};
static const screen_patch_t SOME[5][SCREEN_PATCHES] = {
    {{"OFF BEAT", 77, 38, 51, 'B'}, {"CRAWL", 89, 38, 77, 'B'}, {"GROWL", 128, 179, 230, 'B'}, {"HELD", 77, 102, 26, 'B'}, {"TALKER", 153, 51, 230, 'L'}, {"GLISS", 128, 64, 204, 'L'}, {"TICK", 204, 13, 179, 'L'}, {"", 0, 0, 0, 0}, {"REED GATE", 128, 26, 128, 'S'}, {"STRUCK", 153, 38, 77, 'S'}, {"SIDESTEP", 140, 38, 77, 'S'}, {"", 0, 0, 0, 0}, {"INHALE", 191, 77, 204, 'P'}, {"SLOW BLOCK", 115, 230, 153, 'P'}, {"", 0, 0, 0, 0}, {"", 0, 0, 0, 0}},
    {{"ROUND SINGER", 51, 153, 77, 'B'}, {"DEEP REST", 13, 179, 13, 'B'}, {"FRETLESS", 77, 179, 179, 'B'}, {"FALLING", 89, 26, 128, 'B'}, {"SCOOPED", 128, 204, 128, 'L'}, {"FAR BELL", 166, 128, 77, 'L'}, {"UNDERTOW", 128, 64, 204, 'L'}, {"CHIRP", 204, 13, 204, 'L'}, {"BRIGHT SKANK", 153, 64, 51, 'S'}, {"DARK SKANK", 77, 26, 26, 'S'}, {"SHUFFLE", 77, 13, 26, 'S'}, {"", 0, 0, 0, 0}, {"SLOW BEAT", 38, 255, 102, 'P'}, {"STEPPING", 102, 230, 179, 'P'}, {"DIVE", 51, 102, 255, 'P'}, {"", 0, 0, 0, 0}},
    {{"FLATWOUND", 26, 128, 0, 'B'}, {"STEPPER", 38, 204, 26, 'B'}, {"FINGER", 89, 89, 26, 'B'}, {"PEDAL", 51, 230, 0, 'B'}, {"MELODICA", 140, 128, 102, 'L'}, {"HORN", 128, 51, 51, 'L'}, {"SIREN", 179, 230, 255, 'L'}, {"TEST TONE", 102, 153, 0, 'L'}, {"BUBBLE", 77, 26, 26, 'S'}, {"SKANK", 153, 13, 0, 'S'}, {"OLD PIANO", 115, 51, 26, 'S'}, {"CLAV", 179, 38, 26, 'S'}, {"", 0, 0, 0, 0}, {"DRAWBARS", 115, 230, 128, 'P'}, {"SPRING CRASH", 153, 179, 102, 'P'}, {"", 0, 0, 0, 0}},
    {{"SINGING", 64, 102, 51, 'B'}, {"GROUND", 13, 153, 13, 'B'}, {"TWO FLOORS", 77, 89, 77, 'B'}, {"SKIN NOTE", 77, 64, 51, 'B'}, {"FAR HORN", 102, 204, 77, 'L'}, {"OCTAVES", 128, 64, 179, 'L'}, {"VOICE", 102, 179, 128, 'L'}, {"", 0, 0, 0, 0}, {"WORN KEYS", 89, 128, 26, 'S'}, {"SHORT PAIR", 77, 26, 26, 'S'}, {"WIDE STAB", 128, 51, 51, 'S'}, {"SOFT PLUCK", 102, 51, 26, 'S'}, {"STRINGS", 102, 255, 102, 'P'}, {"LOW ORGAN", 77, 255, 51, 'P'}, {"DUST", 89, 255, 153, 'P'}, {"SLOW BUILD", 115, 255, 153, 'P'}},
    {{"DRY", 102, 38, 51, 'D'}, {"TAIL", 102, 153, 128, 'D'}, {"LONG KICK", 128, 115, 77, 'D'}, {"", 0, 0, 0, 0}, {"SWUNG", 115, 102, 128, 'D'}, {"TRIPLETS", 128, 89, 179, 'D'}, {"HALF TIME", 89, 153, 128, 'D'}, {"", 0, 0, 0, 0}, {"ONE DROP", 77, 77, 77, 'D'}, {"STEPPERS", 89, 89, 51, 'D'}, {"ROCKERS", 128, 89, 153, 'D'}, {"", 0, 0, 0, 0}, {"WARM CLUB", 77, 102, 51, 'D'}, {"SKIN", 89, 128, 153, 'D'}, {"WOOD BLOCK", 128, 51, 128, 'D'}, {"SPARSE", 51, 77, 38, 'D'}},
};
static void holds(uint32_t page) { rests(); view.held = 1; view.page = (uint8_t)page; bases(); }

static void same(const panel_t *p, const char *what)
{
    static panel_t fresh;
    memset(&fresh, 0, sizeof fresh);
    screen_start(&fresh.stage);
    settles(&fresh, &view);
    check(!memcmp(fresh.glass, p->glass, sizeof fresh.glass), what);
}

static void shows(panel_t *p, const char *name)
{
    double before = p->wire_us;
    uint32_t pieces = p->pieces;
    settles(p, &view);
    picture(p, name);
    same(p, name);
    printf("%-26s %2u pieces %5.1f ms on the wire, %2u items\n", name, p->pieces - pieces, (p->wire_us - before) / 1000, p->stage.items);
}

static void every_control_has_its_own_sign(void)
{
    for (view.side = 0; view.side < 2u; view.side++) for (uint32_t page = 0; page < PAGE_COUNT; page++) {
        uint32_t side = view.side;
        rests();
        view.side = (uint8_t)side;
        view.page = (uint8_t)page;
        view.held = page != PAGE_FIXED;
        bases();
        for (uint32_t a = 0; a < CONTROL_COUNT; a++) {
            uint32_t job = scr_job(&view, a);
            char what[96];
            snprintf(what, sizeof what, "page %u side %u control %u, %s: no picture", page, side, a, scr_name_at(&view, a, 0));
            check(!job || STAGE_SIGN_OF[job], what);
            for (uint32_t b = 0; b < a && a < CONTROL_KNOBS; b++) {
                uint32_t other = scr_job(&view, b);
                snprintf(what, sizeof what, "page %u side %u: %s and %s have the same picture", page, side, scr_name_at(&view, a, 0), scr_name_at(&view, b, 0));
                check(!job || STAGE_SIGN_OF[job] != STAGE_SIGN_OF[other] || (job == J_FAR_LOWPASS && other == J_FAR_HIGHPASS), what);
            }
        }
        for (uint32_t k = 0; k < 12u; k++) check(scr_wide_of(SCR_FACE_LABEL, STAGE_KEYS[page][k].word) <= (page == PAGE_CHORD ? 0x54Au >> k & 1u ? 46 : 45 : 0x54Au >> k & 1u ? 27 : 33), STAGE_KEYS[page][k].word);
    }
    view.side = 0;
}

int main(int count, char **words)
{
    static panel_t p;
    static const char *const HOLD[PAGE_COUNT] = {"", "KNOB-BANK", "FADER-BANK", "PATCH", "PARA", "FX", "SEQ", "ARP", "REPEAT", "SCALE", "CHORD", "GLOBE"};
    char name[64];
    if (count > 1) folder = words[1];
    scratch[SCR_PIXELS] = 0x5AA5;
    screen_start(&p.stage);
    rests(); shows(&p, "01-rest");
    view.next_free = 9;
    for (uint32_t l = 5; l < 9u; l++) view.loop[l] = view.loop[l - 5u];
    shows(&p, "02-rest-nine-loops");
    rests(); view.take = 5; view.loop[5] = (scr_loop_t){.state = SCR_RECORDS, .coming = SCR_RECORDS, .start = 100, .sign = 0}; shows(&p, "03-take");
    for (uint32_t page = PAGE_BIG; page <= PAGE_GLOBE; page++) { holds(page); view.state = page == PAGE_SEQ ? "2" : page >= PAGE_ARP && page <= PAGE_CHORD ? "OFF" : ""; view.choices = 2; snprintf(name, sizeof name, "%02u-hold-%s", page + 3u, HOLD[page]); shows(&p, name); }
    for (uint32_t f = 0; f < 5u; f++) {
        char name[32];
        snprintf(name, sizeof name, "%u-PATCH-%s", 29u + f, FAMILY[f]);
        holds(PAGE_PATCH);
        view.patch = SOME[f]; view.patches = SCREEN_PATCHES; view.families = 6; view.family_now = (uint8_t)f; view.family_name = FAMILY[f]; view.patch_now = (uint8_t)(f * 3u + 1u); view.filled = 15;
        shows(&p, name);
        for (uint32_t n = 0; n < SCREEN_PATCHES; n++) {
            char word[16] = "";
            scr_say(word, sizeof word, SOME[f][n].name);
            char *gap = strchr(word, ' ');
            if (gap) *gap = 0;
            check(scr_wide_of(SCR_FACE_TEXT, word) <= 238 && (!gap || scr_wide_of(SCR_FACE_LABEL, gap + 1) <= 238), SOME[f][n].name);
        }
    }
    for (uint32_t kit = 0; kit < 2u; kit++) for (uint32_t k = 0; k < 12u; k++) {
        char word[16] = "";
        scr_say(word, sizeof word, BEATEN[kit][k].name);
        char *gap = strchr(word, ' ');
        if (gap) *gap = 0;
        check(scr_wide_of(SCR_FACE_TEXT, word) <= 238 && (!gap || scr_wide_of(SCR_FACE_LABEL, gap + 1) <= 238), BEATEN[kit][k].name);
    }
    static const char *const TOLD[7] = {"", "", "36-FX-tapped", "37-KNOB-BANK-tapped", "38-GLOBE-tapped", "39-keys-go-to-the-KO", "40-both-BANK-buttons"};
    for (uint32_t t = TELLS_CLEAN; t <= TELLS_FLAT; t++) { rests(); extra.tells = (uint8_t)t; if (t == TELLS_KEYS) { view.low_to = SCR_TO_KO; view.keys_to = SCR_TO_SMK; } shows(&p, TOLD[t]); }
    holds(PAGE_REPEAT); view.state = "1/8T"; shows(&p, "41-hold-REPEAT-on");
    static const uint32_t LOWER[3] = {PAGE_PARA, PAGE_FX, PAGE_GLOBE};
    static const char *const KEYED[3] = {"46-PARA-keys", "47-FX-keys", "48-GLOBE-keys"}, *const SAID[3] = {"SQUARE", "ECHO THROW", "124.0"};
    for (uint32_t n = 0; n < 3u; n++) { holds(LOWER[n]); view.lower = 1; view.choices = n == 2u ? 0 : n ? 4 : 256; view.state = SAID[n]; shows(&p, KEYED[n]); }
    holds(PAGE_GLOBE); view.warns = SCR_WARNS_START; shows(&p, "49-GLOBE-warns");
    for (uint32_t w = SCR_WARNS_FLASH; w < SCR_WARNINGS; w++) { rests(); view.warns = (uint8_t)w; view.notice = SCR_WARNING[w].what; view.notice_value = SCR_WARNING[w].step; view.alarm = 1; snprintf(name, sizeof name, "%u-warns-%u", w == SCR_WARNS_PADS ? 53u : w == SCR_WARNS_START ? 50u : 54u, w); shows(&p, name); }
    rests(); view.touched = F1; view.loud[0] = 90; shows(&p, "51-KEYS-with-meter");
    rests(); for (uint32_t n = 0; n < 16u; n++) view.loop[n].state = view.loop[n].coming = SCR_EMPTY; view.next_free = 0; shows(&p, "42-no-loops");
    static screen_drum_t gaps[12];
    memcpy(gaps, BEATEN[1], sizeof gaps);
    gaps[3].name[0] = gaps[9].name[0] = 0;
    rests(); extra.automation = AUTOMATION_HELD; view.drum = gaps; shows(&p, "45-kit-with-gaps");
    rests(); view.store = SCR_STORE_FAILED; view.store_what = "WHOLE SET"; for (uint32_t n = 0; n < 3u; n++) view.store_now[n] = view.store_there[n] = "";
    view.keeps = 1; view.store_where = "1 WHOLE SET"; shows(&p, "43-store-failed-old-set");
    view.keeps = 0; view.store_where = "1 EMPTY"; shows(&p, "43-store-failed-empty-place");
    view.store = SCR_STORE_NO_ROOM; view.too_big = 25; view.fewer = 1; shows(&p, "44-store-no-room");
    static uint16_t page[SCR_STORE_STATES][240 * 240];
    static const char *const WHERE[SCR_STORE_STATES] = {"", "", "3 EMPTY", "3 WHOLE SET", "3 WHOLE SET", "3 WHOLE SET", "IN 3", "3 WHOLE SET", "FULL", "3 WHOLE SET", "3 WHOLE SET", "3 WHOLE SET", "3 WHOLE SET", "3 IS EMPTY", "3 WHOLE SET", "TO EMPTY", "3 IS GONE"};
    for (uint32_t state = SCR_STORE_OPENING; state < SCR_STORE_STATES; state++) {
        rests(); view.store = (uint8_t)state; view.store_what = state < SCR_STORE_EMPTIES ? "WHOLE SET" : "EMPTY"; view.store_where = WHERE[state];
        view.progress = state == SCR_STORE_EMPTYING || state == SCR_STORE_OPENING ? 50 : 0; view.too_big = 25; view.fewer = 1;
        view.store_now[0] = "7 LOOPS"; view.store_now[1] = "PSY"; view.store_now[2] = "140.0"; view.store_there[0] = "9 LOOPS"; view.store_there[1] = "DEEP"; view.store_there[2] = "124.0";
        snprintf(name, sizeof name, "%u-store-%s", 60u + state, SCR_STORE_WORD[state]); shows(&p, name);
        memcpy(page[state], p.glass, sizeof page[state]);
        if (state >= SCR_STORE_EMPTIES) check(!strstr(SCR_STORE_WORD[state], "STOR"), "emptying never says STORE");
        for (uint32_t other = SCR_STORE_OPENING; other < state; other++) {
            uint32_t unlike = 0;
            for (uint32_t n = 0; n < 240u * 240u; n++) unlike += page[other][n] != p.glass[n];
            char what[80];
            snprintf(what, sizeof what, "%s %u and %s %u look alike, %u dots", SCR_STORE_WORD[state], state, SCR_STORE_WORD[other], other, unlike);
            check(unlike > 1500u, what);
        }
    }
    rests(); extra.automation = AUTOMATION_HELD; view.drum = BEATEN[1]; view.choices = 2; shows(&p, "34-automation-roots-kit");
    holds(PAGE_LOOPS); view.drum = BEATEN[0]; view.picks = SCR_PICKS_DRUM; view.state = "RIM"; shows(&p, "35-FADER-BANK-first-kit");
    rests(); extra.automation = AUTOMATION_HELD; view.drum = BEATEN[0]; shows(&p, "15-automation");
    extra.loop = 1; shows(&p, "16-automation-loop-2");
    rests(); extra.automation = AUTOMATION_LIVE; extra.tells = 1; for (view.beat = 640; view.beat < 704u; view.beat += 10u) { snprintf(name, sizeof name, "17-automation-live-%u", view.beat); shows(&p, name); }
    rests(); view.touched = K4; view.value[K4] = 5200; extra.lanes = LANE_MOVE; extra.loop = 1; shows(&p, "18-filter-moved");
    holds(PAGE_FX); view.touched = K2; view.value[K2] = 9000; shows(&p, "19-FX-K2-stays");
    holds(PAGE_FX); view.touched = F2; view.value[F2] = 5000; extra.returns = 1u << F2; shows(&p, "20-moment-returns"); view.touched = SCR_NOBODY; view.now_ms = 1000; settles(&p, &view); view.now_ms = 1090; for (uint32_t n = 0; n < 60u; n++) settles(&p, &view); picture(&p, "20-returns-released");
    rests(); view.touched = K7; view.value[K7] = 11000; extra.lanes = LANE_MOVE; extra.loop = 1; shows(&p, "21-pitch-moved");
    rests(); extra.pad_held = 1; extra.loop = 1; extra.lanes = LANE_MOVE; shows(&p, "26-pad-2-held");
    view.touched = K2; shows(&p, "27-pad-2-held-filter");
    extra.lanes = LANE_NONE; view.touched = K4; shows(&p, "28-pad-2-held-reverb");
    rests(); view.erases = 1; view.progress = 40; shows(&p, "22-erasing");
    rests(); view.notice = "BACK"; view.notice_value = "LOOP 2"; shows(&p, "23-notice");
    rests(); view.store = SCR_STORE_REPLACES; view.store_what = "PATCH A3"; view.store_where = "PLACE 3"; for (uint32_t i = 0; i < 3u; i++) { view.store_now[i] = "ROUND"; view.store_there[i] = "GLASS"; } shows(&p, "24-store");
    rests(); view.link = SCR_LINK_LOST; shows(&p, "25-link-lost");
    holds(PAGE_FX); view.touched = F2; view.value[F2] = 2000; extra.returns = 1u << F2; settles(&p, &view);
    rests();
    uint32_t glided = 0;
    for (view.now_ms = 0; view.now_ms < 400u; view.now_ms += 8u) { settles(&p, &view); glided += p.stage.glides != 0; }
    check(glided > 15u && glided < 26u, "a returning control glides back in a sixth of a second");
    same(&p, "the loops are back after the glide");
    srand(1);
    for (uint32_t n = 0; n < 4000u; n++) {
        if (rand() % 4 == 0) { if (rand() % 2) holds((uint32_t)(1 + rand() % 11)); else rests(); extra.automation = (uint8_t)(rand() % 6 ? 0 : rand() % 3); extra.loop = (uint8_t)(rand() % 2 ? rand() % 16 : SCR_NOBODY); }
        view.touched = rand() % 3 ? SCR_NOBODY : (uint8_t)(rand() % CONTROL_COUNT);
        view.value[rand() % CONTROL_COUNT] = rand() % (VALUE_TOP + 1);
        extra.lanes = (uint8_t)(rand() % 3);
        extra.pad_held = rand() % 4 == 0;
        extra.lane_at = (uint8_t)(rand() % 238);
        view.now_ms += 1000u;
        view.beat += (uint32_t)rand() % 40u;
        if (rand() % 5 == 0) { screen_rect_t r; uint32_t few = (uint32_t)rand() % 5u; while (few--) if (screen_next(&p.stage, &view, &r, scratch)) for (uint32_t y = 0; y < r.h; y++) memcpy(p.glass + (r.y + y) * 240u + r.x, scratch + y * r.w, r.w * sizeof *scratch); continue; }
        settles(&p, &view);
        view.now_ms += 1000u;
        settles(&p, &view);
        if (n % 4 == 0) same(&p, "after any walk the glass is as drawn afresh");
        if (wrong > 5u) break;
    }
    check(scratch[SCR_PIXELS] == 0x5AA5, "nothing is written past a piece");
    every_control_has_its_own_sign();
    printf("%u checks, %u wrong, the screen keeps %u bytes\n", checks, wrong, (uint32_t)sizeof(screen_t));
    return wrong != 0;
}
