#include "test_homes.h"
static uint16_t kit_echo[SND_KITS][3];
#define KIT_ECHO kit_echo
#include "lights.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static screen_view_t view;
static uint8_t lit[BUTTON_COUNT];
static uint32_t bad, checks;
#define EXPECT(what, that) do { checks++; if (!(that) && ++bad < 30) printf("FAIL line %d: %s\n", __LINE__, what); } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)ports; (void)tick; (void)byte;
}

static void begin(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
}

static void tick(uint32_t at) { in.beat.at = (uint64_t)at << 32; }

static void quiet(void)
{
    in.ms = 5000;
    in.dead = 0;
    tick(0);
    in.loops.top = 0;
    in.beat.follows = 0;
    in.tempo_set = 0;
    in.loops.stopped = 0;
    in.loops.waits = 0;
    in.loops.take = NO_PAD;
    in.loops.backs = 0;
    in.loops.changes = 0;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) in.loops.loop[p] = LOOP_NEW;
    in.swapped = 0;
    in.route.out = 0;
    in.route.octave = 0;
    in.out.starts = in.out.runs = 0;
    in.out_mask = 0;
    in.recents = 0;
    in.now.sound = SOUND_BASS;
    in.now.arps = in.now.chords = in.now.repeats = in.now.scales = 0;
    in.now.value[0][J_LIGHT] = VALUE_TOP;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.arp[s].latch = in.arp[s].count = in.arp[s].down = 0; }
    in.repeat.latched = in.repeat.down = 0;
    in.station = 0;
    in.automation = 0;
    in.drops = 0;
    in.choices = 0;
    in.store.both_ms = 0;
    in.store.state = STORE_CLOSED;
    in.pads = in.pads_took = 0;
    in.picked = in.picked_loop = NOBODY;
    in.picked_far = 0;
    in.families = 1;
    memset(&in.places, 0, sizeof in.places);
    in.far.there = 0;
    in.far.undo = 0;
    in.far.station = 0;
    memset(in.far.state, FAR_IS_EMPTY, sizeof in.far.state);
    memset(in.far.holds, 0, sizeof in.far.holds);
    memset(in.far.groups, 0, sizeof in.far.groups);
    for (uint32_t page = 0; page < PAGE_COUNT; page++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) in.far.value[page][c] = (int16_t)job_base(job_at(page, SIDE_MC420, c));
    in.link.port = LINK_NOWHERE;
    in.controls.held = in.controls.used = 0;
    in.controls.depth = 0;
    in.controls.side = SIDE_SMK;
    memset(&view, 0, sizeof view);
    view.next_free = view.take = view.erases = SCR_NOBODY;
}

static void hold(uint32_t button)
{
    in.controls.held = 1u << button;
    in.controls.order[0] = (uint8_t)button;
    in.controls.depth = 1;
}
static void mc(void) { in.far.there = 1; in.link.port = 0; }

static int is(colour_t c, uint32_t red, uint32_t green, uint32_t blue) { return c.red == red && c.green == green && c.blue == blue; }
static int pad_is(uint32_t pad, uint32_t red, uint32_t green, uint32_t blue) { return is(light_pad(&in, &view, pad), red, green, blue); }
static int button_is(uint32_t button, uint32_t want)
{
    lights_buttons(&in, &view, lit);
    return lit[button] == want;
}

static void loop_shows(uint32_t pad, uint32_t state, uint32_t loud)
{
    view.loop[pad].state = view.loop[pad].coming = (uint8_t)state;
    view.loop[pad].loud = (uint8_t)loud;
}

static void the_colours(void)
{
    quiet();
    EXPECT("nothing lit goes below 6", light_part(2, 53) == 6 && !light_part(0, 256));
    EXPECT("red", is(colour_of_state(SCR_RECORDS, 0), 48, 0, 0));
    EXPECT("muted is a third of yellow", is(colour_of_state(SCR_MUTED, 0), 16, 11, 0));
    EXPECT("empty is dark", is(colour_of_state(SCR_EMPTY, 4), 0, 0, 0));
    static const uint32_t STEP[] = {20, 20, 27, 36, 48};
    for (uint32_t loud = 0; loud <= SCR_STEPS; loud++) EXPECT("four steps of green", is(colour_of_state(SCR_PLAYS, loud), 0, STEP[loud], 6));
    EXPECT("no step past the brightest", is(colour_of_state(SCR_PLAYS, 9), 0, 48, 6));
}

static void chain_of(uint32_t pad, const uint8_t *part, uint32_t n)
{
    in.loops.loop[pad].chain = 0;
    in.loops.chain[0].head = 0;
    for (uint32_t k = 0; k < n; k++) { in.loops.note[k].part = part[k]; in.loops.note[k].next = (uint16_t)(k + 1u < n ? k + 1u : NO_NOTE); }
}

static void which_loop(void)
{
    static const uint8_t COLOUR[SOUND_COUNT][3] = {{0, 9, 48}, {48, 0, 28}, {0, 41, 48}, {22, 0, 48}, {48, 41, 38}};
    quiet();
    hold(FADER_BANK);
    loop_shows(6, SCR_PLAYS, 0);
    for (uint32_t s = 0; s < SOUND_COUNT; s++) {
        uint8_t part[3] = {(uint8_t)s, SOUND_DRUMS, SOUND_DRUMS};
        chain_of(6, part, 3);
        EXPECT("the colour of the sound in the loop, not of its drums", pad_is(6, COLOUR[s][0], COLOUR[s][1], COLOUR[s][2]));
    }
    static const uint8_t MOST[3] = {SOUND_BASS, SOUND_LEAD, SOUND_LEAD};
    chain_of(6, MOST, 3);
    EXPECT("the sound it has most of", pad_is(6, 48, 0, 28));
    view.loop[7].state = view.loop[7].coming = SCR_PLAYS;
    EXPECT("no notes: white", pad_is(7, 48, 41, 38));
    EXPECT("empty pads dark", pad_is(8, 0, 0, 0));
    in.picked_loop = 6;
    in.picked = 7;
    EXPECT("the picked one bright", pad_is(6, 48, 0, 28));
    EXPECT("the others a third", pad_is(7, 16, 14, 13));
    loop_shows(6, SCR_MUTED, 0);
    EXPECT("a muted one stays a third when picked", pad_is(6, 16, 0, 9));
    in.picked_loop = NOBODY;
    in.picked = NOBODY;
    EXPECT("muted ones a third", pad_is(6, 16, 0, 9));

    hold(SEQ);
    loop_shows(6, SCR_PLAYS, 0);
    view.loop[6].coming = SCR_MUTED;
    tick(960);
    EXPECT("SEQ: about to change, in turn", pad_is(6, 16, 0, 9));
    tick(0);
    EXPECT("SEQ: and back", pad_is(6, 48, 0, 28));
    in.picked = 6;
    in.picked_loop = 7;
    EXPECT("SEQ has its own pick", pad_is(6, 48, 0, 28) && pad_is(7, 16, 14, 13));
    view.next_free = 8;
    EXPECT("nothing just played to keep", pad_is(8, 0, 0, 0));
    in.recents = 3;
    EXPECT("something to keep: faint green", pad_is(8, 0, 10, 6) && pad_is(9, 0, 0, 0));
    hold(FADER_BANK);
    EXPECT("only under SEQ", pad_is(8, 0, 0, 0));
}

static void the_looper(void)
{
    quiet();
    view.next_free = 4;
    EXPECT("the next pad faint red", pad_is(4, 10, 0, 0) && pad_is(5, 0, 0, 0));
    in.loops.take = 2;
    EXPECT("none while a take runs", pad_is(4, 0, 0, 0));
    quiet();
    loop_shows(3, SCR_RECORDS, 0);
    in.loops.loop[3].state = LOOP_RECORDING;
    EXPECT("records: red on one beat", pad_is(3, 0, 0, 0));
    tick(960);
    EXPECT("records: and on the other", pad_is(3, 48, 0, 0));
    tick(0);
    in.loops.loop[3].state = LOOP_WAITING;
    EXPECT("waiting for the first key: steady", pad_is(3, 48, 0, 0));

    quiet();
    loop_shows(5, SCR_PLAYS, 4);
    view.loop[5].coming = SCR_MUTED;
    EXPECT("mutes on the bar: green", pad_is(5, 0, 48, 6));
    tick(960);
    EXPECT("and yellow in turn", pad_is(5, 16, 11, 0));

    quiet();
    loop_shows(5, SCR_PLAYS, 4);
    in.pads = 1u << 5;
    in.pad_ms[5] = 1000;
    static const struct { uint32_t held; int shows; } WARN[] = {{500, 1}, {900, 1}, {1001, 1}, {1124, 1}, {1125, 0}, {1249, 0}, {1250, 1}, {1800, 1}, {1999, 0}, {2000, 0}, {2500, 0}};
    for (uint32_t n = 0; n < sizeof WARN / sizeof WARN[0]; n++) {
        in.ms = 1000 + WARN[n].held;
        EXPECT("held to erase: a second as it is, a second blinking, then dark", pad_is(5, 0, WARN[n].shows ? 48 : 0, WARN[n].shows ? 6 : 0));
    }
    in.pads_took = 1u << 5;
    EXPECT("a press that did something else does not warn", pad_is(5, 0, 48, 6));

    quiet();
    in.dead = 1;
    loop_shows(5, SCR_PLAYS, 4);
    EXPECT("dark while they do nothing", pad_is(5, 0, 0, 0));
    in.loops.take = 2;
    EXPECT("not while a take runs", pad_is(5, 0, 48, 6));

    quiet();
    hold(BACK);
    loop_shows(2, SCR_PLAYS, 4);
    EXPECT("nothing to give back: dark", pad_is(2, 0, 0, 0));
    in.loops.backs = 3;
    in.loops.back[0] = (back_t){.pad = 2, .loop = {.state = LOOP_MUTED}};
    in.loops.back[1] = (back_t){.pad = 2, .loop = {.state = LOOP_PLAYING}};
    in.loops.back[2] = (back_t){.pad = 3, .loop = {.state = LOOP_EMPTY}};
    EXPECT("the colour of the latest to come back", pad_is(2, 0, 48, 4));
    EXPECT("back to empty", pad_is(3, 10, 0, 0) && pad_is(4, 0, 0, 0));
    in.loops.backs = 1;
    EXPECT("muted comes back yellow", pad_is(2, 16, 11, 0));
}

static void the_far_pads(void)
{
    quiet();
    mc();
    view.next_free = 2;
    EXPECT("the next free one faint red", pad_is(2, 10, 0, 0) && pad_is(3, 0, 0, 0));
    view.take = 1;
    EXPECT("none during a take", pad_is(2, 0, 0, 0));
    view.take = SCR_NOBODY;
    in.far.state[3] = FAR_RECORDS;
    in.far.state[4] = FAR_FINISHING;
    EXPECT("records", pad_is(3, 0, 0, 0));
    EXPECT("closes: green", pad_is(4, 0, 48, 4));
    tick(960);
    EXPECT("records: red", pad_is(3, 48, 0, 0));
    EXPECT("closes: red", pad_is(4, 48, 0, 0));
    tick(0);

    in.far.state[5] = FAR_PLAYS;
    loop_shows(5, SCR_PLAYS, 2);
    EXPECT("brightest until the outline is there", pad_is(5, 0, 48, 6));
    in.far.groups[5] = 1;
    EXPECT("then as loud as it is", pad_is(5, 0, 27, 6));
    view.erases = 5;
    view.progress = 50;
    EXPECT("fading half way to erased", pad_is(5, 0, 14, 6));
    view.progress = 75;
    in.far.groups[5] = 0;
    EXPECT("fading further", pad_is(5, 0, 12, 6));
    view.erases = SCR_NOBODY;

    hold(FADER_BANK);
    EXPECT("nothing known of it: green", pad_is(5, 0, 48, 6));
    in.far.holds[5] = FAR_HOLDS_DRUMS;
    EXPECT("drums white", pad_is(5, 48, 41, 38));
    in.far.holds[5] = FAR_HOLDS_DRUMS | FAR_HOLDS_KEYS;
    EXPECT("its synth blue", pad_is(5, 0, 9, 48));
    in.far.holds[5] = FAR_HOLDS_DRUMS | FAR_HOLDS_INPUT;
    EXPECT("an input magenta", pad_is(5, 48, 0, 28));
    in.picked_far = 1;
    in.far.picked = 5;
    EXPECT("picked: bright", pad_is(5, 48, 0, 28));
    in.far.picked = 6;
    EXPECT("another picked: a third", pad_is(5, 16, 0, 9));
    in.picked_far = 0;
    in.far.state[5] = FAR_MUTED;
    loop_shows(5, SCR_MUTED, 0);
    EXPECT("muted: a third", pad_is(5, 16, 0, 9));

    hold(BACK);
    in.far.undo_loop = 5;
    EXPECT("nothing to undo: dark", pad_is(5, 0, 0, 0));
    in.far.undo = 1;
    EXPECT("what would come back", pad_is(5, 16, 11, 0));
    EXPECT("only that one", pad_is(6, 0, 0, 0));
    in.far.state[5] = FAR_IS_EMPTY;
    EXPECT("to empty", pad_is(5, 10, 0, 0));
    in.far.state[5] = FAR_PLAYS;
    loop_shows(5, SCR_PLAYS, 0);
    EXPECT("playing, at full", pad_is(5, 0, 48, 6));

    hold(SEQ);
    in.far.undo = 0;
    loop_shows(9, SCR_PLAYS, 4);
    EXPECT("SEQ shows the SMK's own loops", pad_is(9, 48, 41, 38) && pad_is(5, 48, 41, 38));
}

static void brightness(void)
{
    colour_t pad[PAD_COUNT];
    quiet();
    loop_shows(0, SCR_RECORDS, 0);
    loop_shows(15, SCR_RECORDS, 0);
    in.loops.loop[0].state = in.loops.loop[15].state = LOOP_WAITING;
    static const struct { int32_t value; uint32_t red, share; } LIGHT[] = {{0, 24, 128}, {32 << 6, 24, 130}, {VALUE_TOP, 48, 255}};
    for (uint32_t n = 0; n < 3; n++) {
        in.now.value[0][J_LIGHT] = (int16_t)LIGHT[n].value;
        lights_pads(&in, &view, pad);
        EXPECT("from full down to half", is(pad[0], LIGHT[n].red, 0, 0) && is(pad[15], LIGHT[n].red, 0, 0) && is(pad[1], 0, 0, 0));
        EXPECT("the button lamps are told the same share", lights_share(&in) == LIGHT[n].share);
    }
}

static uint32_t number_of(uint32_t kind, uint32_t place) { return SOUND_AT(kind, 0, place)->number; }

static void the_patches(void)
{
    static const uint8_t COLOUR[4][3] = {{0, 9, 48}, {48, 0, 28}, {0, 41, 48}, {22, 0, 48}};
    quiet();
    in.now.value[0][J_FAMILY] = 0;
    for (uint32_t kind = 0; kind < 4; kind++) {
        in.now.sound = (uint8_t)kind;
        in.now.value[kind][J_SOUND] = (int16_t)number_of(kind, 1);
        EXPECT("a row for each sound, the chosen one full", is(light_patch(&in, kind * 4 + 1), COLOUR[kind][0], COLOUR[kind][1], COLOUR[kind][2]));
        colour_t other = light_patch(&in, kind * 4 + 2);
        uint32_t most = other.red > other.blue ? other.red : other.blue;
        EXPECT("the others set back", number_of(kind, 2) == number_of(kind, 1) || (most >= 6 && most <= 16));
    }
    hold(PATCH);
    in.controls.used = 1u << PATCH;
    EXPECT("shown on the pads while PATCH is held", pad_is(13, 22, 0, 48));

    quiet();
    in.families = 0;
    in.now.value[0][J_FAMILY] = 0;
    in.now.value[0][J_KIT] = (int16_t)SND_KIT_NUMBER[1];
    EXPECT("the chosen kit white", is(light_patch(&in, 1), 48, 41, 38));
    colour_t other = light_patch(&in, 0);
    EXPECT("another kit set back", other.red >= 6 && other.red <= 16 && other.green && other.blue);
    for (uint32_t pad = 8; pad < 16; pad++) EXPECT("no kit there: dark", is(light_patch(&in, pad), 0, 0, 0));

    quiet();
    in.places.place[1].holds = HOLDS_SOUND;
    in.places.place[1].tells[0] = 5;
    in.places.place[2].holds = HOLDS_KIT;
    in.now.value[0][J_FAMILY] = VALUE_TOP;
    EXPECT("a stored sound in its colour", is(light_patch(&in, 0), 48, 0, 28));
    EXPECT("a stored kit white", is(light_patch(&in, 1), 48, 41, 38));
    EXPECT("nothing stored: dark", is(light_patch(&in, 2), 0, 0, 0));
}

static void the_transport(void)
{
    quiet();
    EXPECT("REC: a pad is free", button_is(REC, FAINT));
    EXPECT("nothing to undo", button_is(BACK, DARK));
    EXPECT("nothing to stop", button_is(PLAY, DARK) && button_is(OUT, DARK) && button_is(SEQ, DARK));
    in.loops.backs = 1;
    EXPECT("something to undo", button_is(BACK, FAINT));
    in.loops.backs = 0; in.swapped = 1;
    EXPECT("a swap to undo", button_is(BACK, FAINT));
    in.swapped = 0; in.changes = 1;
    EXPECT("a move to undo", button_is(BACK, FAINT));
    in.changes = 0; in.loops.take = 3;
    EXPECT("a take runs", button_is(BACK, BRIGHT) && button_is(REC, BRIGHT));
    in.loops.take = NO_PAD;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) in.loops.loop[p].state = LOOP_MUTED;
    EXPECT("no pad free", button_is(REC, DARK));

    quiet();
    in.loops.loop[0].state = LOOP_PLAYING;
    EXPECT("playing", button_is(PLAY, BRIGHT));
    tick(480);
    EXPECT("playing, the whole beat", button_is(PLAY, BRIGHT));
    in.out.starts = 1;
    EXPECT("the KO's start blinks", button_is(PLAY, DARK));
    tick(0);
    EXPECT("on the first half", button_is(PLAY, BRIGHT));
    in.loops.stopped = 1;
    EXPECT("stopped, something to bring back", button_is(PLAY, FAINT));

    quiet();
    in.out.runs = 1;
    EXPECT("the KO runs with us", button_is(OUT, FAINT));
    in.out.starts = 1;
    EXPECT("about to start: lit half the beat", button_is(OUT, FAINT));
    tick(480);
    EXPECT("about to start: dark the other half", button_is(OUT, DARK));
    tick(0);
    in.route.out = 1;
    EXPECT("keys play the KO", button_is(OUT, BRIGHT));

    quiet();
    in.loops.waits = 1;
    EXPECT("SEQ blinks: on", button_is(SEQ, BRIGHT));
    tick(480);
    EXPECT("SEQ blinks: off", button_is(SEQ, DARK));
    in.loops.waits = 0;
    in.out_mask = 1;
    EXPECT("its loops are out", button_is(SEQ, BRIGHT));
    in.loops.loop[0].state = LOOP_PLAYING;
    EXPECT("not while something sounds", button_is(SEQ, DARK));

    quiet();
    in.tempo_set = 1;
    EXPECT("the first beat of a bar bright", button_is(GLOBE, BRIGHT));
    tick(119);
    EXPECT("for a short flash", button_is(GLOBE, BRIGHT));
    tick(960);
    EXPECT("other beats faint", button_is(GLOBE, FAINT));
    tick(1079);
    EXPECT("to the end of the flash", button_is(GLOBE, FAINT));
    tick(1080);
    EXPECT("then dark", button_is(GLOBE, DARK));
    tick(3840);
    EXPECT("the next bar", button_is(GLOBE, BRIGHT));
    in.tempo_set = 0;
    EXPECT("dark before there is a tempo", button_is(GLOBE, DARK));
    in.beat.follows = 1;
    EXPECT("a followed tempo counts", button_is(GLOBE, BRIGHT));
    in.beat.follows = 0;
    in.loops.loop[0].state = LOOP_PLAYING;
    EXPECT("a loop's tempo counts", button_is(GLOBE, BRIGHT));
}

static void the_other_buttons(void)
{
    quiet();
    EXPECT("no octave shift", button_is(OCTAVE_UP, DARK) && button_is(OCTAVE_DOWN, DARK));
    in.route.octave = 1;
    EXPECT("one up", button_is(OCTAVE_UP, FAINT) && button_is(OCTAVE_DOWN, DARK));
    in.route.octave = 2;
    EXPECT("two up", button_is(OCTAVE_UP, BRIGHT));
    in.route.octave = -1;
    EXPECT("one down", button_is(OCTAVE_DOWN, FAINT) && button_is(OCTAVE_UP, DARK));
    in.route.octave = -3;
    EXPECT("three down", button_is(OCTAVE_DOWN, BRIGHT));
    in.route.octave = 0;
    in.ms = 1000;
    in.store.both_ms = 1000;
    EXPECT("both blink while STORE opens", button_is(OCTAVE_UP, BRIGHT) && button_is(OCTAVE_DOWN, BRIGHT));
    in.ms = 1125;
    EXPECT("dark in turn", button_is(OCTAVE_UP, DARK) && button_is(OCTAVE_DOWN, DARK));
    in.ms = 1250;
    EXPECT("and on", button_is(OCTAVE_UP, BRIGHT));
    in.store.state = STORE_OPEN;
    EXPECT("not once it is open", button_is(OCTAVE_UP, DARK));

    quiet();
    in.now.sound = SOUND_LEAD;
    EXPECT("off", button_is(ARP, DARK) && button_is(CHORD, DARK) && button_is(NOTE_REPEAT, DARK) && button_is(SCALE, DARK));
    in.now.arps = 1u << SOUND_BASS;
    in.now.chords = 1u << SOUND_BASS;
    EXPECT("another sound uses it", button_is(ARP, FAINT) && button_is(CHORD, FAINT));
    in.now.arps = 1u << SOUND_LEAD;
    in.now.chords = 1u << SOUND_LEAD;
    EXPECT("on for the sound in hand", button_is(ARP, BRIGHT) && button_is(CHORD, BRIGHT));
    in.arp[SOUND_LEAD].latch = 1;
    in.arp[SOUND_LEAD].count = 1;
    tick(480);
    EXPECT("latched without a finger: blinks off", button_is(ARP, DARK));
    tick(0);
    EXPECT("and on", button_is(ARP, BRIGHT));
    tick(480);
    in.arp[SOUND_LEAD].down = 1;
    EXPECT("a finger on it: steady", button_is(ARP, BRIGHT));
    in.arp[SOUND_LEAD].down = 0;
    in.arp[SOUND_LEAD].count = 0;
    EXPECT("nothing latched: steady", button_is(ARP, BRIGHT));
    in.now.scales = 1;
    EXPECT("scale on", button_is(SCALE, BRIGHT));
    in.now.repeats = 1;
    EXPECT("repeat on", button_is(NOTE_REPEAT, BRIGHT));
    in.repeat.latched = 1;
    EXPECT("latched repeat blinks off", button_is(NOTE_REPEAT, DARK));
    in.repeat.down = 1;
    EXPECT("steady under a finger", button_is(NOTE_REPEAT, BRIGHT));
    in.repeat.down = 0;
    tick(0);
    EXPECT("latched repeat blinks on", button_is(NOTE_REPEAT, BRIGHT));

    quiet();
    EXPECT("BT dark alone", button_is(BT, DARK));
    view.link = SCR_LINK_THERE;
    EXPECT("faint with the MC-420", button_is(BT, FAINT));
    in.controls.side = SIDE_MC420;
    EXPECT("bright on its side", button_is(BT, BRIGHT));

    quiet();
    in.now.sound = SOUND_LEAD;
    view.loop[2].sign = 'L';
    EXPECT("PATCH dark: not in a running loop", button_is(PATCH, DARK));
    in.loops.loop[2].state = LOOP_PLAYING;
    EXPECT("the sound in hand is in a running loop", button_is(PATCH, FAINT));
    view.loop[2].sign = 'B';
    EXPECT("another sound's loop", button_is(PATCH, DARK));
    view.loop[2].sign = 'L';
    in.loops.loop[2].state = LOOP_MUTED;
    EXPECT("a muted loop is not running", button_is(PATCH, DARK));

    for (uint32_t b = 0; b < BUTTON_COUNT; b++) {
        quiet();
        in.controls.held = 1u << b;
        EXPECT("the one held is bright", button_is(b, BRIGHT));
    }
}

static void what_is_off_its_base(void)
{
    begin();
    quiet();
    EXPECT("clean", button_is(KNOB_BANK, DARK) && button_is(PARA, DARK) && button_is(FX, DARK) && button_is(FADER_BANK, DARK));
    in.drops = 1;
    EXPECT("the drop waits: blinks on", button_is(KNOB_BANK, BRIGHT));
    tick(480);
    EXPECT("and off", button_is(KNOB_BANK, DARK));
    in.drops = 0;
    int16_t was = in.now.value[0][J_CLOUD];
    in.now.value[0][J_CLOUD] = (int16_t)(was + 100);
    EXPECT("one of the big eight is off", button_is(KNOB_BANK, BRIGHT));
    in.now.value[0][J_CLOUD] = was;

    in.loops.loop[4].own[OWN_SHAPES + SND_SHAPES - 1] = 100;
    EXPECT("volume effects on an empty pad count for nothing", button_is(FADER_BANK, DARK));
    in.loops.loop[4].state = LOOP_PLAYING;
    EXPECT("a loop has volume effects", button_is(FADER_BANK, FAINT));
    in.automation = 1;
    EXPECT("on for what you play", button_is(FADER_BANK, BRIGHT));

    quiet();
    was = in.now.value[SOUND_LEAD][J_WIDTH];
    in.now.value[SOUND_LEAD][J_WIDTH] = (int16_t)(was + 100);
    EXPECT("another sound's inside", button_is(PARA, DARK));
    in.now.sound = SOUND_LEAD;
    EXPECT("the inside of this sound is off", button_is(PARA, FAINT));
    in.station = 1;
    EXPECT("its station is on", button_is(PARA, BRIGHT));
    in.now.value[SOUND_LEAD][J_WIDTH] = was;

    static const uint8_t SENT[] = {J_REVERB, J_DELAY, J_PHASER, J_CRUSH};
    quiet();
    for (uint32_t s = 0; s < SOUND_COUNT; s++) for (uint32_t n = 0; n < 4; n++) {
        was = in.now.value[s][SENT[n]];
        in.now.value[s][SENT[n]] = (int16_t)(job_base(SENT[n]) + 100);
        EXPECT("a send or effect is not clean", button_is(FX, BRIGHT));
        in.now.value[s][SENT[n]] = was;
        EXPECT("clean again", button_is(FX, DARK));
    }
    for (uint32_t d = 0; d < KIT_DRUMS; d += KIT_DRUMS - 1) for (uint32_t c = K1; c <= K2; c++) {
        was = in.now.drum[d][c];
        in.now.drum[d][c] = (int16_t)(drum_base(&in.now, d, c) + 100);
        EXPECT("a drum's send is not clean", button_is(FX, BRIGHT));
        in.now.drum[d][c] = was;
    }
    in.choices = 1;
    EXPECT("no throw without FX", !effects_open(&in));
    hold(FX);
    EXPECT("a throw is down", effects_open(&in));
    in.choices = 1u << 12;
    EXPECT("only the throws", !effects_open(&in));
}

static void far_knobs(uint32_t button)
{
    uint32_t page = far_page_of(button);
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
        uint32_t job = job_at(page, SIDE_MC420, c);
        int rate = job == J_RATE || job == J_MOD_RATE;
        static const struct { int32_t by; int open; } AWAY[] = {{255, 0}, {256, 1}, {-255, 0}, {-256, 1}};
        for (uint32_t n = 0; n < 4; n++) {
            in.far.value[page][c] = (int16_t)(job_base(job) + AWAY[n].by);
            EXPECT("open past a 64th either way, rates never", far_open(&in.far, button) == (AWAY[n].open && !rate));
        }
        in.far.value[page][c] = (int16_t)job_base(job);
    }
}

static void lit_far(uint8_t preset)
{
    memset(lit, preset, sizeof lit);
    lights_far(&in, lit);
}

static void the_far_buttons(void)
{
    quiet();
    mc();
    far_knobs(KNOB_BANK);
    far_knobs(FX);

    lit_far(DARK);
    EXPECT("a free far pad", lit[REC] == FAINT && lit[BACK] == DARK && lit[PLAY] == DARK && lit[SEQ] == DARK && lit[KNOB_BANK] == DARK);
    for (uint32_t n = 0; n < LOOP_COUNT; n++) in.far.state[n] = FAR_MUTED;
    lit_far(BRIGHT);
    EXPECT("no free pad, nothing to undo", lit[REC] == DARK && lit[BACK] == DARK && lit[KNOB_BANK] == DARK && lit[PATCH] == BRIGHT && lit[PARA] == BRIGHT && lit[FX] == BRIGHT);
    in.far.undo = 1;
    lit_far(DARK);
    EXPECT("something to undo there", lit[BACK] == FAINT && lit[PLAY] == DARK);
    in.far.state[15] = FAR_PLAYS;
    lit_far(DARK);
    EXPECT("something plays there", lit[PLAY] == BRIGHT);
    in.far.state[15] = FAR_RECORDS;
    lit_far(DARK);
    EXPECT("records there", lit[REC] == BRIGHT && lit[BACK] == BRIGHT && lit[PLAY] == DARK);
    in.far.state[15] = FAR_FINISHING;
    lit_far(DARK);
    EXPECT("closes there", lit[REC] == BRIGHT && lit[BACK] == BRIGHT && lit[PLAY] == BRIGHT);
    in.loops.take = 2;
    lit_far(FAINT);
    EXPECT("a take of the SMK's own keeps REC and undo", lit[REC] == FAINT && lit[BACK] == FAINT);
    in.loops.take = NO_PAD;
    in.drops = 1;
    lit_far(FAINT);
    EXPECT("a drop that waits keeps KNOB BANK", lit[KNOB_BANK] == FAINT);
    in.drops = 0;

    in.loops.loop[0].state = LOOP_PLAYING;
    lit_far(DARK);
    EXPECT("the SMK's loops underneath", lit[SEQ] == FAINT);
    lit_far(BRIGHT);
    EXPECT("out stays bright", lit[SEQ] == BRIGHT);
    in.loops.waits = 1;
    lit_far(DARK);
    EXPECT("its blink is left alone", lit[SEQ] == DARK);
    in.loops.waits = 0;

    in.controls.side = SIDE_MC420;
    lit_far(FAINT);
    EXPECT("on its side: PATCH, PARA and FX are its", lit[PATCH] == DARK && lit[PARA] == DARK && lit[FX] == DARK);
    in.far.station = 1;
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) in.far.value[far_page_of(FX)][c] = (int16_t)(job_base(job_at(far_page_of(FX), SIDE_MC420, c)) + 1000);
    lit_far(DARK);
    EXPECT("its station and effects", lit[PARA] == BRIGHT && lit[FX] == BRIGHT);
    EXPECT("told on the buttons", button_is(REC, BRIGHT) && button_is(PARA, BRIGHT));
    in.far.there = 0;
    EXPECT("gone: the SMK's own again", button_is(REC, FAINT));
}

int main(void)
{
    begin();
    the_colours();
    which_loop();
    the_looper();
    the_far_pads();
    brightness();
    the_patches();
    the_transport();
    the_other_buttons();
    what_is_off_its_base();
    the_far_buttons();
    printf("audit lights: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
