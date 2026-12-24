#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "screen.h"

static unsigned wrong;

static void check(int right, const char *what) { if (right) return; wrong++; printf("WRONG: %s\n", what); }

static void is(const char *got, const char *want, const char *what)
{
    if (got && !strcmp(got, want)) return;
    wrong++;
    printf("WRONG: %s: \"%s\" instead of \"%s\"\n", what, got ? got : "(none)", want);
}

static const char *shown(uint32_t shows, uint32_t places, int32_t value)
{
    static char text[16];
    memset(text, 'x', sizeof text);
    text[15] = 0;
    scr_say_value(text, sizeof text, shows, places, value, 0);
    return text;
}

static void says(uint32_t shows, uint32_t places, int32_t value, const char *want)
{
    char what[64];
    snprintf(what, sizeof what, "kind %u of %u places at %d", shows, places, value);
    is(shown(shows, places, value), want, what);
}

static void words(void)
{
    char text[24];
    memset(text, 'x', sizeof text);
    text[0] = 0;
    scr_say(text, sizeof text, "AB");
    is(text, "AB", "a word is written and ended");
    scr_say(text, sizeof text, "CD");
    is(text, "ABCD", "a second word follows");
    scr_say(text, sizeof text, 0);
    is(text, "ABCD", "no word adds nothing");
    scr_say(text, 6, "EFGH");
    is(text, "ABCDE", "a word is cut to the room with its end");
    text[0] = 0;
    scr_say_number(text, sizeof text, 0);
    is(text, "0", "nought");
    text[0] = 0;
    scr_say_number(text, sizeof text, 907);
    is(text, "907", "a number");
    text[0] = 0;
    scr_say_number(text, sizeof text, -45);
    is(text, "-45", "a number below nought");
    text[0] = 0;
    scr_say_number(text, sizeof text, INT32_MIN);
    is(text, "-2147483648", "the lowest number");
    text[0] = 0;
    scr_say_signed(text, sizeof text, 7);
    is(text, "+7", "a step up");
    text[0] = 0;
    scr_say_signed(text, sizeof text, 0);
    is(text, "0", "no step has no sign");
    text[0] = 0;
    scr_say_tenths(text, sizeof text, 1240);
    is(text, "124.0", "a tempo");
    text[0] = 0;
    scr_say_tenths(text, sizeof text, -5);
    is(text, "-0.5", "half below nought");
    text[0] = 0;
    scr_say_tenths(text, sizeof text, 0);
    is(text, "0.0", "nought in tenths");
    static const struct { uint32_t tenths; const char *want; } HERTZ[] = {{4244, "424"}, {4245, "425"}, {9999, "1000"}, {10000, "1.0k"}, {14499, "1.4k"}, {14500, "1.5k"}};
    for (uint32_t i = 0; i < sizeof HERTZ / sizeof HERTZ[0]; i++) { text[0] = 0; scr_say_hertz(text, sizeof text, HERTZ[i].tenths); is(text, HERTZ[i].want, "a pitch in hertz"); }
    static const struct { uint32_t micro; const char *want; } TIMES[] = {{1000, "1.0"}, {5249, "5.2"}, {5250, "5.3"}, {10000, "10"}, {10499, "10"}, {10500, "11"}, {999499, "999"}, {1000000, "1.0s"}, {1249999, "1.2s"}, {1250000, "1.3s"}, {30000000, "30.0s"}};
    for (uint32_t i = 0; i < sizeof TIMES / sizeof TIMES[0]; i++) { text[0] = 0; scr_say_milliseconds(text, sizeof text, TIMES[i].micro); is(text, TIMES[i].want, "a length of time"); }
}

static void curves(void)
{
    for (uint32_t octaves = 0; octaves < 6u * 4096u; octaves++) {
        double exact = 65536.0 * pow(2.0, octaves / 4096.0), got = scr_doubled(65536u, octaves);
        if (fabs(got - exact) > exact * 0.004) { check(0, "a value doubles with every octave"); break; }
    }
    for (uint32_t whole = 0; whole < 10u; whole++) check(scr_doubled(300u, whole * 4096u) == 300u << whole, "whole octaves double exactly");
    check(scr_from_middle(VALUE_MIDDLE) == 0, "the middle is nought");
    check(scr_from_middle(VALUE_MIDDLE + 246) == 0 && scr_from_middle(VALUE_MIDDLE - 246) == 0, "the clear middle is nought");
    check(scr_from_middle(VALUE_MIDDLE + 247) == 1 && scr_from_middle(VALUE_MIDDLE - 247) == -1, "the first step out of the middle counts");
    check(scr_from_middle(VALUE_TOP) == 100 && scr_from_middle(0) == -100, "the ends are a whole hundred");
    check(scr_from_middle(12410) == 50 && scr_from_middle(3974) == -50, "half way is fifty");
    check(scr_two_octaves(VALUE_MIDDLE) == 0 && scr_two_octaves(VALUE_TOP) == 24 && scr_two_octaves(0) == -24, "a drum tunes two octaves each way");
    check(scr_two_octaves(VALUE_MIDDLE + 170) == 0 && scr_two_octaves(VALUE_MIDDLE + 171) == 1 && scr_two_octaves(VALUE_MIDDLE - 171) == -1, "a drum's tune is rounded to the nearest step");
    check(scr_input_level(VALUE_TOP) == 12 && scr_input_level(VALUE_MIDDLE) == 0 && scr_input_level(4096) == -12 && scr_input_level(0) == -48, "an input has nought in the middle and twelve above");
    check(scr_decibels(VALUE_TOP, VALUE_TOP) == 0 && scr_decibels(SCR_PLAIN_LEVEL, SCR_PLAIN_LEVEL) == 0, "the plain level is nought");
    check(scr_decibels(SCR_PLAIN_LEVEL / 2, SCR_PLAIN_LEVEL) == -12, "half the plain level is twelve down");
    check(scr_decibels(0, SCR_PLAIN_LEVEL) == SCR_SILENT, "nothing is silence");
}

static void values(void)
{
    says(SCR_PERCENT, 0, 0, "0");
    says(SCR_PERCENT, 0, 81, "0");
    says(SCR_PERCENT, 0, 82, "1");
    says(SCR_PERCENT, 0, VALUE_MIDDLE, "50");
    says(SCR_PERCENT, 0, VALUE_TOP, "100");
    says(SCR_FEEDBACK, 0, 0, "0");
    says(SCR_FEEDBACK, 0, VALUE_MIDDLE, "55");
    says(SCR_FEEDBACK, 0, VALUE_TOP, "110");
    says(SCR_BRIGHTNESS, 0, 0, "50");
    says(SCR_BRIGHTNESS, 0, VALUE_TOP, "100");
    says(SCR_TWO_OCTAVES, 0, 0, "-24");
    says(SCR_TWO_OCTAVES, 0, VALUE_TOP, "+24");
    says(SCR_OUTPUT, 0, VALUE_TOP, "0");
    says(SCR_OUTPUT, 0, 12288, "-5");
    says(SCR_OUTPUT, 0, VALUE_MIDDLE, "-12");
    says(SCR_OUTPUT, 0, 0, "OFF");
    says(SCR_LEVEL, 0, SCR_PLAIN_LEVEL, "0");
    says(SCR_LEVEL, 0, VALUE_MIDDLE, "-7");
    says(SCR_LEVEL, 0, 6144, "-12");
    says(SCR_LEVEL, 0, 500, "-56");
    says(SCR_LEVEL, 0, 0, "OFF");
    says(SCR_TWO_WAY, 0, 0, "-100");
    says(SCR_TWO_WAY, 0, VALUE_MIDDLE, "0");
    says(SCR_TWO_WAY, 0, 12410, "+50");
    static const uint32_t SIDES[3] = {SCR_GATE_PUMP, SCR_PHASER, SCR_SUB_NOISE};
    for (uint32_t i = 0; i < 3u; i++) {
        says(SIDES[i], 0, 3974, "50");
        says(SIDES[i], 0, VALUE_MIDDLE, "0");
        says(SIDES[i], 0, VALUE_TOP, "100");
    }
    says(SCR_GLIDE, 0, 0, "ON");
    says(SCR_GLIDE, 0, VALUE_MIDDLE, "ON");
    says(SCR_GLIDE, 0, 12410, "125ms");
    says(SCR_GLIDE, 0, VALUE_TOP, "500ms");
    says(SCR_SPEED, 5, 0, "x1/4");
    says(SCR_SPEED, 5, 4096, "x1/2");
    says(SCR_SPEED, 5, VALUE_MIDDLE, "x1");
    says(SCR_SPEED, 5, 12288, "x2");
    says(SCR_SPEED, 5, VALUE_TOP, "x4");
    says(SCR_SPEED, 9, VALUE_TOP, "x4");
    says(SCR_BARS, 16, 0, "1");
    says(SCR_BARS, 16, VALUE_TOP, "16");
    says(SCR_COUNT, 4, 0, "0");
    says(SCR_COUNT, 4, VALUE_TOP, "3");
    says(SCR_COUNT, 1, VALUE_TOP, "0");
    static const uint32_t FILTERS[5] = {SCR_FILTER, SCR_FILTER_BASS, SCR_FILTER_PAD, SCR_FILTER_DRUMS, SCR_FILTER_ALL};
    for (uint32_t i = 0; i < 5u; i++) says(FILTERS[i], 0, VALUE_MIDDLE, "OPEN");
    says(SCR_FILTER, 0, 3974, "-50");
    says(SCR_FILTER_BASS, 0, 3974, "-50");
    says(SCR_FILTER_PAD, 0, 3974, "-50");
    says(SCR_FILTER_DRUMS, 0, 0, "60");
    says(SCR_FILTER_DRUMS, 0, 3974, "1.0k");
    says(SCR_FILTER_ALL, 0, 0, "150");
    says(SCR_FILTER_ALL, 0, 3974, "1.6k");
    says(SCR_FILTER, 0, VALUE_TOP, "6.0k");
    says(SCR_FILTER_DRUMS, 0, VALUE_TOP, "6.0k");
    says(SCR_FILTER_PAD, 0, VALUE_TOP, "2.5k");
    says(SCR_FILTER_ALL, 0, VALUE_TOP, "2.5k");
    says(SCR_FILTER, 0, 12410, "345");
    says(SCR_FILTER_DRUMS, 0, 12410, "345");
    says(SCR_FILTER_PAD, 0, 12410, "223");
    says(SCR_FILTER_ALL, 0, 12410, "223");
    says(SCR_FILTER_BASS, 0, 12410, "57");
    int top = 0;
    check(sscanf(shown(SCR_FILTER_BASS, 0, VALUE_TOP), "%d", &top) == 1 && top >= 100 && top <= 400 && !strchr(shown(SCR_FILTER_BASS, 0, VALUE_TOP), 'k'), "a bass keeps its lows");
    says(SCR_CUT, 0, 0, "42");
    check(strchr(shown(SCR_CUT, 0, VALUE_TOP), 'k') != 0, "the far cutoff reaches thousands");
    says(SCR_LOW_CUT, 0, 0, "OPEN");
    says(SCR_LOW_CUT, 0, VALUE_MIDDLE, "640");
    says(SCR_LOW_CUT, 0, VALUE_TOP, "20.5k");
    says(SCR_HIGH_CUT, 0, 0, "20");
    says(SCR_HIGH_CUT, 0, VALUE_MIDDLE, "640");
    check(strcmp(shown(SCR_HIGH_CUT, 0, 16301), "OPEN"), "a low-pass short of its end is not open");
    says(SCR_HIGH_CUT, 0, 16302, "OPEN");
    says(SCR_HIGH_CUT, 0, VALUE_TOP, "OPEN");
    says(SCR_SEMITONES, 25, 0, "-12");
    says(SCR_SEMITONES, 25, VALUE_MIDDLE, "0");
    says(SCR_SEMITONES, 25, VALUE_TOP, "+12");
    says(SCR_SEMITONES, 49, 0, "-24");
    says(SCR_SEMITONES, 49, VALUE_TOP, "+24");
    for (int32_t seven = 0; seven < 128; seven++) {
        int32_t wide = seven < 64 ? seven * 128 : VALUE_MIDDLE + (seven - 64) * (VALUE_TOP - VALUE_MIDDLE) / 63;
        char want[8] = "";
        scr_say_signed(want, sizeof want, (seven * 24 + 63) / 127 - 12);
        says(SCR_SEMITONES, 0, wide, want);
    }
    says(SCR_TIMES, 0, 0, "x0.1");
    says(SCR_TIMES, 0, VALUE_MIDDLE, "x1.0");
    says(SCR_TIMES, 0, VALUE_TOP, "x8.0");
    says(SCR_INPUT, 0, 0, "OFF");
    says(SCR_INPUT, 0, 511, "OFF");
    says(SCR_INPUT, 0, 512, "-48dB");
    says(SCR_INPUT, 0, VALUE_MIDDLE, "0dB");
    says(SCR_INPUT, 0, VALUE_TOP, "+12dB");
    says(SCR_TEMPO, 0, 0, "40.0");
    says(SCR_TEMPO, 0, job_base(J_TEMPO), "120.0");
    says(SCR_TEMPO, 0, VALUE_TOP, "240.0");
    says(SCR_SECONDS, 0, 0, "300");
    says(SCR_SECONDS, 0, VALUE_TOP, "30.5s");
    says(SCR_ATTACK, 0, 0, "1.0");
    says(SCR_ATTACK, 0, VALUE_TOP, "4.1s");
    says(SCR_DECAY, 0, 0, "5.0");
    says(SCR_DECAY, 0, VALUE_TOP, "10.2s");
    says(SCR_MILLISECONDS, 0, 0, "0ms");
    says(SCR_MILLISECONDS, 0, VALUE_TOP, "120ms");
    says(SCR_SWING, 0, 0, "50");
    says(SCR_SWING, 0, VALUE_TOP, "75");
    says(SCR_ON, 2, 0, "OFF");
    says(SCR_ON, 2, 8191, "OFF");
    says(SCR_ON, 2, VALUE_MIDDLE, "ON");
    says(SCR_ON, 2, VALUE_TOP, "ON");
    says(SCR_NOTHING, 0, 0, "-");
    says(SCR_GIVEN, 0, 0, "-");
    char text[16] = "OLD";
    scr_say_value(text, sizeof text, SCR_PERCENT, 0, VALUE_TOP, "1/8.");
    is(text, "1/8.", "the given words stand instead of the number");
    scr_say_value(text, sizeof text, SCR_PERCENT, 0, VALUE_TOP, "");
    is(text, "100", "empty given words leave the number");
}

static void letters(void)
{
    for (uint32_t face = 0; face < 2u; face++) {
        const scr_face_t *f = &SCR_FACES[face];
        check(scr_glyph(f, ' ') == &f->glyphs[0], "the first letter of a face");
        check(scr_glyph(f, 'A') == &f->glyphs['A' - 32], "a capital");
        check(scr_glyph(f, 'a') == scr_glyph(f, 'A') && scr_glyph(f, 'z') == &f->glyphs['Z' - 32], "small letters are written as capitals");
        check(scr_glyph(f, 'Z') == &f->glyphs['Z' - 32], "the last letter of a face");
        check(!scr_glyph(f, '[') && !scr_glyph(f, '{') && !scr_glyph(f, 31), "no letter outside a face");
    }
    check(scr_wide_of(SCR_FACE_LABEL, "") == 0, "no words take no room");
    check(scr_wide_of(SCR_FACE_TEXT, "Loop") == scr_wide_of(SCR_FACE_TEXT, "LOOP"), "case takes no room");
    check(scr_wide_of(SCR_FACE_TEXT, "A{B") == scr_wide_of(SCR_FACE_TEXT, "AB"), "an unknown letter takes no room");
    int32_t one = scr_wide_of(SCR_FACE_LABEL, "MMMMMMMM"), two = scr_wide_of(SCR_FACE_VALUE, "MMMMMMMM");
    check(one > 8 * 5 && two >= 2 * one - 1 && two <= 2 * one + 1, "a doubled face is twice as wide");
}

static screen_view_t view;
static screen_extra_t extra __attribute__((aligned(4)));

static void rests(void)
{
    memset(&view, 0, sizeof view);
    memset(&extra, 0, sizeof extra);
    view.take = view.picked = view.touched = view.erases = SCR_NOBODY;
}

static void holds(uint32_t page) { rests(); view.held = 1; view.page = (uint8_t)page; }

static void jobs(uint32_t control, uint32_t job, const char *what) { check(scr_job(&view, control) == job, what); }

static void controls(void)
{
    rests();
    jobs(K1, J_REVERB, "at rest K1 is reverb");
    jobs(F1, J_KEYS, "at rest F1 is the keys");
    view.side = SIDE_MC420;
    jobs(K3, J_FAR_TIME, "on the MC-420 K3 is its time");
    holds(PAGE_GLOBE);
    jobs(K1, J_REVERB, "with no input named K1 keeps its job under GLOBE");
    view.inputs = 1;
    jobs(K1, J_FAR_INPUT, "a named input takes K1 under GLOBE");
    jobs(K3, J_TEMPO, "a named input leaves the tempo");
    is(scr_name_at(&view, K1, VALUE_MIDDLE), "INPUT 1", "the first input");
    view.inputs = 2;
    is(scr_name_at(&view, K1, VALUE_MIDDLE), "INPUT 2", "the second input");
    view.inputs = 3;
    is(scr_name_at(&view, K1, VALUE_MIDDLE), "INPUTS", "both inputs");
    is(scr_name_at(&view, K3, VALUE_MIDDLE), "TEMPO", "another knob keeps its name");
    view.held = 0;
    view.page = PAGE_FIXED;
    jobs(K1, J_REVERB, "an input takes nothing at rest");
    holds(PAGE_FX);
    view.inputs = 1;
    jobs(K1, J_TAIL, "an input takes nothing under another hold");
    rests();
    view.station = 1;
    jobs(K1, J_WIDTH, "a station gives the knobs the inside of the sound");
    jobs(F1, J_KEYS, "a station leaves the faders");
    view.side = SIDE_MC420;
    jobs(K4, SCR_CUTOFF, "on the MC-420 a station has a cutoff");
    jobs(K1, J_REVERB, "on the MC-420 a station keeps reverb");
    holds(PAGE_FX);
    view.station = 1;
    jobs(K1, J_TAIL, "a hold comes before a station");
    rests();
    view.extra = &extra;
    extra.automation = AUTOMATION_HELD;
    extra.loop = 15;
    jobs(K1, J_PUMP, "automation held gives the first volume effect");
    jobs(K8, J_DROPS, "automation held gives the eighth volume effect");
    jobs(F1, J_KEYS, "automation leaves the faders");
    extra.loop = 16;
    jobs(K1, J_REVERB, "automation held with no loop changes nothing");
    extra.automation = AUTOMATION_LIVE;
    jobs(K2, J_GATE, "live automation gives the volume effects");
    view.held = 1;
    view.page = PAGE_FX;
    jobs(K2, J_FEEDBACK, "a hold comes before live automation");
    view.held = 0;
    view.page = PAGE_FIXED;
    extra.drum_held = 1;
    jobs(K2, J_DELAY, "a drum key comes before live automation");
    view.picks = SCR_PICKS_DRUM;
    jobs(K7, SCR_TUNE, "a held drum key tunes the drum");
    jobs(K4, J_TONE, "a held drum key has its tone");
    jobs(K3, J_TIME, "a drum other than the kick has time");
    jobs(F3, J_DRUMS, "a drum's level is on F3");
    jobs(F4, J_LENGTH, "a drum's length is on F4");
    view.picks = SCR_PICKS_KICK;
    jobs(K3, SCR_RUMBLE, "the kick has rumble where the time is");
    jobs(K7, SCR_TUNE, "the kick is tuned");
    view.held = 1;
    view.page = PAGE_FX;
    jobs(K7, J_WARBLE, "another hold comes before a drum key");
    holds(PAGE_LOOPS);
    view.picks = SCR_PICKS_DRUM;
    jobs(K1, J_REVERB, "a drum picked under FADER BANK has its reverb");
    jobs(K7, SCR_TUNE, "a drum picked under FADER BANK is tuned");
    view.picks = SCR_PICKS_NOTHING;
    jobs(K7, J_PITCH, "with nothing picked the knobs keep their jobs");
    jobs(F1, J_KEYS, "with nothing picked the faders keep their jobs");
    view.side = SIDE_MC420;
    jobs(K3, J_FAR_TIME, "with nothing picked the MC-420 keeps its jobs");
    holds(PAGE_PATCH);
    jobs(K4, J_FILTER, "under PATCH the SMK keeps its filter");
    view.side = SIDE_MC420;
    jobs(K4, SCR_FILTER_TYPE, "under PATCH the MC-420 names a filter type");
    jobs(K5, J_RESONANCE, "only K4 names the filter type");
    rests();
    view.extra = &extra;
    extra.pad_held = 1;
    extra.loop = 0;
    jobs(K1, J_LOOP_LEVEL, "a held pad gives the loop's level");
    jobs(K5, J_TRANSPOSE, "a held pad gives the loop's pitch");
    jobs(F1, J_LEVEL_1, "a held pad gives the loops' levels on the faders");
    view.held = 1;
    view.page = PAGE_LOOPS;
    jobs(K2, J_LOOP_FILTER, "a pad held under FADER BANK gives its strip");
    view.page = PAGE_FX;
    jobs(K2, J_FEEDBACK, "another hold comes before a held pad");
    view.held = 0;
    view.page = PAGE_FIXED;
    extra.loop = 16;
    jobs(K1, J_REVERB, "no loop, no strip");
    extra.loop = 0;
    extra.automation = AUTOMATION_HELD;
    jobs(K1, J_PUMP, "automation held comes before the strip");
    jobs(F1, J_KEYS, "automation held gives no strip faders");

    holds(PAGE_FX);
    check(scr_of_hold(&view, K1), "a knob the hold changed belongs to it");
    holds(PAGE_CHORD);
    check(!scr_of_hold(&view, K1) && scr_of_hold(&view, K3), "an empty place of a hold does not belong to it");
    view.extra = &extra;
    check(!scr_of_hold(&view, K1), "no drum key, no claim on a resting knob");
    extra.drum_held = 1;
    check(scr_of_hold(&view, K1), "a drum key claims the knobs");
    holds(PAGE_LOOPS);
    check(!scr_of_hold(&view, K1) && scr_of_hold(&view, F1), "under FADER BANK only the faders change");
    view.picked = 3;
    check(scr_of_hold(&view, K1), "a picked loop claims the knobs");
    view.picked = SCR_NOBODY;
    view.picks = SCR_PICKS_DRUM;
    check(scr_of_hold(&view, K1), "a picked drum claims the knobs");
    holds(PAGE_CHORD);
    view.picked = 3;
    check(!scr_of_hold(&view, K1), "a picked loop claims nothing in another hold");

    check(scr_places(J_PITCH) == 25u && scr_places(J_ARP_LATCH) == 2u && scr_places(J_REVERB) == 0u && scr_places(SCR_CUTOFF) == 0u && scr_places(SCR_TUNE) == 0u, "the places of a job");
    rests();
    view.filters = SCR_FILTER_BASS;
    check(scr_shows(&view, J_FILTER) == SCR_FILTER_BASS, "the filter shows the kind of the sound");
    check(scr_shows(&view, J_KEYS) == SCR_LEVEL && scr_shows(&view, J_REVERB) == SCR_PERCENT, "the SMK shows its levels in decibels");
    view.side = SIDE_MC420;
    check(scr_shows(&view, J_KEYS) == SCR_PERCENT && scr_shows(&view, J_TEMPO) == SCR_TEMPO, "the MC-420 shows its levels in percent");
}

static void named(uint32_t job, int32_t value, const char *want) { is(scr_name(job, value), want, "the name of a turned thing"); }

static void names(void)
{
    named(SCR_CUTOFF, 0, "CUTOFF");
    named(SCR_FILTER_TYPE, 0, "TYPE");
    named(SCR_RUMBLE, 0, "RUMBLE");
    named(SCR_TUNE, 0, "PITCH");
    named(J_GATE_PUMP, 0, "GATE");
    named(J_GATE_PUMP, VALUE_MIDDLE, "GATE PUMP");
    named(J_GATE_PUMP, VALUE_TOP, "PUMP");
    named(J_PHASER, 0, "PHASER");
    named(J_PHASER, VALUE_MIDDLE, "PHASER");
    named(J_PHASER, VALUE_TOP, "FLANGER");
    named(J_SUB_NOISE, 0, "SUB");
    named(J_SUB_NOISE, VALUE_MIDDLE, "SUB NOISE");
    named(J_SUB_NOISE, VALUE_TOP, "NOISE");
    named(J_GLIDE, 0, "POLY");
    named(J_GLIDE, VALUE_MIDDLE, "POLY");
    named(J_GLIDE, VALUE_MIDDLE + 1, "MONO");
    named(J_GLIDE, VALUE_TOP, "GLIDE");
    named(J_FILTER, 0, "LOWPASS");
    named(J_FILTER, VALUE_MIDDLE, "FILTER");
    named(J_FILTER, VALUE_TOP, "HIGHPASS");
    named(J_ALL_FILTER, 0, "LOWPASS");
    named(J_ALL_FILTER, VALUE_MIDDLE, "FILTER");
    named(J_REVERB, 0, "REVERB");

    char number[4][8] = {"LOOP 1", "LOOP 2", "LOOP 3", "LOOP 4"}, later[4][8] = {"LOOP 9", "LOOP 10", "LOOP 11", "LOOP 12"}, last[4][8] = {"LOOP 13", "LOOP 14", "LOOP 15", "LOOP 16"};
    holds(PAGE_LOOPS);
    for (uint32_t f = 0; f < 4u; f++) {
        view.picked = SCR_NOBODY;
        is(scr_name_at(&view, F1 + f, 0), number[f], "with nothing picked the faders are the first four loops");
        view.picked = 9;
        is(scr_name_at(&view, F1 + f, 0), later[f], "the faders follow the picked loop's four");
        view.picked = 15;
        is(scr_name_at(&view, F1 + f, 0), last[f], "the last four loops");
        view.picked = 16;
        is(scr_name_at(&view, F1 + f, 0), number[f], "no loop beyond the sixteenth is picked");
    }
}

static void states(void)
{
    rests();
    view.runs = 1;
    static const struct { uint32_t beat; int lit; } BEATS[5] = {{0, 1}, {31, 1}, {32, 0}, {63, 0}, {64, 1}};
    for (uint32_t i = 0; i < 5u; i++) { view.beat = BEATS[i].beat; view.now_ms = 256; check(scr_blink(&view) == BEATS[i].lit, "while running things blink with the beat"); }
    view.runs = 0;
    view.beat = 32;
    static const struct { uint32_t ms; int lit; } CLOCK[5] = {{0, 1}, {255, 1}, {256, 0}, {511, 0}, {512, 1}};
    for (uint32_t i = 0; i < 5u; i++) { view.now_ms = CLOCK[i].ms; check(scr_blink(&view) == CLOCK[i].lit, "while stopped things blink with the clock"); }
    view.take = 0;
    check(scr_takes(&view), "the first pad takes");
    view.take = 15;
    check(scr_takes(&view), "the last pad takes");
    view.take = 16;
    check(!scr_takes(&view), "there is no seventeenth pad");
    view.take = SCR_NOBODY;
    check(!scr_takes(&view), "no take");
    view.side = SIDE_SMK;
    check(scr_side_ink(&view) == SCR_SIDE_INK[SCR_TO_SMK], "the SMK has its colour");
    view.side = SIDE_MC420;
    check(scr_side_ink(&view) == SCR_SIDE_INK[SCR_TO_MC420], "the MC-420 has its colour");

    rests();
    view.take = 4;
    view.loop[4].start = 100;
    static const struct { uint32_t after, length; const char *want; } AT[9] = {{0, 0, "1.1"}, {63, 0, "1.1"}, {64, 0, "1.2"}, {255, 0, "1.4"}, {256, 0, "2.1"}, {1024, 0, "5.1"}, {512, 512, "1.1"}, {448, 512, "2.4"}, {832, 512, "2.2"}};
    for (uint32_t i = 0; i < 9u; i++) {
        char text[12] = "";
        view.beat = 100 + AT[i].after;
        view.loop[4].length = (uint16_t)AT[i].length;
        scr_say_taken(&view, text, sizeof text);
        is(text, AT[i].want, "the bar and beat of a take");
    }
    char text[12] = "";
    view.loop[4].coming = SCR_RECORDS;
    scr_say_take(&view, text, sizeof text);
    is(text, "REC 5", "a take that records");
    text[0] = 0;
    view.loop[4].coming = SCR_PLAYS;
    scr_say_take(&view, text, sizeof text);
    is(text, "LOOP 5", "a take about to play");

    check(SCR_MODE_KEY[SCR_MODE_LOW_KEYS] == 3 && SCR_MODE_KEY[SCR_MODE_LENGTHS] == 1 && SCR_MODE_KEY[SCR_MODE_IN1] == 8 && SCR_MODE_KEY[SCR_MODE_IN2] == 10, "the keys of the modes are D#, C#, G# and A#");
    static const char *const RESTING[SCR_MODES] = {"KEYS", "POWERS", "PLAIN", "PLAIN"};
    static const char *const ON[SCR_MODES] = {"DRUMS", "ANY BEAT", "FX", "FX"};
    rests();
    for (uint32_t m = 0; m < SCR_MODES; m++) {
        check(!scr_mode_on(&view, m), "a mode not told is off");
        view.modes[m] = RESTING[m];
        check(!scr_mode_on(&view, m), "a resting mode is off");
        view.modes[m] = ON[m];
        check(scr_mode_on(&view, m) == ON[m], "a mode that is on is named");
        char other[12] = "";
        scr_say(other, sizeof other, RESTING[m]);
        other[0] = 'X';
        view.modes[m] = other;
        check(scr_mode_on(&view, m) == other, "a mode unlike its rest in the first letter is on");
        view.modes[m] = 0;
    }
}

static void seen(void)
{
    static screen_patch_t patch[SCREEN_PATCHES] __attribute__((aligned(4)));
    static screen_drum_t drum[12] __attribute__((aligned(4)));
    static uint32_t shapes[16];
    static char given[8], said[8], now[3][8], there[3][8], mode[8];
    rests();
    view.extra = &extra;
    view.patch = patch;
    view.drum = drum;
    view.shapes = shapes;
    view.runs = 1;
    view.given[F4] = given;
    view.notice_value = said;
    view.modes[SCR_MODE_IN2] = mode;
    for (uint32_t i = 0; i < 3u; i++) { view.store_now[i] = now[i]; view.store_there[i] = there[i]; }
    uint32_t was = scr_seen(&view);
#define CHANGES(set, back, what) do { set; check(scr_seen(&view) != was, what); back; check(scr_seen(&view) == was, what); } while (0)
#define KEEPS(set, back, what) do { set; check(scr_seen(&view) == was, what); back; } while (0)
    CHANGES(view.beat = 1, view.beat = 0, "the beat is shown");
    CHANGES(view.value[0] = 1, view.value[0] = 0, "a value is shown");
    CHANGES(view.loop[15].state = SCR_PLAYS, view.loop[15].state = 0, "a loop is shown");
    CHANGES(view.warns = 1, view.warns = 0, "the last thing of a view is shown");
    KEEPS(view.now_ms = 256, view.now_ms = 0, "while running the clock alone changes nothing");
    CHANGES(extra.volumes[0][0] = 1, extra.volumes[0][0] = 0, "a volume effect is shown");
    CHANGES(extra.own_spare = 1, extra.own_spare = 0, "the last of the extra is shown");
    CHANGES(shapes[15] = 1, shapes[15] = 0, "a loop's shape is shown");
    CHANGES(patch[SCREEN_PATCHES - 1].sign = 1, patch[SCREEN_PATCHES - 1].sign = 0, "the last patch is shown");
    CHANGES(drum[11].lasts = 1, drum[11].lasts = 0, "the last drum is shown");
    CHANGES(given[0] = 'A', given[0] = 0, "a given word is shown");
    CHANGES(said[0] = 'A', said[0] = 0, "a notice is shown");
    KEEPS(mode[0] = 'A', mode[0] = 0, "a mode is not shown at rest");
    KEEPS(there[2][0] = 'A', there[2][0] = 0, "the store is not shown when closed");
    view.held = 1;
    was = scr_seen(&view);
    CHANGES(mode[0] = 'A', mode[0] = 0, "a mode is shown under a hold");
    view.store = SCR_STORE_REPLACES;
    was = scr_seen(&view);
    CHANGES(now[0][0] = 'A', now[0][0] = 0, "what a store brings is shown");
    CHANGES(there[2][0] = 'A', there[2][0] = 0, "what a place holds is shown");
    view.runs = 0;
    was = scr_seen(&view);
    CHANGES(view.now_ms = 256, view.now_ms = 0, "while stopped the blink is shown");
    KEEPS(view.now_ms = 255, view.now_ms = 0, "within one blink nothing changes");
#undef CHANGES
#undef KEEPS

    uint32_t tops[2] = {0x80000000u, 0x80000000u}, none[2] = {0, 0};
    check(scr_summed(1, tops, 2) != scr_summed(1, none, 2), "two changed top bits do not cancel");
    check(scr_summed(1, tops, 0) == 1, "nothing summed changes nothing");
    check(scr_mixed_text(scr_mixed_text(1, "AB"), "C") != scr_mixed_text(scr_mixed_text(1, "A"), "BC"), "a letter moved to the next line is noticed");
    check(scr_mixed_text(1, "A") != scr_mixed_text(1, "B"), "another letter is noticed");

    check(scr_warns(1, 1, 1, 0) == SCR_WELL && scr_warns(0, 1, 1, 0) == SCR_WARNS_FLASH && scr_warns(1, 0, 1, 0) == SCR_WARNS_PADS && scr_warns(1, 1, 0, 0) == SCR_WARNS_WATCHDOG && scr_warns(1, 1, 1, 1) == SCR_WARNS_START, "each fault has its warning");
}

int main(void)
{
    words();
    curves();
    values();
    letters();
    controls();
    names();
    states();
    seen();
    if (wrong) printf("%u wrong on the screen\n", wrong);
    return wrong != 0;
}
