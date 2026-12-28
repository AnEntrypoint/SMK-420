/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdlib.h>
#include "agree.h"
#include "far.h"

enum { TAPE = 66400, FRAMES = 32 };
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static screen_live_t live;
static screen_far_t far_live;
static struct { uint32_t on, count, rest, state[16], start[16], length[16], holds[16], volume[16], told_ms; } mc;
static screen_view_t view;
static screen_t glass;
static uint16_t dots[READ_DOTS], other[READ_DOTS], piece[SCR_PIXELS];
static agree_t all;
static uint64_t frames;
static uint32_t dice, bad, checks, writes_ms, looks, held;
static FILE *told;

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static uint32_t ms(void) { return (uint32_t)(frames * 10u / 441u); }
static uint32_t any(uint32_t of) { dice = dice * 1103515245u + 12345u; return (dice >> 16) * of >> 16; }
static void right(int that, const char *what) { checks++; if (that) return; bad++; printf("WRONG: %s\n", what); }

static void draw(void)
{
    screen_rect_t r;
    for (uint32_t turns = 0; turns < 2000u; turns++) {
        if (screen_next(&glass, &view, &r, piece)) { for (uint32_t n = 0; n < (uint32_t)r.w * r.h; n++) dots[(r.y + n / r.w) * 240u + r.x + n % r.w] = piece[n]; continue; }
        if (!screen_busy(&glass)) return;
    }
    right(0, "the drawing ends");
}

static void look(void)
{
    colour_t light[PAD_COUNT];
    screen_player(&live, &in, ms(), &view);
    if (mc.on) screen_far(&far_live, &in.far, view.held ? controls_hold(&in.controls) : NO_HOLD, in.ms, &view);
    draw();
    lights_pads(&in, &view, light);
    agree(&all, &glass, dots, &in, light, ms());
    if (told && looks++ % 25u == 0) read_tell(told, ms(), &glass, dots);
}

static void says_far(uint32_t type, const uint8_t *payload, uint32_t count)
{
    uint8_t frame[48] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, (uint8_t)type};
    memcpy(frame + 6, payload, count);
    frame[6u + count] = 0xF7;
    right(far_message(&in.far, frame, 7u + count, in.ms), "the MC-420 is understood");
}
#define SAYS_FAR(type, ...) says_far(type, (const uint8_t[]){__VA_ARGS__}, sizeof (const uint8_t[]){__VA_ARGS__})

static void says_loops(void)
{
    uint8_t states[10] = {0}, holds[10] = {0};
    for (uint32_t n = 0; n < 16u; n++) { states[n / 2u] |= (uint8_t)(mc.state[n] << (n & 1u) * 3u); holds[n / 2u] |= (uint8_t)(mc.holds[n] << (n & 1u) * 3u); }
    says_far(FAR_STATES, states, sizeof states);
    says_far(FAR_HOLDS, holds, sizeof holds);
    for (uint32_t n = 0; n < 16u; n++) if (mc.state[n]) { uint32_t since = mc.length[n] ? (mc.count - mc.start[n]) % mc.length[n] : 0; SAYS_FAR(FAR_LOOP, n, mc.state[n], mc.volume[n], mc.length[n] & 127, mc.length[n] >> 7, since & 127, since >> 7); }
}

static void mc_goes_on(void)
{
    static uint32_t ran_ms;
    uint32_t now = in.ms;
    in.link.port = 0;
    in.link.up |= 1u;
    if (now < ran_ms) ran_ms = now;
    mc.rest += (now - ran_ms) * 1240u;
    ran_ms = now;
    mc.count += mc.rest / 9375u;
    mc.rest %= 9375u;
    if (now - mc.told_ms < 500u) return;
    mc.told_ms = now;
    uint32_t n = any(16), before = mc.state[n];
    mc.state[n] = before == FAR_IS_EMPTY ? (uint32_t)FAR_RECORDS : before == FAR_RECORDS ? (uint32_t)FAR_FINISHING : before == FAR_PLAYS ? (any(3) ? FAR_MUTED : FAR_IS_EMPTY) : (uint32_t)FAR_PLAYS;
    if (before == FAR_IS_EMPTY) { for (uint32_t k = 0; k < 16u; k++) if (k != n && mc.state[k] && mc.state[k] < FAR_PLAYS) mc.state[k] = FAR_PLAYS; mc.start[n] = mc.count; mc.length[n] = 128u << any(5); mc.holds[n] = 1u << any(3); mc.volume[n] = 1u + any(127); }
    says_far(FAR_ANNOUNCE, (const uint8_t[]){0, 12, 1, in.far.frames, 0}, 5);
    SAYS_FAR(FAR_TIME, 1, 1240 & 127, 1240 >> 7, 16, mc.count % 1024u & 127u, mc.count % 1024u >> 7, 0);
    says_loops();
    SAYS_FAR(FAR_VALUES, 0, any(128), any(128), any(128), any(128), any(128), any(128), any(128), any(128), any(128), any(128), any(128), any(128));
}

static void pass(uint32_t for_ms)
{
    for (uint32_t until = ms() + for_ms; ms() < until;) {
        instrument_run(&in, ms(), FRAMES);
        frames += FRAMES;
        if (mc.on) mc_goes_on();
        if (in.store.state == STORE_WRITES) { if (!writes_ms) writes_ms = ms(); else if (ms() - writes_ms > 200u) { in.store.told = 0; in.store.state = STORE_DONE; writes_ms = 0; } }
        if (frames / FRAMES % 55u == 0) look();
    }
    look();
}

static void button(uint32_t which, int down) { instrument_button(&in, which, down); held = down ? held | 1u << which : held & ~(1u << which); agree_touch(&all, ms()); }
static void key(uint32_t which, uint32_t hard) { instrument_key(&in, which, hard); agree_touch(&all, ms()); }
static void pad(uint32_t which, uint32_t hard) { instrument_pad(&in, which, hard); agree_touch(&all, ms()); }
static void knob(uint32_t which, int32_t by) { instrument_turn(&in, which, by); screen_touch(&live, which, ms()); agree_turned(&all, which, ms()); }
static void fader(uint32_t which, uint32_t to) { instrument_fader(&in, which, to); agree_touch(&all, ms()); }
static void tap(uint32_t which) { button(which, 1); pass(40); button(which, 0); pass(60); }

static void takes(uint32_t which, uint32_t from, uint32_t apart)
{
    pad(which, 100); pass(30); pad(which, 0);
    for (uint32_t n = 0; n < 4u; n++) { key(from + n * apart, 90); pass(90); key(from + n * apart, 0); pass(410); }
    pad(which, 100); pass(30); pad(which, 0); pass(200);
}

static void starts(uint32_t seed)
{
    memset(&rig, 0, sizeof rig);
    memset(&live, 0, sizeof live);
    memset(&far_live, 0, sizeof far_live);
    memset(&mc, 0, sizeof mc);
    memset(&view, 0, sizeof view);
    memset(&all, 0, sizeof all);
    memset(dots, 0, sizeof dots);
    frames = held = writes_ms = 0;
    dice = seed * 7919u + 1u;
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    screen_start(&glass);
}

static void every_rule(void)
{
    pass(2200);
    takes(0, 0, 0);
    takes(1, 20, 2);
    pass(9000);
    knob(K4, -3000); pass(120); knob(K2, 2500); pass(120); pass(1800);
    pad(1, 100); pass(30); pad(1, 0); pass(5000);
    static const uint8_t HELD[] = {KNOB_BANK, FADER_BANK, PATCH, PARA, FX, SEQ, ARP, NOTE_REPEAT, SCALE, CHORD, GLOBE};
    for (uint32_t n = 0; n < sizeof HELD; n++) { button(HELD[n], 1); pass(2300); button(HELD[n], 0); pass(500); }
    button(SCALE, 1); pass(100); key(3, 90); pass(30); key(3, 0); pass(2300); button(SCALE, 0); pass(1900);
    button(CHORD, 1); pass(100); key(6, 90); pass(30); key(6, 0); pass(2300); button(CHORD, 0); pass(1900);
    button(FX, 1); pass(400); knob(K3, 3000); pass(150); button(FX, 0); pass(1900);
    for (uint32_t n = 2; n < 9u; n++) { pad(n, 100); pass(30); pad(n, 0); key(16u + n, 90); pass(60); key(16u + n, 0); pass(440); pad(n, 100); pass(30); pad(n, 0); pass(60); }
    pass(3000);
    button(SEQ, 1); pass(20000); button(SEQ, 0); pass(1900);
    tap(PLAY);
    for (uint32_t n = 0; n < 6u; n++) { pad(2, 100); pass(1850); pad(2, 0); pass(350); }
    tap(PLAY); pass(1500);
    pad(9, 100); pass(30); pad(9, 0); key(20, 90); pass(460); key(20, 0); pass(3500); pad(9, 100); pass(30); pad(9, 0); pass(1900);
    tap(REC); pass(6000); tap(REC); pass(1900);    pad(8, 100); pass(1500); pad(8, 0); pass(1500);
    pad(3, 100); pass(2400); pad(3, 0); pass(1800);
    tap(PLAY); pass(2500); tap(PLAY); pass(1500);
    knob(K7, -3000); pass(60); instrument_pad(&in, 0, 100); pass(250); right(held_pads(&in) && what_at(&in, NO_HOLD, K7).kind == WHAT_VALUE, "a pad pressed while a knob turns leaves the knob its value"); pad(0, 0); pass(1900);
}

static void musician(uint32_t for_ms)
{
    uint32_t downs = 0, pads = 0;
    static uint8_t down[4], beaten[4];
    for (uint32_t until = ms() + for_ms; ms() < until;) {
        uint32_t what = any(100);
        if (what < 22u) { uint32_t b = any(BUTTON_COUNT); if (b != BT) button(b, !(held >> b & 1u)); }
        else if (what < 34u) { for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (held >> b & 1u && any(3)) { button(b, 0); if (any(2)) pass(1u + any(25)); } }
        else if (what < 52u) { if (downs == 4u) key(down[--downs], 0); else key(down[downs++] = (uint8_t)any(KEY_COUNT), 1u + any(127)); }
        else if (what < 62u) while (downs) key(down[--downs], 0);
        else if (what < 74u) { if (pads == 4u) pad(beaten[--pads], 0); else pad(beaten[pads++] = (uint8_t)any(any(3) ? 4u : 16u), 1u + any(127)); }
        else if (what < 84u) while (pads) pad(beaten[--pads], 0);
        else if (what < 95u) knob(any(CONTROL_KNOBS), (int32_t)any(4000) - 2000);
        else fader(any(CONTROL_FADERS), any(1024));
        pass(any(4) ? 1u + any(120) : any(3) ? any(700) : any(3000));
    }
    while (downs) key(down[--downs], 0);
    while (pads) pad(beaten[--pads], 0);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (held >> b & 1u) button(b, 0);
    pass(2500);
}

static void the_reader_sees(void)
{
    int32_t x = -1, y = -1;
    uint32_t words = 0, columns = 0;
    right(!read_again(&glass, dots, &x, &y), "the resting picture is the drawn one");
    right(!read_wire(&glass, dots), "a settled glass has nothing on the wire");
    memcpy(other, dots, sizeof other);
    other[77 * 240 + 31] ^= 0x1000u;
    right(read_again(&glass, other, &x, &y) == 1u && x == 31 && y == 77, "one changed dot is found in its place");
    right(read_wire(&glass, other) == 1u, "one changed dot is one column on the wire");
    for (uint32_t n = 0; n < glass.items; n++) {
        const stage_item_t *i = &glass.item[n];
        char has[READ_ROOM], want[READ_ROOM];
        if (i->kind == ITEM_TEXT && i->text[0]) {
            read_wanted(i->text, want);
            right(read_word(dots, i, has) && !strcmp(has, want), "a word is read");
            memcpy(other, dots, sizeof other);
            for (int32_t row = i->y; row < i->y + i->h; row++) for (int32_t at = i->x + (i->align == 0 ? 0 : i->align == 1 ? (i->w - scr_wide_of(i->style, i->text)) / 2 : i->w - scr_wide_of(i->style, i->text)) + scr_wide_of(i->style, i->text) / 2; at < i->x + i->w; at++) other[row * 240 + at] = 0;
            right(!read_word(other, i, has) || strcmp(has, want), "half a word is not the word");
            words++;
        }
        if (i->kind != ITEM_PAD) continue;
        read_pad_t was = read_pad(dots, i);
        if (was.state != READ_RUNS) continue;
        memcpy(other, dots, sizeof other);
        for (int32_t row = i->y; row < i->y + i->h; row++) for (int32_t at = i->x; at < i->x + i->w; at++) if (read_dot(other, at, row) == SCR_GREEN) other[row * 240 + at] = 0;
        right(read_pad(other, i).state != READ_RUNS, "a column without its line does not run");
        columns++;
    }
    right(words >= 12u && !columns, "the resting picture is words and no loop columns");
    char plain[READ_ROOM];
    read_plain(plain, "Wood, high");
    right(!strcmp(plain, "WOOD HIGH"), "a comma in a name is not read as a letter");
    read_plain(plain, "126.4");
    right(!strcmp(plain, "1264"), "a number keeps its digits");
    memcpy(other, dots, sizeof other);
    for (uint32_t row = 220; row < 240u; row++) other[row * 240u + 49] ^= 0x1000u;
    right(read_wire(&glass, other) == 1u, "a beat line on the wire is one column");
    colour_t light[PAD_COUNT];
    lights_pads(&in, &view, light);
    agree_t trial = {0};
    trial.patient_ms = 100;
    for (uint32_t at_ms = 1000; at_ms <= 1000u + 3u * AGREE_WIRE_MS; at_ms += 500u) agree(&trial, &glass, other, &in, light, at_ms);
    right(!trial.wrong[AGREE_GLASS], "a last beat line on the wire is not a contradiction");
    memcpy(other, dots, sizeof other);
    for (uint32_t row = 216; row < 240u; row++) for (uint32_t at = 48; at < 72u; at++) other[row * 240u + at] ^= 0x1000u;
    right(read_wire(&glass, other) == 3u, "a region on the wire is three columns");
    agree_t big = {0};
    big.patient_ms = 100;
    agree(&big, &glass, other, &in, light, 5000);
    agree(&big, &glass, other, &in, light, 5000u + AGREE_WIRE_MS + 200u);
    agree(&big, &glass, other, &in, light, 5000u + AGREE_WIRE_MS + 270u);
    agree(&big, &glass, other, &in, light, 5000u + AGREE_WIRE_MS + 340u);
    right(big.wrong[AGREE_GLASS] > 0u, "a region that never arrives is a contradiction");
    agree_t busy = {0};
    busy.patient_ms = 100;
    for (uint32_t n = 0; n < 60u; n++) {
        memcpy(other, dots, sizeof other);
        uint32_t left = n % 3u * 72u;
        for (uint32_t row = 216; row < 240u; row++) for (uint32_t at = left; at < left + 24u; at++) other[row * 240u + at] ^= 0x1000u;
        agree(&busy, &glass, other, &in, light, 5000u + 100u * n);
    }
    right(!busy.wrong[AGREE_GLASS], "regions that arrive while others leave are no contradiction");
    agree_t late = {0};
    late.patient_ms = 100;
    memset(other, 0, sizeof other);
    agree(&late, &glass, other, &in, light, 5000);
    agree(&late, &glass, other, &in, light, 5400);
    right(!late.wrong[AGREE_WORDS] && !late.wrong[AGREE_LOOPS], "a picture on its way is not read");
    agree(&late, &glass, other, &in, light, 5000u + AGREE_WIRE_MS + 200u);
    agree(&late, &glass, other, &in, light, 5000u + AGREE_WIRE_MS + 270u);
    agree(&late, &glass, other, &in, light, 5000u + AGREE_WIRE_MS + 340u);
    right(late.wrong[AGREE_GLASS] > 0u, "one that never comes is told");
    agree_t seldom = {0}, stands = {0};
    seldom.patient_ms = stands.patient_ms = 100;
    for (uint32_t n = 0; n < 6u; n++) { agree_on(&seldom, AGREE_LINE, 0, 1000u + 1000u * n, "one look"); agree_on(&stands, AGREE_LINE, 0, 1000u + 60u * n, "many looks"); }
    right(!seldom.wrong[AGREE_LINE] && stands.wrong[AGREE_LINE] == 4u, "single looks far apart are no contradiction, one that stands is");
}

int main(int count, char **words)
{
    uint32_t seed = count > 2 ? (uint32_t)strtoul(words[2], 0, 10) : 1u, seconds = count > 3 ? (uint32_t)strtoul(words[3], 0, 10) : 30u;
    if (count > 1) { char path[512]; snprintf(path, sizeof path, "%s/reading.jsonl", words[1]); told = fopen(path, "w"); }
    starts(seed);
    every_rule();
    the_reader_sees();
    bad += agree_tells(&all);
    for (uint32_t r = 0; r < AGREE_RULES; r++) { checks += all.looked[r]; if (!all.looked[r]) { bad++; printf("WRONG: never looked at: %s\n", AGREE_RULE[r]); } }
    starts(seed);
    musician(seconds * 1000u);
    printf("seed %u, %u seconds of play\n", seed, seconds);
    bad += agree_tells(&all);
    for (uint32_t r = 0; r < AGREE_RULES; r++) checks += all.looked[r];
    starts(seed);
    mc.on = 1;
    mc.told_ms = 0u - 1000u;
    in.link.port = 0;
    mc_goes_on();
    musician(seconds * 500u);
    printf("with a MC-420, %u seconds\n", seconds / 2u);
    bad += agree_tells(&all);
    for (uint32_t r = 0; r < AGREE_RULES; r++) checks += all.looked[r];
    if (told) fclose(told);
    printf("the glass against state, lights and sound: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
