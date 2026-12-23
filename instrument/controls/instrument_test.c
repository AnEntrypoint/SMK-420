#include "lights.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad, starts, stops, pulses, start_tick, ko_on, ko_off;
static float left[SND_BLOCK], right[SND_BLOCK], loudest;
static screen_live_t live;
static screen_view_t view;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    static uint32_t have, status;
    (void)self;
    if (!(ports & PORT_JACK)) return;
    if (byte == 0xFA) { starts++; start_tick = tick; }
    else if (byte == 0xFC) stops++;
    else if (byte == 0xF8) pulses++;
    else if (byte & 0x80u) { status = byte; have = 0; }
    else if (++have == 2u) { have = 0; if (status == 0x90) ko_on++; if (status == 0x80) ko_off++; }
}

static void turn(void)
{
    instrument_run(&in, ms_whole, SND_BLOCK);
    snd_rig_block(&rig, left, right, SND_BLOCK);
    for (uint32_t i = 0; i < SND_BLOCK; i++) if (snd_abs(left[i]) > loudest) loudest = snd_abs(left[i]);
    frames += SND_BLOCK;
    ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u);
}
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void fresh(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = starts = stops = pulses = ko_on = ko_off = 0;
    wait(1000);
    loudest = 0.0f;
}
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void turn_knob(uint32_t knob, int32_t by, uint32_t ms) { for (uint32_t n = 0; n < 16; n++) { instrument_turn(&in, knob, by / 16); wait(ms / 16); } }
static uint32_t state(uint32_t pad) { return in.loops.loop[pad].state; }
static void beat_loop(uint32_t pad) { tap_pad(pad); for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); } tap_pad(pad); }

static void colours(colour_t pad[PAD_COUNT], uint8_t lit[BUTTON_COUNT])
{
    static const uint8_t VOLUME[LOOP_COUNT] = {96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96};
    screen_loops(&live, &in.loops, instrument_tick(&in), in.ms, in.picked, VOLUME, &view);
    screen_controls(&live, &in.controls, in.ms, &view);
    lights_pads(&in, &view, pad);
    lights_buttons(&in, &view, lit);
}
static int is_red(colour_t c) { return c.red > 5 && !c.green && !c.blue; }
static int is_green(colour_t c) { return !c.red && c.green > 5; }

static void first_things(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh();
    EXPECT("clock runs from power-on", pulses > 40);
    EXPECT("no start at power-on", !starts);
    EXPECT("nothing sounds by itself", loudest < 1e-4f);
    colours(pad, lit);
    EXPECT("the first pad is ready", is_red(pad[0]) && pad[0].red <= 12 && !pad[1].red);
    EXPECT("REC is there, drums are low", lit[REC] == FAINT && lit[FADER_BANK] == BRIGHT && lit[PLAY] == DARK);
    beat_loop(0);
    EXPECT("the first loop plays", state(0) == LOOP_PLAYING);
    EXPECT("and sets the tempo", in.beat.bpm > 117000 && in.beat.bpm < 123000);
    wait(2200);
    EXPECT("the KO starts once, with the loop", starts == 1);
    EXPECT("on its top", (start_tick - in.loops.loop[0].origin) % loop_period(&in.loops.loop[0]) == 0);
    colours(pad, lit);
    EXPECT("green while it plays", is_green(pad[0]) && lit[PLAY] == BRIGHT);
    tap_pad(1);
    key(20, 300);
    tap(REC);
    EXPECT("a second loop, REC closed it", state(1) == LOOP_PLAYING && in.loops.take == NO_PAD);
    tap(PATCH);
    EXPECT("next sound", in.now.sound == SOUND_LEAD);
    tap_pad(2);
    key(30, 200);
    tap_pad(3);
    EXPECT("the next pad closes and opens", state(2) == LOOP_PLAYING && in.loops.take == 3);
    tap(BACK);
    EXPECT("undo throws the take", in.loops.take == NO_PAD && state(3) == LOOP_EMPTY);
    EXPECT("never a second start", starts == 1);
    tap_pad(0);
    EXPECT("mute", state(0) == LOOP_MUTED);
    colours(pad, lit);
    EXPECT("muted is yellow and set back", pad[0].red == 16 && pad[0].green > 5 && !pad[0].blue);
    tap_pad(0);
    instrument_pad(&in, 1, 100); wait(1100); instrument_pad(&in, 1, 0);
    EXPECT("held erases", state(1) == LOOP_EMPTY);
    tap(BACK);
    EXPECT("undo brings it back playing", state(1) == LOOP_PLAYING);
    tap(PLAY);
    EXPECT("stop", in.loops.stopped && stops == 1);
    wait(3000);
    tap(PLAY);
    wait(2500);
    EXPECT("and back, the KO on the bar", !in.loops.stopped && starts == 2);
}

static void knobs(void)
{
    fresh();
    turn_knob(K1, 6400, 200);
    EXPECT("a bare knob turns the sound in hand", in.now.value[SOUND_BASS][J_REVERB] == 6400 && !in.now.value[SOUND_LEAD][J_REVERB]);
    tap(FX);
    EXPECT("FX tapped cleans", !in.now.value[SOUND_BASS][J_REVERB]);
    tap(BACK);
    EXPECT("undo brings it back", in.now.value[SOUND_BASS][J_REVERB] == 6400);
    beat_loop(0);
    int32_t base = in.now.value[SOUND_BASS][J_FILTER];
    turn_knob(K4, 4800, 500);
    turn_knob(K4, -4800, 500);
    wait(1500);
    int32_t most = 0, least = VALUE_TOP;
    for (uint32_t n = 0; n < 4000; n++) { turn(); int32_t v = in.now.value[SOUND_BASS][J_FILTER]; if (v > most) most = v; if (v < least) least = v; }
    EXPECT("a sweep that comes back repeats", most > base + 3500 && least < base + 700);
    press(BACK); instrument_turn(&in, K4, 32); wait(20); let(BACK);
    wait(3000);
    EXPECT("back to base and no more moves", in.now.value[SOUND_BASS][J_FILTER] == base);
    turn_knob(K4, 3200, 200);
    wait(4200);
    EXPECT("a short turn only sets", in.now.value[SOUND_BASS][J_FILTER] == base + 3200);
    press(KNOB_BANK); turn_knob(K4, -3200, 100); let(KNOB_BANK);
    EXPECT("the mix's filter", in.now.value[0][J_ALL_FILTER] == VALUE_MIDDLE - 3200);
    tap(KNOB_BANK);
    wait(600);
    EXPECT("the drop", in.now.value[0][J_ALL_FILTER] == VALUE_MIDDLE);
    press(SEQ); for (uint32_t n = 0; n < 7; n++) { instrument_turn(&in, K7, 100); wait(10); } let(SEQ);
    wait(2200);
    EXPECT("transpose in small turns", in.loops.loop[0].transpose == 2);
    press(FADER_BANK); tap_pad(0);
    EXPECT("picked, not cut", state(0) == LOOP_PLAYING && in.picked_loop == 0);
    instrument_fader(&in, 0, 700); wait(20); instrument_fader(&in, 0, 300); wait(20);
    EXPECT("its level", in.now.level[0] < 96);
    let(FADER_BANK);
}

static void holds(void)
{
    fresh();
    press(PATCH); wait(400);
    instrument_key(&in, LOW_FS, 100); wait(20); instrument_key(&in, LOW_FS, 0); let(PATCH);
    EXPECT("A7 keeps the moment", in.moment[6].used == 1);
    turn_knob(K6, 8000, 100);
    press(PATCH); wait(400); key(LOW_FS, 60); let(PATCH);
    EXPECT("and gives it back", in.now.value[SOUND_BASS][J_DRIVE] == 0);
    tap(PATCH);
    EXPECT("a tap with a key chooses nothing", in.now.sound == SOUND_LEAD);
    tap(PATCH); tap(PATCH); tap(PATCH);
    beat_loop(0);
    beat_loop(1);
    uint32_t origin = in.loops.loop[0].origin;
    press(GLOBE); wait(400); instrument_key(&in, LOW_E, 100); wait(500); let(GLOBE);
    EXPECT("half speed also after the button", in.loops.loop[0].speed == -1);
    instrument_key(&in, LOW_E, 0); wait(10);
    EXPECT("and back in time", in.loops.loop[0].speed == 0 && in.loops.loop[0].origin == origin);
    press(GLOBE); wait(400); instrument_key(&in, LOW_B, 100); wait(1700); instrument_key(&in, LOW_B, 0); let(GLOBE);
    EXPECT("clear all", state(0) == LOOP_EMPTY && state(1) == LOOP_EMPTY);
    tap(BACK);
    EXPECT("one undo for all", state(0) == LOOP_PLAYING && state(1) == LOOP_PLAYING);
    tap(SEQ); wait(2100);
    EXPECT("out on the bar", state(0) == LOOP_MUTED && state(1) == LOOP_MUTED);
    tap(SEQ); wait(2100);
    EXPECT("in on the bar", state(0) == LOOP_PLAYING && state(1) == LOOP_PLAYING);
    press(FX);
    instrument_key(&in, LOW_C, 100); wait(20);
    EXPECT("a throw at once", rig.thrown[SND_TRACK_DRUMS] != 0);
    let(FX); wait(300);
    EXPECT("as long as the key", rig.thrown[SND_TRACK_DRUMS] != 0);
    instrument_key(&in, LOW_C, 0); wait(20);
    EXPECT("and no longer", rig.thrown[SND_TRACK_DRUMS] == 0);
    tap(OUT);
    key(3, 50);
    EXPECT("the KO's group A", ko_on == 1 && ko_off == 1);
    tap(OUT);
    wait(2500);
    for (uint32_t n = 0; n < 4; n++) key(16, 100);
    wait(50);
    press(SEQ); tap_pad(5); let(SEQ);
    EXPECT("what was just played", state(5) == LOOP_PLAYING && in.loops.chain[in.loops.loop[5].chain].count >= 1);
}

static void to_the_top(void)
{
    for (uint32_t alone = 0; alone < 2; alone++) {
        fresh();
        beat_loop(0);
        wait(2700);
        in.out.runs = !alone;
        uint32_t top = in.loops.top, tick = instrument_tick(&in);
        press(GLOBE); wait(400); key(LOW_C, 40); let(GLOBE); wait(900);
        uint32_t moved = in.loops.loop[0].origin;
        EXPECT("the loops start on a whole beat", (int32_t)(moved - tick) > 0 && (moved - top) % TICKS_A_BEAT == 0);
        EXPECT("the bar moves only alone", (in.loops.top == moved) == (int)alone && (alone || in.loops.top == top));
    }
}

static void keys_and_holds_end(void)
{
    fresh();
    float before = rig.filter[SOUND_BASS].position;
    turn_knob(K4, 3200, 50);
    EXPECT("a knob reaches the sound", rig.filter[SOUND_BASS].position != before);
    tap(ARP);
    instrument_key(&in, 20, 100);
    wait(900);
    EXPECT("the ARP holds the key", in.arp[SOUND_BASS].count == 1);
    instrument_key(&in, 20, 0);
    wait(300);
    EXPECT("and lets it go", !in.arp[SOUND_BASS].count && !in.arp[SOUND_BASS].sounding);
    tap(ARP);
    fresh();
    beat_loop(0);
    press(SEQ); tap_pad(0); let(SEQ);
    EXPECT("a pad under SEQ waits for the bar", state(0) == LOOP_PLAYING && in.loops.waits == 1);
    wait(2300);
    EXPECT("and is muted there", state(0) == LOOP_MUTED);
    press(SEQ); key(3, 60);
    EXPECT("a key under SEQ adds to the loop", in.loops.take == 0);
    let(SEQ);
    EXPECT("until SEQ is let go", in.loops.take == NO_PAD && in.loops.chain[in.loops.loop[0].chain].count == 5);
}

static int near(float a, float b) { return a - b < 0.002f && b - a < 0.002f; }
static float ducks(uint32_t style) { return (float)STYLE_START[style].duck / (float)VALUE_TOP; }
static float rumbles(uint32_t style) { float part = (float)STYLE_START[style].rumble / (float)VALUE_TOP; return part * part; }

static void styles_pump(void)
{
    fresh();
    EXPECT("techno pumps and rumbles from the first loop", near(rig.duck.depth, ducks(SND_TECHNO)) && near(rig.drums.rumble.amount, rumbles(SND_TECHNO)) && rig.duck.depth > 0.5f && rig.drums.rumble.amount > 0.1f);
    for (uint32_t style = 0; style < STYLES; style++) {
        press(PATCH); wait(400); key(style, 60); let(PATCH); wait(300);
        EXPECT("every style is one press", job_place(J_KIT, in.now.value[0][J_KIT]) == style && job_place(J_SOUND, in.now.value[SOUND_BASS][J_SOUND]) == style);
        EXPECT("with its own pumping", near(rig.duck.depth, ducks(style)));
        EXPECT("and its own rumble", near(rig.drums.rumble.amount, rumbles(style)));
    }
    press(PATCH); turn_knob(K8, -16383, 100); let(PATCH); wait(20);
    EXPECT("the kit alone brings them too", near(rig.duck.depth, ducks(SND_TECHNO)) && near(rig.drums.rumble.amount, rumbles(SND_TECHNO)));
    float length = rig.duck.length;
    tempo_set(&in, 60000);
    EXPECT("its length follows the tempo", rig.duck.length > 1.9f * length && rig.duck.length < 2.1f * length);
    press(KNOB_BANK); turn_knob(K8, 16383, 200); let(KNOB_BANK);
    EXPECT("PUMP goes all the way", rig.duck.depth > 0.99f);
    tap(KNOB_BANK); wait(1300);
    EXPECT("clean goes back to the style", near(rig.duck.depth, ducks(SND_TECHNO)));
    fresh();
    press(FADER_BANK); wait(400); key(SND_KICK_SHORT, 60);
    turn_knob(RUMBLE_KNOB, -16383, 200);
    let(FADER_BANK);
    EXPECT("the kick's own knob takes the rumble away", rig.drums.rumble.amount == 0.0f);
    press(FADER_BANK); wait(400); key(SND_CLAP, 60);
    int32_t time = in.now.value[0][J_TIME];
    turn_knob(RUMBLE_KNOB, 16383, 200);
    let(FADER_BANK);
    EXPECT("another drum has none", rig.drums.rumble.amount == 0.0f && in.now.value[0][J_TIME] != time);
}

static void every_job_has_a_place(void)
{
    for (uint32_t job = 1; job < J_COUNT; job++) {
        uint32_t places = 0;
        for (uint32_t page = 0; page < PAGE_COUNT; page++) for (uint32_t side = 0; side < 2; side++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) places += MAP[page][side][c] == job;
        if (!places) printf("no place for %s\n", JOB[job].name);
        EXPECT("every job is on the panel", places);
    }
}

static uint32_t chance_seed = 1;
static uint32_t chance(uint32_t below) { chance_seed = chance_seed * 1664525u + 1013904223u; return (chance_seed >> 8) % below; }

static void random_player(uint32_t seed, uint32_t minutes)
{
    chance_seed = seed;
    fresh();
    uint64_t keys = 0;
    uint32_t buttons = 0, pads = 0;
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    for (uint32_t until = minutes * 60000u; ms_whole < until;) {
        uint32_t what = chance(100);
        if (what < 40) { uint32_t k = chance(KEY_COUNT); keys ^= 1ull << k; instrument_key(&in, k, keys >> k & 1u ? 1u + chance(127) : 0u); }
        else if (what < 60) { uint32_t p = chance(PAD_COUNT); pads ^= 1u << p; instrument_pad(&in, p, pads >> p & 1u ? 1u + chance(127) : 0u); }
        else if (what < 75) { uint32_t b = chance(BUTTON_COUNT); buttons ^= 1u << b; instrument_button(&in, b, (int)(buttons >> b & 1u)); }
        else if (what < 92) instrument_turn(&in, chance(8), (int32_t)chance(2000) - 1000);
        else if (what < 97) instrument_fader(&in, chance(4), chance(1024));
        else if (what < 98) instrument_bend(&in, (int32_t)chance(16384));
        else wait(chance(1500));
        wait(chance(40));
        colours(pad, lit);
        for (uint32_t p = 0; p < PAD_COUNT; p++) EXPECT("no light above the limit", pad[p].red <= 48 && pad[p].green <= 48 && pad[p].blue <= 48);
        for (uint32_t s = 0; s < SOUND_COUNT; s++) for (uint32_t j = 0; j < J_COUNT; j++) EXPECT("values stay in range", in.now.value[s][j] >= 0);
        EXPECT("sound stays finite", left[0] == left[0] && snd_abs(left[0]) < 4.0f);
    }
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (keys >> k & 1u) instrument_key(&in, k, 0);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons >> b & 1u) instrument_button(&in, b, 0);
    for (uint32_t p = 0; p < PAD_COUNT; p++) if (pads >> p & 1u) instrument_pad(&in, p, 0);
    if (in.loops.take != NO_PAD) tap(REC);
    if (plays(&in)) tap(PLAY);
    wait(1500);
    uint32_t held = 0;
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) held += rig.part[s].voices[v].gate;
    EXPECT("no note hangs", !held && !in.loops.soundings);
    EXPECT("the KO's notes all end", ko_on <= ko_off);
}

int main(int count, char **words)
{
    uint32_t minutes = count > 1 ? (uint32_t)atoi(words[1]) : 4u;
    first_things();
    knobs();
    holds();
    to_the_top();
    keys_and_holds_end();
    styles_pump();
    every_job_has_a_place();
    for (uint32_t seed = 1; seed <= 6 && bad < 20; seed++) { uint32_t was = bad; random_player(seed * 7919u, minutes); if (bad != was) printf("seed %u\n", seed); }
    printf("instrument: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
