/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "lights.h"
#include <stdio.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad, chance_seed;
static float left[SND_BLOCK], right[SND_BLOCK];
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static void turn(void) { instrument_run(&in, ms_whole, SND_BLOCK); snd_rig_block(&rig, left, right, SND_BLOCK); frames += SND_BLOCK; ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u); }
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void fresh(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = 0;
    wait(3000);
}
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); if (button == BACK) wait(6); }
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void beat_loop(uint32_t pad) { tap_pad(pad); for (uint32_t n = 0; n < 4; n++) { key(n & 1u ? 20 : 0, 60); wait(440); } tap_pad(pad); }
static void knob(uint32_t k, int32_t by) { for (uint32_t n = 0; n < 10; n++) { instrument_turn(&in, k, by / 10); wait(20); } }
static void rest(void) { wait(KNOB_RESTS_MS + 50); }
static int32_t is(uint32_t sound, uint32_t job) { return in.now.value[slot_of(job, sound)][job]; }
static uint32_t chance(uint32_t n) { chance_seed = chance_seed * 1664525u + 1013904223u; return (chance_seed >> 8) % n; }
static void pins(uint32_t hold, uint32_t control, int32_t by) { press(hold); wait(300); knob(control, by); tap(KNOB_BANK); let(hold); rest(); }
static int none(void) { return !macros_any(&in); }

static void one_gesture_keeps_a_control(void)
{
    fresh();
    press(FX); wait(300); knob(K7, 800);
    int32_t warble = is(0, J_WARBLE);
    EXPECT("the page offers it", macro_offers(&in) == sound_key(0, J_WARBLE));
    press(KNOB_BANK);
    EXPECT("at the press it is on knob 5", in.macro[0] == sound_key(0, J_WARBLE) && in.notice == SAYS_KNOB_KEPT && in.notice_with == 0);
    let(KNOB_BANK);
    let(FX);
    rest();
    EXPECT("nothing dropped and nothing moved", is(0, J_WARBLE) == warble && in.notice != SAYS_DROP && in.notice != SAYS_CLEAN);
    int32_t was = is(SOUND_BASS, J_RESONANCE);
    knob(K5, 1000);
    EXPECT("knob 5 turns it with nothing held", is(0, J_WARBLE) > warble && is(SOUND_BASS, J_RESONANCE) == was);
    EXPECT("and is read there", own_get(&in, NO_HOLD, K5) == is(0, J_WARBLE));
    rest();
    press(BACK); knob(K5, 300); let(BACK);
    EXPECT("< and a turn puts it back to its start", is(0, J_WARBLE) == set_base(&in.now, 0, J_WARBLE));
    knob(K6, 1000);
    EXPECT("the others are as they were", is(SOUND_BASS, J_DRIVE) > 0);
}

static void a_sound_s_own_control_stays_its_own(void)
{
    fresh();
    pins(PARA, K4, 500);
    uint32_t key = in.macro[0];
    EXPECT("a knob of the bass's own bank", key / JOB_ROOM == SOUND_BASS && key % JOB_ROOM == SND_BANK[set_sound(&in.now, SOUND_BASS)->number][K4]);
    tap(PATCH);
    EXPECT("the lead is played", in.now.sound == SOUND_LEAD);
    set_t was = in.now;
    knob(K5, -900);
    EXPECT("the bass turns", was.value[SOUND_BASS][key % JOB_ROOM] != in.now.value[SOUND_BASS][key % JOB_ROOM]);
    in.now.value[SOUND_BASS][key % JOB_ROOM] = was.value[SOUND_BASS][key % JOB_ROOM];
    EXPECT("and nothing else", !memcmp(&was, &in.now, sizeof was));
}

static void four_find_their_knobs(void)
{
    static const uint8_t PAGE_KNOB[5] = {K1, K2, K4, K7, K8};
    fresh();
    for (uint32_t n = 0; n < 4; n++) { pins(FX, PAGE_KNOB[n], 400); EXPECT("the next free knob", in.macro[n] && macro_place(&in, 0) == (n == 3 ? MACROS : n + 1u)); }
    uint16_t were[MACROS];
    memcpy(were, in.macro, sizeof were);
    press(FX); wait(300); knob(PAGE_KNOB[4], 400); press(KNOB_BANK);
    EXPECT("full: it asks and takes nothing", in.macro_asks && in.notice == SAYS_KNOBS_FULL && !memcmp(were, in.macro, sizeof were));
    let(KNOB_BANK);
    wait(1000);
    knob(K6, 300);
    EXPECT("the knob turned next is given", in.macro[1] == sound_key(0, J_SPREAD) && in.macro[0] == were[0] && in.macro[2] == were[2] && in.macro[3] == were[3]);
    int32_t spread = is(0, J_SPREAD), crush = is(SOUND_BASS, J_CRUSH);
    knob(K6, 300);
    EXPECT("that turn moves no sound", is(0, J_SPREAD) == spread && is(SOUND_BASS, J_CRUSH) == crush);
    let(FX); rest();
    knob(K6, 300);
    EXPECT("let go, it plays", is(0, J_SPREAD) > spread);
    tap(BACK); tap(BACK);
    EXPECT("undo gives the old one its knob", in.macro[1] == were[1]);
    press(FX); wait(300); knob(PAGE_KNOB[4], -400); tap(KNOB_BANK); let(FX); rest();
    knob(K6, 300);
    EXPECT("let go without a choice nothing changes", in.macro[1] == were[1] && !in.macro_asks);
}

static void another_knob_while_knob_bank_is_down(void)
{
    fresh();
    press(FX); wait(300); knob(K7, 400); press(KNOB_BANK); rest();
    int32_t noise = is(0, J_SHIMMER);
    knob(K7, 400);
    wait(500);
    EXPECT("turned while KNOB BANK is down, knob 7 has it", !in.macro[0] && in.macro[2] == sound_key(0, J_WARBLE) && is(0, J_SHIMMER) == noise);
    knob(K8, 400);
    EXPECT("or knob 8", !in.macro[2] && in.macro[3] == sound_key(0, J_WARBLE));
    let(KNOB_BANK); let(FX);
    tap(BACK);
    EXPECT("one undo takes the whole gesture back", none());
    fresh();
    press(FX); wait(300); knob(K7, 400);
    instrument_button(&in, KNOB_BANK, 1);
    int32_t warble = is(0, J_WARBLE);
    for (uint32_t n = 0; n < 20; n++) { instrument_turn(&in, K7, 60); wait(20); }
    EXPECT("a hand that turns on keeps turning what it turned", is(0, J_WARBLE) > warble && in.macro[0] == sound_key(0, J_WARBLE));
    let(KNOB_BANK); let(FX);
}

static void the_same_gesture_lets_it_go(void)
{
    fresh();
    pins(FX, K7, 400);
    pins(FX, K2, 400);
    pins(FX, K7, 400);
    EXPECT("knob 5 is free, knob 6 stays", !in.macro[0] && in.macro[1] == sound_key(0, J_FEEDBACK) && in.notice_with == 0);
    pins(FX, K4, 400);
    EXPECT("the free one is taken next", in.macro[0] == sound_key(0, J_TONE));
}

static void one_press_clears(void)
{
    fresh();
    press(KNOB_BANK); wait(300); knob(K5, 2000); let(KNOB_BANK);
    EXPECT("noise is up", is(0, J_NOISE) > 0);
    int32_t noise = is(0, J_NOISE);
    pins(FX, K7, 400);
    pins(FX, K2, 400);
    press(BACK); tap(KNOB_BANK); let(BACK);
    EXPECT("< and KNOB BANK frees all four and drops nothing", none() && is(0, J_NOISE) == noise && in.notice == SAYS_KNOBS_FREED);
    press(BACK); tap(KNOB_BANK); let(BACK);
    EXPECT("with none kept it drops, as before", is(0, J_NOISE) == 0);
    tap(BACK); tap(BACK);
    EXPECT("undo brings them back", in.macro[0] == sound_key(0, J_WARBLE) && in.macro[1] == sound_key(0, J_FEEDBACK));
    rest();
    press(BACK); knob(K6, 100); tap(KNOB_BANK); let(BACK);
    EXPECT("< with a turned knob frees that one", in.macro[0] && !in.macro[1]);
}

static void the_drop_is_still_a_tap(void)
{
    fresh();
    pins(FX, K7, 400);
    press(KNOB_BANK); wait(300); knob(K5, 2000); let(KNOB_BANK);
    EXPECT("held, KNOB BANK's own page is there", is(0, J_NOISE) > 0 && in.macro[0] && !in.macro[1]);
    rest();
    tap(KNOB_BANK);
    EXPECT("a tap drops", is(0, J_NOISE) == 0 && in.macro[0]);
    press(FX); wait(600); tap(KNOB_BANK); let(FX);
    EXPECT("with nothing turned nothing is kept", !in.macro[1]);
}

static void fader_bank_keeps_what_knob_bank_shows(void)
{
    fresh();
    press(KNOB_BANK); wait(300); knob(K5, 1000); tap(FADER_BANK);
    EXPECT("KNOB BANK's own knob is kept by FADER BANK", in.macro[0] == sound_key(0, J_NOISE) && !in.automation);
    let(KNOB_BANK);
    EXPECT("letting KNOB BANK go drops nothing", is(0, J_NOISE) > 0);
    fresh();
    beat_loop(0);
    press(FADER_BANK); tap_pad(0); wait(300); knob(K2, -1000); press(KNOB_BANK); knob(K2, -500); let(KNOB_BANK); let(FADER_BANK);
    EXPECT("turned with both down it is one value for the loop, not kept", none());
    rest();
    press(FADER_BANK); tap_pad(0); wait(300); knob(K2, -1000); tap(KNOB_BANK); let(FADER_BANK);
    EXPECT("turned and then tapped it is kept", in.macro[0] == own_key(0, OWN_FILTER));
}

static void pads_drums_and_faders_too(void)
{
    fresh();
    beat_loop(3);
    instrument_pad(&in, 3, 100); wait(200); knob(K4, 1500); tap(KNOB_BANK);
    EXPECT("a loop's own reverb", in.macro[0] == own_key(3, OWN_REVERB) && in.loops.loop[3].state == LOOP_PLAYING);
    instrument_pad(&in, 3, 0); rest();
    int32_t was = in.loops.loop[3].own[OWN_REVERB];
    knob(K5, 1500);
    EXPECT("turns with no pad held", in.loops.loop[3].own[OWN_REVERB] > was);
    EXPECT("the loop plays on", in.loops.loop[3].state == LOOP_PLAYING);
    instrument_key(&in, 2, 100); wait(500); knob(K7, 1500); tap(KNOB_BANK); instrument_key(&in, 2, 0); rest();
    EXPECT("a drum's own pitch", in.macro[1] == KEY_DRUMS + 2u * CONTROL_COUNT + K7);
    was = in.now.drum[2][K7];
    knob(K6, 1500);
    EXPECT("turns with no drum held", in.now.drum[2][K7] > was);
    press(PARA); wait(300); instrument_fader(&in, 1, 200); wait(20); instrument_fader(&in, 1, 500); wait(20); instrument_fader(&in, 1, 700); wait(20); tap(KNOB_BANK); let(PARA); rest();
    EXPECT("a fader's job too", in.macro[2] == sound_key(SOUND_BASS, SND_BANK[set_sound(&in.now, SOUND_BASS)->number][F2]));
    tap_pad(3); wait(3000);
    instrument_pad(&in, 3, 100); wait(LOOP_ERASE_MS + 100); instrument_pad(&in, 3, 0); wait(500);
    EXPECT("the loop is gone", !loop_full(&in.loops.loop[3]));
    knob(K5, 1500);
    EXPECT("its knob does no harm", !loop_full(&in.loops.loop[3]));
}

static void held_things_and_modes(void)
{
    fresh();
    beat_loop(0);
    pins(FX, K7, 400);
    tap(PARA);
    int32_t was = is(0, J_WARBLE);
    knob(K5, 500);
    EXPECT("it stays on hand while PARA is on", is(0, J_WARBLE) > was);
    tap(PARA); tap(FADER_BANK); rest();
    was = is(0, J_WARBLE);
    knob(K5, 500);
    EXPECT("and while the volume effects are", is(0, J_WARBLE) > was);
    tap(FADER_BANK); rest();
    was = is(0, J_WARBLE);
    rest();
    instrument_pad(&in, 0, 100); wait(200); knob(K5, 1500); instrument_pad(&in, 0, 0);
    EXPECT("a held pad has its own knob 5", is(0, J_WARBLE) == was && in.loops.loop[0].own[OWN_PITCH] != value_rests(&in, own_key(0, OWN_PITCH)));
    rest();
    press(PARA); wait(300); knob(K5, 500); let(PARA);
    EXPECT("and so has a held button", is(0, J_WARBLE) == was);
}

static void gone_with_the_track(void)
{
    fresh();
    pins(FX, K7, 400);
    press(GLOBE); wait(400); key(RESET_KEY, 40); let(GLOBE);
    EXPECT("CLEAR ALL frees them, also with no loop", none());
    tap(BACK);
    EXPECT("undo brings them back with it", in.macro[0] == sound_key(0, J_WARBLE));
    macros_aside(&in);
    EXPECT("a loaded set starts with none", none());
    macros_swap(&in);
    EXPECT("its undo has them again", in.macro[0] == sound_key(0, J_WARBLE));
    press(PATCH); wait(400); key(LOW_FS, 60); wait(30); key(LOW_C, 60); let(PATCH); wait(200);
    EXPECT("a recalled moment leaves them", in.macro[0] == sound_key(0, J_WARBLE));
    instrument_begin(&in, &rig, sent, 0);
    EXPECT("switched on again there are none", none());
}

static void what_cannot_be_kept(void)
{
    fresh();
    press(PATCH); wait(300); knob(K1, 3000);
    EXPECT("the page of patches is no value", !macro_offers(&in));
    knob(K6, 1000);
    EXPECT("a knob with no job there is the panel's own", macro_offers(&in) == sound_key(SOUND_BASS, J_DRIVE));
    let(PATCH);
    fresh();
    beat_loop(0);
    press(SEQ); wait(300); knob(K1, 1000);
    EXPECT("a loop's length is no value", !macro_offers(&in));
    knob(K6, 1000);
    EXPECT("its swing is", macro_offers(&in) == own_key(0, OWN_SWING));
    let(SEQ);
    fresh();
    press(FX); wait(300);
    for (uint32_t n = 0; n < 60; n++) { instrument_turn(&in, K2, 300); wait(8); }
    tap(KNOB_BANK); let(FX); rest();
    for (uint32_t n = 0; n < 60; n++) { instrument_turn(&in, K5, 300); wait(8); }
    EXPECT("feedback on hand never runs away", is(0, J_FEEDBACK) == FEEDBACK_FALLS_TO);
}

static void every_control_can_be_kept(void)
{
    static const uint8_t HOLD[] = {PATCH, PARA, FX, ARP, NOTE_REPEAT, SCALE, CHORD, GLOBE, SEQ, KNOB_BANK};
    uint32_t kept = 0;
    for (uint32_t h = 0; h < sizeof HOLD; h++) for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
        fresh();
        if (HOLD[h] == SEQ) beat_loop(0);
        for (uint32_t n = 0; n < sound; n++) tap(PATCH);
        press(HOLD[h]); wait(300); knob(c, 1500);
        uint32_t key = macro_offers(&in);
        tap(HOLD[h] == KNOB_BANK ? FADER_BANK : KNOB_BANK);
        let(HOLD[h]); rest();
        EXPECT("what is offered is kept", in.macro[0] == key);
        if (!key) { EXPECT("only the page of patches and a loop's length are not", (HOLD[h] == PATCH && c == K1) || (HOLD[h] == SEQ && c <= K2)); continue; }
        kept++;
        int32_t was = value_at(&in, key);
        knob(K5, was > VALUE_MIDDLE ? -4000 : 4000);
        EXPECT("and turns what it turned", value_at(&in, key) != was);
        if (value_at(&in, key) == was) printf("hold %u sound %u control %u key %u\n", HOLD[h], sound, c, key);
    }
    printf("macros: %u controls kept\n", kept);
}

static void random_hands(uint32_t seed, uint32_t steps)
{
    chance_seed = seed;
    fresh();
    uint64_t keys = 0;
    uint32_t buttons = 0, pads = 0;
    for (uint32_t n = 0; n < steps; n++) {
        uint32_t what = chance(100);
        if (what < 15) { uint32_t k = chance(KEY_COUNT); keys ^= 1ull << k; instrument_key(&in, k, keys >> k & 1u ? 1u + chance(127) : 0u); }
        else if (what < 25) { uint32_t p = chance(PAD_COUNT); pads ^= 1u << p; instrument_pad(&in, p, pads >> p & 1u ? 1u + chance(127) : 0u); }
        else if (what < 55) { uint32_t b = chance(3) ? chance(BUTTON_COUNT) : (uint32_t)KNOB_BANK; buttons ^= 1u << b; instrument_button(&in, b, (int)(buttons >> b & 1u)); }
        else if (what < 90) instrument_turn(&in, chance(8), (int32_t)chance(2000) - 1000);
        else if (what < 95) instrument_fader(&in, chance(4), chance(1024));
        else wait(chance(900));
        wait(chance(40));
        for (uint32_t m = 0; m < MACROS; m++) {
            uint32_t key = in.macro[m];
            EXPECT("a kept key is a value that is known", !key || (!far_macro(key) && key_known(key)));
            for (uint32_t o = 0; o < m; o++) EXPECT("no two knobs keep one", !key || in.macro[o] != key);
        }
        for (uint32_t c = 0; c < CONTROL_KNOBS; c++) { int32_t value = own_get(&in, NO_HOLD, c); EXPECT("what is read is in range", value >= 0 && value <= VALUE_TOP); }
    }
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons >> b & 1u) instrument_button(&in, b, 0);
    EXPECT("nothing waits with all let go", !in.macro_new && !in.macro_asks && !in.macro_took && !in.macro_waits);
}

int main(void)
{
    one_gesture_keeps_a_control();
    a_sound_s_own_control_stays_its_own();
    four_find_their_knobs();
    another_knob_while_knob_bank_is_down();
    the_same_gesture_lets_it_go();
    one_press_clears();
    the_drop_is_still_a_tap();
    fader_bank_keeps_what_knob_bank_shows();
    pads_drums_and_faders_too();
    held_things_and_modes();
    gone_with_the_track();
    what_cannot_be_kept();
    every_control_can_be_kept();
    for (uint32_t seed = 1; seed <= 12 && bad < 20; seed++) random_hands(seed * 7919u, 3000);
    printf("macros: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
