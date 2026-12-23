/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "../../instrument/controls/lights.h"
#include "../../instrument/screen/player.h"
#include "../../instrument/screen/shown.h"

#define GIVES(name) __attribute__((export_name(#name)))
enum { TAPE_BYTES = 66400, MOST_BLOCKS = 32, GLASS = 240, LOOK_EVERY = 14, FACTS_ROOM = 65536 };
enum { ACT_BUTTON, ACT_PAD, ACT_KEY, ACT_KNOB, ACT_FADER, ACT_BEND, ACT_WHEEL };

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE_BYTES] __attribute__((aligned(4)));
static int16_t room[SND_REVERB_WORDS] __attribute__((aligned(4)));
static screen_live_t live;
static screen_view_t view;
static screen_t glass;
static screen_shown_t shown;
static uint16_t piece[SCR_PIXELS], dots[GLASS * GLASS];
static float left[SND_BLOCK], right[SND_BLOCK], out[2][MOST_BLOCKS * SND_BLOCK];
static uint8_t lights[PAD_COUNT * 3 + BUTTON_COUNT];
static uint8_t sent[4096];
static uint32_t sent_count;
static uint64_t frames;
static char facts[FACTS_ROOM];
static uint32_t facts_at;

static uint8_t chip[PLACE_SECTORS * SECTOR_BYTES];
static writer_t writer;

static int chip_read(void *self, uint32_t from, void *to, uint32_t n) { (void)self; memcpy(to, chip + from - PLACES_FROM, n); return 0; }
static int chip_erase(void *self, uint32_t sector) { (void)self; memset(chip + sector - PLACES_FROM, 0xFF, SECTOR_BYTES); return 0; }
static int chip_write(void *self, uint32_t to, const void *from, uint32_t n) { (void)self; for (uint32_t b = 0; b < n; b++) chip[to - PLACES_FROM + b] &= ((const uint8_t *)from)[b]; return 0; }
static void chip_rest(void *self) { (void)self; }
static const flash_t FLASH = {0, chip_read, chip_erase, chip_write, chip_rest};

static uint32_t now_ms(void) { return (uint32_t)(frames * 10u / 441u); }
static void sends(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)tick; if (ports & PORT_JACK && sent_count < sizeof sent) sent[sent_count++] = byte; }

GIVES(start) void start(void)
{
    static const uint16_t PLACES[CONTROL_FADERS] = {768, 768, 768, 512};
    memset(&live, 0, sizeof live);
    memset(&view, 0, sizeof view);
    memset(dots, 0, sizeof dots);
    frames = 0;
    sent_count = 0;
    snd_rig_start(&rig, tape, TAPE_BYTES, room);
    instrument_begin(&in, &rig, sends, 0);
    memset(chip, 0xFF, sizeof chip);
    places_find(&in.places, &FLASH);
    for (uint32_t f = 0; f < CONTROL_FADERS; f++) instrument_fader(&in, f, PLACES[f]);
    screen_start(&glass);
}

GIVES(act) void act(uint32_t what, uint32_t which, int32_t value)
{
    switch (what) {
    case ACT_BUTTON: instrument_button(&in, which, value != 0); return;
    case ACT_PAD: instrument_pad(&in, which, (uint32_t)value); return;
    case ACT_KEY: instrument_key(&in, which, (uint32_t)value); return;
    case ACT_KNOB: instrument_turn(&in, which, value); if (value) screen_touch(&live, which, now_ms()); return;
    case ACT_FADER: instrument_fader(&in, which, (uint32_t)value); return;
    case ACT_BEND: instrument_bend(&in, value); return;
    case ACT_WHEEL: instrument_wheel(&in, value); return;
    default: return;
    }
}

GIVES(look) uint32_t look(uint32_t pieces)
{
    uint32_t drawn = 0;
    for (uint32_t n = 0; n < pieces; n++) {
        screen_rect_t r = {0, 0, 0, 0};
        if (!screen_next(&glass, &view, &r, piece)) { if (!screen_busy(&glass)) break; continue; }
        for (uint32_t i = 0; i < (uint32_t)r.w * r.h; i++) dots[(r.y + i / r.w) * GLASS + r.x + i % r.w] = (uint16_t)(piece[i] >> 8 | piece[i] << 8);
        drawn++;
    }
    return drawn;
}

GIVES(see) void see(void)
{
    colour_t pad[PAD_COUNT];
    screen_player(&live, &in, now_ms(), &view);
    screen_shown(&view, &shown);
    lights_pads(&in, &view, pad);
    for (uint32_t p = 0; p < PAD_COUNT; p++) { lights[3 * p] = pad[p].red; lights[3 * p + 1] = pad[p].green; lights[3 * p + 2] = pad[p].blue; }
    lights_buttons(&in, &view, lights + 3 * PAD_COUNT);
}

GIVES(run) void run(uint32_t blocks)
{
    for (uint32_t b = 0; b < blocks; b++) {
        instrument_run(&in, now_ms(), SND_BLOCK);
        for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig, t, SND_BLOCK);
        snd_rig_effects(&rig, SND_BLOCK);
        snd_rig_mix_apart(&rig, left, right, SND_BLOCK);
        float gain = gain_of(in.now.value[0][J_OUTPUT]) * 0.35f;
        for (uint32_t i = 0; i < SND_BLOCK && b < MOST_BLOCKS; i++) { out[0][b * SND_BLOCK + i] = left[i] * gain; out[1][b * SND_BLOCK + i] = right[i] * gain; }
        frames += SND_BLOCK;
        if (in.store.state == STORE_WRITES) store_writes(&in, &FLASH, &writer);
        if (in.bring.state == BRING_ASKED) bring_reads(&in, &FLASH);
        if (frames / SND_BLOCK % LOOK_EVERY == 0) see();
    }
}

GIVES(sound_choose) void sound_choose(uint32_t sound, uint32_t style)
{
    in.now.sound = in.route.sound = (uint8_t)(sound % SOUND_DRUMS);
    value_put(&in, in.now.sound, J_SOUND, place_value(J_SOUND, style % STYLES));
}
GIVES(kit_choose) void kit_choose(uint32_t kit) { value_put(&in, 0, J_KIT, place_value(J_KIT, kit % STYLES)); }

GIVES(at_dots) uint16_t *at_dots(void) { return dots; }
GIVES(at_sound) float *at_sound(void) { return out[0]; }
GIVES(sound_stride) uint32_t sound_stride(void) { return MOST_BLOCKS * SND_BLOCK; }
GIVES(at_lights) uint8_t *at_lights(void) { return lights; }
GIVES(at_values) int32_t *at_values(void) { return view.value; }
GIVES(at_shown) screen_shown_t *at_shown(void) { return &shown; }
GIVES(at_sent) uint8_t *at_sent(void) { return sent; }
GIVES(sent_size) uint32_t sent_size(void) { return sent_count; }
GIVES(sent_clear) void sent_clear(void) { sent_count = 0; }
GIVES(loop_state) uint32_t loop_state(uint32_t pad) { return in.loops.loop[pad % LOOP_COUNT].state; }
GIVES(loop_length) uint32_t loop_length(uint32_t pad) { return loop_ticks(&in.loops.loop[pad % LOOP_COUNT], loop_period(&in.loops.loop[pad % LOOP_COUNT])); }
GIVES(says_not_there) uint32_t says_not_there(void) { return in.notice == SAYS_NOT_THERE; }
GIVES(says_nothing) void says_nothing(void) { in.notice = SAYS_NOTHING; }

static void put(const char *text) { while (*text && facts_at + 1u < FACTS_ROOM) facts[facts_at++] = *text++; facts[facts_at] = 0; }
static void put_number(int32_t number)
{
    char digits[12];
    uint32_t n = 0, left_over = (uint32_t)(number < 0 ? -number : number);
    if (number < 0) put("-");
    do digits[n++] = (char)('0' + left_over % 10u); while (left_over /= 10u);
    while (n) { char one[2] = {digits[--n], 0}; put(one); }
}
static void put_text(const char *text)
{
    put("\"");
    for (; text && *text; text++) { char one[3] = {*text == '"' || *text == '\\' ? '\\' : *text, *text == '"' || *text == '\\' ? *text : 0, 0}; put(one); }
    put("\"");
}
static void put_named(const char *name, int32_t number) { put_text(name); put(":"); put_number(number); put(","); }
static void put_list(const char *name, const char *first, uint32_t room_of_one, uint32_t count)
{
    put_text(name);
    put(":[");
    for (uint32_t i = 0; i < count; i++) { if (i) put(","); put_text(first + i * room_of_one); }
    put("],");
}
static void put_value(uint32_t job, int32_t value)
{
    char text[20] = "";
    what_t w = {WHAT_VALUE, 0, (uint8_t)job, 0};
    scr_say_value(text, sizeof text, SCR_JOB[job].shows, JOB[job].places, value, scr_given_at(&live, &in, &w, value));
    put_text(text);
}
static void put_colour(const char *name, colour_t c)
{
    put_text(name); put(":["); put_number(c.red); put(","); put_number(c.green); put(","); put_number(c.blue); put("],");
}
#define JOB_ID(id, name, scope, draw, places, base, caught) #id,
static const char *const JOB_IDS[J_COUNT] = {JOBS(JOB_ID)};
#undef JOB_ID
#define LIST(name, table) put_list(name, table[0], sizeof table[0], sizeof table / sizeof table[0])

GIVES(tell) const char *tell(void)
{
    static const char BUTTONS[BUTTON_COUNT][12] = {"KNOB BANK", "FADER BANK", "<", ">", "OCTAVE -", "OCTAVE +", "ARP", "NOTE REPEAT", "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY", "SEQ REC"};
    facts_at = 0;
    put("{");
    put_named("tapMs", TAP_MS); put_named("eraseMs", ERASE_MS); put_named("clearMs", CLEAR_MS); put_named("loops", LOOP_COUNT); put_named("keys", KEY_COUNT);
    put_named("lowKeys", LOW_KEYS); put_named("bpmLowest", BPM_LOWEST / 1000); put_named("bpmHighest", BPM_HIGHEST / 1000); put_named("undo", BACK_COUNT);
    put_named("notes", SND_NOTES); put_named("moments", MOMENTS); put_named("octaves", OCTAVES_MOST); put_named("koFirst", 36); put_named("padMost", PAD_MOST);
    put_colour("RED", RED); put_colour("GREEN", GREEN); put_colour("YELLOW", YELLOW);
    for (uint32_t s = 0; s < SOUND_COUNT; s++) put_colour(SCR_SOUND_NAME[s], SOUND_COLOUR[s]);
    LIST("buttons", BUTTONS); LIST("drums", SCR_DRUM_NAME); LIST("chords", SCR_CHORD_NAME); LIST("scales", SCR_SCALE_NAME); LIST("fx", SCR_FX_NAME);
    LIST("inside", SCR_INSIDE_NAME); LIST("globe", SCR_GLOBE_NAME); LIST("kits", SND_KIT_NAME); LIST("gates", SCR_GATE_NAME);
    put("\"sounds\":[");
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) {
        put(s ? ",[" : "[");
        for (uint32_t n = 0; n < STYLES; n++) { if (n) put(","); put_text(snd_sound(s, n)->name); }
        put("]");
    }
    put("],\"notesOf\":[");
    for (uint32_t s = 0; s < SND_KINDS; s++) { if (s) put(","); put_number(SND_NOTES_OF[s]); }
    put("],\"jobs\":[");
    for (uint32_t j = 0; j < J_COUNT; j++) {
        put(j ? ",{" : "{");
        put("\"id\":"); put_text(JOB_IDS[j]); put(",\"name\":"); put_text(JOB[j].name); put(",\"brief\":"); put_text(SCR_JOB[j].brief); put(",");
        put_named("scope", JOB[j].scope); put_named("draw", JOB[j].draw); put_named("caught", JOB[j].caught); put_named("places", JOB[j].places);
        put("\"least\":"); put_value(j, 0); put(",\"base\":"); put_value(j, job_base(j)); put(",\"most\":"); put_value(j, VALUE_TOP);
        put(",\"names\":[");
        for (uint32_t p = 0; JOB[j].places && JOB[j].places <= 13u && p < JOB[j].places; p++) { if (p) put(","); put_value(j, place_value(j, p)); }
        put("]}");
    }
    put("],\"pages\":[");
    for (uint32_t p = 0; p < PAGE_COUNT; p++) {
        put(p ? ",{" : "{");
        put("\"title\":"); put_text(SCR_PAGE[p].title);
        put(",\"button\":");
        uint32_t button = BUTTON_COUNT;
        for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (p && PAGE_OF[b] == p) button = b;
        put_number(button == BUTTON_COUNT ? -1 : (int32_t)button);
        put(",\"low\":[");
        for (uint32_t k = 0; k < LOW_KEYS; k++) { if (k) put(","); put_text(SCR_PAGE[p].low[k]); }
        put("],\"map\":[");
        for (uint32_t side = 0; side < 2u; side++) {
            put(side ? ",[" : "[");
            for (uint32_t c = 0; c < CONTROL_COUNT; c++) { if (c) put(","); put_number(MAP[p][side][c]); }
            put("]");
        }
        put("]}");
    }
    put("]}");
    return facts;
}
