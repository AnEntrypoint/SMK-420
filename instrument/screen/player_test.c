/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "player.h"
#include "shown.h"
#include "picture.h"

enum { TAPE = 66400, FRAMES = 32 };
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static screen_live_t live;
static screen_view_t view;
static screen_t glass;
static uint16_t piece[SCR_PIXELS];
static screen_shown_t shown;
static uint64_t frames;
static uint32_t bad, checks;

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
    reads("the start", shown.line[2], "SMK-420");
    picture("the-start");
    key(LOW_C, 20);
    reads("the start ends with the first key", shown.line[2], set_sound(&in.now, 0)->name);
    live.starts = 0;
    pass(1400);
    reads("the start again", shown.line[2], "SMK-420");
    pass(200);
    reads("sound", shown.line[2], set_sound(&in.now, 0)->name);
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
    reads("the knob", shown.line[4], "FILTER");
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
    reads("the low keys at the start", shown.mode[0], "DRUMS");
    key(LOW_DS, 30); key(LOW_CS, 30);
    reads("the low keys play notes", shown.mode[0], "KEYS");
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
    const char *kick = SND_KIT[kit_now(&in)][0].name;
    reads("the drum", shown.line[2], kick[0] ? kick : "DRUM 1");
    turn(K3, 3000);
    reads("the kick's third knob", shown.dial[K3].name, "RUMBLE");
    picture("a-kick-picked,-RUMBLE-turned");
    key(LOW_D, 30);
    reads("the snare's third knob", shown.dial[K3].name, "TIME");
    key(LOW_C, 30);
    instrument_pad(&in, 1, 100); instrument_pad(&in, 1, 0); pass(30);
    reads("the loop", shown.line[2], "LOOP 2");
    reads("its level", shown.dial[F2].name, "LOOP 2");
    picture("a-loop-picked");
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) { checks++; if (scr_job(&view, c) != job_at(PAGE_STRIP, SIDE_SMK, c)) { bad++; printf("a pad touched under FADER BANK names control %u %s\n", c, shown.dial[c].name); } }
    instrument_button(&in, GLOBE, 1); pass(60);
    checks++;
    if (view.page != PAGE_LOOPS) { bad++; printf("one hold gives way to another and page %u is shown between\n", view.page); }
    pass(300);
    checks++;
    if (view.page != PAGE_GLOBE) { bad++; printf("the second hold is not shown but page %u\n", view.page); }
    let_go(GLOBE); pass(60);
    let_go(FADER_BANK); pass(1600);
    hold(SEQ, 400);
    picture("SEQ-held");
    let_go(SEQ); pass(100);
    instrument_pad(&in, 1, 100); pass(500);
    checks++;
    if (!strncmp(shown.line[4], "ERASE", 5) || !live.extra.pad_held) { bad++; printf("a pad held for 500 ms: %s, its own knobs %u\n", shown.line[4], live.extra.pad_held); }
    picture("a-held-pad");
    pass(1000);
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
    hold(REC, 30); let_go(REC); pass(1600);
    hold(ARP, 30); let_go(ARP); pass(60); hold(ARP, 30); let_go(ARP); pass(60);
    reads("the arp latched", shown.line[4], "");
    reads("the arp latched", shown.line[2], "LATCHED");
    hold(ARP, 30); let_go(ARP); pass(1600);
    hold(SCALE, 30); let_go(SCALE); pass(60); hold(SCALE, 30); let_go(SCALE); pass(60);
    picture("SCALE-tapped-twice");
    pass(1600);
    hold(PLAY, 30); let_go(PLAY); pass(1600);
    in.places.place[1].holds = HOLDS_SET;
    in.places.place[1].tells[0] = 5; in.places.place[1].tells[1] = 2; in.places.place[1].tells[2] = 1380 & 255; in.places.place[1].tells[3] = 1380 >> 8;
    for (uint32_t odd = 0; odd < 2u; odd++) {
        while ((in.ms & 1u) != odd) pass(1);
        instrument_button(&in, OCTAVE_DOWN, 1); instrument_button(&in, OCTAVE_UP, 1); pass(600);
        checks++;
        if (in.store.state != STORE_CLOSED || view.store != SCR_STORE_OPENING || view.progress < 50 || view.progress > 65) { bad++; printf("both OCTAVE held for 600 ms: state %u, shown %u, %u %%\n", in.store.state, view.store, view.progress); }
        if (odd) break;
        let_go(OCTAVE_DOWN); let_go(OCTAVE_UP); pass(100);
    }
    picture("STORE-opens");
    pass(600);
    let_go(OCTAVE_DOWN); let_go(OCTAVE_UP); pass(30);
    reads("STORE", shown.line[4], "STORE");
    picture("STORE,-an-empty-place");
    turn(K8, -600);
    picture("STORE,-replaces");
    turn(K8, 600);
    hold(OCTAVE_UP, 30); let_go(OCTAVE_UP);
    checks++;
    if (in.store.state != STORE_WRITES) { bad++; printf("STORE does not write\n"); }
    in.store.told = 0;
    in.store.state = STORE_DONE;
    pass(100);
    reads("stored", shown.line[4], "STORED");
    picture("STORED");
    pass(1600);
    instrument_button(&in, OCTAVE_DOWN, 1); instrument_button(&in, OCTAVE_UP, 1); pass(1200);
    let_go(OCTAVE_DOWN); let_go(OCTAVE_UP); pass(30);
    turn(K1, 6000); pass(1600);
    reads("choosing what to empty", shown.line[4], "EMPTY");
    checks++;
    if (view.store != SCR_STORE_EMPTIES || strcmp(view.store_where, "1 WHOLE SET")) { bad++; printf("EMPTY offers place 1: shown %u, %s\n", view.store, view.store_where); }
    instrument_button(&in, OCTAVE_UP, 1); pass(500);
    checks++;
    if (view.store != SCR_STORE_EMPTYING || view.progress < 40 || view.progress > 60 || in.store.state != STORE_OPEN) { bad++; printf("half held: shown %u, %u %%, state %u\n", view.store, view.progress, in.store.state); }
    picture("EMPTY,-half-held");
    let_go(OCTAVE_UP); pass(30);
    reads("let go too early", shown.line[4], "EMPTY");
    instrument_button(&in, OCTAVE_UP, 1); pass(1050);
    checks++;
    if (in.store.state != STORE_WRITES || view.store != SCR_STORE_EMPTY_WRITES) { bad++; printf("held: state %u, shown %u\n", in.store.state, view.store); }
    let_go(OCTAVE_UP);
    in.places.place[1].holds = HOLDS_NOTHING;
    in.store.told = 0;
    in.store.state = STORE_DONE;
    pass(100);
    reads("emptied", shown.line[4], "EMPTIED");
    checks++;
    if (strcmp(view.store_where, "1 IS EMPTY")) { bad++; printf("emptied: %s\n", view.store_where); }
    pass(1600);
    static const struct { uint8_t wants, frees, less, fewer; } ROOM[] = {{2, 1, 50, 1}, {4, 3, 25, 1}, {3, 1, 67, 1}, {1, 0, 0, 0}, {4, 0, 0, 0}};
    store_t kept = in.store;
    for (uint32_t n = 0; n < sizeof ROOM / sizeof *ROOM; n++) {
        in.store = (store_t){.state = STORE_OPEN, .what = 0, .place = 2, .full = 1, .wants = ROOM[n].wants, .frees = ROOM[n].frees};
        scr_player_store(&live, &in, &view);
        checks++;
        if (view.store != SCR_STORE_NO_ROOM || view.too_big != ROOM[n].less || view.fewer != ROOM[n].fewer) { bad++; printf("wants %u, frees %u: shown %u, %u %% less, fewer %u\n", ROOM[n].wants, ROOM[n].frees, view.store, view.too_big, view.fewer); }
    }
    uint8_t holds = in.places.place[1].holds, nothing = 0;
    while (STORES[nothing] != HOLDS_NOTHING) nothing++;
    for (uint32_t left = 0; left < 2u; left++) {
        in.store = (store_t){.state = STORE_FAILED, .what = nothing, .place = 1};
        in.places.place[1].holds = left ? HOLDS_SET : HOLDS_NOTHING;
        scr_player_store(&live, &in, &view);
        checks++;
        if (view.store != (left ? SCR_STORE_EMPTY_FAILED : SCR_STORE_GONE) || strcmp(view.store_where, left ? "1 WHOLE SET" : "1 IS GONE")) { bad++; printf("emptying failed, left %u: shown %u, %s\n", left, view.store, view.store_where); }
    }
    for (uint32_t old = 0; old < 2u; old++) {
        in.store = (store_t){.state = STORE_FAILED, .what = 0, .place = 1};
        in.places.place[1].holds = old ? HOLDS_SET : HOLDS_NOTHING;
        pass(20);
        checks++;
        if (view.store != SCR_STORE_FAILED || (strcmp(shown.line[4], "NOT STORED") && strcmp(shown.line[3], "NOT STORED")) || strcmp(view.store_where, old ? "1 WHOLE SET" : "1 EMPTY") || view.keeps != old) { bad++; printf("not stored, old %u: shown %u, %s, keeps %u, %s\n", old, view.store, view.store_where, view.keeps, shown.line[4]); }
        uint32_t safe = 0;
        for (uint32_t n = 0; n < sizeof shown.line / sizeof *shown.line; n++) safe += strstr(shown.line[n], "OLD ONE SAFE") != 0;
        checks++;
        if (safe != old) { bad++; printf("OLD ONE SAFE is said %u times, old %u\n", safe, old); }
    }
    in.places.place[1].holds = holds;
    in.store = kept;
    pass(1600);
    uint32_t mine = 0;
    while (mine < LOOP_COUNT && in.loops.loop[mine].state == LOOP_EMPTY) mine++;
    if (mine < LOOP_COUNT) {
        instrument_pad(&in, mine, 100); pass(60);
        turn(K1, -400); pass(60);
        checks++;
        if (!live.extra.pad_held || live.extra.loop != mine || live.extra.own_works != (uint8_t)strip_works() || live.extra.own[0] != (int16_t)(strip_value(&in, mine, 0) >> 4)) { bad++; printf("a held pad: held %u, loop %u, works %02x, own %d\n", live.extra.pad_held, live.extra.loop, live.extra.own_works, live.extra.own[0]); }
        for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
            uint32_t job = job_at(PAGE_STRIP, SIDE_SMK, c), there = c >= CONTROL_KNOBS || (strip_works() >> c & 1u);
            checks++;
            if (scr_job(&view, c) != job || strcmp(shown.dial[c].name, there ? scr_name_at(&view, c, VALUE_MIDDLE) : "")) { bad++; printf("a held pad names control %u %s\n", c, shown.dial[c].name); }
        }
        checks++;
        if (strcmp(shown.dial[K1].name, "LEVEL")) { bad++; printf("K1 of a held pad is %s\n", shown.dial[K1].name); }
        picture("a-held-pad-turned");
        instrument_pad(&in, mine, 0); pass(1600);
        checks++;
        if (live.extra.pad_held) { bad++; printf("the pad is let go and still shown\n"); }
    } else { bad++; printf("no loop to hold\n"); }
#ifdef SEEN_PATCHES
    instrument_button(&in, PATCH, 1); pass(400);
    checks++;
    if (!view.patch || view.families != patch_pages(&in)) { bad++; printf("PATCH shows no sounds: %u pages\n", view.families); }
    for (uint32_t pad = 0; pad < 16u; pad++) {
        const snd_sound_t *there = patch_sound_at(pad / 4u, patch_page(&in), pad % 4u);
        checks++;
        if (patch_page(&in) < SND_FAMILIES && strcmp(view.patch[pad].name, there ? there->name : "")) { bad++; printf("pad %u of PATCH: %s instead of %s\n", pad, view.patch[pad].name, there ? there->name : "nothing"); }
    }
    picture("PATCH-from-the-real-sounds");
    instrument_button(&in, PATCH, 0); pass(1600);
#endif
    static screen_live_t fresh;
    memset(&fresh, 0, sizeof fresh);
    view.warns = scr_warns(1, 1, 1, 1);
    uint32_t began = in.ms;
    for (uint32_t late = 0; late < 9000u; late += 1000u) {
        view.warns = scr_warns(1, 1, 1, 1);
        screen_player(&fresh, &in, began + late, &view);
        int told = view.notice == SCR_WARNING[SCR_WARNS_START].what;
        checks++;
        if (late >= SCR_START_MS && told != (late < SCR_WARN_MS)) { bad++; printf("the warning %u ms after the start: %d\n", late, told); }
    }
    checks += 5;
    if (scr_warns(1, 1, 1, 0) != SCR_WELL || scr_warns(0, 0, 1, 0) != SCR_WARNS_FLASH || scr_warns(1, 0, 1, 1) != SCR_WARNS_PADS || scr_warns(1, 1, 0, 1) != SCR_WARNS_WATCHDOG || scr_warns(1, 1, 1, 2) != SCR_WARNS_START) { bad++; printf("a warning names the wrong thing\n"); }
    for (uint32_t w = SCR_WARNS_FLASH; w < SCR_WARNINGS; w++) if (!SCR_WARNING[w].what[0] || !SCR_WARNING[w].step[0] || !SCR_WARNING[w].cure || scr_wide_of(SCR_FACE_TEXT, SCR_WARNING[w].what) > 240 || scr_wide_of(SCR_FACE_TEXT, SCR_WARNING[w].step) > 240) { bad++; printf("warning %u says no cure, or more than the glass holds\n", w); }
    view.warns = 0;
    memset(&fresh, 0, sizeof fresh);
    in.notice = SAYS_PHRASE;
    in.notice_with = SOUND_BASS;
    in.notice_ms = in.ms;
    screen_player(&fresh, &in, in.ms, &view);
    reads("a phrase names its sound", view.notice_value ? view.notice_value : "", "BASS");
    checks++;
    if (scr_tenths(SCR_TIMES, 0, VALUE_MIDDLE / 2) != 4) { bad++; printf("the length at a quarter is read as %d tenths\n", scr_tenths(SCR_TIMES, 0, VALUE_MIDDLE / 2)); }
    in.notice = SAYS_NOTHING;
    uint32_t button = SCALE, free = 0;
    while (free < CONTROL_KNOBS && !brief_at(&in, button, free)) free++;
    checks++;
    if (free == CONTROL_KNOBS) { bad++; printf("SCALE has no free knob\n"); }
    else {
        instrument_button(&in, button, 1); pass(300);
        turn(free, 700); pass(60);
        int32_t rests = 0;
        int back = returns_now(&in, button, free, &rests);
        checks++;
        if (!back || !(live.extra.returns >> free & 1u) || view.base[free] != rests || view.value[free] == rests) { bad++; printf("a value that goes back: %d, shown %04x, value %d, rests %d\n", back, live.extra.returns, view.value[free], view.base[free]); }
        picture("a-moment-in-a-hold");
        instrument_button(&in, button, 0); pass(1600);
        checks++;
        if (live.extra.returns || returns_now(&in, NO_HOLD, free, &rests)) { bad++; printf("after the hold it still returns\n"); }
    }
    instrument_button(&in, FX, 1); instrument_button(&in, FX, 0); pass(60); instrument_button(&in, FX, 1); instrument_button(&in, FX, 0); pass(40);
    reads("FX tapped twice", shown.line[2], "CLEAN");
    pass(1700);
    instrument_button(&in, KNOB_BANK, 1); pass(300); turn(K1, -500); pass(60); instrument_button(&in, KNOB_BANK, 0); pass(200);
    drop(&in); pass(40);
    reads("the drop", shown.line[2], "DROP");
    picture("DROP");
    pass(1700);
    printf("the real instrument on the screen: %u checks, %u wrong; view with live %zu bytes\n", checks, bad, sizeof live + sizeof view);
    return bad != 0;
}
