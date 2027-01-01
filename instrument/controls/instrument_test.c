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
static void tap(uint32_t button) { press(button); let(button); if (button == BACK) wait(6); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void turn_knob(uint32_t knob, int32_t by, uint32_t ms) { for (uint32_t n = 0; n < 16; n++) { instrument_turn(&in, knob, by / 16); wait(ms / 16); } }
static uint32_t state(uint32_t pad) { return in.loops.loop[pad].state; }
static void beat_loop(uint32_t pad) { tap_pad(pad); for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); } tap_pad(pad); }

static void bass_loop(uint32_t pad) { tap_pad(pad); for (uint32_t n = 0; n < 4; n++) { key(20, 60); wait(440); } tap_pad(pad); }

static void a_hanging_note_on_the_ko(void)
{
    fresh();
    tap(OUT);
    instrument_key(&in, 0, 100);
    wait(200);
    EXPECT("the low key plays the KO", ko_on == 1 && ko_off == 0);
    press(BACK); tap(PLAY); let(BACK);
    EXPECT("undo held with play ends the held note on the KO", ko_off == 1);
    instrument_key(&in, 0, 0);
}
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
    EXPECT("REC is there, AUTOMATION is off", lit[REC] == FAINT && lit[FADER_BANK] == DARK && lit[PLAY] == DARK);
    tap(FADER_BANK);
    colours(pad, lit);
    EXPECT("AUTOMATION on is bright", lit[FADER_BANK] == BRIGHT && in.route.drums_low);
    tap(FADER_BANK);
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
    instrument_pad(&in, 1, 100); wait(900);
    colours(pad, lit);
    EXPECT("no warning before the last second", pad[1].red | pad[1].green | pad[1].blue);
    wait(200);
    uint32_t dark = 0, seen = 0;
    for (uint32_t n = 0; n < 32; n++) { wait(25); colours(pad, lit); dark += !(pad[1].red | pad[1].green | pad[1].blue); seen++; }
    EXPECT("then it blinks", dark > seen / 4u && dark < seen * 3u / 4u && state(1) != LOOP_EMPTY);
    wait(200); instrument_pad(&in, 1, 0);
    EXPECT("held two seconds erases", state(1) == LOOP_EMPTY);
    tap(BACK);
    EXPECT("undo brings it back playing", state(1) == LOOP_PLAYING);
    tap(PLAY);
    EXPECT("stop", in.loops.stopped && stops == 1);
    wait(3000);
    tap(PLAY);
    wait(2500);
    EXPECT("and back, the KO on the bar", !in.loops.stopped && starts == 2);
}

static void long_evenings(void)
{
    fresh();
    in.recents = in.agains = 65531;
    for (uint32_t n = 0; n < RECENT_COUNT; n++) in.recent[n].tick = 1u << 30;
    for (uint32_t n = 0; n < 8; n++) key(20 + n, 60);
    EXPECT("counted on", in.recents == 65539u);
    just_played(&in, 6);
    EXPECT("all eight are kept after 65,536 notes", loop_full(&in.loops.loop[6]) && in.loops.chain[in.loops.loop[6].chain].count == 8);
    fresh();
    beat_loop(0);
    press(GLOBE);
    wait(400);
    instrument_key(&in, LOW_F, 100);
    wait(300);
    EXPECT("fast while held", in.loops.loop[0].speed == 1);
    loops_erase(&in.loops, 0, instrument_tick(&in));
    instrument_key(&in, LOW_F, 0);
    let(GLOBE);
    (void)loops_undo(&in.loops, NO_PAD, instrument_tick(&in));
    EXPECT("a loop erased under the held key comes back at its own speed", state(0) == LOOP_PLAYING && in.loops.loop[0].speed == 0);
    uint32_t now = instrument_tick(&in);
    EXPECT("a take", loops_record(&in.loops, 7, now, 1) && loops_note(&in.loops, 0, 40, 100, now));
    loops_throw(&in.loops, now);
    const loop_t *thrown = &in.loops.back[in.loops.backs - 1u].loop;
    EXPECT("a note thrown at its own tick has a length", in.loops.note[in.loops.chain[thrown->chain].head].length == 1);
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
    bass_loop(0);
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
    most = 0, least = VALUE_TOP;
    for (uint32_t n = 0; n < 4000; n++) { turn(); int32_t v = in.now.value[SOUND_BASS][J_FILTER]; if (v > most) most = v; if (v < least) least = v; }
    EXPECT("a short turn repeats too", most == base + 3200 && least < base + 1000);
    press(KNOB_BANK); turn_knob(K4, -3200, 100); let(KNOB_BANK);
    EXPECT("the mix's filter", in.now.value[0][J_ALL_FILTER] == VALUE_MIDDLE - 3200);
    tap(KNOB_BANK);
    wait(600);
    EXPECT("the drop", in.now.value[0][J_ALL_FILTER] == VALUE_MIDDLE);
    press(SEQ); for (uint32_t n = 0; n < 7; n++) { instrument_turn(&in, K7, 32); wait(10); } let(SEQ);
    wait(2200);
    EXPECT("transpose in small turns", in.loops.loop[0].transpose == 2);
    press(FADER_BANK); tap_pad(0);
    EXPECT("picked, not cut", state(0) == LOOP_PLAYING && in.picked_loop == 0);
    instrument_fader(&in, 0, 700); wait(20); instrument_fader(&in, 0, 300); wait(20);
    EXPECT("its level", in.loops.loop[0].own[OWN_LEVEL] < OWN_NO_GAIN);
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
    press(GLOBE); wait(400); key(LOW_B, 60); let(GLOBE);
    EXPECT("GLOBE's low B does nothing", state(0) == LOOP_PLAYING && state(1) == LOOP_PLAYING);
    press(GLOBE); instrument_key(&in, RESET_KEY, 100); EXPECT("clear all at the press", state(0) == LOOP_EMPTY); wait(20); instrument_key(&in, RESET_KEY, 0); let(GLOBE);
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

static void a_take_across_a_move_to_the_top(void)
{
    fresh();
    tempo_set(&in, 120000);
    wait(2700);
    tap(FADER_BANK);
    turn_knob(0, 4000, 200);
    tap_pad(1);
    key(20, 300);
    press(GLOBE); wait(400); key(LOW_C, 40); let(GLOBE); wait(900);
    key(22, 300);
    int32_t after = (int32_t)(in.loops.loop[1].origin - in.loops.top);
    tap_pad(1);
    wait(100);
    uint32_t live_began = rig.shapes.began[SND_SHAPED_LOOPS + in.now.sound];
    EXPECT("the bar moved past the take's start", after < 0 && state(1) == LOOP_PLAYING);
    EXPECT("its volume effects stand where the hand heard them", rig.shapes.began[1] == (live_began + (uint32_t)(after + SND_SHAPE_ROUND)) % SND_SHAPE_ROUND);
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

static void turn_to_family(uint32_t page)
{
    instrument_turn(&in, K1, -20000); wait(20);
    for (uint32_t n = 0; n < 400 && patch_page(&in) != page; n++) { instrument_turn(&in, K1, 32); wait(8); }
}

static int same_colour(colour_t a, colour_t b) { return a.red == b.red && a.green == b.green && a.blue == b.blue; }
static int is_dark(colour_t c) { return !c.red && !c.green && !c.blue; }
static int32_t is(uint32_t sound, uint32_t job);
static uint32_t number_of(uint32_t kind) { return (uint32_t)in.now.value[kind][J_SOUND]; }
static uint32_t at_pad(uint32_t family, uint32_t pad) { const snd_sound_t *at = patch_sound_at(pad / 4u, family, pad % 4u); return at ? at->number : 0u; }
static void struck_drum(void) { key(1, 30); }

static void sounds_by_pads(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh();
    bass_loop(0);
    wait(3000);
    uint32_t bass = number_of(SOUND_BASS), lead = number_of(SOUND_LEAD);
    own_set(&in, NO_HOLD, K4, 3000);
    instrument_button(&in, PATCH, 1);
    instrument_pad(&in, 0, 100); instrument_pad(&in, 0, 0);
    EXPECT("the sound in hand again changes nothing", number_of(SOUND_BASS) == bass && is(SOUND_BASS, J_FILTER) == 3000 && state(0) == LOOP_PLAYING);
    instrument_pad(&in, 1, 100); instrument_pad(&in, 1, 0);
    EXPECT("at the press, without a wait", number_of(SOUND_BASS) == at_pad(0, 1) && number_of(SOUND_BASS) != bass);
    EXPECT("with its own start values", is(SOUND_BASS, J_FILTER) == set_base(&in.now, SOUND_BASS, J_FILTER) && is(SOUND_BASS, J_DECAY) == set_base(&in.now, SOUND_BASS, J_DECAY));
    EXPECT("and in the rig", rig.part[SOUND_BASS].patch.kind == SOUND_BASS && rig.part[SOUND_BASS].patch.decay == set_sound(&in.now, SOUND_BASS)->patch.decay);
    instrument_pad(&in, 2, 100); wait(300);
    colours(pad, lit);
    EXPECT("bright what sounds, faint the others", same_colour(pad[2], SOUND_COLOUR[SOUND_BASS]) && !same_colour(pad[1], pad[2]) && !is_dark(pad[1]) && !is_dark(pad[4]));
    instrument_pad(&in, 2, 0);
    instrument_pad(&in, 6, 100);
    EXPECT("a lead pad puts LEAD in hand", in.now.sound == SOUND_LEAD && in.route.sound == SOUND_LEAD && number_of(SOUND_LEAD) == at_pad(0, 6));
    let(PATCH);
    wait(200);
    instrument_pad(&in, 6, 0);
    wait(50);
    EXPECT("a pad pressed as a sound stays one", state(6) == LOOP_EMPTY && in.loops.take == NO_PAD && state(0) == LOOP_PLAYING);
    EXPECT("and the tap is taken back", in.now.sound == SOUND_LEAD);
    tap(BACK);
    EXPECT("one step brings all back", number_of(SOUND_BASS) == bass && number_of(SOUND_LEAD) == lead && in.now.sound == SOUND_BASS && is(SOUND_BASS, J_FILTER) == 3000 && loop_full(&in.loops.loop[0]));
    press(PATCH);
    in.now.value[SOUND_LEAD][J_SOUND] = (int16_t)at_pad(0, 4);
    tap_pad(4); tap_pad(9); let(PATCH);
    tap(BACK);
    EXPECT("the hand of before the hold", in.now.sound == SOUND_BASS);
    press(PATCH); tap_pad(1); let(PATCH);
    press(PATCH); tap_pad(2); let(PATCH);
    tap(BACK);
    EXPECT("each hold is a step", number_of(SOUND_BASS) == at_pad(0, 1));
    tap_pad(5);
    EXPECT("without PATCH a pad records", in.loops.take == 5);

    fresh();
    instrument_key(&in, 24, 100); wait(100);
    uint32_t gates = 0;
    press(PATCH); tap_pad(1); wait(100);
    for (uint32_t v = 0; v < rig.part[SOUND_BASS].count; v++) gates += rig.part[SOUND_BASS].voices[v].gate;
    EXPECT("a held note rings on", gates == 1);
    let(PATCH);
    instrument_key(&in, 24, 0);
}

static void families_by_knob(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh();
    uint32_t bass = number_of(SOUND_BASS);
    press(PATCH);
    EXPECT("PSY at power-on, no MINE", patch_page(&in) == SND_FAMILY_PSY && !(patch_there(&in) >> PATCHES_MINE & 1u));
    for (uint32_t page = 1; page <= PATCHES_KITS; page++) {
        if (!(patch_there(&in) >> page & 1u)) { EXPECT("only an empty family is passed over", !patch_sound_at(0, page, 0) && page > 1u); continue; }
        for (uint32_t n = 0; n < 13u; n++) { instrument_turn(&in, K1, 32); wait(8); }
        wait(CLICK_REST_MS + 50);
        EXPECT("fifty degrees, one family", patch_page(&in) == page);
    }
    for (uint32_t n = 0; n < 60; n++) { instrument_turn(&in, K1, 32); wait(8); }
    EXPECT("it stops at the end", patch_page(&in) == PATCHES_KITS && number_of(SOUND_BASS) == bass && !in.swapped);
    for (uint32_t n = 0; n < 13u; n++) { instrument_turn(&in, K1, -32); wait(8); }
    wait(CLICK_REST_MS + 50);
    EXPECT("and back over the empty ones", patch_page(&in) == SND_FAMILY_PSYDUB);
    for (uint32_t n = 0; n < 13u; n++) { instrument_turn(&in, K1, 32); wait(8); }
    wait(300);
    colours(pad, lit);
    EXPECT("kits are white, the empty ones dark", same_colour(pad[0], SOUND_COLOUR[SOUND_DRUMS]) && !is_dark(pad[1]) && (patch_kit_at(3, 3) < SND_KITS || is_dark(pad[15])));
    if (patch_kit_at(3, 3) >= SND_KITS) { tap_pad(15); EXPECT("an empty place does nothing", !in.swapped && state(15) == LOOP_EMPTY && in.loops.take == NO_PAD); }
    in.now.drum[0][K2] = 5000;
    tap_pad(1);
    EXPECT("a kit at the press", set_kit(&in.now) == patch_kit_at(0, 1) && in.now.drum[0][K2] == drum_base(&in.now, 0, K2) && in.now.sound == SOUND_BASS);
    let(PATCH);
    wait(500);
    press(PATCH);
    EXPECT("it stays where it was", patch_page(&in) == PATCHES_KITS);
    let(PATCH);
    tap(BACK);
    EXPECT("the kit comes back, the page stays", set_kit(&in.now) == patch_kit_at(0, 0) && in.now.drum[0][K2] == 5000 && patch_page(&in) == PATCHES_KITS);
}

static void echo_of_a_kit(void)
{
    kit_echo[1][0] = 3; kit_echo[1][1] = 355; kit_echo[1][2] = 9000;
    fresh();
    float beat = rig.delay.seconds;
    press(PATCH); turn_to_family(PATCHES_KITS); tap_pad(1); let(PATCH); wait(50);
    EXPECT("a kit brings its echo", job_place(J_TIME, in.now.value[0][J_TIME]) == 2 && rig.delay.seconds > 0.354f && rig.delay.seconds < 0.356f && in.now.value[0][J_TIME] == set_base(&in.now, 0, J_TIME));
    press(PATCH); tap_pad(0); let(PATCH); wait(50);
    EXPECT("the next one its own", rig.delay.seconds == beat && in.now.value[0][J_TIME] == job_base(J_TIME));
    in.now.value[0][J_TIME] = (int16_t)place_value(J_TIME, 1);
    instrument_apply(&in, 0, J_TIME);
    press(PATCH); tap_pad(1); let(PATCH); wait(50);
    EXPECT("a time set by hand stays", job_place(J_TIME, in.now.value[0][J_TIME]) == 1 && rig.delay.fixed == 0.0f);
    memset(kit_echo, 0, sizeof kit_echo);
}

static void both_at_once(void)
{
    for (uint32_t low_first = 0; low_first < 2; low_first++) for (uint32_t apart = 0; apart <= 20; apart += 10) {
        fresh();
        wait(3000);
        instrument_button(&in, PATCH, 1); wait(400);
        instrument_key(&in, low_first ? (uint32_t)LOW_AS : LOW_KEYS + 5u, 100); wait(apart);
        instrument_key(&in, low_first ? LOW_KEYS + 5u : (uint32_t)LOW_AS, 100); wait(60);
        instrument_key(&in, LOW_KEYS + 5, 0); instrument_key(&in, LOW_AS, 0);
        let(PATCH);
        key(LOW_F, 60);
        EXPECT("struck together: the drum is that note", in.now.sung[LOW_F] == SOUND_BASS + 1u && in.now.sung_note[LOW_F] == KEY_BASE + LOW_KEYS + 5u - BASS_LOWER);
        fresh();
        wait(3000);
        instrument_button(&in, PATCH, 1); wait(400);
        instrument_key(&in, low_first ? (uint32_t)LOW_B : LOW_KEYS + 5u, 100); wait(apart);
        instrument_key(&in, low_first ? LOW_KEYS + 5u : (uint32_t)LOW_B, 100); wait(60);
        instrument_key(&in, LOW_KEYS + 5, 0); wait(60);
        key(LOW_KEYS + 7, 60); wait(60); key(LOW_KEYS + 9, 60);
        instrument_key(&in, LOW_B, 0);
        let(PATCH);
        EXPECT("the phrase has all three", in.phrase.count == 3);
    }
    fresh();
    wait(3000);
    instrument_button(&in, PATCH, 1); wait(400);
    key(LOW_KEYS + 5, 60); wait(200);
    instrument_key(&in, LOW_AS, 100); wait(60); instrument_key(&in, LOW_AS, 0);
    let(PATCH);
    key(LOW_F, 60);
    EXPECT("a note of before is none", !in.now.sung[LOW_F]);
}

static uint32_t notes_in(uint32_t pad) { return loop_full(&in.loops.loop[pad]) ? in.loops.chain[in.loops.loop[pad].chain].count : 0u; }
static const note_t *first_in(uint32_t pad) { return &in.loops.note[in.loops.chain[in.loops.loop[pad].chain].head]; }
static void a_hit_before_the_pad(void)
{
    static const uint8_t EARLY[] = {0, 5, 20, 45, 55, 90, 150};
    for (uint32_t second = 0; second < 2; second++) for (uint32_t n = 0; n < sizeof EARLY; n++) for (uint32_t upper = 0; upper < 2; upper++) {
        fresh();
        if (second) { bass_loop(0); wait(700); }
        uint32_t k = upper ? LOW_KEYS + 5u : 1u, inside = EARLY[n] <= 60;
        instrument_key(&in, k, 100); wait(EARLY[n]);
        instrument_pad(&in, 7, 100);
        if (inside && !second) EXPECT("the first take begins with it", in.loops.loop[7].state == LOOP_RECORDING && in.loops.loop[7].origin == in.recent[(in.recents - 1u) % RECENT_COUNT].tick);
        wait(30); instrument_pad(&in, 7, 0);
        wait(300);
        instrument_key(&in, k, 0); wait(200);
        uint32_t was = in.recents;
        key(3, 60); wait(1400);
        tap_pad(7); wait(100);
        EXPECT("struck up to 60 ms before the pad it is in the take", notes_in(7) == 1u + inside && in.recents == was + 1u);
        if (!inside) continue;
        EXPECT("at its very beginning, as long as it was held", first_in(7)->at == 0 && first_in(7)->part == (upper ? (uint32_t)SOUND_BASS : (uint32_t)DRUM_PART) && first_in(7)->length > ticks_of(&in, 300) && first_in(7)->length < ticks_of(&in, 420));
        tap(BACK);
        EXPECT("one step takes it all away", state(7) == LOOP_EMPTY);
    }
    fresh();
    tap_pad(2); key(1, 60); wait(440); key(1, 60); wait(400);
    instrument_key(&in, 1, 100); wait(20);
    tap_pad(3); instrument_key(&in, 1, 0); wait(300); key(3, 60); wait(300); tap_pad(3);
    EXPECT("a hit of the take that ends stays in that one", notes_in(3) == 1u);
}

static void a_short_hit_before_the_pad(void)
{
    for (uint32_t second = 0; second < 2; second++) {
        fresh();
        if (second) { bass_loop(0); wait(700); }
        key(1, 20); wait(20);
        tap_pad(7); wait(200); key(3, 60); wait(1400);
        tap_pad(7);
        EXPECT("let go before the pad: as short as it was", notes_in(7) == 2u && !first_in(7)->at && first_in(7)->length >= ticks_of(&in, 15) && first_in(7)->length < ticks_of(&in, 40));
    }
}

static void button_and_key_at_once(void)
{
    for (uint32_t busy = 0; busy < 2; busy++) {
        fresh();
        wait(3000);
        if (busy) { key(3, 40); wait(300); }
        instrument_key(&in, 2, 100); wait(10);
        instrument_button(&in, FADER_BANK, 1);
        EXPECT("FADER BANK with a drum takes it in hand, not while drumming", (in.picked_drum == 2) == !busy);
        instrument_key(&in, 2, 0);
        let(FADER_BANK);
    }
    static const uint8_t WITH[] = {SCALE, CHORD, GLOBE, PARA, PATCH};
    for (uint32_t b = 0; b < sizeof WITH; b++) for (uint32_t apart = 0; apart <= 20; apart += 5) {
        fresh();
        wait(3000);
        instrument_key(&in, 2, 100); wait(apart);
        instrument_button(&in, WITH[b], 1);
        EXPECT("pressed together, the key first: it chooses", in.choices == 1u << 2 && in.drum_held != 2);
        wait(100);
        instrument_key(&in, 2, 0); wait(30);
        EXPECT("and is let go", !in.choices);
        let(WITH[b]);
        fresh();
        wait(3000);
        key(2, 40); wait(300);
        instrument_key(&in, 2, 100); wait(apart);
        instrument_button(&in, WITH[b], 1);
        EXPECT("while drumming it stays a drum", !in.choices);
        instrument_key(&in, 2, 0);
        let(WITH[b]);
        fresh();
        wait(3000);
        tap_pad(0); wait(300);
        instrument_key(&in, 2, 100); wait(apart);
        instrument_button(&in, WITH[b], 1);
        instrument_key(&in, 2, 0); wait(30);
        let(WITH[b]);
        EXPECT("a key that chose does not begin the first take", in.loops.take == 0 && state(0) == LOOP_WAITING && !in.recents);
        fresh();
        beat_loop(0);
        wait(700);
        tap_pad(1); wait(3000);
        instrument_key(&in, 2, 100); wait(apart);
        instrument_button(&in, WITH[b], 1);
        instrument_key(&in, 2, 0); wait(30);
        let(WITH[b]);
        EXPECT("nor leaves a hit in a later one", in.loops.take == 1 && state(1) == LOOP_RECORDING && !in.loops.chain[in.loops.loop[1].chain].count);
    }
}

static void keys_of_a_hold(void)
{
    fresh();
    wait(3000);
    instrument_button(&in, PATCH, 1);
    key(6, 30);
    EXPECT("a quiet hand: the key chooses at once", in.moment[6].used);
    let(PATCH);
    fresh();
    wait(3000);
    struck_drum();
    uint32_t hits = in.recents;
    instrument_button(&in, PATCH, 1);
    key(6, 30);
    EXPECT("after a drum it is one", !in.moment[6].used && in.recents == hits + 1u);
    wait(400);
    key(6, 30);
    EXPECT("after a moment it chooses", in.moment[6].used);
    let(PATCH);
    fresh();
    wait(3000);
    struck_drum();
    instrument_button(&in, PATCH, 1);
    instrument_turn(&in, K4, 200);
    key(6, 30);
    EXPECT("a turned knob ends the doubt", in.moment[6].used);
    let(PATCH);
    fresh();
    wait(3000);
    press(PATCH); wait(400); key(6, 60); let(PATCH);
    own_set(&in, NO_HOLD, K6, 9000);
    instrument_button(&in, PATCH, 1);
    instrument_key(&in, 6, 100); wait(20);
    EXPECT("a full one is called at the press", is(SOUND_BASS, J_DRIVE) == 0);
    wait(1100);
    EXPECT("held on: taken back and emptied", is(SOUND_BASS, J_DRIVE) == 9000 && !in.moment[6].used);
    instrument_key(&in, 6, 0);
    let(PATCH);
    fresh();
    wait(3000);
    instrument_turn(&in, K4, 400); wait(20);
    int32_t before = is(SOUND_BASS, J_FILTER);
    instrument_button(&in, KNOB_BANK, 1); wait(20);
    for (uint32_t n = 0; n < 10; n++) { instrument_turn(&in, K4, -200); wait(20); }
    EXPECT("a turning hand keeps what it turns", is(SOUND_BASS, J_FILTER) < before);
    wait(KNOB_RESTS_MS + 50);
    int32_t kept = is(SOUND_BASS, J_FILTER);
    for (uint32_t n = 0; n < 10; n++) { instrument_turn(&in, K4, -200); wait(20); }
    EXPECT("rested, it turns the button's", is(SOUND_BASS, J_FILTER) == kept);
    let(KNOB_BANK);
}

static void styles_pump(void)
{
    fresh();
    EXPECT("techno pumps and rumbles from the first loop", near(rig.duck.depth, ducks(SND_TECHNO)) && near(rig.drums.rumble.amount, rumbles(SND_TECHNO)) && rig.duck.depth > 0.5f && rig.drums.rumble.amount > 0.1f);
    for (uint32_t family = 0; family < FAMILIES; family++) {
        uint32_t kit = snd_kit_numbered(kit_first(family)), style = kit;
        press(PATCH); wait(400); key(family, 60); let(PATCH); wait(900);
        EXPECT("every family is one press", set_kit(&in.now) == kit && in.now.value[SOUND_BASS][J_SOUND] == (int16_t)sound_first(SOUND_BASS, family));
        EXPECT("with its own pumping", near(rig.duck.depth, ducks(style)));
        EXPECT("and its own rumble", near(rig.drums.rumble.amount, rumbles(style)));
    }
    press(PATCH); turn_to_family(PATCHES_KITS); tap_pad(0); let(PATCH); wait(20);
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
    press(FADER_BANK); wait(400); key(SND_SECOND, 60);
    int32_t time = in.now.value[0][J_TIME];
    turn_knob(RUMBLE_KNOB, 16383, 200);
    let(FADER_BANK);
    EXPECT("another drum has none", rig.drums.rumble.amount == 0.0f && in.now.value[0][J_TIME] != time);
}

static void click(uint32_t knob, int32_t clicks, int32_t speed)
{
    for (int32_t n = 0; n < (clicks < 0 ? -clicks : clicks) * CLICK_EDGES; n++) { instrument_turn(&in, knob, clicks < 0 ? -speed : speed); wait(8); }
    wait(CLICK_REST_MS + 50);
}

static void one_click_one_place(void)
{
    fresh();
    for (uint32_t hold = 0; hold < BUTTON_COUNT; hold++) {
        if (!PAGE_OF[hold] || hold == SEQ || hold == FADER_BANK) continue;
        for (uint32_t knob = K1; knob <= K8; knob++) {
            what_t w = what_at(&in, hold, knob);
            uint32_t places = JOB[w.job].places;
            if (w.job == J_FAMILY) continue;
            if (w.kind != WHAT_VALUE || !places || w.job == J_TEMPO) continue;
            in.now.value[slot_of(w.job, w.sound)][w.job] = 0;
            press(hold);
            for (uint32_t n = 1; n < 4u && n < places; n++) {
                click(knob, 1, TURN_SLOW);
                if (job_place(w.job, own_get(&in, hold, knob)) != n) printf("%s after %u clicks: %u\n", JOB[w.job].name, n, job_place(w.job, own_get(&in, hold, knob)));
                EXPECT("one click, one place", job_place(w.job, own_get(&in, hold, knob)) == n);
            }
            click(knob, -1, TURN_SLOW);
            EXPECT("and one back", job_place(w.job, own_get(&in, hold, knob)) == (places < 4u ? places : 4u) - 2u);
            if (places >= MANY_PLACES) { uint32_t from = job_place(w.job, own_get(&in, hold, knob)); click(knob, 2, TURN_FAST); EXPECT("many places skip when turned fast", job_place(w.job, own_get(&in, hold, knob)) == from + 2u * PLACES_A_CLICK); }
            let(hold);
        }
        fresh();
    }
}

static void fast_hands(void)
{
    fresh();
    instrument_button(&in, PATCH, 1); wait(80);
    instrument_button(&in, ARP, 1); wait(60);
    instrument_button(&in, PATCH, 0); wait(60);
    instrument_button(&in, ARP, 0); wait(20);
    EXPECT("two buttons that overlap are two taps", in.now.sound == SOUND_LEAD && in.now.arps == 1u << SOUND_LEAD);
    press(BACK); tap(ARP); let(BACK);
    EXPECT("but < makes neither a tap", in.now.arps == 1u << SOUND_LEAD);
    fresh();
    tap(ARP); wait(600); tap(ARP); wait(600);
    EXPECT("two slow taps are on and off", !in.now.arps);
    tap(ARP); wait(100); tap(ARP);
    EXPECT("two quick ones latch", in.now.arps == 1u && in.arp[SOUND_BASS].latch && in.arp[SOUND_BASS].on);
    wait(600); tap(ARP);
    EXPECT("one ends it", !in.now.arps && !in.arp[SOUND_BASS].on);
    wait(600); tap(ARP);
    EXPECT("and the next is a plain one", in.now.arps == 1u && !in.arp[SOUND_BASS].latch);
    wait(600); tap(ARP); wait(100); tap(ARP);
    EXPECT("from on, twice latches too", in.now.arps == 1u && in.arp[SOUND_BASS].latch);
    fresh();
    tap(NOTE_REPEAT); wait(100); tap(NOTE_REPEAT);
    EXPECT("REPEAT the same", in.now.repeats && job_place(J_REPEAT_LATCH, in.now.value[0][J_REPEAT_LATCH]) == 1u);
    tap(SCALE); wait(100); tap(SCALE);
    EXPECT("SCALE goes to the next one", in.now.scales && job_place(J_SCALE_KIND, in.now.value[0][J_SCALE_KIND]) == 1u);
    wait(100); tap(SCALE);
    EXPECT("the third tap is a first one", !in.now.scales && job_place(J_SCALE_KIND, in.now.value[0][J_SCALE_KIND]) == 1u);
    fresh();
    tap(CHORD); wait(100); tap(CHORD);
    EXPECT("CHORD twice is on and off", !in.now.chords);
    press(ARP); click(K1, 1, TURN_SLOW); let(ARP);
    EXPECT("LATCH turned on switches ARP on", in.now.arps == 1u && in.arp[SOUND_BASS].latch);
    press(NOTE_REPEAT); click(K1, 1, TURN_SLOW); let(NOTE_REPEAT);
    EXPECT("and REPEAT", in.now.repeats);
}

static void pads_offered_and_stopped(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh();
    beat_loop(0);
    tap_pad(1); key(20, 100); tap(BACK);
    colours(pad, lit);
    EXPECT("a thrown take's pad is offered again", is_red(pad[1]) && !pad[2].red);
    tap(REC);
    EXPECT("and REC takes it", in.loops.take == 1);
    key(20, 200); tap(REC);
    instrument_pad(&in, 0, 100); wait(2100); instrument_pad(&in, 0, 0); wait(20);
    colours(pad, lit);
    EXPECT("an erased pad is offered", is_red(pad[0]) && !pad[2].red);
    tap(PLAY);
    wait(500);
    uint32_t before = starts;
    tap_pad(4);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    tap_pad(4);
    wait(2500);
    EXPECT("a take begun while stopped plays", !in.loops.stopped && state(4) == LOOP_PLAYING);
    EXPECT("the old ones stay out", state(1) == LOOP_MUTED);
    EXPECT("and the KO starts with it", starts == before + 1u);
    fresh();
    in.now.sound = in.route.sound = SOUND_BASS;
    instrument_key(&in, LOW_KEYS, 100); wait(10);
    EXPECT("the bass begins at C1", in.key[LOW_KEYS].note[0] == 24);
    instrument_key(&in, LOW_KEYS, 0);
    in.now.sound = in.route.sound = SOUND_LEAD;
    instrument_key(&in, LOW_KEYS, 100); wait(10);
    EXPECT("the others an octave above", in.key[LOW_KEYS].note[0] == 36);
    instrument_key(&in, LOW_KEYS, 0);
}

static int32_t place_in_bar(uint32_t pad) { return ((int32_t)(in.loops.loop[pad].origin - in.loops.top) % (int32_t)BAR_TICKS + (int32_t)BAR_TICKS) % (int32_t)BAR_TICKS; }
static void keys_between_stop_and_play(void)
{
    fresh();
    beat_loop(0);
    wait(700);
    int32_t was = place_in_bar(0);
    tap(PLAY); wait(333);
    tap(ARP); key(20, 200); wait(300); tap(ARP);
    press(PLAY);
    EXPECT("PLAY begins the loops where they began, whatever was played on ARP before it", !in.loops.stopped && place_in_bar(0) == was);
    let(PLAY);
    wait(500);
    bass_loop(1);
    wait(300);
    was = place_in_bar(1);
    instrument_pad(&in, 1, 100); wait(2100); instrument_pad(&in, 1, 0); wait(20);
    EXPECT("erased", state(1) == LOOP_EMPTY);
    tap(PLAY); wait(333); tap(PLAY); wait(300);
    tap(BACK);
    EXPECT("a loop taken back after STOP and PLAY stands at its old place in the bar", state(1) == LOOP_PLAYING && place_in_bar(1) == was);
}

static void pump_dial(void)
{
    fresh();
    int32_t start = in.now.value[0][J_GATE_PUMP];
    EXPECT("the dial shows the style's own", start == VALUE_MIDDLE + STYLE_START[SND_TECHNO].duck / 2 && !big_open(&in));
    EXPECT("without a pump in time", pulse_value(&in.now) == VALUE_MIDDLE);
    in.now.value[0][J_GATE_PUMP] = VALUE_MIDDLE; instrument_apply(&in, 0, J_GATE_PUMP);
    EXPECT("the middle is really nothing", rig.duck.depth < 0.001f && big_open(&in));
    in.now.value[0][J_GATE_PUMP] = VALUE_TOP; instrument_apply(&in, 0, J_GATE_PUMP);
    EXPECT("the end is all of both", rig.duck.depth > 0.99f && pulse_value(&in.now) > VALUE_TOP - 4);
    tap(KNOB_BANK); wait(1300);
    EXPECT("the drop goes back to the style", in.now.value[0][J_GATE_PUMP] == start && !big_open(&in));
    press(PATCH); turn_to_family(PATCHES_KITS); tap_pad(1); let(PATCH);
    EXPECT("another kit brings its own", in.now.value[0][J_GATE_PUMP] == VALUE_MIDDLE + STYLE_START[SND_PSYTRANCE].duck / 2 && near(rig.duck.depth, ducks(SND_PSYTRANCE)));
}

static int32_t is(uint32_t sound, uint32_t job) { return in.now.value[slot_of(job, sound)][job]; }
static void moment(void) { press(PATCH); wait(400); key(LOW_FS, 60); let(PATCH); }

static void taken_back(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh();
    own_set(&in, NO_HOLD, K1, 9000);
    tap(FX);
    wait(600);
    EXPECT("clean", !is(0, J_REVERB));
    tap(FX);
    wait(600);
    tap(BACK);
    EXPECT("a second clean keeps what the first took", is(0, J_REVERB) == 9000);
    fresh();
    own_set(&in, KNOB_BANK, K5, 9000);
    tap(KNOB_BANK);
    wait(600);
    tap(KNOB_BANK);
    wait(600);
    tap(BACK);
    EXPECT("a second drop keeps what the first took", is(0, J_NOISE) == 9000);
    fresh();
    own_set(&in, NO_HOLD, K4, 4000);
    press(BACK);
    turn_knob(K4, 600, 60);
    let(BACK);
    EXPECT("back to base", is(0, J_FILTER) == VALUE_MIDDLE);
    tap(BACK);
    EXPECT("and back again", is(0, J_FILTER) == 4000);

    fresh();
    beat_loop(0);
    wait(300);
    moment();
    own_set(&in, NO_HOLD, K4, 3000);
    tap_pad(0);
    uint32_t muted = state(0);
    wait(700);
    moment();
    wait(700);
    EXPECT("the moment again", muted == LOOP_MUTED && state(0) == LOOP_PLAYING && is(0, J_FILTER) == VALUE_MIDDLE);
    tap(BACK);
    wait(700);
    EXPECT("one step back from a moment, loops too", state(0) == LOOP_MUTED && is(0, J_FILTER) == 3000);

    fresh();
    bass_loop(0);
    for (uint32_t n = 0; n < 150; n++) { own_set(&in, NO_HOLD, K4, 4000 + (int32_t)(n % 75) * 100); wait(20); }
    wait(500);
    uint32_t move = sound_key(0, J_FILTER);
    EXPECT("a move was caught", lines_find(&in.lines, move) && in.lines.used);
    uint32_t born = lines_find(&in.lines, move)->born;
    press(BACK);
    turn_knob(K4, 600, 60);
    let(BACK);
    wait(300);
    EXPECT("its move is off", !lines_find(&in.lines, move) && is(0, J_FILTER) == VALUE_MIDDLE);
    for (uint32_t n = 0; n < 150; n++) { own_set(&in, NO_HOLD, K4, 9000 + (int32_t)(n % 75) * 50); wait(20); }
    wait(500);
    EXPECT("another move in its place", lines_find(&in.lines, move) && lines_find(&in.lines, move)->born != born);
    tap(BACK);
    EXPECT("one step takes the other", !lines_find(&in.lines, move) && is(0, J_FILTER) == VALUE_MIDDLE);
    tap(BACK);
    EXPECT("the next brings the first move back", lines_find(&in.lines, move) && lines_find(&in.lines, move)->born == born);
    wait(200);
    int32_t least = VALUE_TOP, most = 0;
    for (uint32_t n = 0; n < 200; n++) { wait(20); int32_t v = is(0, J_FILTER); least = v < least ? v : least; most = v > most ? v : most; }
    EXPECT("and it moves as before", least >= 3900 && least < 5000 && most > 10000 && most < 11600);
    own_set(&in, NO_HOLD, K1, 9000);
    tap(FX);
    for (uint32_t n = 0; n < 150; n++) { own_set(&in, NO_HOLD, K4, 9000 + (int32_t)(n % 75) * 50); wait(20); }
    wait(500);
    tap(BACK);
    wait(200);
    least = VALUE_TOP;
    for (uint32_t n = 0; n < 200; n++) { wait(20); int32_t v = is(0, J_FILTER); least = v < least ? v : least; }
    EXPECT("a move made over it goes with the step", least < 5000);

    fresh();
    press(FX);
    own_set(&in, FX, K2, VALUE_TOP);
    EXPECT("above a hundred while held", is(0, J_FEEDBACK) == VALUE_TOP);
    let(FX);
    EXPECT("falls to 95", is(0, J_FEEDBACK) * 110 / VALUE_TOP == 95 || (is(0, J_FEEDBACK) * 110 + VALUE_TOP / 2) / VALUE_TOP == 95);

    fresh();
    tap(SCALE);
    uint32_t steps = 0;
    for (int32_t way = -1; way <= 1; way += 2) for (uint32_t n = 0; n < 40; n++) {
        uint32_t was = job_place(J_PITCH, is(0, J_PITCH));
        for (uint32_t edge = 0; edge < CLICK_EDGES; edge++) instrument_turn(&in, K7, way);
        wait(200);
        uint32_t place = job_place(J_PITCH, is(0, J_PITCH));
        steps += way > 0 && place != was;
        EXPECT("only steps of the scale", pitch_steps(&in.now, place) == (int32_t)place - 12);
    }
    EXPECT("all of them", steps == 14 && job_place(J_PITCH, is(0, J_PITCH)) == 24);

    fresh();
    colours(pad, lit);
    wait(100);
}

static uint32_t bass_in_loops(uint32_t ms)
{
    uint32_t seen = NOTE_COUNT;
    for (uint32_t until = ms_whole + ms; ms_whole < until;) { turn(); for (uint32_t n = 0; n < in.loops.soundings; n++) if (in.loops.sounding[n].part == SOUND_BASS) seen = in.loops.sounding[n].note; }
    return seen;
}
static uint32_t struck_since(uint32_t from, uint32_t part, uint32_t notes[8], uint32_t at[8])
{
    uint32_t found = 0;
    for (uint32_t n = (uint16_t)(in.recents - from); n; n--) { const recent_t *r = &in.recent[(uint16_t)(in.recents - n) % RECENT_COUNT]; if (r->part == part && found < 8u) { notes[found] = r->note; at[found++] = r->tick; } }
    return found;
}

static void three_from_the_low_keys(void)
{
    uint32_t notes[8], at[8];
    fresh();
    tap_pad(0);
    for (uint32_t n = 0; n < 4; n++) { key(LOW_KEYS, 200); wait(300); }
    tap_pad(0);
    uint32_t plain = bass_in_loops(1200);
    EXPECT("the loop as it is", plain < 128u);
    press(GLOBE);
    wait(400);
    instrument_key(&in, LOW_G, 100);
    let(GLOBE);
    uint32_t was = in.recents;
    key(LOW_KEYS + 7, 60);
    wait(600);
    EXPECT("LIVE moves the loops and the key itself is silent", bass_in_loops(1200) == plain + 7u && in.recents == was);
    instrument_key(&in, LOW_G, 0);
    wait(600);
    EXPECT("let go: as before", bass_in_loops(1200) == plain);

    fresh();
    in.now.sound = in.route.sound = SOUND_STAB;
    press(PATCH);
    wait(400);
    instrument_key(&in, LOW_AS, 100);
    key(LOW_KEYS + 5, 80);
    instrument_key(&in, LOW_AS, 0);
    let(PATCH);
    key(LOW_F, 60);
    EXPECT("a sound as a drum", in.now.sung[LOW_F] == SOUND_STAB + 1u && in.now.sung_note[LOW_F] == in.next_note && in.sung[LOW_F].waits && in.sung[LOW_F].part == SOUND_STAB);
    wait(300);
    EXPECT("it ends by itself", !in.sung[LOW_F].waits);
    key(LOW_FS, 60);
    EXPECT("only that one", !in.now.sung[LOW_FS]);
    tap(BACK);
    EXPECT("one step takes it off", !in.now.sung[LOW_F]);

    fresh();
    press(PATCH);
    wait(400);
    instrument_key(&in, LOW_B, 100);
    for (uint32_t n = 0; n < 3; n++) { key(LOW_KEYS + 2 * n, 100); wait(100); }
    instrument_key(&in, LOW_B, 0);
    let(PATCH);
    EXPECT("three notes kept", in.phrase.count == 3 && in.phrase.sound == SOUND_BASS);
    wait(500);
    uint32_t from = in.recents;
    key(LOW_KEYS + 12, 900);
    uint32_t found = struck_since(from, SOUND_BASS, notes, at);
    EXPECT("one key plays them, higher", found == 3 && notes[0] == in.phrase.note[0].note + 12u && notes[1] == notes[0] + 2u && notes[2] == notes[0] + 4u);
    for (uint32_t n = 1; n <= 3; n++) EXPECT("each as long as it was played", in.recent[(uint16_t)(in.recents - n) % RECENT_COUNT].length < 400u);
    EXPECT("in time", found == 3 && at[1] - at[0] == (uint32_t)(in.phrase.note[1].at - in.phrase.note[0].at) && at[2] - at[1] == (uint32_t)(in.phrase.note[2].at - in.phrase.note[1].at));
    from = in.recents;
    key(LOW_KEYS, 120);
    wait(900);
    EXPECT("let go: it stops, and nothing hangs", struck_since(from, SOUND_BASS, notes, at) == 1 && !phrase_sounds(in.phrases) && in.recent[(uint16_t)(in.recents - 1u) % RECENT_COUNT].length);
    press(PATCH);
    wait(400);
    key(LOW_B, 60);
    let(PATCH);
    from = in.recents;
    key(LOW_KEYS, 700);
    EXPECT("nothing played: the keys are keys again", !in.phrase.count && struck_since(from, SOUND_BASS, notes, at) == 1);
    tap(BACK);
    EXPECT("one step brings the phrase back", in.phrase.count == 3);
}

static void every_job_has_a_place(void)
{
    for (uint32_t job = 1; job < J_COUNT; job++) {
        uint32_t places = job == J_SOUND || job == J_KIT;
        for (uint32_t page = 0; page < PAGE_COUNT; page++) for (uint32_t side = 0; side < 2; side++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) places += MAP[page][side][c] == job;
        for (uint32_t number = SND_BANK_FIRST; number <= SND_BANK_LAST; number++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) places += SND_BANK[number][c] == job;
        if (!places) printf("no place for %s\n", JOB[job].name);
        EXPECT("every job is on the panel", places);
    }
}

static void a_roll_ends(void)
{
    fresh();
    in.now.sound = in.route.sound = SOUND_PAD;
    in.now.chords = 1u << SOUND_PAD;
    for (uint32_t n = 0; n < 16; n++) { key(LOW_KEYS + n, 10); wait(3); }
    in.now.value[0][J_ROLL] = place_value(J_ROLL, 1);
    wait(3000);
    EXPECT("a roll repeats the last beat", in.again_on);
    uint32_t held = 0;
    in.now.value[0][J_ROLL] = 0;
    wait(1500);
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) held += rig.part[s].voices[v].gate;
    EXPECT("every note of a roll ends", !in.again_on && !held);
    in.now.value[0][J_ROLL] = VALUE_TOP;
    key(LOW_KEYS, 20);
    wait(600);
    EXPECT("a note just played rolls", in.again_on);
    press(BACK); tap(PLAY); let(BACK);
    wait(700);
    held = 0;
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) held += rig.part[s].voices[v].gate;
    EXPECT("< with PLAY ends a roll", !in.again_on && !held);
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
        for (uint32_t s = 0; s < SOUND_COUNT; s++) for (uint32_t j = 0; j < J_IN_SET; j++) EXPECT("values stay in range", in.now.value[s][j] >= 0);
        EXPECT("sound stays finite", left[0] == left[0] && snd_abs(left[0]) < 4.0f);
    }
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (keys >> k & 1u) instrument_key(&in, k, 0);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons >> b & 1u) instrument_button(&in, b, 0);
    for (uint32_t p = 0; p < PAD_COUNT; p++) if (pads >> p & 1u) instrument_pad(&in, p, 0);
    if (in.loops.take != NO_PAD) tap(REC);
    if (plays(&in)) tap(PLAY);
    press(BACK); tap(PLAY); let(BACK);
    wait(1500);
    uint32_t held = 0;
    for (uint32_t s = 0; s < SND_KINDS; s++) for (uint32_t v = 0; v < rig.part[s].count; v++) held += rig.part[s].voices[v].gate;
    EXPECT("no note hangs", !held && !in.loops.soundings);
    EXPECT("the KO's notes all end", ko_on <= ko_off);
}

static void printed_keys(void)
{
    static const uint16_t PRINTED[RATE_KEYS] = {960, 640, 480, 320, 240, 160, 120, 80};
    uint32_t notes[8];
    uint32_t at[8];
    fresh();
    for (uint32_t n = 0; n < RATE_KEYS; n++) {
        press(NOTE_REPEAT);
        uint32_t from = in.recents;
        instrument_key(&in, FIRST_RATE_KEY + n, 100);
        EXPECT("every rate key sets its rate at the press", in.now.repeats && in.repeat.on && REPEAT_TICKS[in.repeat.rate] == PRINTED[n]);
        wait(30);
        instrument_key(&in, FIRST_RATE_KEY + n, 0);
        let(NOTE_REPEAT);
        EXPECT("no note, and REPEAT stays on", in.recents == from && in.now.repeats && in.repeat.rate == RATE_OF_KEY[n]);
    }
    press(NOTE_REPEAT);
    uint32_t from = in.recents;
    key(FIRST_RATE_KEY + RATE_KEYS, 60);
    EXPECT("the other upper keys play on", struck_since(from, SOUND_BASS, notes, at) == 1);
    let(NOTE_REPEAT);
    fresh();
    beat_loop(0);
    from = in.recents;
    instrument_key(&in, RESET_KEY, 100);
    wait(50);
    press(GLOBE);
    wait(400);
    instrument_key(&in, RESET_KEY, 0);
    let(GLOBE);
    EXPECT("RESET alone is a note, and stays one", state(0) == LOOP_PLAYING && struck_since(from, SOUND_BASS, notes, at) == 1 && !in.choices && !in.key[RESET_KEY].count);
}

static void holds_are_no_taps(void)
{
    for (uint32_t held = 0; held < 3u; held++) {
        fresh();
        wait(2000);
        for (uint32_t n = 0; n < 4u; n++) { instrument_button(&in, GLOBE, 1); wait(80); instrument_button(&in, GLOBE, 0); wait(320); }
        uint32_t bpm = in.beat.bpm;
        EXPECT("four taps are a tempo", bpm > 149000u && bpm < 151000u);
        wait(300u + 400u * held);
        for (uint32_t twice = 0; twice < 2u; twice++) {
            instrument_button(&in, GLOBE, 1);
            wait(held == 1u ? 60u : 600u);
            if (held == 1u) { instrument_key(&in, LOW_CS, 100); wait(40); instrument_key(&in, LOW_CS, 0); }
            instrument_button(&in, GLOBE, 0);
            EXPECT("GLOBE held, or used, is no tap", in.beat.bpm == bpm);
            wait(200);
        }
    }
}

static uint32_t struck_at[64], struck_count;
static void odd_steps(uint32_t groove, uint32_t swing)
{
    fresh();
    tap_pad(0);
    for (uint32_t n = 0; n < 8u; n++) { key(0, 40); wait(85); }
    tap_pad(0);
    in.loops.loop[0].quantise = 128;
    in.loops.loop[0].swing = (uint8_t)swing;
    in.now.value[0][J_GROOVE] = (int16_t)groove;
    value_changed(&in, 0, J_GROOVE);
    wait(2000);
    struck_count = 0;
    uint32_t hits = in.agains;
    for (uint32_t n = 0; n < 6000u && struck_count < 32u; n++) { turn(); for (; hits != in.agains; hits++) struck_at[struck_count++ % 64u] = in.again[hits % AGAIN_COUNT].tick - in.loops.top; }
}

static void groove_moves_all_loops(void)
{
    static const struct { uint32_t groove, swing, late; } SET[] = {{0, 0, 0}, {VALUE_TOP, 0, 120}, {VALUE_TOP / 2, 0, 60}, {VALUE_TOP / 2, 100, 100}, {VALUE_TOP, 30, 120}};
    for (uint32_t s = 0; s < sizeof SET / sizeof SET[0]; s++) {
        odd_steps(SET[s].groove, SET[s].swing);
        uint32_t odd = 0, wrong = 0;
        for (uint32_t n = 0; n < struck_count && n < 64u; n++) {
            uint32_t in_pair = struck_at[n] % 480u;
            if (in_pair < 180u) wrong += in_pair > 2u; else { odd++; wrong += in_pair + 2u < 240u + SET[s].late || in_pair > 242u + SET[s].late; }
        }
        EXPECT("the later sixteenths stand where the largest swing puts them", struck_count >= 16u && odd && !wrong);
    }
}

static void the_gate_of_repeat(void)
{
    static uint32_t rings[3];
    for (uint32_t g = 0; g < 3u; g++) {
        fresh();
        in.now.repeats = 1;
        in.now.value[0][J_REPEAT_RATE] = (int16_t)place_value(J_REPEAT_RATE, 1);
        in.now.value[0][J_REPEAT_GATE] = (int16_t)(g * VALUE_TOP / 2u);
        repeat_set(&in);
        instrument_key(&in, LOW_AS, 110);
        wait(1000);
        for (uint32_t n = 0; n < 2000u; n++) { turn(); float most = 0.0f; for (uint32_t k = 0; k < SND_BLOCK; k++) if (snd_abs(left[k]) > most) most = snd_abs(left[k]); rings[g] += most > 0.003f; }
        instrument_key(&in, LOW_AS, 0);
    }
    if (!(rings[0] * 2u < rings[2] && rings[0] < rings[1])) printf("rings %u %u %u\n", rings[0], rings[1], rings[2]);
    EXPECT("GATE shortens what REPEAT strikes, and fully open lets it ring", rings[0] * 2u < rings[2] && rings[0] < rings[1]);
}

static void a_gate_cuts_its_own_strike(void)
{
    fresh();
    in.now.repeats = 1;
    in.now.value[0][J_REPEAT_RATE] = (int16_t)place_value(J_REPEAT_RATE, 1);
    in.now.value[0][J_REPEAT_GATE] = VALUE_TOP / 2;
    repeat_set(&in);
    tap_pad(0);
    instrument_key(&in, LOW_AS, 110);
    wait(100);
    while (!in.repeat_offs) turn();
    uint32_t drum = (uint32_t)__builtin_ctz(in.repeat_offs), off = in.repeat_off[drum];
    loop_plays(&in, instrument_tick(&in), DRUM_PART, drum, 100, 5);
    while ((int32_t)(instrument_tick(&in) - off) < 4) turn();
    EXPECT("a loop's hit on the same drum rings through the gate", rig.drums.voice[drum].choke > 0.5f);
    wait(1900);
    instrument_key(&in, LOW_AS, 0);
    tap_pad(0);
    uint32_t gated = 0, all = 0;
    for (uint32_t n = in.loops.chain[in.loops.loop[0].chain].head; n != NO_NOTE; n = in.loops.note[n].next) { all++; gated += in.loops.note[n].by_hand & BY_GATE && in.loops.note[n].length < REPEAT_TICKS[1]; }
    if (gated != all) printf("%u of %u gated\n", gated, all);
    EXPECT("the take knows what the gate cut", all > 3u && gated == all);
    in.now.repeats = 0;
    repeat_set(&in);
    recent_t *last = &in.recent[(in.recents - 1u) % RECENT_COUNT];
    EXPECT("and so does what was just played", last->part == DRUM_PART && last->source == RECENT_GATED);
    in.loops.any_beat = 1;
    just_played(&in, 5);
    uint32_t kept = 0, cut = 0;
    if (loop_full(&in.loops.loop[5])) for (uint32_t n = in.loops.chain[in.loops.loop[5].chain].head; n != NO_NOTE; n = in.loops.note[n].next) { kept++; cut += (in.loops.note[n].by_hand & BY_GATE) != 0; }
    if (!kept || kept != cut) printf("%u kept, %u cut\n", kept, cut);
    EXPECT("and the loop made of it", kept && kept == cut);
    loop_empty(&in.loops, 5, instrument_tick(&in));
    uint32_t cuts = 0, was = 0;
    for (uint32_t n = 0; n < 4000u; n++) { turn(); uint32_t open = rig.drums.voice[drum].choke > 0.5f; cuts += was && !open; was = open; }
    EXPECT("and the loop cuts there too", cuts > 3u);
}

static float loop_at_level(int32_t level)
{
    fresh();
    beat_loop(0);
    hand_turns(&in, own_key(0, OWN_LEVEL), level);
    wait(2500);
    float most = 0.0f;
    for (uint32_t n = 0; n < 3000u; n++) { turn(); for (uint32_t k = 0; k < SND_BLOCK; k++) if (snd_abs(left[k]) > most) most = snd_abs(left[k]); }
    return most;
}

static void a_loops_level_is_a_level(void)
{
    float whole = loop_at_level(OWN_NO_GAIN), half = loop_at_level(OWN_NO_GAIN / 2), nearly = loop_at_level(OWN_NO_GAIN / 8), off = loop_at_level(0);
    int right = whole > 0.01f && half < 0.35f * whole && half > 0.15f * whole && nearly < 0.04f * whole && off < 0.001f;
    if (!right) printf("levels %g %g %g %g\n", (double)whole, (double)half, (double)nearly, (double)off);
    EXPECT("half the way is a quarter of the loudness, almost shut is almost nothing", right);
}

static uint32_t takes_of(uint32_t pad, uint32_t part, uint32_t note)
{
    uint32_t found = 0;
    if (loop_full(&in.loops.loop[pad])) for (uint32_t n = in.loops.chain[in.loops.loop[pad].chain].head; n != NO_NOTE; n = in.loops.note[n].next) found += in.loops.note[n].part == part && in.loops.note[n].note == note;
    return found;
}

static uint32_t worst_resample_gap(uint32_t from, uint32_t to, uint32_t part)
{
    const loop_t *a = &in.loops.loop[from], *b = &in.loops.loop[to];
    uint32_t worst = 0;
    for (uint32_t n = in.loops.chain[b->chain].head; n != NO_NOTE; n = in.loops.note[n].next) {
        if (in.loops.note[n].part != part) continue;
        uint32_t place = (uint32_t)(b->origin - a->origin + in.loops.note[n].at + loop_shift(&in.loops, b, &in.loops.note[n])) % a->content, near = a->content;
        for (uint32_t m = in.loops.chain[a->chain].head; m != NO_NOTE; m = in.loops.note[m].next) {
            uint32_t away = (place + 2u * a->content - (uint32_t)(in.loops.note[m].at + loop_shift(&in.loops, a, &in.loops.note[m]))) % a->content;
            if (away > a->content / 2u) away = a->content - away;
            if (away < near) near = away;
        }
        if (near > worst) worst = near;
    }
    return worst;
}

static uint32_t sounding_of(uint32_t pad)
{
    uint32_t found = 0;
    for (uint32_t n = 0; n < in.loops.soundings; n++) found += in.loops.sounding[n].pad == pad;
    return found;
}

static void press_resample(void) { press(GLOBE); wait(400); key(LOW_FS, 40); let(GLOBE); }

static void resample_takes_the_loops_together(void)
{
    fresh();
    beat_loop(0);
    uint32_t drum = in.loops.note[in.loops.chain[in.loops.loop[0].chain].head].note;
    press_resample();
    EXPECT("armed and said", in.resample && in.notice == SAYS_RESAMPLE);
    bass_loop(1);
    EXPECT("the take has the loop's drum and the hand's key", takes_of(1, DRUM_PART, drum) >= 3u && notes_in(1) > takes_of(1, DRUM_PART, drum));
    EXPECT("where the loop plays them", worst_resample_gap(0, 1, DRUM_PART) <= 2u);
    EXPECT("one take only", !in.resample);
    bass_loop(2);
    EXPECT("the next take is the hand's own", notes_in(2) && !takes_of(2, DRUM_PART, drum));
    press_resample();
    press_resample();
    EXPECT("twice takes it back", !in.resample && in.notice == SAYS_PLAIN_TAKE);
    bass_loop(3);
    EXPECT("and nothing is gathered", !takes_of(3, DRUM_PART, drum));
    loop_mute(&in.loops, 0, instrument_tick(&in));
    loop_mute(&in.loops, 1, instrument_tick(&in));
    loop_mute(&in.loops, 2, instrument_tick(&in));
    loop_mute(&in.loops, 3, instrument_tick(&in));
    press_resample();
    bass_loop(4);
    EXPECT("a muted loop is not taken", !takes_of(4, DRUM_PART, drum));
    loop_mute(&in.loops, 0, instrument_tick(&in));
    in.loops.loop[0].own[OWN_LEVEL] = 0;
    press_resample();
    bass_loop(5);
    EXPECT("nor one turned to nothing", !takes_of(5, DRUM_PART, drum));
    in.loops.loop[0].own[OWN_LEVEL] = OWN_NO_GAIN;
    press_resample();
    tap(BACK);
    wait(100);
    EXPECT("armed stays until a take or a clear", in.resample);
    clear_all(&in);
    EXPECT("clear all ends it", !in.resample);
    press_resample();
    tap_pad(6); key(20, 60); wait(200); tap(BACK); wait(100);
    press_resample();
    EXPECT("armed again after a take thrown away", in.resample && in.notice == SAYS_RESAMPLE);
    fresh();
    beat_loop(0);
    press_resample();
    for (uint32_t n = 0; n < 4000u && sounding_of(0); n++) turn();
    for (uint32_t n = 0; n < 4000u && !sounding_of(0); n++) turn();
    wait(20);
    tap_pad(1);
    wait(700);
    tap_pad(1);
    uint32_t start = 0;
    if (loop_full(&in.loops.loop[1])) for (uint32_t n = in.loops.chain[in.loops.loop[1].chain].head; n != NO_NOTE; n = in.loops.note[n].next) start += in.loops.note[n].part == DRUM_PART && in.loops.note[n].at < TICKS_A_STEP && in.loops.note[n].length < TICKS_A_STEP;
    EXPECT("a hit heard just before the pad opens the take", start == 1u);
    fresh();
    bass_loop(0);
    uint32_t part = in.loops.note[in.loops.chain[in.loops.loop[0].chain].head].part, low = in.loops.note[in.loops.chain[in.loops.loop[0].chain].head].note;
    for (uint32_t n = in.loops.chain[in.loops.loop[0].chain].head; n != NO_NOTE; n = in.loops.note[n].next) in.loops.note[n].at = (uint16_t)(in.loops.note[n].at + 40u);
    loop_shifts(&in.loops, 0, instrument_tick(&in));
    in.loops.loop[0].transpose = 3;
    in.loops.loop[0].own[OWN_LEVEL] = OWN_NO_GAIN / 2;
    press_resample();
    for (uint32_t n = 0; n < 4000u && !sounding_of(0); n++) turn();
    for (uint32_t n = 0; n < 4000u && sounding_of(0); n++) turn();
    wait(100);
    tap_pad(1); wait(2000); tap_pad(1);
    uint32_t soft = 0, timed = 0;
    if (loop_full(&in.loops.loop[1])) for (uint32_t n = in.loops.chain[in.loops.loop[1].chain].head; n != NO_NOTE; n = in.loops.note[n].next) { soft += in.loops.note[n].velocity < 60u; timed += in.loops.note[n].length > 4u && in.loops.note[n].length < 400u; }
    EXPECT("a sound's loop comes as it is heard: moved, softer, as long", takes_of(1, part, low + 3u) >= 3u && !takes_of(1, part, low) && soft == notes_in(1) && timed == notes_in(1));
    EXPECT("and off the grid as it was, not pulled twice", worst_resample_gap(0, 1, part) <= 2u);
    fresh();
    beat_loop(0);
    bass_loop(1);
    uint32_t own = in.loops.note[in.loops.chain[in.loops.loop[1].chain].head].note, owned = notes_in(1), struck = in.loops.note[in.loops.chain[in.loops.loop[0].chain].head].note;
    EXPECT("an overdub", loops_overdub(&in.loops, 1));
    press_resample();
    wait(2500);
    EXPECT("an overdub takes the other loops and not itself", takes_of(1, DRUM_PART, struck) >= 4u && takes_of(1, part, own) == owned);
    fresh();
    press_resample();
    tap_pad(6);
    key(20, 60);
    wait(400);
    instrument_pad(&in, 6, 100);
    EXPECT("over as soon as its take is", !in.resample);
    instrument_pad(&in, 6, 0);
}

static void second_press_latches_held_or_not(void)
{
    for (uint32_t held = 40; held < 1200u; held += 380u) {
        fresh();
        tap(NOTE_REPEAT); wait(60);
        press(NOTE_REPEAT);
        EXPECT("latched at the second press", in.now.repeats && in.repeat.latch);
        wait(held); let(NOTE_REPEAT);
        EXPECT("and after it", in.now.repeats && in.repeat.latch);
        wait(600); tap(NOTE_REPEAT);
        EXPECT("the next tap ends it", !in.now.repeats && !in.repeat.latch);
    }
}

static void a_patch_gets_its_own_number_back(void)
{
    uint32_t tried = 0;
    for (uint32_t family = 0; family < SND_FAMILIES; family++) for (uint32_t place = 0; place < SND_FAMILY_PLACES; place++) for (uint32_t kind = 0; kind < SOUND_DRUMS; kind++) {
        const snd_sound_t *at = SOUND_AT(kind, family, place);
        if (!at) continue;
        fresh();
        value_put(&in, kind, J_SOUND, (int32_t)at->number);
        wait(200);
        float interval = rig.part[kind].target[SND_INTERVAL], speed = rig.part[kind].patch.speed;
        for (uint32_t job = 0; job < 2u; job++) {
            uint32_t j = job ? J_SPEED : J_INTERVAL;
            int32_t was = in.now.value[kind][j];
            value_put(&in, kind, j, was > VALUE_MIDDLE ? 0 : VALUE_TOP);
            EXPECT("turned away", job ? rig.part[kind].patch.speed != speed : rig.part[kind].target[SND_INTERVAL] != interval);
            value_put(&in, kind, j, was);
        }
        EXPECT("and back, the patch has its own numbers", rig.part[kind].target[SND_INTERVAL] == interval && rig.part[kind].patch.speed == speed);
        tried++;
    }
    EXPECT("some sounds were tried", tried);
}

static void a_number_that_is_gone_is_a_passed_one(void)
{
    fresh();
    in.now.value[0][J_KIT] = 9999;
    EXPECT("the second family's first kit", kit_first(1) == SND_KIT_NUMBER[KIT_AT(1, 0)]);
    EXPECT("a kit", SND_KIT_NUMBER[set_kit(&in.now)] == kit_first(0));
    for (uint32_t kind = 0; kind < SOUND_DRUMS; kind++) { in.now.value[kind][J_SOUND] = 9999; EXPECT("a sound", set_sound(&in.now, kind)->number == sound_first(kind, 0)); }
}

static void a_patch_delay_is_a_panel_value(void)
{
    fresh();
    const snd_sound_t *own = set_sound(&in.now, SOUND_LEAD);
    EXPECT("a sound starts with its patch's delay", in.now.value[SOUND_LEAD][J_DELAY] == own->patch.delay && sound_base(&own->patch, J_DELAY) == own->patch.delay);
    in.now.value[SOUND_LEAD][J_DELAY] = 777;
    rig_sound(in.rig, &in.now, SOUND_LEAD);
    float part = snd_part_of(777);
    EXPECT("a sound's delay opens on its rig send", in.rig->to_delay[SOUND_LEAD].target > part * part * 0.99f && in.rig->to_delay[SOUND_LEAD].target < part * part * 1.01f);
}

static void a_note_right_after_a_setup_has_its_sound(void)
{
    for (uint32_t kind = 0; kind < SOUND_DRUMS; kind++) {
        fresh();
        in.moment[1] = in.now;
        in.moment[1].used = 1;
        in.moment[1].value[kind][J_SOUND] = (int16_t)sound_first(kind, 1);
        const snd_patch_t *want = &snd_sound_numbered(sound_first(kind, 1))->patch;
        EXPECT("another sound", want != &set_sound(&in.now, kind)->patch);
        moment_call(&in, 1);
        strike(&in, instrument_tick(&in), kind, 60, 100, SND_LIVE);
        EXPECT("the note has the new sound at once", rig.part[kind].patch.decay == want->decay && rig.part[kind].patch.cutoff == want->cutoff);
        EXPECT("the others come one a block", in.anew);
        for (uint32_t n = 0; n < 6u; n++) turn();
        EXPECT("and soon", !in.anew);
        for (uint32_t other = 0; other < SOUND_DRUMS; other++) if (other != kind) EXPECT("all have it soon", rig.part[other].patch.decay == set_sound(&in.now, other)->patch.decay);
    }
}

static int32_t setup_and_back(uint32_t blocks, uint32_t phase)
{
    fresh();
    beat_loop(0);
    hand_turns(&in, own_key(0, OWN_LEVEL), 9000);
    line_t *e = lines_begin(&in.lines, sound_key(SOUND_BASS, J_FILTER), 0, 3000, 0, in.loops.step);
    e->loop_born = in.loops.loop[0].born;
    EXPECT("a move", line_moves(&in.lines, e, 960, 0, 3000) && line_adds(&in.lines, e, 480, 5000));
    wait(700 + phase);
    in.moment[1] = in.now;
    in.moment[1].used = 1;
    in.moment[1].value[SOUND_BASS][J_FILTER] = 12000;
    act_asked(&in, ACT_CALL, 1);
    for (uint32_t n = 0; n < 3u; n++) { int32_t was = in.now.value[SOUND_BASS][J_FILTER]; turn(); EXPECT("until it turns the old setup stands whole", n == 2u || (was != 12000 && in.now.value[SOUND_BASS][J_FILTER] != 12000)); }
    EXPECT("the setup's own value stands after two blocks", in.now.value[SOUND_BASS][J_FILTER] == 12000);
    for (uint32_t n = 0; n < blocks; n++) { turn(); EXPECT("no move of the old setup writes into the new one", in.now.value[SOUND_BASS][J_FILTER] == 12000); }
    instrument_button(&in, BACK, 1); wait(30); instrument_button(&in, BACK, 0);
    wait(6);
    EXPECT("taken back, the move runs again", e->state == LINE_ON && line_runs(e) && !in.acting);
    wait(400);
    return in.now.value[SOUND_BASS][J_FILTER];
}

static void a_setup_comes_in_two_steps(void)
{
    for (uint32_t phase = 0; phase < 24u; phase++) for (uint32_t blocks = 0; blocks < 5u; blocks++) { int32_t value = setup_and_back(blocks, phase); EXPECT("and writes its own values", value >= 2900 && value <= 5100); }
    fresh();
    in.moment[1] = in.moment[2] = in.now;
    in.moment[1].used = in.moment[2].used = 1;
    in.moment[1].value[SOUND_BASS][J_FILTER] = 12000;
    in.moment[2].value[SOUND_BASS][J_FILTER] = 2000;
    int32_t was = in.now.value[SOUND_BASS][J_FILTER];
    moment_call(&in, 1);
    moment_call(&in, 2);
    undo(&in);
    EXPECT("two at once are two steps", in.now.value[SOUND_BASS][J_FILTER] == 12000 && was != 12000);
    for (uint32_t hand = 0; hand < 5u; hand++) {
        moment_call(&in, 1 + hand % 2u);
        if (hand == 0) instrument_turn(&in, 0, 2);
        if (hand == 1) instrument_pad(&in, 0, 90);
        if (hand == 2) instrument_fader(&in, 0, 700);
        if (hand == 3) instrument_button(&in, SEQ, 1);
        if (hand == 4) instrument_button(&in, SEQ, 0);
        EXPECT("a hand after a setup finds it finished", !in.acting);
        wait(50);
    }
}

static void a_setup_keeps_away_from_many_notes(void)
{
    fresh();
    in.moment[1] = in.now;
    in.moment[1].used = 1;
    in.moment[1].value[SOUND_BASS][J_FILTER] = 12000;
    act_asked(&in, ACT_CALL, 1);
    turn();
    uint32_t blocks = 0;
    for (; in.now.value[SOUND_BASS][J_FILTER] != 12000 && blocks < 40u; blocks++) { in.hits = 8; turn(); }
    EXPECT("beside many notes a step waits, three blocks at most", blocks == 8u);
    wait(20);
    act_asked(&in, ACT_CALL, 1);
    instrument_key(&in, 30, 100);
    EXPECT("a note does not wait for it", in.acting == ACT_CALL);
    act_asked(&in, ACT_UNDO, 0);
    EXPECT("a second press finishes the first", in.acting == ACT_UNDO && in.swapped == SWAPPED_MOMENT);
}

static void a_chosen_wave_lights_and_goes_back(void)
{
    static screen_view_t shown;
    uint8_t lit[BUTTON_COUNT];
    fresh();
    instrument_button(&in, PARA, 1);
    wait(400);
    instrument_key(&in, 1, 100);
    wait(30);
    instrument_key(&in, 1, 0);
    instrument_button(&in, PARA, 0);
    wait(50);
    lights_buttons(&in, &shown, lit);
    EXPECT("a wave chosen under PARA leaves its light faint", inside_chosen(&in.now, in.now.sound) && lit[PARA] == FAINT);
    instrument_button(&in, BACK, 1);
    wait(30);
    instrument_button(&in, PARA, 1);
    wait(30);
    instrument_button(&in, PARA, 0);
    instrument_button(&in, BACK, 0);
    wait(50);
    lights_buttons(&in, &shown, lit);
    EXPECT("UNDO and PARA give the patch its own wave back", !inside_chosen(&in.now, in.now.sound) && lit[PARA] == DARK);
}

static void feedback_never_stays_above(void)
{
    for (uint32_t last = 0; last < 300u; last += 30u) {
        fresh();
        instrument_button(&in, FX, 1);
        wait(400);
        for (uint32_t n = 0; n < 60u; n++) { instrument_turn(&in, K2, 300); wait(8); }
        EXPECT("held it goes to the top", in.now.value[0][J_FEEDBACK] == VALUE_TOP);
        instrument_button(&in, FX, 0);
        for (uint32_t ms = 0; ms < last; ms += 8u) { instrument_turn(&in, K2, 300); wait(8); }
        wait(20);
        EXPECT("let go it falls to 95, also under a hand that turns on", in.now.value[0][J_FEEDBACK] <= (VALUE_TOP * 95 + 55) / 110);
    }
}

static void clear_all_lets_a_held_echo_throw_go(void)
{
    fresh();
    press(FX);
    instrument_key(&in, LOW_D, 100);
    wait(20);
    for (uint32_t n = 0; n < 60u; n++) { instrument_turn(&in, K2, 300); wait(8); }
    let(FX);
    EXPECT("the throw holds the feedback up", rig.thrown[SND_TRACK_DRUMS] && in.now.value[0][J_FEEDBACK] == VALUE_TOP);
    press(GLOBE);
    instrument_key(&in, RESET_KEY, 100);
    wait(20);
    EXPECT("CLEAR ALL ends the throw", !rig.thrown[SND_TRACK_DRUMS] && !in.echo_thrown);
    EXPECT("and its feedback falls to 95", in.now.value[0][J_FEEDBACK] == (VALUE_TOP * 95 + 55) / 110);
    instrument_key(&in, RESET_KEY, 0);
    let(GLOBE);
    instrument_key(&in, LOW_D, 0);
}

static void a_drum_s_send_lights_fx(void)
{
    static screen_view_t shown;
    uint8_t lit[BUTTON_COUNT];
    fresh();
    wait(20);
    lights_buttons(&in, &shown, lit);
    EXPECT("clean is dark", lit[FX] == DARK);
    in.now.drum[3][K1] = VALUE_TOP / 2;
    lights_buttons(&in, &shown, lit);
    EXPECT("a drum's send is not clean", lit[FX] == BRIGHT);
    instrument_button(&in, FX, 1); wait(20); instrument_button(&in, FX, 0); wait(700);
    lights_buttons(&in, &shown, lit);
    EXPECT("and the tap takes it back", lit[FX] == DARK && in.now.drum[3][K1] == drum_base(&in.now, 3, K1));
}

static void a_sound_with_its_own_echo_is_clean(void)
{
    static screen_view_t shown;
    uint8_t lit[BUTTON_COUNT];
    for (uint32_t n = 0; n < SND_SOUNDS; n++) {
        const snd_sound_t *at = &SND_SOUND[n];
        if (at->patch.kind >= SOUND_DRUMS || at->patch.delay == (uint32_t)job_base(J_DELAY)) continue;
        fresh();
        value_put(&in, at->patch.kind, J_SOUND, (int32_t)at->number);
        wait(20);
        lights_buttons(&in, &shown, lit);
        EXPECT("the echo a sound comes with is clean", lit[FX] == DARK && in.now.value[at->patch.kind][J_DELAY] == (int32_t)at->patch.delay);
        value_to(&in, sound_key(at->patch.kind, J_DELAY), 0);
        lights_buttons(&in, &shown, lit);
        EXPECT("without it it is not", lit[FX] == BRIGHT);
    }
}

static void small_rules_of_sound(void)
{
    fresh();
    uint32_t lower = 0;
    for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t s = 0; s < SND_SOUNDS; s++) {
        set_t set = in.now;
        set.value[0][J_KIT] = (int16_t)SND_KIT_NUMBER[kit];
        if (SND_SOUND[s].patch.kind == SOUND_BASS) set.value[0][J_SOUND] = (int16_t)SND_SOUND[s].number;
        for (int32_t v = VALUE_MIDDLE; v <= VALUE_TOP; v += 97) { set.value[0][J_GATE_PUMP] = (int16_t)v; lower += pulse_value(&set) < VALUE_MIDDLE; }
    }
    EXPECT("PUMP never turns into the other half", !lower);
    fresh();
    for (uint32_t q = 0; q < LATER_COUNT; q++) in.later[q] = (later_t){instrument_tick(&in) + 1000000u, SOUND_BASS, 40, 0, 2, SND_LIVE};
    in.again[0] = (recent_t){.tick = instrument_tick(&in) - 960u, .part = SOUND_BASS, .note = 52, .velocity = 100, .source = SND_LIVE};
    in.agains = 1;
    in.again_at = instrument_tick(&in) - 960u;
    in.again_length = 240;
    in.again_on = 1;
    uint32_t held = 0;
    for (uint32_t n = 0; n < 700u; n++) { again_run(&in, instrument_tick(&in) + n, instrument_tick(&in) + n + 1u); snd_rig_block(&rig, left, right, SND_BLOCK); for (uint32_t k = 0; k < SND_BLOCK; k++) held += snd_abs(left[k]) > 1e-3f; }
    EXPECT("a roll starts no note whose end finds no place", !held);
}

static void a_bank_turns_its_own_sound_and_comes_back(void)
{
    enum { FIELDS = __builtin_offsetof(snd_patch_t, kind) / 4 };
    typedef struct { snd_patch_t patch; float target[SND_CONTROLS]; } heard_as_t;
#define HEARD_AS(to) do { memset(&(to), 0, sizeof(to)); memcpy(&(to).patch, &rig.part[s].patch, sizeof(snd_patch_t)); memcpy((to).target, rig.part[s].target, sizeof (to).target); } while (0)
    static heard_as_t was, low, high, is;
    fresh();
    for (uint32_t n = 0; n < SND_VERSIONS * SND_PASSED_COUNT; n++) {
        uint32_t number = n / SND_PASSED_COUNT * SND_A_VERSION + SND_BANK_FIRST + n % SND_PASSED_COUNT;
        const snd_sound_t *at = snd_sound_numbered(number);
        EXPECT("a bank belongs to a sound", at != 0);
        if (!at) continue;
        uint32_t s = at->patch.kind, dead = 0, lost = 0, others = 0;
        in.now.sound = in.route.sound = (uint8_t)s;
        value_put(&in, s, J_SOUND, (int32_t)number);
        wait(60);
        HEARD_AS(was);
        for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
            what_t w = what_at(&in, PARA, c);
            others += w.job != sound_bank(number)[c] || w.sound != s;
            value_put(&in, s, w.job, 0); wait(3);
            HEARD_AS(low);
            value_put(&in, s, w.job, VALUE_TOP); wait(3);
            HEARD_AS(high);
            if (!memcmp(&low, &high, sizeof low)) { dead++; printf("FAIL %u %s: %s turns nothing\n", number, at->name, JOB[w.job].name); }
        }
        press(BACK); press(PARA); let(PARA); let(BACK);
        wait(20);
        HEARD_AS(is);
        for (uint32_t n = 0; n < FIELDS + SND_CONTROLS; n++) {
            float before = n < FIELDS ? ((const float *)&was.patch)[n] : was.target[n - FIELDS], after = n < FIELDS ? ((const float *)&is.patch)[n] : is.target[n - FIELDS];
            if (snd_abs(after - before) > 0.02f * snd_abs(before) + 0.003f) { lost++; printf("FAIL %u %s: %s %u was %g, comes back as %g\n", number, at->name, n < FIELDS ? "field" : "target", n < FIELDS ? n : n - FIELDS, (double)before, (double)after); }
        }
        const uint8_t *small_was = &was.patch.kind, *small_is = &is.patch.kind;
        for (uint32_t n = 0; n < 7u; n++) if (small_was[n] != small_is[n]) { lost++; printf("FAIL %u %s: small field %u was %u, comes back as %u\n", number, at->name, n, small_was[n], small_is[n]); }
        EXPECT("PARA holds the bank of the sound in hand", !others);
        EXPECT("each control of a bank turns something", !dead);
        EXPECT("< and PARA give the sound back as it was", !lost);
    }
#undef HEARD_AS
}

int main(int count, char **words)
{
    uint32_t minutes = count > 1 ? (uint32_t)atoi(words[1]) : 4u;
    first_things();
    a_hanging_note_on_the_ko();
    knobs();
    long_evenings();
    holds();
    to_the_top();
    a_take_across_a_move_to_the_top();
    keys_and_holds_end();
    styles_pump();
    sounds_by_pads();
    families_by_knob();
    small_rules_of_sound();
    holds_are_no_taps();
    groove_moves_all_loops();
    the_gate_of_repeat();
    a_gate_cuts_its_own_strike();
    a_loops_level_is_a_level();
    resample_takes_the_loops_together();
    second_press_latches_held_or_not();
    a_note_right_after_a_setup_has_its_sound();
    a_setup_comes_in_two_steps();
    a_setup_keeps_away_from_many_notes();
    feedback_never_stays_above();
    clear_all_lets_a_held_echo_throw_go();
    a_chosen_wave_lights_and_goes_back();
    a_drum_s_send_lights_fx();
    a_sound_with_its_own_echo_is_clean();
    a_patch_gets_its_own_number_back();
    a_number_that_is_gone_is_a_passed_one();
    a_patch_delay_is_a_panel_value();
    keys_of_a_hold();
    both_at_once();
    echo_of_a_kit();
    a_hit_before_the_pad();
    a_short_hit_before_the_pad();
    button_and_key_at_once();
    one_click_one_place();
    fast_hands();
    pads_offered_and_stopped();
    keys_between_stop_and_play();
    pump_dial();
    printed_keys();
    taken_back();
    three_from_the_low_keys();
    every_job_has_a_place();
    a_bank_turns_its_own_sound_and_comes_back();
    a_roll_ends();
    for (uint32_t seed = 1; seed <= 6 && bad < 20; seed++) { uint32_t was = bad; random_player(seed * 7919u, minutes); if (bad != was) printf("seed %u\n", seed); }
    printf("instrument: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
