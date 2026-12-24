#include "test_homes.h"
static uint16_t kit_echo[SND_KITS][3];
#define KIT_ECHO kit_echo
#include "lights.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad, stops;
static float left[SND_BLOCK], right[SND_BLOCK];
static screen_live_t live;
static screen_view_t view;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)tick;
    if ((ports & PORT_JACK) && byte == 0xFC) stops++;
}
static void turn(void)
{
    instrument_run(&in, ms_whole, SND_BLOCK);
    snd_rig_block(&rig, left, right, SND_BLOCK);
    frames += SND_BLOCK;
    ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u);
}
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void fresh(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = 0;
    wait(1000);
    stops = 0;
}
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); wait(100); }
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void beat_loop(uint32_t pad)
{
    tap_pad(pad);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    tap_pad(pad);
    EXPECT("a loop to work on", loop_full(&in.loops.loop[pad]));
}
static uint32_t light(uint32_t button)
{
    static const uint8_t VOLUME[LOOP_COUNT] = {96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96};
    uint8_t lit[BUTTON_COUNT];
    screen_loops(&live, &in.loops, instrument_tick(&in), in.ms, in.picked, VOLUME, &view);
    screen_controls(&live, &in.controls, in.ms, &view);
    lights_buttons(&in, &view, lit);
    return lit[button];
}
static void turn_knob(uint32_t knob, int32_t by) { for (uint32_t n = 0; n < 16; n++) { instrument_turn(&in, knob, by / 16); wait(20); } wait(500); }

static void back_and_a_pad(void)
{
    fresh();
    beat_loop(0);
    beat_loop(1);
    for (uint32_t pad = 0; pad < 2u; pad++) {
        instrument_pad(&in, pad, 100);
        wait(LOOP_ERASE_MS + 100);
        instrument_pad(&in, pad, 0);
        wait(100);
    }
    EXPECT("two loops erased", !loop_full(&in.loops.loop[0]) && !loop_full(&in.loops.loop[1]));
    press(BACK);
    tap_pad(0);
    wait(40);
    let(BACK);
    wait(200);
    EXPECT("BACK and a pad bring back that pad, also when another changed later", in.loops.loop[0].state == LOOP_PLAYING);
    EXPECT("and only that pad", !loop_full(&in.loops.loop[1]));
    EXPECT("it is told", in.notice == SAYS_BACK && in.notice_with == 0);
}

static void bt_alone(void)
{
    fresh();
    in.notice = SAYS_NOTHING;
    uint32_t pressed = in.ms;
    tap(BT);
    EXPECT("BT without an MC-420 says ALONE", in.notice == SAYS_ALONE && in.notice_ms == pressed);
    EXPECT("and stays on the SMK", in.controls.side == SIDE_SMK);
}

static void para_is_a_station(void)
{
    fresh();
    uint32_t sound = in.now.sound;
    EXPECT("dark at rest", light(PARA) == DARK);
    tap(PARA);
    EXPECT("a tap on PARA opens the SOUND station", in.station && light(PARA) == BRIGHT);
    EXPECT("the faders keep their job", what_at(&in, NO_HOLD, F1).job == J_KEYS);
    int32_t width = in.now.value[sound][J_WIDTH], reverb = in.now.value[sound][J_REVERB];
    turn_knob(K1, width > VALUE_MIDDLE ? -4000 : 4000);
    EXPECT("in the station K1 is WIDTH", in.now.value[sound][J_WIDTH] != width && in.now.value[sound][J_REVERB] == reverb);
    tap(PARA);
    EXPECT("a second tap ends it, the inside stays off its base", !in.station && light(PARA) == FAINT);
    width = in.now.value[sound][J_WIDTH];
    turn_knob(K1, reverb > VALUE_MIDDLE ? -4000 : 4000);
    EXPECT("and K1 is REVERB again", in.now.value[sound][J_REVERB] != reverb && in.now.value[sound][J_WIDTH] == width);
}

static void the_low_keys_under_para(void)
{
    static const struct { uint8_t key, moves; float depth; } MOVES[7] = {{LOW_C, SND_MOVES_OPEN, 30.0f}, {LOW_D, SND_MOVES_SHAPE, 1.0f}, {LOW_E, SND_MOVES_PITCH, 12.0f}, {LOW_F, SND_MOVES_LEVEL, 1.0f}, {LOW_G, SND_MOVES_PAN, 1.0f}, {LOW_A, SND_MOVES_BITE, 0.8f}, {LOW_B, SND_MOVES_WIDTH, 1.0f}};
    static const struct { uint8_t key, wave; } WAVES[5] = {{LOW_CS, SND_WAVE_SINE}, {LOW_DS, SND_WAVE_DOWN}, {LOW_FS, SND_WAVE_UP}, {LOW_GS, SND_WAVE_SQUARE}, {LOW_AS, SND_WAVE_RANDOM}};
    for (uint32_t n = 0; n < 7u; n++) {
        fresh();
        uint32_t sound = in.now.sound;
        uint8_t wave = in.now.wave[sound];
        press(PARA);
        instrument_key(&in, MOVES[n].key, 100);
        const snd_patch_t *p = &in.rig->part[sound].patch;
        float depth[7] = {p->motion_open, p->motion_shape, p->motion_pitch, p->motion_level, p->motion_pan, p->motion_bite, p->motion_width};
        EXPECT("a white low key under PARA says where MOTION goes", in.now.moves[sound] == MOVES[n].moves && in.now.wave[sound] == wave);
        for (uint32_t m = 0; m < 7u; m++) EXPECT("and the sound moves there and nowhere else", depth[m] == (m == n ? MOVES[n].depth : 0.0f));
        instrument_key(&in, MOVES[n].key, 0);
        let(PARA);
        EXPECT("the hold was used, no station", !in.station);
    }
    for (uint32_t n = 0; n < 5u; n++) {
        fresh();
        uint32_t sound = in.now.sound;
        uint8_t moves = in.now.moves[sound];
        press(PARA);
        instrument_key(&in, WAVES[n].key, 100);
        EXPECT("a black low key under PARA says the wave of MOTION", in.now.wave[sound] == WAVES[n].wave && in.rig->part[sound].patch.wave == WAVES[n].wave && in.now.moves[sound] == moves);
        instrument_key(&in, WAVES[n].key, 0);
        let(PARA);
    }
}

static void fx_tap_cleans(void)
{
    static const uint8_t JOBS_DIRTY[4] = {J_REVERB, J_DELAY, J_PHASER, J_CRUSH};
    fresh();
    uint32_t sound = in.now.sound;
    int32_t dirty[4];
    for (uint32_t n = 0; n < 4u; n++) {
        dirty[n] = set_base(&in.now, sound, JOBS_DIRTY[n]) < VALUE_MIDDLE + 1 ? VALUE_TOP : 0;
        value_put(&in, sound, JOBS_DIRTY[n], dirty[n]);
    }
    in.now.drum[3][K1] = VALUE_TOP / 2;
    EXPECT("effects open", light(FX) == BRIGHT);
    tap(FX);
    for (uint32_t n = 0; n < 4u; n++) EXPECT("a tap on FX takes the effect away", in.now.value[slot_of(JOBS_DIRTY[n], sound)][JOBS_DIRTY[n]] == set_base(&in.now, sound, JOBS_DIRTY[n]));
    EXPECT("and the drum's own send", in.now.drum[3][K1] == drum_base(&in.now, 3, K1));
    EXPECT("the light goes dark", light(FX) == DARK);
    tap(BACK);
    for (uint32_t n = 0; n < 4u; n++) EXPECT("BACK brings the effect again", in.now.value[slot_of(JOBS_DIRTY[n], sound)][JOBS_DIRTY[n]] == dirty[n]);
    EXPECT("and the send", in.now.drum[3][K1] == VALUE_TOP / 2);
}

static void seq_tap_takes_the_loops_out(void)
{
    fresh();
    beat_loop(0);
    beat_loop(1);
    wait(2500);
    press(SEQ);
    instrument_button(&in, SEQ, 0);
    EXPECT("they wait for the bar", in.loops.loop[0].state == LOOP_PLAYING && in.loops.loop[1].state == LOOP_PLAYING && in.loops.waits == 3u);
    wait(2300);
    EXPECT("a tap on SEQ takes the loops out", in.loops.loop[0].state == LOOP_MUTED && in.loops.loop[1].state == LOOP_MUTED);
    EXPECT("bright while they are out", light(SEQ) == BRIGHT);
    EXPECT("the KO is not stopped", !stops);
    tap(SEQ);
    wait(2300);
    EXPECT("the next tap brings them in", in.loops.loop[0].state == LOOP_PLAYING && in.loops.loop[1].state == LOOP_PLAYING);
    EXPECT("dark again", light(SEQ) == DARK);
}

int main(void)
{
    back_and_a_pad();
    bt_alone();
    para_is_a_station();
    the_low_keys_under_para();
    fx_tap_cleans();
    seq_tap_takes_the_loops_out();
    printf("audit held: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
