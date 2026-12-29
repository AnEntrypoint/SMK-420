/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
static unsigned cuts;
#define STAGE_CUT(text) (printf("cut: %s\n", text), cuts++)
#include "player.h"

enum { TAPE = 66400, FRAMES = 32 };
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static screen_live_t live;
static screen_view_t view;
static screen_t glass;
static uint16_t dots[240 * 240], piece[SCR_PIXELS];
static uint64_t frames;
static uint32_t wrong, checks, pictures, dice = 7;
static const char *folder;
static char where[64] = "start";

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static uint32_t ms(void) { return (uint32_t)(frames * 10u / 441u); }
static uint32_t any(uint32_t of) { dice = dice * 1103515245u + 12345u; return (dice >> 16) * of >> 16; }

static void right(int that, const char *what, const char *more)
{
    checks++;
    if (that) return;
    if (wrong++ < 80u) printf("WRONG in %s: %s %s\n", where, what, more);
}

static void draw(uint16_t *to, screen_t *s)
{
    screen_rect_t r;
    for (uint32_t turns = 0; turns < 2000u; turns++) {
        if (screen_next(s, &view, &r, piece)) { for (uint32_t y = 0; y < r.h; y++) memcpy(to + (r.y + y) * 240u + r.x, piece + y * r.w, r.w * sizeof *piece); continue; }
        if (!screen_busy(s)) return;
    }
    right(0, "the picture never settles", "");
}

static int a_sound_name(const char *text)
{
    for (uint32_t p = 0; view.patch && p < view.patches && p < SCREEN_PATCHES; p++) if (!strcmp(view.patch[p].name, text)) return 1;
    return 0;
}

static void reads_plainly(const stage_item_t *i)
{
    static const char *const TERSE[] = {"2X", "4X", " 1S", " 2S", "OCT ", "REC/", "HOLD: MORE", "AS USUAL", "OUT/IN", "TAP: ON", "K1:", "K4:", "FX: CLEAN", "SEQ: LOOPS", "PARA: KEEP", "KNOB BANK: DROP"};
    right(i->style != SCR_FACE_LABEL || a_sound_name(i->text), "small letters:", i->text);
    for (uint32_t n = 0; n < sizeof TERSE / sizeof *TERSE; n++) right(!strstr(i->text, TERSE[n]), "a terse word:", i->text);
    size_t length = strlen(i->text);
    right(length < 2u || strcmp(i->text + length - 2u, " -"), "a control with a dash for a name:", i->text);
}

static void fits(void)
{
    right(glass.items < STAGE_ITEMS, "the list of items is full", "");
    for (uint32_t n = 0; n < glass.items; n++) {
        const stage_item_t *i = &glass.item[n];
        right(i->x + i->w <= 243 && i->y + i->h <= 240, "an item is off the glass", i->text);
        if (i->kind != ITEM_TEXT) continue;
        right(scr_wide_of(i->style, i->text) + (i->align == 2u ? 2 : 0) <= i->w, "a text is wider than its room", i->text);
        reads_plainly(i);
        for (const char *c = i->text; *c; c++) right(*c == ' ' || scr_glyph(&SCR_FACES[SCR_STYLE[i->style].face], *c) != 0, "a letter has no shape", i->text);
        for (uint32_t m = 0; m < n; m++) {
            const stage_item_t *o = &glass.item[m];
            if (o->kind != ITEM_TEXT || !o->text[0] || !i->text[0]) continue;
            int apart = i->x >= o->x + o->w || o->x >= i->x + i->w || i->y >= o->y + o->h || o->y >= i->y + i->h;
            right(apart, "two texts lie on each other", i->text);
            const stage_item_t *first = o->x < i->x ? o : i, *second = o->x < i->x ? i : o;
            right(o->y != i->y || first->align || second->align || first->x + scr_wide_of(first->style, first->text) + 5 <= second->x, "two words on a line run into each other:", first->text);
        }
    }
}

static void look(void)
{
    screen_player(&live, &in, ms(), &view);
    draw(dots, &glass);
    fits();
}

static void pass(uint32_t for_ms)
{
    for (uint32_t until = ms() + for_ms; ms() < until;) {
        instrument_run(&in, ms(), FRAMES);
        frames += FRAMES;
        if (frames / FRAMES % 30u == 0) look();
    }
    look();
}

static void button(uint32_t which, int down) { instrument_button(&in, which, down); }
static void key(uint32_t which, uint32_t hard) { instrument_key(&in, which, hard); }
static void pad(uint32_t which, uint32_t hard) { instrument_pad(&in, which, hard); }
static void knob(uint32_t which, int32_t by) { instrument_turn(&in, which, by); screen_touch(&live, which, ms()); }
static void fader(uint32_t which, uint32_t to) { instrument_fader(&in, which, to); }
static void tap(uint32_t which) { button(which, 1); pass(60); button(which, 0); pass(120); }
static void strikes(uint32_t which) { if (which >= PAD_COUNT) { pass(60); return; } pad(which, 100); pass(30); pad(which, 0); pass(30); }

static void starts(void)
{
    memset(&rig, 0, sizeof rig);
    memset(&live, 0, sizeof live);
    memset(&view, 0, sizeof view);
    memset(dots, 0, sizeof dots);
    frames = 0;
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    screen_start(&glass);
    pass(2200);
}

static void takes(uint32_t which)
{
    strikes(which);
    for (uint32_t n = 0; n < 4u; n++) { key(20u + n, 90); pass(90); key(20u + n, 0); pass(410); }
    strikes(which);
    pass(300);
}

static const stage_item_t *find(const char *text)
{
    for (uint32_t n = 0; n < glass.items; n++) if (glass.item[n].kind == ITEM_TEXT && !strcmp(glass.item[n].text, text)) return &glass.item[n];
    return 0;
}

static char heard[3 * STAGE_ITEMS][STAGE_SAID];
static uint32_t heard_many;

static void listens(void)
{
    uint8_t shown = view.leaf;
    heard_many = 0;
    for (uint32_t leaf = 0; leaf < STAGE_PAGES; leaf++) {
        view.leaf = (uint8_t)leaf;
        draw(dots, &glass);
        fits();
        for (uint32_t n = 0; n < glass.items; n++) if (glass.item[n].kind == ITEM_TEXT) memcpy(heard[heard_many++], glass.item[n].text, STAGE_SAID);
    }
    view.leaf = shown;
    draw(dots, &glass);
}

static int hears(const char *text)
{
    listens();
    for (uint32_t n = 0; n < heard_many; n++) if (!strcmp(heard[n], text)) return 1;
    return 0;
}

static void is_said(const char *text)
{
    right(hears(text), "is not said:", text);
}

static void picture(const char *name)
{
    char path[512];
    static screen_t fresh;
    static uint16_t again[240 * 240];
    screen_start(&fresh);
    memset(again, 0, sizeof again);
    draw(again, &fresh);
    right(!memcmp(again, dots, sizeof again), "the glass is not as drawn afresh", name);
    pictures++;
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%02u-%s.ppm", folder, pictures, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n240 240\n255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint32_t c = (uint32_t)(dots[i] >> 8 | (dots[i] & 255u) << 8);
        fputc((int)((c >> 11) * 255u / 31u), f);
        fputc((int)((c >> 5 & 63u) * 255u / 63u), f);
        fputc((int)((c & 31u) * 255u / 31u), f);
    }
    fclose(f);
}

static void pictures_of_the_pages(const char *name)
{
    uint8_t shown = view.leaf;
    for (uint32_t leaf = 1; leaf < STAGE_PAGES; leaf++) {
        char paged[80];
        snprintf(paged, sizeof paged, "%s-page-%u", name, leaf + 1u);
        view.leaf = (uint8_t)leaf;
        draw(dots, &glass);
        picture(paged);
    }
    view.leaf = shown;
    draw(dots, &glass);
}

static void in_state(const char *name) { snprintf(where, sizeof where, "%s", name); }

static struct { instrument_t in; snd_rig_t rig; screen_live_t live; screen_view_t view; uint64_t frames; } kept;
static void keep(void) { kept.in = in; kept.rig = rig; kept.live = live; kept.view = view; kept.frames = frames; }
static void back(void) { in = kept.in; rig = kept.rig; live = kept.live; view = kept.view; frames = kept.frames; look(); }

static const char *row_of(uint32_t c)
{
    static char said[32];
    char start[8];
    snprintf(start, sizeof start, c < CONTROL_KNOBS ? "%u " : "F%u ", c < CONTROL_KNOBS ? c + 1u : c - F1 + 1u);
    for (uint32_t n = 0; n < glass.items; n++) {
        const stage_item_t *i = &glass.item[n];
        if (i->kind == ITEM_TEXT && !strncmp(i->text, start, strlen(start))) { snprintf(said, sizeof said, "%s", i->text + strlen(start)); return said; }
    }
    return 0;
}

static void does_what_it_says(uint32_t c)
{
    const char *found = row_of(c);
    if (!found) { right(c >= CONTROL_KNOBS && (find("F1-F4: AS NORMAL") || (c < F4 && find("F1-3: NORMAL"))), "a control has no line", where); return; }
    char word[32];
    snprintf(word, sizeof word, "%s", found);
    keep();
    set_t before = in.now;
    uint32_t named = 0, changed = 0, moved = 0;
    for (uint32_t way = 0; way < 2u && !changed; way++) {
        if (c < CONTROL_KNOBS) knob(c, way ? -600 : 600);
        else { fader(c - F1, way ? 900u : 100u); pass(60); fader(c - F1, way ? 100u : 900u); }
        pass(120);
        moved |= memcmp(&before, &in.now, sizeof before) != 0;
        for (uint32_t s = 0; s < SOUND_COUNT; s++) for (uint32_t j = 1; j < J_IN_SET; j++) if (in.now.value[s][j] != before.value[s][j]) {
            changed++;
            named |= !strcmp(word, stage_job_word(j));
        }
    }
    if (changed && strcmp(word, "NOTHING")) right(named, "turning changes something else than", word);
    if (!changed && strcmp(word, "NOTHING")) right(moved || in.controls.used != kept.in.controls.used, "turning does nothing where a job is named:", word);
    if (!strcmp(word, "NOTHING")) right(!changed, "turning changes a value where nothing is named, control", row_of(c));
    back();
}

typedef struct { const char *name; uint8_t button; const char *title, *knob[8], *fader[4]; } held_t;
static const held_t HELD[] = {
    {"knob-bank", KNOB_BANK, "KNOB BANK", {"CLOUD", "ROLL", "RATE", "FILTER", "NOISE", "DRIVE", "SHIMMER", "GATE/PUMP"}, {0}},
    {"fx", FX, "FX", {"TAIL", "FEEDBACK", "RATE", "TONE", "PHASER", "CRUSH", "WARBLE", "SPREAD"}, {0}},
    {"seq", SEQ, "SEQ", {"BARS", "REST BARS", "SPEED", "NOTE TIME", "SNAP", "SWING", "PITCH", "START"}, {0}},
    {"arp", ARP, "ARP", {"LATCH", "OCTAVE", "RATE", "GATE", "ACCENT", "SWING", "PITCH", "DIRECTION"}, {0}},
    {"note-repeat", NOTE_REPEAT, "NOTE REPEAT", {"LATCH", "DELAY", "RATE", "GATE", "ACCENT", "SWING", "PITCH", "SHAPE"}, {0}},
    {"scale", SCALE, "SCALE", {"REVERB", "DELAY", "TIME", "FILTER", "RESONANCE", "DRIVE", "SCALE", "SHAPE"}, {0}},
    {"chord", CHORD, "CHORD", {"REVERB", "DELAY", "STRUM", "FILTER", "RESONANCE", "DRIVE", "VOICING", "SPREAD"}, {0}},
    {"globe", GLOBE, "GLOBE", {"REVERB", "DELAY", "TEMPO", "LIGHT", "RESONANCE", "GROOVE", "PITCH", "PICK SET"}, {0}},
    {"para", PARA, "PARA", {0}, {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"}},
};

typedef struct { uint8_t button, plain; const char *printed, *tapped, *twice, *often; } print_t;
static const print_t PRINT[] = {
    {KNOB_BANK, 0, "KNOB BANK", "KNOB BANK: ", 0, 0}, {FADER_BANK, 0, "FADER BANK", "FADER BANK: ", 0, 0}, {BACK, 0, "<", "<: ", 0, 0},
    {OUT, 0, ">", ">: ", 0, 0}, {OCTAVE_DOWN, 1, "OCTAVE -", 0, 0, 0}, {OCTAVE_UP, 1, "OCTAVE +", 0, 0, 0},
    {ARP, 1, "ARP", 0, "ARP TWICE: ", 0}, {NOTE_REPEAT, 1, "NOTE REPEAT", 0, "REPEAT TWICE: ", 0}, {SCALE, 1, "SCALE", 0, "SCALE TWICE: ", 0},
    {CHORD, 1, "CHORD", 0, 0, 0}, {GLOBE, 0, "GLOBE", "GLOBE 4 TIMES: ", 0, "GLOBE 4 TIMES: "}, {BT, 0, "BT", "BT: ", 0, 0},
    {PATCH, 0, "PATCH", "PATCH: ", 0, 0}, {PARA, 0, "PARA", "PARA: ", 0, 0}, {FX, 0, "FX", "FX: ", 0, 0},
    {SEQ, 0, "SEQ", "SEQ: ", 0, 0}, {PLAY, 1, "SEQ PLAY", 0, 0, 0}, {REC, 1, "SEQ REC", 0, 0, 0},
};
_Static_assert(sizeof PRINT / sizeof *PRINT == BUTTON_COUNT, "every button is listed with its print");

static int begins(const char *text)
{
    listens();
    for (uint32_t n = 0; n < heard_many; n++) if (!strncmp(heard[n], text, strlen(text))) return 1;
    return 0;
}

static void buttons_are_clear(void)
{
    for (uint32_t n = 0; n < BUTTON_COUNT; n++) {
        const print_t *p = &PRINT[n];
        char repeats[24];
        snprintf(repeats, sizeof repeats, "%s: ", p->printed);
        right(!hears(p->printed), "the print is written again:", p->printed);
        if (p->plain) right(!begins(repeats), "what the print says is written again:", p->printed);
        else if (p->button != BT || view.link == SCR_LINK_THERE) right(begins(p->tapped), "a button's tap is not named:", p->printed);
        if (p->twice) right(begins(p->twice), "a double tap is not named:", p->printed);
    }
    right(begins("HOLD BOTH OCTAVE: "), "holding both OCTAVE is not named", "");
    right(begins("HOLD ANY BUTTON: "), "that holding shows more is not said", "");
}

typedef struct { uint8_t state[16], stopped, out, side, station, automation; uint32_t bpm, latched; uint8_t now[sizeof ((instrument_t *)0)->now]; } doing_t;

static doing_t doing(void)
{
    doing_t d;
    memset(&d, 0, sizeof d);
    for (uint32_t n = 0; n < 16u; n++) d.state[n] = in.loops.loop[n].state;
    d.stopped = in.loops.stopped;
    d.out = in.route.out;
    d.side = in.controls.side;
    d.station = in.station;
    d.automation = in.automation;
    d.bpm = in.beat.bpm;
    d.latched = in.repeat.latched;
    memcpy(d.now, &in.now, sizeof d.now);
    return d;
}

static doing_t tapped(uint32_t which, uint32_t times, uint32_t apart)
{
    back();
    for (uint32_t n = 0; n < times; n++) { tap(which); if (n + 1u < times) pass(apart); }
    pass(2500);
    return doing();
}

static void every_tap_is_named(const char *from)
{
    pass(1800);
    in_state(from);
    buttons_are_clear();
    keep();
    for (uint32_t n = 0; n < BUTTON_COUNT; n++) {
        const print_t *p = &PRINT[n];
        doing_t none = tapped(p->button, 0, 0), once = tapped(p->button, 1, 0);
        back();
        if (memcmp(&none, &once, sizeof none)) right(p->plain || begins(p->tapped), "a tap changes something and is named nowhere:", p->printed);
        for (uint32_t times = 2; times <= 4u; times++) {
            doing_t quick = tapped(p->button, times, 0), slow = tapped(p->button, times, 2000);
            back();
            if (!memcmp(&quick, &slow, sizeof quick)) continue;
            const char *named = p->often ? p->often : p->twice;
            right(named && begins(named), times == 2u ? "a double tap does its own thing and is named nowhere:" : "taps in a row do their own thing and are named nowhere:", p->printed);
        }
    }
    back();
}

static doing_t under(uint32_t held_button, uint32_t tapped_button)
{
    back();
    if (held_button < BUTTON_COUNT) button(held_button, 1);
    pass(500);
    if (tapped_button < BUTTON_COUNT) tap(tapped_button);
    pass(500);
    if (held_button < BUTTON_COUNT) button(held_button, 0);
    pass(2500);
    return doing();
}

static int contains(const char *text)
{
    for (uint32_t n = 0; n < glass.items; n++) if (glass.item[n].kind == ITEM_TEXT && strstr(glass.item[n].text, text)) return 1;
    return 0;
}

static doing_t under_pad(uint32_t held_button, uint32_t which)
{
    back();
    if (held_button < BUTTON_COUNT) button(held_button, 1);
    pass(500);
    strikes(which);
    pass(500);
    if (held_button < BUTTON_COUNT) button(held_button, 0);
    pass(2500);
    return doing();
}

static void every_pad_under_a_button_is_named(const char *from)
{
    pass(1800);
    in_state(from);
    keep();
    for (uint32_t h = 0; h < BUTTON_COUNT; h++) {
        if (h == PLAY || h == REC) continue;
        for (uint32_t which = 0; which < 6u; which += 5u) {
            doing_t none = under_pad(BUTTON_COUNT, PAD_COUNT), only = under_pad(h, PAD_COUNT), alone = under_pad(BUTTON_COUNT, which), both = under_pad(h, which);
            if (!memcmp(&both, &alone, sizeof both) || !memcmp(&both, &only, sizeof both) || !memcmp(&both, &none, sizeof both)) continue;
            back();
            button(h, 1);
            pass(1800);
            right(contains("PAD"), "a pad does its own thing under a button and is named nowhere:", PRINT[h].printed);
            button(h, 0);
            pass(1800);
        }
    }
    back();
}

static void every_combination_is_named(const char *from)
{
    pass(1800);
    in_state(from);
    keep();
    for (uint32_t h = 0; h < BUTTON_COUNT; h++) {
        if (h == PLAY || h == REC) continue;
        doing_t none = under(BUTTON_COUNT, BUTTON_COUNT), only = under(h, BUTTON_COUNT);
        for (uint32_t b = 0; b < BUTTON_COUNT; b++) {
            if (b == h) continue;
            doing_t alone = under(BUTTON_COUNT, b), both = under(h, b);
            if (!memcmp(&both, &alone, sizeof both) || !memcmp(&both, &only, sizeof both) || !memcmp(&both, &none, sizeof both)) continue;
            back();
            button(h, 1);
            pass(1800);
            char plus[24], pair[48];
            snprintf(plus, sizeof plus, "+ %s: ", b == OCTAVE_DOWN || b == OCTAVE_UP ? "OCTAVE" : b == PLAY ? "PLAY" : b == REC ? "REC" : PRINT[b].printed);
            snprintf(pair, sizeof pair, "%s with %s", PRINT[h].printed, PRINT[b].printed);
            right(begins(plus), "a second button does its own thing and is named nowhere:", pair);
            button(h, 0);
            pass(1800);
        }
    }
    back();
}

static void links_an_mc420(void)
{
    uint8_t frame[12] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, FAR_ANNOUNCE, 0, 12, 1, 0, 0, 0xF7};
    in.link.port = 0;
    in.link.up |= 1u;
    frame[9] = (uint8_t)in.far.frames;
    right(far_message(&in.far, frame, sizeof frame, in.ms), "the MC-420 is understood", "");
}

static void stays_linked(uint32_t for_ms)
{
    for (uint32_t done = 0; done < for_ms; done += 400u) { links_an_mc420(); pass(400); }
}

static void linked_states(void)
{
    starts();
    links_an_mc420();
    pass(400);
    in_state("rest-linked");
    is_said("BT: PLAY THE MC-420");
    buttons_are_clear();
    picture(where);
    links_an_mc420();
    tap(BT);
    stays_linked(3200);
    in_state("rest-mc420");
    is_said("BT: BACK TO THIS SYNTH");
    buttons_are_clear();
    picture(where);
    for (uint32_t side = 0; side < 2u; side++) {
        stays_linked(7000);
        tap(BT);
        stays_linked(3200);
        right(find("PAGE 1 OF 3: KNOBS") != 0, "a change of instrument does not bring the first page back", "");
    }
    pictures_of_the_pages(where);
    button(PATCH, 1);
    stays_linked(1200);
    in_state("mc420-patch");
    is_said("TAP A PAD: PICK SOUND");
    is_said("LOW C-A: SAVE OR PLAY");
    picture(where);
    button(PATCH, 0);
}

static void rest_states(void)
{
    static const char *const REST[CONTROL_COUNT] = {"REVERB", "DELAY", "TIME", "FILTER", "RESONANCE", "DRIVE", "PITCH", "SHAPE", "KEYS", "LOOPS", "DRUMS", "LENGTH"};
    starts();
    in_state("rest-empty");
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) { right(row_of(c) && !strcmp(row_of(c), REST[c]), "at rest a control is not named", REST[c]); does_what_it_says(c); }
    is_said("LOW 12 KEYS: DRUMS");
    is_said("PAD: RECORD A LOOP");
    every_tap_is_named("rest-empty");
    picture(where);
    pictures_of_the_pages(where);
    for (uint32_t leaf = 1; leaf <= STAGE_PAGES; leaf++) {
        static const char *const SHOWN[STAGE_PAGES] = {"PAGE 2 OF 3: BUTTONS", "PAGE 3 OF 3: HOLDS", "PAGE 1 OF 3: KNOBS"};
        pass(6000);
        right(find(SHOWN[leaf - 1u]) != 0, "the pages do not turn:", SHOWN[leaf - 1u]);
    }
    tap(PATCH);
    pass(600);
    right(find("PAGE 1 OF 3: KNOBS") != 0, "a press does not bring the first page back", "");
    pass(6000);
    tap(OCTAVE_UP);
    pass(600);
    right(find("PAGE 1 OF 3: KNOBS") != 0, "a button with no page of its own does not bring the first page back", "");
    tap(OCTAVE_DOWN);
    pass(600);
    takes(0);
    takes(1);
    pass(1800);
    in_state("rest-loops");
    is_said("PAD: RECORD OR MUTE");
    is_said("HOLD PAD 2 SEC: ERASE");
    every_tap_is_named("rest-loops");
    every_combination_is_named("rest-loops");
    every_pad_under_a_button_is_named("rest-loops");
    view.leaf = 0;
    draw(dots, &glass);
    picture(where);
    pictures_of_the_pages(where);
    keep();
    strikes(0);
    pass(2500);
    right(in.loops.loop[0].state == LOOP_MUTED, "a tap on a playing pad does not mute", "");
    back();
    for (uint32_t n = 2; n < 10u; n++) takes(n);
    pass(1800);
    in_state("rest-ten-loops");
    picture(where);
}

static void held_states(void)
{
    for (uint32_t h = 0; h < sizeof HELD / sizeof *HELD; h++) {
        const held_t *held = &HELD[h];
        starts();
        takes(0);
        pass(1800);
        button(held->button, 1);
        pass(900);
        in_state(held->name);
        is_said(held->title);
        for (uint32_t c = 0; c < CONTROL_KNOBS; c++) if (held->knob[c]) right(row_of(c) && !strcmp(row_of(c), held->knob[c]), "a knob is not named", held->knob[c]);
        for (uint32_t c = 0; c < CONTROL_FADERS; c++) if (held->fader[c]) right(row_of(F1 + c) && !strcmp(row_of(F1 + c), held->fader[c]), "a fader is not named", held->fader[c]);
        for (uint32_t c = 0; c < CONTROL_COUNT; c++) does_what_it_says(c);
        picture(where);
        button(held->button, 0);
        pass(600);
    }
}

static void picks_key(uint32_t which, const char *word)
{
    is_said(word);
    keep();
    key(which, 90);
    pass(250);
}

static void key_states(void)
{
    starts();
    takes(0);
    button(CHORD, 1);
    pass(900);
    in_state("chord-keys");
    for (uint32_t k = 0; k < 12u; k++) {
        picks_key(k, STAGE_KEY_WORD[PAGE_CHORD][k]);
        right((in.now.chords >> in.now.sound & 1u) && in.now.chord[in.now.sound] == k, "the key does not choose its chord", STAGE_KEY_WORD[PAGE_CHORD][k]);
        right(find(STAGE_KEY_WORD[PAGE_CHORD][k]) && find(STAGE_KEY_WORD[PAGE_CHORD][k])->ink == SCR_GROUND, "the chosen chord is not lit", STAGE_KEY_WORD[PAGE_CHORD][k]);
        if (k == 3u) picture("chord-chosen");
        key(k, 0);
        pass(100);
        back();
    }
    button(CHORD, 0);
    pass(600);
    starts();
    takes(0);
    button(PARA, 1);
    pass(900);
    in_state("para-keys");
    static const uint8_t WAVES[5] = {1, 3, 6, 8, 10};
    for (uint32_t n = 0; n < 5u; n++) {
        uint32_t k = WAVES[n], sound = in.now.sound;
        picks_key(k, STAGE_KEY_WORD[PAGE_PARA][k]);
        right(in.now.wave[sound] < SND_WAVES, "a black key chooses no wave", STAGE_KEY_WORD[PAGE_PARA][k]);
        key(k, 0);
        pass(100);
        back();
    }
    static const uint8_t TARGETS[7] = {0, 2, 4, 5, 7, 9, 11};
    for (uint32_t n = 0; n < 7u; n++) {
        uint32_t k = TARGETS[n], sound = in.now.sound;
        picks_key(k, STAGE_KEY_WORD[PAGE_PARA][k]);
        right(in.now.moves[sound] == n, "a white key does not aim the wobble", STAGE_KEY_WORD[PAGE_PARA][k]);
        key(k, 0);
        pass(100);
        back();
    }
    button(PARA, 0);
    pass(600);
    starts();
    takes(0);
    button(GLOBE, 1);
    pass(900);
    in_state("globe-keys");
    int drums = in.route.drums_low;
    int any_beat = in.loops.any_beat;
    picks_key(1, "C# ANY BAR");
    right(in.loops.any_beat != any_beat, "C# does not change the lengths", "");
    is_said("C# EVEN BAR");
    key(1, 0);
    pass(100);
    back();
    picks_key(3, "D# NO DRUM");
    right(in.route.drums_low != drums, "D# does not move the drums", "");
    is_said("D# DRUMS");
    picture("globe-drums-off");
    key(3, 0);
    pass(100);
    back();
    picks_key(7, "G LIVE");
    right(in.live != 0, "G does not go live", "");
    key(7, 0);
    pass(100);
    back();
    is_said("TOP C: ERASE");
    key(KEY_COUNT - 1u, 90);
    pass(400);
    right(in.loops.loop[0].state == LOOP_EMPTY, "TOP C does not clear", "");
    key(KEY_COUNT - 1u, 0);
    button(GLOBE, 0);
    pass(600);
    starts();
    takes(0);
    button(FX, 1);
    pass(900);
    in_state("fx-keys");
    for (uint32_t n = 0; n < STAGE_FX_WORDS; n++) is_said(STAGE_FX[n].text);
    keep();
    key(4, 90);
    pass(250);
    right(in.choices >> 4 & 1u, "E does not freeze", "");
    right(find("E FREEZE") && find("E FREEZE")->ink == SCR_GROUND, "the freeze is not lit", "");
    right(find("F LOW CUT") && find("F LOW CUT")->ink != SCR_GROUND, "a key beside the freeze is lit with it", "");
    starts(); button(FX, 1); pass(400); key(5, 90); pass(250);
    right(find("F LOW CUT") && find("F LOW CUT")->ink == SCR_GROUND, "the low cut is not lit", "");
    right(find("E FREEZE") && find("E FREEZE")->ink != SCR_GROUND, "a key beside the low cut is lit with it", "");
    key(5, 0); button(FX, 0); pass(200);
    picture("fx-freeze");
    key(4, 0);
    pass(100);
    back();
    button(FX, 0);
    pass(600);
}

static void tap_claims(void)
{
    starts();
    takes(0);
    pass(1500);
    uint32_t sound = in.now.sound;
    button(PATCH, 1); pass(60); button(PATCH, 0); pass(200);
    in_state("tap-patch");
    right(in.now.sound == (sound + 1u) % SOUND_DRUMS, "TAP: NEXT SOUND", "did not");
    starts(); tap(ARP); in_state("tap-arp"); right(in.now.arps >> in.now.sound & 1u, "TAP: ON/OFF", "ARP");
    starts(); tap(ARP); tap(ARP); in_state("twice-arp"); right(in.now.value[in.now.sound][J_ARP_LATCH] == VALUE_TOP, "2X: LOCK", "ARP");
    starts(); tap(NOTE_REPEAT); in_state("tap-repeat"); right(in.now.repeats, "TAP: ON/OFF", "NOTE REPEAT");
    starts(); tap(NOTE_REPEAT); tap(NOTE_REPEAT); in_state("twice-repeat"); right(in.now.value[0][J_REPEAT_LATCH] == VALUE_TOP, "2X: LOCK", "NOTE REPEAT");
    starts(); tap(SCALE); in_state("tap-scale"); right(in.now.scales, "TAP: ON/OFF", "SCALE"); pass(1800); picture("rest-scale");
    starts(); tap(CHORD); in_state("tap-chord"); right(in.now.chords >> in.now.sound & 1u, "TAP: CHORDS ON/OFF", ""); pass(1800); tap(ARP); tap(SCALE); pass(1800); is_said("ARPEGGIO AND CHORD ON"); buttons_are_clear(); picture("rest-all-modes");
    starts(); tap(PARA); pass(1800); in_state("station"); right(in.station, "TAP: STAY", ""); is_said("PARA: NORMAL KNOBS"); buttons_are_clear(); for (uint32_t c = 0; c < CONTROL_KNOBS; c++) does_what_it_says(c); picture("rest-station");
    starts(); tap(FADER_BANK); in_state("volume-fx-tapped"); picture("volume-fx-tapped"); pass(2000); is_said("FADER BANK: FX OFF"); buttons_are_clear(); for (uint32_t c = 0; c < CONTROL_KNOBS; c++) right(row_of(c) && !strcmp(row_of(c), stage_job_word(J_PUMP + c)), "a volume effect is not named", stage_job_word(J_PUMP + c)); picture("rest-volume-fx");
    starts(); takes(0); tap(FX); in_state("tap-fx"); is_said("FX: ALL CLEAN"); picture("tap-fx");
    starts(); takes(0); tap(KNOB_BANK); pass(200); in_state("tap-knob-bank"); is_said("FX DROPPED"); picture("tap-knob-bank");
    starts(); for (uint32_t n = 0; n < 4u; n++) { tap(GLOBE); pass(420); } in_state("tap-tempo"); is_said("TAP TEMPO"); right(in.beat.bpm != 120000, "TAP 4X: SET", ""); picture("tap-tempo");
    starts(); takes(0); tap(SEQ); pass(2500); in_state("tap-seq"); right(in.loops.loop[0].state == LOOP_MUTED, "TAP: LOOPS OUT/IN", "");
    starts(); tap(OUT); in_state("keys-to-ko"); is_said("KEYS NOW PLAY"); picture("keys-to-ko"); pass(2000); picture("rest-ko");
}

static void other_states(void)
{
    starts();
    takes(0);
    takes(1);
    pass(1500);
    strikes(2);
    pass(700);
    in_state("take");
    is_said("REC LOOP 3");
    is_said("TAP PAD 3: PLAY IT");
    is_said("SEQ REC: FINISH IT");
    is_said("<: THROW IT AWAY");
    picture(where);
    keep();
    tap(REC);
    pass(3000);
    right(in.loops.take != 2u, "REC does not finish", "");
    back();
    tap(BACK);
    pass(600);
    right(in.loops.loop[2].state == LOOP_EMPTY, "< does not throw the take away", "");

    starts();
    takes(0);
    pass(1500);
    pad(0, 100);
    pass(500);
    in_state("pad-held");
    is_said("PAD 1 HELD");
    is_said("KEEP HOLDING: ERASE");
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) right(row_of(c) != 0, "a knob of the held pad has no line", where);
    picture(where);
    keep();
    pass(800);
    in_state("erasing");
    is_said("ERASE LOOP 1");
    is_said("LET GO NOW: IT STAYS");
    picture(where);
    pass(1200);
    right(in.loops.loop[0].state == LOOP_EMPTY, "holding on does not erase", "");
    back();
    knob(K1, -600);
    pass(200);
    in_state("pad-knob");
    is_said("LEVEL");
    is_said("KNOB 1");
    is_said("LEFT: QUIETER");
    picture(where);
    pass(3000);
    right(in.loops.loop[0].state != LOOP_EMPTY, "TURN A KNOB: KEEPS", "did not");
    pad(0, 0);
    pass(600);

    starts();
    takes(0);
    pass(1500);
    button(FADER_BANK, 1);
    pass(900);
    in_state("fader-bank");
    is_said("FADER BANK");
    is_said("HOLD PAD + TURN:");
    is_said("TAP: VOLUME FX");
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) does_what_it_says(c);
    picture(where);
    pad(0, 100);
    pass(500);
    in_state("fader-bank-pad");
    is_said("LOOP 1 VOLUME");
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) right(row_of(c) && !strcmp(row_of(c), stage_job_word(J_PUMP + c)), "a volume effect is not named", stage_job_word(J_PUMP + c));
    picture(where);
    pad(0, 0);
    pass(300);
    key(0, 90);
    pass(60);
    key(0, 0);
    pass(500);
    in_state("fader-bank-drum");
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) does_what_it_says(c);
    picture(where);
    button(FADER_BANK, 0);
    pass(600);

    starts();
    key(0, 90);
    pass(900);
    in_state("drum-held");
    is_said("TURN: THIS DRUM ONLY");
    picture(where);
    key(0, 0);
    pass(600);

    starts();
    takes(0);
    pass(1500);
    tap(ARP);
    tap(ARP);
    key(20, 90);
    pass(200);
    key(20, 0);
    pass(200);
    right(in.arp[in.now.sound].count != 0, "the locked arp does not hold the note", "");
    button(BACK, 1);
    pass(500);
    in_state("undo-held");
    is_said("< IS HELD");
    is_said("+ TURN KNOB: RESET IT");
    is_said("+ PLAY: ALL NOTES OFF");
    picture(where);
    keep();
    tap(GLOBE);
    right(in.beat.bpm == 120000, "+ GLOBE: TEMPO 120", "did not");
    back();
    tap(OCTAVE_UP);
    right(!in.route.octave, "+ OCTAVE: MIDDLE", "did not");
    back();
    tap(PLAY);
    pass(300);
    right(!in.arp[in.now.sound].count, "+ PLAY: ALL NOTES OFF", "did not");
    button(BACK, 0);
    pass(600);

    starts();
    knob(K4, -900);
    pass(150);
    in_state("moved-filter");
    is_said("LOWPASS");
    is_said("KNOB 4");
    is_said("LEFT: DARKER");
    is_said("RIGHT: THINNER");
    is_said("IT STAYS THERE");
    picture(where);
    starts();
    takes(0);
    knob(K4, -900); pass(400); knob(K4, 500); pass(400); knob(K4, -600); pass(150);
    in_state("moved-filter-loop");
    picture(where);
    starts();
    button(FX, 1); pass(900);
    fader(0, 100); pass(100); fader(0, 700); pass(150);
    in_state("moment-returns");
    is_said("LET GO: GOES BACK");
    picture(where);
    button(FX, 0); pass(600);

    for (uint32_t family = 0; family < 5u; family++) {
        starts();
        button(PATCH, 1);
        pass(900);
        for (uint32_t n = 0; n < family; n++) { knob(K1, 1200); pass(200); }
        pass(1800);
        char name[24];
        snprintf(name, sizeof name, "patch-%u", family);
        in_state(name);
        is_said("PAD OR KNOB 1: SOUNDS");
        picture(where);
        pad(5, 100); pass(200); pad(5, 0); pass(200);
        button(PATCH, 0);
        pass(600);
    }

    starts();
    button(OCTAVE_DOWN, 1); button(OCTAVE_UP, 1);
    pass(500);
    in_state("store-opening");
    is_said("KEEP HOLDING BOTH");
    picture(where);
    pass(900);
    button(OCTAVE_DOWN, 0); button(OCTAVE_UP, 0);
    pass(300);
    in_state("store");
    is_said("KNOB 1: WHAT TO SAVE");
    is_said("KNOB 8: WHICH PLACE");
    is_said("OCTAVE -: CANCEL");
    picture(where);
    for (uint32_t n = 0; n < 8u; n++) { knob(K1, 600); pass(120); char name[24]; snprintf(name, sizeof name, "store-what-%u", n); in_state(name); }
    picture("store-empty");
    tap(OCTAVE_DOWN);
    pass(600);
    right(in.store.state == STORE_CLOSED, "OCTAVE -: CANCEL", "did not");

    starts();
    takes(0);
    button(KNOB_BANK, 1); pass(400); button(FADER_BANK, 1); pass(400);
    in_state("flat");
    is_said("NO MOVES");
    picture(where);
    button(FADER_BANK, 0); button(KNOB_BANK, 0); pass(600);
}

static void every_page_of_the_table(const char *path)
{
    static const char *const BUTTON[BUTTON_COUNT] = {"KNOB BANK", "FADER BANK", "<", ">", "OCTAVE -", "OCTAVE +", "ARP", "NOTE REPEAT", "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "PLAY", "REC"};
    char line[2048];
    FILE *f = fopen(path, "r");
    if (!f || !fgets(line, sizeof line, f)) { right(0, "no table", path); return; }
    uint32_t seen = 0;
    while (fgets(line, sizeof line, f)) {
        char *way = line;
        for (uint32_t tabs = 0; *way && tabs < 10u; way++) tabs += *way == '\t';
        for (uint32_t b = 0; b < BUTTON_COUNT; b++) {
            const char *at = strstr(way, BUTTON[b]);
            if (at && at == way + 5 && !strncmp(way, "hold ", 5) && PAGE_OF[b] != PAGE_FIXED) seen |= 1u << b;
        }
    }
    fclose(f);
    static const uint8_t WALKED[] = {KNOB_BANK, FADER_BANK, PATCH, PARA, FX, SEQ, ARP, NOTE_REPEAT, SCALE, CHORD, GLOBE};
    uint32_t walked = 0;
    for (uint32_t n = 0; n < sizeof WALKED; n++) walked |= 1u << WALKED[n];
    in_state("table");
    right(!(seen & ~walked), "the table holds a button no state walks", "");
}

static void every_bank_word_fits(void)
{
    in_state("banks");
    for (uint32_t row = SND_BANK_FIRST; row <= SND_BANK_LAST; row++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        char line[40];
        uint32_t side = c < CONTROL_KNOBS ? c / 4u : (c - F1) % 2u;
        snprintf(line, sizeof line, c < CONTROL_KNOBS ? "%u %s" : "F%u %s", c < CONTROL_KNOBS ? c + 1u : c - F1 + 1u, stage_job_word(SND_BANK[row][c]));
        right(scr_wide_of(SCR_FACE_TEXT, line) <= (side ? 122 : 112), "a bank word does not fit its column:", line);
    }
}

static void musician(uint32_t steps)
{
    uint32_t held = 0, downs = 0, pads = 0;
    static uint8_t down[4], beaten[4];
    starts();
    in_state("random-play");
    for (uint32_t n = 0; n < steps && wrong < 40u; n++) {
        uint32_t what = any(100);
        if (what < 24u) { uint32_t b = any(BUTTON_COUNT); if (b != BT) { button(b, !(held >> b & 1u)); held ^= 1u << b; } }
        else if (what < 36u) { for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (held >> b & 1u && any(3)) { button(b, 0); held &= ~(1u << b); } }
        else if (what < 52u) { if (downs == 4u) key(down[--downs], 0); else key(down[downs++] = (uint8_t)any(KEY_COUNT), 1u + any(127)); }
        else if (what < 62u) while (downs) key(down[--downs], 0);
        else if (what < 74u) { if (pads == 4u) pad(beaten[--pads], 0); else pad(beaten[pads++] = (uint8_t)any(any(3) ? 4u : 16u), 1u + any(127)); }
        else if (what < 84u) while (pads) pad(beaten[--pads], 0);
        else if (what < 95u) knob(any(CONTROL_KNOBS), (int32_t)any(4000) - 2000);
        else fader(any(CONTROL_FADERS), any(1024));
        pass(any(4) ? 1u + any(120) : any(3) ? any(700) : any(3000));
    }
}

int main(int count, char **words)
{
    folder = count > 2 ? words[2] : 0;
    if (count > 1) every_page_of_the_table(words[1]);
    rest_states();
    held_states();
    key_states();
    tap_claims();
    other_states();
    linked_states();
    every_bank_word_fits();
    musician(3000);
    right(!cuts, "a text was cut", "");
    printf("the words against what the controls do: %u checks, %u wrong, %u pictures, the screen keeps %u bytes\n", checks, wrong, pictures, (uint32_t)sizeof(screen_t));
    return wrong != 0;
}
