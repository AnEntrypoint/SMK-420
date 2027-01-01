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
static int chip_rest(void *self) { (void)self; return 0; }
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

GIVES(sound_choose) void sound_choose(uint32_t family, uint32_t pad, uint32_t turn)
{
    const snd_sound_t *at = patch_sound_at(pad / 4u % SOUND_DRUMS, family % FAMILIES, pad % 4u);
    if (at) at = snd_sound_numbered(snd_version_to(at->number, turn));
    if (!at) return;
    in.now.sound = in.route.sound = (uint8_t)(pad / 4u % SOUND_DRUMS);
    value_put(&in, in.now.sound, J_SOUND, (int32_t)at->number);
}
GIVES(kit_choose) void kit_choose(uint32_t pad, uint32_t turn)
{
    uint32_t kit = patch_kit_at(pad / 4u % FAMILIES, pad % 4u);
    if (kit < SND_KITS) kit = snd_kit_numbered(snd_version_to(SND_KIT_NUMBER[kit], turn));
    if (kit < SND_KITS) { set_kit_to(&in.now, SND_KIT_NUMBER[kit]); kit_is_new(&in); }
}

GIVES(at_words) const char *at_words(void)
{
    static char words[STAGE_ITEMS * (STAGE_SAID + 1) + 1];
    uint32_t at = 0;
    for (uint32_t n = 0; n < glass.items; n++) {
        if (glass.item[n].kind != ITEM_TEXT) continue;
        for (uint32_t c = 0; c < STAGE_SAID && glass.item[n].text[c]; c++) words[at++] = glass.item[n].text[c];
        words[at++] = '\n';
    }
    words[at] = 0;
    return words;
}
GIVES(at_dots) uint16_t *at_dots(void) { return dots; }
GIVES(at_sound) float *at_sound(void) { return out[0]; }
GIVES(sound_stride) uint32_t sound_stride(void) { return MOST_BLOCKS * SND_BLOCK; }
GIVES(at_lights) uint8_t *at_lights(void) { return lights; }
GIVES(at_values) int32_t *at_values(void) { return view.value; }
GIVES(at_shown) screen_shown_t *at_shown(void) { return &shown; }
GIVES(at_sent) uint8_t *at_sent(void) { return sent; }
GIVES(sent_size) uint32_t sent_size(void) { return sent_count; }
GIVES(sent_clear) void sent_clear(void) { sent_count = 0; }
GIVES(low_drums) uint32_t low_drums(void) { return in.route.drums_low; }
GIVES(loop_state) uint32_t loop_state(uint32_t pad) { return in.loops.loop[pad % LOOP_COUNT].state; }
GIVES(loop_length) uint32_t loop_length(uint32_t pad) { return loop_ticks(&in.loops.loop[pad % LOOP_COUNT], loop_period(&in.loops.loop[pad % LOOP_COUNT])); }
GIVES(says_not_there) uint32_t says_not_there(void) { return in.notice == SAYS_NOT_THERE; }
GIVES(says_nothing) void says_nothing(void) { in.notice = SAYS_NOTHING; }

static void fact(const char *text) { while (*text && facts_at + 1u < FACTS_ROOM) facts[facts_at++] = *text++; facts[facts_at] = 0; }
static void fact_number(int32_t number)
{
    char digits[12];
    uint32_t n = 0, left_over = (uint32_t)(number < 0 ? -number : number);
    if (number < 0) fact("-");
    do digits[n++] = (char)('0' + left_over % 10u); while (left_over /= 10u);
    while (n) { char one[2] = {digits[--n], 0}; fact(one); }
}
static void fact_text(const char *text)
{
    fact("\"");
    for (; text && *text; text++) { char one[3] = {*text == '"' || *text == '\\' ? '\\' : *text, *text == '"' || *text == '\\' ? *text : 0, 0}; fact(one); }
    fact("\"");
}
static void fact_named(const char *name, int32_t number) { fact_text(name); fact(":"); fact_number(number); fact(","); }
static void fact_list(const char *name, const char *first, uint32_t room_of_one, uint32_t count)
{
    fact_text(name);
    fact(":[");
    for (uint32_t i = 0; i < count; i++) { if (i) fact(","); fact_text(first + i * room_of_one); }
    fact("],");
}
static void fact_value(uint32_t job, int32_t value)
{
    char text[20] = "";
    what_t w = {WHAT_VALUE, 0, (uint8_t)job, 0};
    scr_say_value(text, sizeof text, SCR_JOB[job].shows, JOB[job].places, value, scr_given_at(&live, &in, &w, value));
    fact_text(text);
}
static void fact_colour(const char *name, colour_t c)
{
    fact_text(name); fact(":["); fact_number(c.red); fact(","); fact_number(c.green); fact(","); fact_number(c.blue); fact("],");
}
#define JOB_ID(id, name, scope, draw, places, base, repeats) [J_##id] = #id,
static const char *const JOB_IDS[J_COUNT] = {JOBS(JOB_ID)};
#undef JOB_ID
#define LIST(name, table) fact_list(name, table[0], sizeof table[0], sizeof table / sizeof table[0])

static void fact_drums(uint32_t kit)
{
    fact("\"drums\":[");
    for (uint32_t d = 0; d < LOW_KEYS && kit < SND_KITS; d++) { if (d) fact(","); fact_text(SND_KIT[kit][d].name); }
    fact("]");
}

GIVES(tell) const char *tell(void)
{
    static const char BUTTONS[BUTTON_COUNT][12] = {"KNOB BANK", "FADER BANK", "<", ">", "OCTAVE -", "OCTAVE +", "ARP", "NOTE REPEAT", "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY", "SEQ REC"};
    char RATES[RATE_KEYS][8] = {{0}};
    for (uint32_t k = 0; k < RATE_KEYS; k++) scr_say(RATES[k], sizeof RATES[k], SCR_REPEAT_NAME[RATE_OF_KEY[k]]);
    facts_at = 0;
    fact("{");
    fact_named("tapMs", TAP_MS); fact_named("holdMs", HOLD_MS); fact_named("eraseMs", LOOP_ERASE_MS); fact_named("ownWorks", (int32_t)strip_works()); fact_named("drummingMs", DRUMMING_MS); fact_named("loops", LOOP_COUNT); fact_named("keys", KEY_COUNT);
    fact_named("lowKeys", LOW_KEYS); fact_named("bpmLowest", BPM_LOWEST / 1000); fact_named("bpmHighest", BPM_HIGHEST / 1000); fact_named("undo", BACK_COUNT);
    fact_named("notes", SND_NOTES); fact_named("moments", MOMENTS); fact_named("octaves", OCTAVES_MOST); fact_named("koFirst", 36); fact_named("padMost", PAD_MOST);
    fact_colour("RED", RED); fact_colour("GREEN", GREEN); fact_colour("YELLOW", YELLOW);
    for (uint32_t s = 0; s < SOUND_COUNT; s++) fact_colour(SCR_SOUND_NAME[s], SOUND_COLOUR[s]);
    LIST("buttons", BUTTONS); LIST("rates", RATES); LIST("chords", SCR_CHORD_NAME); LIST("scales", SCR_SCALE_NAME); LIST("fx", SCR_FX_NAME);
    LIST("inside", SCR_INSIDE_NAME); LIST("globe", SCR_GLOBE_NAME);
    fact("\"sounds\":[");
    for (uint32_t f = 0; f < FAMILIES; f++) {
        fact(f ? ",[" : "[");
        for (uint32_t p = 0; p < PAD_COUNT; p++) { const snd_sound_t *at = patch_sound_at(p / 4u, f, p % 4u); if (p) fact(","); fact_text(at ? at->name : ""); }
        fact("]");
    }
    fact("],\"moreSounds\":[");
    for (uint32_t f = 0; f < FAMILIES; f++) {
        fact(f ? ",[" : "[");
        for (uint32_t p = 0; p < PAD_COUNT; p++) {
            const snd_sound_t *at = patch_sound_at(p / 4u, f, p % 4u);
            fact(p ? ",[" : "[");
            for (uint32_t turn = 1; at && turn < SND_VERSIONS; turn++) { if (turn > 1u) fact(","); fact_text(scr_sound_name(snd_version_to(at->number, turn))); }
            fact("]");
        }
        fact("]");
    }
    fact("],\"bankJobs\":[");
    uint32_t banked = 0;
    for (uint32_t job = 1; job < J_COUNT; job++) {
        uint32_t used = 0;
        for (uint32_t n = 0; n < SND_SOUNDS && !used; n++) { const uint8_t *bank = sound_bank(SND_SOUND[n].number); for (uint32_t c = 0; bank && c < CONTROL_COUNT; c++) used |= bank[c] == job; }
        if (!used) continue;
        if (banked++) fact(",");
        fact_number((int32_t)job);
    }
    fact("],\"banks\":[");
    for (uint32_t f = 0; f < FAMILIES; f++) {
        fact(f ? ",[" : "[");
        for (uint32_t p = 0; p < PAD_COUNT; p++) {
            const snd_sound_t *at = patch_sound_at(p / 4u, f, p % 4u);
            fact(p ? ",[" : "[");
            for (uint32_t c = 0; at && c < CONTROL_COUNT; c++) { if (c) fact(","); fact_number((int32_t)job_banked(PAGE_PARA, SIDE_SMK, c, sound_bank(at->number))); }
            fact("]");
        }
        fact("]");
    }
    fact("],\"kits\":[");
    for (uint32_t p = 0; p < PAD_COUNT; p++) {
        uint32_t kit = patch_kit_at(p / 4u, p % 4u);
        fact(p ? ",{\"name\":" : "{\"name\":");
        fact_text(kit < SND_KITS ? SND_KIT_NAME[kit] : "");
        fact(",");
        fact_drums(kit);
        fact(",\"more\":[");
        for (uint32_t turn = 1; kit < SND_KITS && turn < SND_VERSIONS; turn++) {
            uint32_t beside = snd_kit_numbered(snd_version_to(SND_KIT_NUMBER[kit], turn));
            fact(turn > 1u ? ",{\"name\":" : "{\"name\":");
            fact_text(beside < SND_KITS ? SND_KIT_NAME[beside] : "");
            fact(",");
            fact_drums(beside);
            fact("}");
        }
        fact("]}");
    }
    fact("],\"kit\":");
    fact_text(SND_KIT_NAME[kit_now(&in)]);
    fact(",");
    fact_drums(kit_now(&in));
    fact(",\"notesOf\":[");
    for (uint32_t s = 0; s < SND_KINDS; s++) { if (s) fact(","); fact_number(SND_NOTES_OF[s]); }
    fact("],\"jobs\":[");
    for (uint32_t j = 0; j < J_COUNT; j++) {
        fact(j ? ",{" : "{");
        fact("\"id\":"); fact_text(JOB_IDS[j]); fact(",\"name\":"); fact_text(JOB[j].name); fact(",\"brief\":"); fact_text(SCR_JOB[j].brief); fact(",");
        fact_named("scope", JOB[j].scope); fact_named("draw", JOB[j].draw); fact_named("repeats", JOB[j].repeats); fact_named("places", JOB[j].places);
        fact("\"least\":"); fact_value(j, 0); fact(",\"base\":"); fact_value(j, job_base(j)); fact(",\"most\":"); fact_value(j, VALUE_TOP);
        fact(",\"names\":[");
        for (uint32_t p = 0; JOB[j].places && JOB[j].places <= 13u && p < JOB[j].places; p++) { if (p) fact(","); fact_value(j, place_value(j, p)); }
        fact("]}");
    }
    fact("],\"pages\":[");
    for (uint32_t p = 0; p < PAGE_COUNT; p++) {
        fact(p ? ",{" : "{");
        fact("\"title\":"); fact_text(SCR_PAGE[p].title);
        fact(",\"button\":");
        uint32_t button = BUTTON_COUNT;
        for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (p && PAGE_OF[b] == p) button = b;
        fact_number(button == BUTTON_COUNT ? -1 : (int32_t)button);
        fact(",\"low\":[");
        for (uint32_t k = 0; k < LOW_KEYS; k++) { if (k) fact(","); fact_text(SCR_PAGE[p].low[k]); }
        fact("],\"map\":[");
        for (uint32_t side = 0; side < 2u; side++) {
            fact(side ? ",[" : "[");
            for (uint32_t c = 0; c < CONTROL_COUNT; c++) { if (c) fact(","); fact_number(MAP[p][side][c]); }
            fact("]");
        }
        fact("]}");
    }
    fact("]}");
    return facts;
}
