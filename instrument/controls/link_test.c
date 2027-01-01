#include "test_homes.h"
#include "lights.h"
#include "../screen/player.h"
#include "../screen/far.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad, talks, frames_told, jack_pulses, jack_starts, jack_start_tick, side_bytes, port_now, holds_back;
static float left[SND_BLOCK], right[SND_BLOCK], loudest;
static screen_live_t live;
static screen_far_t shown;
static screen_view_t view;
enum { HEARD_MOST = 4096 };
static struct { uint8_t type, channel, one, two; uint32_t ms; } heard[HEARD_MOST];
static uint32_t heards, hellos, last_session, last_state, refreshes, places, tempos, modes;
static uint8_t held_notes[17][128];
enum { MET = 90 };
static uint32_t other, other_session, other_news, other_refreshes, gone;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self;
    if (ports & (in.out.far_port) && in.out.linked) side_bytes++;
    if (ports & PORT_JACK && byte == 0xF8) jack_pulses++;
    if (ports & PORT_JACK && byte == 0xFA) { jack_starts++; jack_start_tick = tick; }
}

static void meets(uint32_t port, uint32_t session, uint32_t type, const uint8_t *body, uint32_t count);

static void tells(uint32_t type, const uint8_t *body, uint32_t count)
{
    static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
    for (uint32_t n = 0; n < 5; n++) link_in_byte(&in.link_in[port_now], HEAD[n]);
    link_in_byte(&in.link_in[port_now], type);
    for (uint32_t n = 0; n < count; n++) link_in_byte(&in.link_in[port_now], body[n]);
    link_in_byte(&in.link_in[port_now], 0xF7);
    if (type != FAR_ANNOUNCE) frames_told = (frames_told + 1u) & 127u;
}
static void told(uint32_t type, const char *hex)
{
    uint8_t body[32];
    uint32_t count = 0;
    for (char *end; *hex && count < 32u; hex = end) { body[count] = (uint8_t)strtoul(hex, &end, 16); if (end == hex) break; count++; }
    tells(type, body, count);
}
static void meets(uint32_t port, uint32_t session, uint32_t type, const uint8_t *body, uint32_t count)
{
    static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
    uint8_t named[5] = {0, (uint8_t)(session & 127u), (uint8_t)(session >> 7), 0, 0};
    if (type == FAR_ANNOUNCE) { body = named; count = 5; }
    for (uint32_t n = 0; n < 5; n++) link_in_byte(&in.link_in[port], HEAD[n]);
    link_in_byte(&in.link_in[port], type);
    for (uint32_t n = 0; n < count; n++) link_in_byte(&in.link_in[port], body[n]);
    link_in_byte(&in.link_in[port], 0xF7);
}

static void announces(void) { tells(FAR_ANNOUNCE, (const uint8_t[]){0, 21, 1, (uint8_t)frames_told, 0}, 5); }
static uint8_t states[FAR_LOOPS];
static void state(uint32_t loop, uint32_t is)
{
    uint8_t b[10] = {0};
    states[loop] = (uint8_t)is;
    for (uint32_t n = 0; n < FAR_LOOPS; n++) b[n / 2u] |= (uint8_t)(states[n] << (n & 1u) * 3u);
    tells(FAR_STATES, b, 10);
}

static void takes(void)
{
    static uint8_t frame[16];
    static uint32_t count;
    link_t *l = &in.link;
    l->up = (uint8_t)((talks & 2u && !gone ? 1u << port_now : 0u) | (other ? 1u << other : 0u));
    for (uint32_t p = 0; p < LINK_PORTS; p++) l->room[p] = holds_back ? 0u : 64u;
    if (holds_back) return;
    for (; l->r != l->w; l->r++) {
        uint32_t packet = l->packet[l->r % LINK_QUEUE], kind = packet & 15u, port = l->to[l->r % LINK_QUEUE], status = packet >> 8 & 255u;
        if (other && port == other) {
            static uint8_t its[16];
            static uint32_t long_of;
            if (kind < 4u || kind > 7u) continue;
            for (uint32_t n = 0; n < (kind == 6u ? 2u : 3u); n++) { if (long_of < 16u) its[long_of] = (uint8_t)(packet >> (8u + 8u * n)); long_of++; }
            if (kind == 4u) continue;
            long_of = 0;
            if (its[5] == LINK_REFRESH) other_refreshes++;
            if (its[5] != LINK_HELLO) continue;
            if ((its[7] | (uint32_t)its[8] << 7) != other_session || !other_session) { other_session = MET + ++other_news; }
            meets(other, other_session, FAR_ANNOUNCE, 0, 0);
            continue;
        }
        EXPECT("only to the port that is there", port == port_now);
        if (kind >= 4u && kind <= 7u) {
            for (uint32_t n = 0; n < (kind == 6u ? 2u : 3u); n++) { if (count < 16u) frame[count] = (uint8_t)(packet >> (8u + 8u * n)); count++; }
            if (kind == 4u) continue;
            EXPECT("eleven bytes a frame", count == 11u && frame[0] == 0xF0 && frame[1] == 0x7D && frame[2] == 0x4D && frame[3] == 0x34 && frame[4] == 1 && frame[10] == 0xF7);
            for (uint32_t n = 1; n < 10; n++) EXPECT("seven bits", frame[n] < 128u);
            if (frame[5] == LINK_HELLO) { hellos++; last_session = frame[7] | (uint32_t)frame[8] << 7; last_state = frame[9]; EXPECT("the model", frame[6] == 3); if (talks & 1u) announces(); }
            if (frame[5] == LINK_MODE) { modes++; last_state = frame[6]; }
            refreshes += frame[5] == LINK_REFRESH;
            places += frame[5] == LINK_PLACES;
            tempos += frame[5] == LINK_TEMPO;
            count = 0;
            continue;
        }
        EXPECT("nothing inside a frame", count == 0);
        EXPECT("a whole message", kind == status >> 4 && status >= 0x80u && status < 0xF0u);
        uint32_t channel = (status & 15u) + 1u, one = packet >> 16 & 127u, two = packet >> 24 & 127u;
        if (kind == 9u) held_notes[channel][one]++;
        if (kind == 8u) held_notes[channel][one] = 0;
        heard[heards++ % HEARD_MOST] = (__typeof__(heard[0])){(uint8_t)kind, (uint8_t)channel, (uint8_t)one, (uint8_t)two, ms_whole};
    }
}

static void turn(void)
{
    takes();
    instrument_run(&in, ms_whole, SND_BLOCK);
    snd_rig_block(&rig, left, right, SND_BLOCK);
    for (uint32_t i = 0; i < SND_BLOCK; i++) if (snd_abs(left[i]) > loudest) loudest = snd_abs(left[i]);
    frames += SND_BLOCK;
    ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u);
}
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void clear(void) { wait(30); heards = 0; loudest = 0.0f; }
static uint32_t count_of(uint32_t type, uint32_t channel, uint32_t one)
{
    uint32_t found = 0;
    for (uint32_t n = 0; n < heards && n < HEARD_MOST; n++) found += heard[n].type == type && heard[n].channel == channel && (one == 255u || heard[n].one == one);
    return found;
}
static uint32_t on_channel(uint32_t channel) { return count_of(9, channel, 255) + count_of(8, channel, 255) + count_of(11, channel, 255) + count_of(14, channel, 255); }
static int32_t value_sent(uint32_t channel, uint32_t cc) { for (uint32_t n = 0; n < heards && n < HEARD_MOST; n++) if (heard[n].type == 11u && heard[n].channel == channel && heard[n].one == cc) return heard[n].two; return -1; }
static int32_t steps_of(uint32_t channel, uint32_t cc)
{
    int32_t steps = 0;
    for (uint32_t n = 0; n < heards && n < HEARD_MOST; n++) if (heard[n].type == 11u && heard[n].channel == channel && heard[n].one == cc) steps += (int32_t)heard[n].two - 64;
    return steps;
}
static uint32_t still_down(void) { uint32_t n = 0; for (uint32_t c = 0; c < 17u; c++) for (uint32_t k = 0; k < 128u; k++) n += held_notes[c][k] != 0; return n; }

static void fresh(int there)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    memset(states, 0, sizeof states);
    memset(held_notes, 0, sizeof held_notes);
    other = other_session = other_news = other_refreshes = gone = 0;
    ms_whole = frames = heards = hellos = frames_told = refreshes = places = tempos = modes = jack_pulses = jack_starts = side_bytes = holds_back = 0;
    talks = there ? 3 : 0;
    wait(50);
    if (!there) return;
    told(FAR_TIME, "01 30 09 10 00 00 00");
    state(0, FAR_IS_EMPTY);
    wait(DEAD_MS + 100);
    clear();
}
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); wait(20); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); wait(5); }
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); wait(5); }
static void turn_knob(uint32_t knob, int32_t by) { for (uint32_t n = 0; n < 16; n++) { instrument_turn(&in, knob, by / 16); wait(8); } wait(20); }
static void click(uint32_t knob, int32_t way) { for (uint32_t n = 0; n < 4u; n++) { instrument_turn(&in, knob, way * TURN_SLOW); wait(12); } wait(20); }
static void looks(void) { screen_player(&live, &in, in.ms, &view); screen_far(&shown, &in.far, view.held ? controls_hold(&in.controls) : NO_HOLD, in.ms, &view); }

static void session(void)
{
    fresh(0);
    EXPECT("no word without a link", !hellos && !in.link.w);
    tap(BT);
    EXPECT("alone is said and nothing changes", in.notice == SAYS_ALONE && !in.controls.side && !in.route.far);
    talks = 2;
    wait(12);
    EXPECT("HELLO at once on a new link", hellos == 1u && last_session == 0u && last_state == MC_WANTS_BEAT);
    wait(3000);
    EXPECT("HELLO each second", hellos >= 3u && hellos <= 5u);
    EXPECT("no session yet", !mc_there(&in) && last_session == 0u && !in.out.linked);
    talks = 3;
    wait(2100);
    EXPECT("the session is named", mc_there(&in) && last_session == 149u && in.out.linked && tempos && places);
    side_bytes = jack_pulses = 0;
    wait(2000);
    EXPECT("the clock goes to the jack and not back to the MC-420", jack_pulses > 90u && jack_pulses < 100u && !side_bytes);
    told(FAR_TIME, "11 30 09 10 00 00 00");
    wait(50);
    jack_pulses = 0;
    wait(2000);
    EXPECT("silent on the jack while the MC-420 clocks the KO", !jack_pulses);
    frames_told = (frames_told + 3u) & 127u;
    refreshes = 0;
    wait(2100);
    EXPECT("missing frames are asked for", refreshes >= 1u);
    tap(BT);
    EXPECT("BT: its side, told at once", in.controls.side && in.route.far && modes == 1u && last_state == (MC_WANTS_BEAT | 1u));
    told(FAR_BYE, "");
    wait(20);
    EXPECT("BYE ends it and the side is ours", !mc_there(&in) && !in.controls.side && !in.route.far && !in.out.linked);
    wait(1500);
    EXPECT("back with the next HELLO", mc_there(&in) && !in.controls.side);
    talks = 2;
    wait(2000);
    tap(BT);
    wait(1200);
    EXPECT("three seconds of silence end it", !mc_there(&in) && !in.controls.side);
    talks = 3;
    wait(1500);
    press(BT);
    EXPECT("held: a visit", in.controls.side);
    wait(400);
    let(BT);
    EXPECT("and back", !in.controls.side && mc_there(&in));
    talks = 0;
    wait(20);
    EXPECT("a lost link ends it at once", !mc_there(&in) && !in.out.linked);
    port_now = 2;
    fresh(1);
    EXPECT("by radio too", mc_there(&in) && in.out.far_port == PORT_RADIO);
    port_now = 0;
}

static void two_ways_at_once(void)
{
    fresh(1);
    other = 2;
    wait(5000);
    EXPECT("the way that waits is met once and then named", mc_there(&in) && other_news == 1u && in.out.far_port == PORT_USB);
    gone = 1;
    wait(2100);
    EXPECT("the other way takes over and is told everything", mc_there(&in) && in.out.far_port == PORT_RADIO && other_news == 2u && !other_refreshes);
    fresh(1);
    other = 2;
    wait(2100);
    gone = 1;
    wait(12);
    meets(2, other_session, FAR_ANNOUNCE, 0, 0);
    wait(40);
    EXPECT("an answer on its way still begins it, and everything is asked for", mc_there(&in) && other_refreshes == 1u);
}

static void whose_side(void)
{
    fresh(1);
    tap_pad(0);
    EXPECT("a pad is its loop", count_of(9, 10, 36) == 1u && count_of(8, 10, 36) == 1u && in.loops.loop[0].state == LOOP_EMPTY);
    clear();
    tap(REC);
    EXPECT("REC", count_of(9, 16, 95) == 1u && in.loops.take == NO_PAD);
    state(0, FAR_PLAYS);
    clear();
    tap(PLAY);
    EXPECT("PLAY", count_of(9, 16, 81) == 1u);
    clear();
    tap(BACK);
    EXPECT("undo", count_of(9, 16, 94) == 1u && count_of(8, 16, 94) == 1u);
    clear();
    key(20, 200);
    EXPECT("dark: the keys are ours", !on_channel(13) && loudest > 0.001f);
    turn_knob(K4, 800);
    EXPECT("and the knobs", !on_channel(16) && !on_channel(15) && in.now.value[SOUND_BASS][J_FILTER] != 8192);
    press(KNOB_BANK);
    wait(400);
    turn_knob(K4, 1600);
    let(KNOB_BANK);
    EXPECT("big moves are its own", count_of(9, 16, 109) == 1u && count_of(8, 16, 109) == 1u && steps_of(16, 23) == 100 && in.now.value[0][J_ALL_FILTER] == 8192);
    clear();
    instrument_fader(&in, 1, 300);
    wait(100);
    instrument_fader(&in, 1, 700);
    wait(100);
    EXPECT("LOOPS is its fader", count_of(11, 16, 103) && count_of(11, 16, 71) && in.now.value[0][J_LOOPS] == 12288);
    tap(BT);
    clear();
    key(0, 40);
    key(11, 40);
    EXPECT("its drums", count_of(9, 10, 52) == 1u && count_of(9, 10, 63) == 1u && count_of(8, 10, 63));
    loudest = 0.0f;
    wait(1500);
    loudest = 0.0f;
    key(20, 100);
    wait(50);
    EXPECT("its keys, and nothing of ours", count_of(9, 13, 44) == 1u && count_of(8, 13, 44) == 1u && loudest < 0.001f);
    clear();
    for (uint32_t k = K1; k <= K8; k++) { turn_knob(k, 1600); turn_knob(k, -1600); }
    for (uint32_t k = K1; k <= K8; k++) EXPECT("the eight of DUB", count_of(11, 16, 20u + k) && steps_of(16, 20u + k) == 0);
    clear();
    tap(PARA);
    static const uint8_t STATION[8] = {31, 32, 33, 12, 13, 15, 30, 29};
    for (uint32_t k = K1; k <= K8; k++) turn_knob(k, 1600);
    for (uint32_t k = K1; k <= K8; k++) EXPECT("the synth's eight after PARA", steps_of(15, STATION[k]) == 100);
    EXPECT("and only those", !on_channel(16));
    press(PARA);
    wait(400);
    clear();
    for (uint32_t k = K1; k <= K8; k++) turn_knob(k, 1600);
    for (uint32_t f = 0; f < 4u; f++) { instrument_fader(&in, f, 400); wait(60); instrument_fader(&in, f, 800); wait(60); }
    for (uint32_t k = 0; k < 12u; k++) EXPECT("inside the synth", steps_of(15, k) > 0);
    let(PARA);
    told(FAR_NOT_THERE, "00 00 00 00 01");
    press(PARA);
    looks();
    wait(400);
    clear();
    turn_knob(K1, 1600);
    looks();
    EXPECT("a parameter that is not there sends nothing and shows it", !on_channel(15) && view.missing & 1u);
    let(PARA);
    clear();
    tap(PATCH);
    EXPECT("next sound", count_of(9, 15, 1) == 1u);
    press(BACK);
    tap(PATCH);
    let(BACK);
    EXPECT("as it came", count_of(9, 15, 2) == 1u && !still_down());
    clear();
    press(BACK);
    turn_knob(K5, 160);
    let(BACK);
    EXPECT("undo held and a knob: undo first, let go after", heard[0].one == 94u && heard[0].type == 9u && steps_of(15, 13) && heard[heards - 1u].one == 94u && heard[heards - 1u].type == 8u);
    clear();
    press(BACK);
    for (uint32_t n = 0; n < 10u; n++) { instrument_turn(&in, K1, 100); wait(10); }
    instrument_button(&in, BACK, 0);
    for (uint32_t n = 0; n < 10u; n++) { instrument_turn(&in, K1, 100); wait(30); }
    wait(600);
    EXPECT("undo let go under a turning knob is let go", count_of(9, 16, 94) == count_of(8, 16, 94) && count_of(9, 16, 94));
    clear();
    instrument_bend(&in, 12000);
    instrument_wheel(&in, 9000);
    instrument_pedal(&in, 1);
    wait(30);
    instrument_pedal(&in, 0);
    wait(30);
    EXPECT("the wheels and the pedal", count_of(14, 13, 255) == 1u && count_of(11, 13, 1) == 1u && count_of(11, 13, 64) == 2u);
    clear();
    tap(BT);
    EXPECT("leaving its side centres the bend", count_of(14, 13, 0) == 1u && heard[heards - 1u].type != 9u);
}

static void low_keys(void)
{
    static const uint8_t FXS[LOW_KEYS] = {40, 82, 41, 83, 42, 43, 84, 44, 85, 45, 86, 46}, GLOBES[LOW_KEYS] = {123, 125, 47, 124, 70, 71, 98, 64, 126, 113, 127, 0};
    fresh(1);
    press(GLOBE);
    wait(400);
    clear();
    key(LOW_G, 100);
    wait(30);
    EXPECT("LIVE is ours while the keys are", !on_channel(16));
    let(GLOBE);
    tap(BT);
    wait(500);
    press(GLOBE);
    wait(400);
    uint32_t low = in.route.drums_low;
    for (uint32_t k = 0; k < LOW_B; k++) { clear(); key(k, 100); wait(30); if (k == LOW_DS) { EXPECT("D# moves the drums here and says nothing there", !on_channel(16) && in.route.drums_low != low); key(k, 100); wait(30); continue; } EXPECT("GLOBE's low keys are its own, lit or not", count_of(9, 16, GLOBES[k]) == 1u && count_of(8, 16, GLOBES[k]) == 1u && on_channel(16) == 2u); }
    clear(); key(LOW_B, 100); wait(30); EXPECT("low B sends nothing", !on_channel(16));
    clear(); key(RESET_KEY, 100); wait(30); EXPECT("RESET sends CLEAR ALL", count_of(9, 16, 91) == 1u && count_of(8, 16, 91) == 1u && on_channel(16) == 2u);
    let(GLOBE);
    tap(BT);
    EXPECT("and never ours", !in.loops.any_beat);
    press(FX);
    wait(400);
    for (uint32_t k = 0; k < LOW_KEYS; k++) { clear(); key(k, 100); wait(30); EXPECT("dark: throws stay ours, drops go to both", count_of(9, 16, FXS[k]) == (k == LOW_C || k == LOW_D ? 0u : 1u)); }
    let(FX);
    tap(BT);
    clear();
    press(FX);
    wait(400);
    EXPECT("FX is held there", count_of(9, 16, 110) == 1u);
    for (uint32_t k = 0; k < LOW_KEYS; k++) { clear(); key(k, 100); wait(30); EXPECT("lit: all twelve", count_of(9, 16, FXS[k]) == 1u && count_of(8, 16, FXS[k]) == 1u); }
    clear();
    turn_knob(K6, 1600);
    let(FX);
    EXPECT("DRIVE", steps_of(16, 25) == 100 && count_of(8, 16, 110) == 1u);
    press(PATCH);
    wait(400);
    static const uint8_t A[12] = {0, 1, 8, 9, 16, 17, 24, 25, 32, 33, 66, 65};
    for (uint32_t k = 0; k < LOW_KEYS; k++) { clear(); key(k, 100); wait(30); EXPECT("A1 to A10, DRUM REC, SAMPLE REC", count_of(9, 16, A[k]) == 1u && count_of(8, 16, A[k]) == 1u); }
    let(PATCH);
    EXPECT("nothing hangs", !still_down());
}

static uint32_t place_of(int32_t step, uint32_t places) { return (uint32_t)(step < 0 ? 0 : step * (int32_t)places / 1024) >= places ? places - 1u : (uint32_t)(step < 0 ? 0 : step * (int32_t)places / 1024); }
static uint32_t roll_of(int32_t step) { return step < 31 ? 0u : 1u + place_of((step - 31) * 1024 / 993, 4); }

static void one_click(void)
{
    static const struct { uint8_t hold, knob, channel, cc, places; int16_t from; } DIAL[] = {{PATCH, K4, 15, 34, 8, 64}, {KNOB_BANK, K3, 16, 22, 5, 512}, {FX, K3, 16, 22, 8, 320}, {KNOB_BANK, K2, 16, 21, 0, 0}};
    fresh(1);
    tap(BT);
    for (uint32_t d = 0; d < 4u; d++) {
        int32_t at = DIAL[d].from;
        uint8_t dials[13] = {0}, type[2] = {34, (uint8_t)(at >> 3)};
        for (uint32_t k = 0; k < 12; k++) dials[k + 1u] = (uint8_t)(at >> 3);
        press(DIAL[d].hold);
        if (DIAL[d].hold == KNOB_BANK) told(FAR_NAME, "20 42 49 47 20 4D 4F 56 45 53");
        if (DIAL[d].hold == FX) told(FAR_NAME, "20 46 58");
        tells(FAR_SYNTH, type, 2);
        tells(FAR_VALUES, dials, 13);
        wait(700);
        for (int32_t n = 0; n < 24; n++) {
            int32_t way = n / 3 & 1 ? -1 : 1;
            uint32_t was = DIAL[d].places ? place_of(at, DIAL[d].places) : roll_of(at), last = DIAL[d].places ? DIAL[d].places - 1u : 4u;
            clear();
            click(DIAL[d].knob, way);
            at += steps_of(DIAL[d].channel, DIAL[d].cc);
            at = at < 0 ? 0 : at > 1024 ? 1024 : at;
            uint32_t now = DIAL[d].places ? place_of(at, DIAL[d].places) : roll_of(at), wanted = way > 0 ? was < last ? was + 1u : was : was ? was - 1u : 0u;
            if (now != wanted) printf("dial %u click %d: %u to %u instead of %u, %d steps\n", d, n, was, now, wanted, steps_of(DIAL[d].channel, DIAL[d].cc));
            EXPECT("one click, one place", now == wanted);
        }
        let(DIAL[d].hold);
    }
    press(PATCH);
    wait(400);
    for (uint32_t knob = K1; knob <= K2; knob++) { clear(); click(knob, 1); EXPECT("the family stays here", !on_channel(15)); }
    in.now.value[0][J_FAMILY] = 0;
    set_t mine = in.now;
    clear();
    instrument_pad(&in, 5, 100); wait(20); instrument_pad(&in, 5, 0);
    EXPECT("a pad asks the MC-420 for its sound", value_sent(15, 115) == (int32_t)patch_sound_at(1, 0, 1)->number && on_channel(15) == 1u);
    for (uint32_t n = 0; n < FAMILY_EDGES * FAMILIES; n++) { instrument_turn(&in, K1, 32); wait(8); }
    clear();
    instrument_pad(&in, 1, 100); wait(20); instrument_pad(&in, 1, 0);
    EXPECT("and for its kit", patch_page(&in) == PATCHES_KITS && value_sent(15, 116) == SND_KIT_NUMBER[patch_kit_at(0, 1)] && on_channel(15) == 1u);
    if (patch_kit_at(3, 3) >= SND_KITS) { clear(); instrument_pad(&in, 15, 100); wait(20); instrument_pad(&in, 15, 0); EXPECT("an empty place asks nothing", !on_channel(15)); }
    EXPECT("ours stays as it is", !memcmp(&mine.value[SOUND_LEAD], &in.now.value[SOUND_LEAD], sizeof mine.value[SOUND_LEAD]) && in.now.value[SOUND_BASS][J_SOUND] == mine.value[SOUND_BASS][J_SOUND] && in.now.value[0][J_KIT] == mine.value[0][J_KIT] && in.now.sound == mine.sound);
    EXPECT("nothing told, nothing in hand", patch_number(&in) == FAR_NONE_OF_THESE);
    uint8_t choice[2] = {31, 9};
    tells(FAR_CHOICE, choice, 2);
    wait(50);
    EXPECT("its kit is told", patch_number(&in) == 9);
    in.now.value[0][J_FAMILY] = 0;
    EXPECT("its sound too", patch_number(&in) == 31);
    clear();
    instrument_pad(&in, 6, 100); wait(20);
    let(PATCH);
    instrument_pad(&in, 6, 0); wait(30);
    EXPECT("a pad that chose is let go in silence", !on_channel(10));
}

static void comes_and_goes(void)
{
    fresh(0);
    instrument_pad(&in, 3, 100);
    wait(30);
    instrument_pad(&in, 3, 0);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    talks = 3;
    wait(60);
    told(FAR_TIME, "01 30 09 10 00 00 00");
    state(3, FAR_IS_EMPTY);
    wait(30);
    heards = 0;
    tap_pad(5);
    EXPECT("dead for two seconds", !on_channel(10) && in.loops.loop[5].state == LOOP_EMPTY);
    tap_pad(3);
    EXPECT("our open take ends on its own pad", in.loops.take == NO_PAD && in.loops.loop[3].state == LOOP_PLAYING && !on_channel(10));
    wait(DEAD_MS);
    tap_pad(3);
    EXPECT("then the pad is its loop and ours plays on", count_of(9, 10, 39) == 1u && in.loops.loop[3].state == LOOP_PLAYING);
    press(SEQ);
    tap_pad(3);
    let(SEQ);
    EXPECT("SEQ held: ours", in.picked == 3u && count_of(9, 10, 39) == 1u);
    if (in.loops.waits) wait(3000);
    state(7, FAR_RECORDS);
    tap(BT);
    clear();
    instrument_key(&in, 20, 100);
    instrument_key(&in, 5, 100);
    wait(50);
    talks = 0;
    wait(50);
    instrument_key(&in, 20, 0);
    instrument_key(&in, 5, 0);
    talks = 3;
    memset(states, 0, sizeof states);
    memset(held_notes, 0, sizeof held_notes);
    wait(50);
    EXPECT("held keys leave nothing behind", !on_channel(17) && in.route.went[20].goes == 0);
    talks = 0;
    wait(DEAD_MS + 200);
    tap_pad(7);
    EXPECT("the pad of its open take waits ten seconds", in.loops.loop[7].state == LOOP_EMPTY && in.loops.take == NO_PAD);
    wait(FAR_OPEN_MS);
    tap_pad(7);
    EXPECT("then it is ours", in.loops.take == 7u);
    loudest = 0.0f;
    key(20, 100);
    EXPECT("and the keys sound here again", loudest > 0.001f);
}

static void ko_starts(void)
{
    fresh(1);
    state(0, FAR_RECORDS);
    wait(500);
    EXPECT("recording starts nothing", !jack_starts);
    told(FAR_PENDING, "01 00 40 00");
    state(0, FAR_FINISHING);
    uint32_t from = instrument_tick(&in);
    wait(700);
    EXPECT("its first loop starts the KO at its top, a beat on", jack_starts == 1u && jack_start_tick - from > 900u && jack_start_tick - from < 1020u);
    state(0, FAR_PLAYS);
    wait(500);
    state(1, FAR_PLAYS);
    wait(500);
    EXPECT("once", jack_starts == 1u);
    fresh(0);
    talks = 3;
    wait(60);
    state(0, FAR_PLAYS);
    wait(3000);
    EXPECT("loops that already played when it came start nothing", !jack_starts);
}

static void follows(void)
{
    fresh(1);
    uint32_t bpm = 133500;
    float beat = 0.0f;
    for (uint32_t n = 0; n < 60; n++) {
        uint32_t place = (uint32_t)(beat * 1024.0f) % 131072u;
        tells(FROM_FAR, (const uint8_t[]){bpm & 127u, bpm >> 7 & 127u, (uint8_t)(bpm >> 14), place & 127u, place >> 7 & 127u, (uint8_t)(place >> 14)}, 6);
        uint32_t begun = frames;
        wait(503);
        beat += (float)(frames - begun) / 44117.647f * (float)bpm / 60000.0f;
    }
    uint32_t place = (uint32_t)(beat * 960.0f) % BAR_TICKS, ours = (instrument_tick(&in) - in.beat.bar) % BAR_TICKS, away = (place - ours + BAR_TICKS) % BAR_TICKS;
    EXPECT("the beat is followed", in.beat.follows && in.beat.bpm == bpm && (away < 40u || away > BAR_TICKS - 40u));
    talks = 0;
    wait(50);
    EXPECT("alone again, no jump in tempo", !in.beat.follows && in.beat.bpm == bpm);
}

static void lights(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh(1);
    state(0, FAR_PLAYS);
    state(1, FAR_MUTED);
    wait(100);
    looks();
    lights_pads(&in, &view, pad);
    lights_buttons(&in, &view, lit);
    EXPECT("its loops on the pads and BT faint", pad[0].green > 15 && !pad[0].blue == !pad[0].blue && pad[1].red && pad[1].green && lit[BT] == FAINT && lit[PLAY] == BRIGHT && lit[REC] == FAINT);
    tap(BT);
    told(FAR_NAME, "22 53 54 41 52 54");
    wait(50);
    looks();
    lights_buttons(&in, &view, lit);
    EXPECT("BT bright, its sound on the screen", lit[BT] == BRIGHT && !strcmp(view.sound, "START") && view.side == SIDE_MC420);
    talks = 0;
    wait(50);
    looks();
    lights_pads(&in, &view, pad);
    lights_buttons(&in, &view, lit);
    EXPECT("dark while the pads do nothing", !pad[0].green && !pad[1].red && lit[BT] == DARK && view.notice && !strcmp(view.notice, "PADS"));
}

static void pads_rise_and_fall(void)
{
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    fresh(1);
    looks();
    lights_pads(&in, &view, pad);
    EXPECT("nothing recorded: the first pad is offered", pad[0].red && !pad[1].red);
    state(0, FAR_PLAYS);
    told(FAR_LOOP, "00 03 64 00 02 00 00");
    told(FAR_OUTLINE, "0 0 7 0 0 0 7 0 0 0 7 0 0 0 7 0 0 0");
    told(FAR_TIME, "09 30 09 10 00 00 00");
    wait(500);
    looks();
    shown.turned_ms -= 25;
    uint32_t rises = 0, was = 0;
    for (uint32_t n = 0; n < 200; n++) {
        wait(10);
        looks();
        lights_pads(&in, &view, pad);
        rises += pad[0].green > was;
        was = pad[0].green;
        EXPECT("a playing pad never goes below its lowest step", was >= 19);
    }
    EXPECT("one rise a beat", rises >= 3 && rises <= 5);

    fresh(0);
    tap_pad(0);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    tap_pad(0);
    talks = 3;
    wait(DEAD_MS + 1500);
    tap(SEQ);
    wait(2300);
    looks();
    lights_buttons(&in, &view, lit);
    EXPECT("SEQ is bright while it holds the loops silent", mc_there(&in) && lit[SEQ] == BRIGHT);

    fresh(1);
    tap(BT);
    for (uint32_t n = 0; n < LOOP_COUNT; n++) { state(n, FAR_PLAYS); wait(5); }
    for (uint32_t loop = 0; loop < LOOP_COUNT; loop++) {
        press(FADER_BANK);
        wait(100);
        tap_pad(loop);
        instrument_fader(&in, loop % 4u, 300);
        wait(30);
        clear();
        instrument_fader(&in, loop % 4u, 700);
        wait(60);
        EXPECT("the level of the loop in hand", steps_of(MC, MC_LEVELS + loop) > 0);
        for (uint32_t other = 0; other < 20u; other++) EXPECT("and of no other", other == loop || !steps_of(MC, MC_LEVELS + other));
        let(FADER_BANK);
        wait(50);
    }
}

static const char *knob_says(uint32_t knob)
{
    static char text[24];
    looks();
    scr_say_value(text, sizeof text, scr_shows(&view, scr_job(&view, knob)), scr_places(scr_job(&view, knob)), view.value[knob], view.given[knob]);
    return view.missing >> knob & 1u ? "-" : text;
}

static void input_levels(void)
{
    fresh(1);
    tap(BT);
    wait(500);
    press(GLOBE);
    looks();
    wait(400);
    clear();
    instrument_turn(&in, K1, 600);
    wait(60);
    EXPECT("no input held: nothing", !on_channel(16) && !strcmp(knob_says(K1), "-"));
    instrument_key(&in, LOW_GS, 100);
    wait(30);
    told(FAR_NAME, "20 44 55 42");
    tells(FAR_VALUES, (const uint8_t[]){0, 127}, 2);
    wait(1200);
    EXPECT("the right end is +12 dB", !strcmp(knob_says(K1), "+12dB"));
    tells(FAR_VALUES, (const uint8_t[]){0, 64}, 2);
    wait(1200);
    EXPECT("the middle is 0 dB", !strcmp(knob_says(K1), "0dB") && !strcmp(scr_name_at(&view, K1, 0), "INPUT 1"));
    clear();
    instrument_turn(&in, K1, 1200);
    wait(60);
    EXPECT("K1 is its level", on_channel(16) && in.far.value[PAGE_GLOBE][K1] > 9000 && in.far.value[PAGE_FIXED][K1] == 0);
    instrument_key(&in, LOW_AS, 100);
    looks();
    EXPECT("both", !strcmp(scr_name_at(&view, K1, 0), "INPUTS"));
    instrument_key(&in, LOW_GS, 0);
    looks();
    EXPECT("the second alone", !strcmp(scr_name_at(&view, K1, 0), "INPUT 2"));
    instrument_key(&in, LOW_AS, 0);
    clear();
    instrument_turn(&in, K1, 600);
    wait(60);
    EXPECT("let go: nothing again", !on_channel(16));
    let(GLOBE);
    static const int16_t LEVEL_AT[7][2] = {{16383, 12}, {11585, 6}, {8192, 0}, {5793, -6}, {4096, -12}, {2048, -24}, {1024, -36}};
    for (uint32_t n = 0; n < 7; n++) EXPECT("the level in dB", scr_input_level(LEVEL_AT[n][0]) == LEVEL_AT[n][1]);
}

static void inputs_alone_go_through_the_effects_or_plain(void)
{
    fresh(0);
    press(GLOBE);
    wait(400);
    looks();
    EXPECT("both plain at rest", !strcmp(view.modes[SCR_MODE_IN1], "PLAIN") && !strcmp(view.modes[SCR_MODE_IN2], "PLAIN") && !in.inputs_fx);
    instrument_key(&in, LOW_GS, 100); wait(60); instrument_key(&in, LOW_GS, 0);
    looks();
    EXPECT("G# takes the first through the effects", in.inputs_fx == 1u && !strcmp(view.modes[SCR_MODE_IN1], "FX") && !strcmp(view.modes[SCR_MODE_IN2], "PLAIN"));
    instrument_key(&in, LOW_AS, 100); wait(60); instrument_key(&in, LOW_AS, 0);
    looks();
    EXPECT("A# the second", in.inputs_fx == 3u && !strcmp(view.modes[SCR_MODE_IN2], "FX"));
    let(GLOBE);
    press(GLOBE);
    wait(400);
    instrument_key(&in, LOW_GS, 100); wait(60); instrument_key(&in, LOW_GS, 0);
    looks();
    EXPECT("they stay, and G# takes the first back", in.inputs_fx == 2u && !strcmp(view.modes[SCR_MODE_IN1], "PLAIN") && !strcmp(view.modes[SCR_MODE_IN2], "FX"));
    let(GLOBE);
}

static void input_level_from_our_side(void)
{
    fresh(1);
    press(GLOBE);
    wait(400);
    instrument_key(&in, LOW_AS, 100);
    told(FAR_NAME, "20 44 55 42");
    tells(FAR_VALUES, (const uint8_t[]){0, 64}, 2);
    wait(1200);
    clear();
    instrument_turn(&in, K1, 1200);
    wait(60);
    EXPECT("K1 is the held input's level, BT dark", on_channel(16) && !in.controls.side);
    EXPECT("and says so", knob_says(K1)[0] == '+' && strstr(knob_says(K1), "dB"));
    EXPECT("by its name", !strcmp(scr_name_at(&view, K1, 0), "INPUT 2"));
    instrument_key(&in, LOW_AS, 0);
    clear();
    instrument_turn(&in, K1, 600);
    wait(60);
    EXPECT("let go: nothing", !on_channel(16));
    let(GLOBE);
}

static void their_moves(void)
{
    fresh(1);
    tap(BT);
    wait(500);
    told(FAR_NAME, "20 44 55 42");
    tells(FAR_MOVES, (const uint8_t[]){5, 1, 1 << 5, 4, 0, 0, 0}, 7);
    wait(20);
    EXPECT("K1, K3 and K8 move", far_moves(&in.far, NO_HOLD, K1) && !far_moves(&in.far, NO_HOLD, K2) && far_moves(&in.far, NO_HOLD, K3) && far_moves(&in.far, NO_HOLD, K8));
    EXPECT("and the synth's numbers 5 and 9", far_moves(&in.far, PARA, K6) && far_moves(&in.far, PARA, F2) && !far_moves(&in.far, PARA, K1));
    EXPECT("not on a page that was not told", !far_moves(&in.far, KNOB_BANK, K1));
    in.far.lost = 1;
    told(FAR_LIMITING, "00");
    wait(20);
    EXPECT("asked again: none until told", !far_moves(&in.far, NO_HOLD, K1) && !far_moves(&in.far, PARA, K6));
    tells(FAR_MOVES, (const uint8_t[]){5, 1, 1 << 5, 4, 0, 0, 0}, 7);
    wait(20);
    told(FAR_BYE, "");
    wait(20);
    EXPECT("BYE ends them", !in.far.moves_dials && !in.far.moves_synth[0]);
}

static void station_values(void)
{
    fresh(1);
    tap(BT);
    wait(500);
    tap(PARA);
    tells(FAR_SYNTH, (const uint8_t[]){12, 100}, 2);
    wait(400);
    looks();
    EXPECT("K4 of the station is its number 12", view.station && view.value[K4] == far_wide(100));
    tells(FAR_SYNTH_TEXT, (const uint8_t *)"\x0c" "1.4 kHz", 8);
    wait(20);
    EXPECT("and says what the MC-420 says", !strcmp(knob_says(K4), "1.4 kHz"));
    tells(FAR_SYNTH, (const uint8_t[]){12, 50}, 2);
    wait(400);
    EXPECT("an old text goes with a new number", strcmp(knob_says(K4), "1.4 kHz"));
}

static void lies_at(uint32_t type, uint32_t loop, uint32_t place, uint32_t when)
{
    if (type == FAR_LOOP) tells(type, (const uint8_t[]){(uint8_t)loop, 3, 100, 0, 16, place & 127u, (uint8_t)(place >> 7), when & 127u, (uint8_t)(when >> 7)}, 9);
    else tells(type, (const uint8_t[]){1, (uint8_t)loop, place & 127u, (uint8_t)(place >> 7), when & 127u, (uint8_t)(when >> 7)}, 6);
}
static void beats_at(uint32_t beat_1024) { tells(FROM_FAR, (const uint8_t[]){120000 & 127, 120000 >> 7 & 127, 120000 >> 14, beat_1024 & 127u, beat_1024 >> 7 & 127u, (uint8_t)(beat_1024 >> 14)}, 6); }
static int32_t place_now(uint32_t loop) { return (int32_t)(far_count(&in.far, in.ms) - in.far.start[loop]); }

static void counts_again(void)
{
    static const uint32_t PHASE[7] = {300, 1740, 2600, 3500, 1890, 700, 114814};
    for (uint32_t n = 0; n < 7; n++) {
        fresh(1);
        told(FAR_TIME, "09 30 09 10 00 00 00");
        uint32_t began = ms_whole;
        for (uint32_t k = 0; k < 12; k++) { beats_at((PHASE[n] + 4096u + (ms_whole - began) * 2048u / 1000u) & 131071u); wait(503); }
        told(FAR_STATES, "03 00 00 00 00 00 00 00 00 00");
        uint32_t closed = ms_whole;
        wait(20);
        if (n & 1u) beats_at((PHASE[n] + 4096u + (closed - began) * 2048u / 1000u) & 131071u);
        wait(144);
        EXPECT("the clock starts with its first loop", in.out.runs);
        if (!(n & 1u)) {
            uint32_t early = (ms_whole - closed) * 128u / 1000u;
            lies_at(FAR_LOOP, 4, 200, early);
            wait(5);
            EXPECT("told before the next BEAT: from its arrival", abs(place_now(4) - 200) <= 2);
        }
        beats_at((ms_whole - closed) * 2048u / 1000u);
        wait(177);
        uint32_t when = (ms_whole - closed) * 128u / 1000u;
        lies_at(FAR_LOOP, 2, 200, when);
        wait(120);
        lies_at(FAR_LOOP, 3, 200, when);
        wait(5);
        int32_t late = (int32_t)((ms_whole - closed) * 128u / 1000u - when);
        EXPECT("told in time", abs(place_now(2) - 200 - late) <= 4);
        EXPECT("told late, after the count began again", abs(place_now(3) - 200 - late) <= 4);
        int32_t own = beat_apart((int32_t)(beat_now(&in.beat) - in.beat.bar) - (int32_t)((ms_whole - closed) * 1920u / 1000u));
        EXPECT("the own beat goes with the loop's top at once", abs(own) < 60);
        for (uint32_t k = 0; k < 8; k++) { wait(503); beats_at((ms_whole - closed) * 2048u / 1000u); }
        own = beat_apart((int32_t)(beat_now(&in.beat) - in.beat.bar) - (int32_t)((ms_whole - closed) * 1920u / 1000u));
        EXPECT("and stays with it", abs(own) < 40);
    }
}

static void a_beat_before_the_bar_keeps_the_top_on_a_bar(void)
{
    fresh(1);
    in.beat.bar = beat_now(&in.beat) + 960u;
    beats_at(3072);
    wait(5);
    EXPECT("the top is a bar top also when the clock is short of the bar", (int32_t)(in.loops.top - in.beat.bar) % BAR_TICKS == 0 && (int32_t)(beat_now(&in.beat) - in.loops.top) >= 0);
}

static void late_places(void)
{
    fresh(1);
    told(FAR_TIME, "09 30 09 10 00 00 00");
    lies_at(FAR_LOOP, 2, 300, 5);
    wait(5);
    int32_t early = place_now(2);
    EXPECT("without a shared beat it counts from arrival", early >= 300 && early <= 304);
    uint32_t began = ms_whole, start = 127u * 1024u;
    for (uint32_t n = 0; n < 12; n++) { beats_at((start + (ms_whole - began) * 2048u / 1000u) & 131071u); wait(500); }
    uint32_t now = (127u * 64u + (ms_whole - began) * 128u / 1000u) & 8191u;
    lies_at(FAR_LOOP, 3, 300, (now - 19u) & 8191u);
    lies_at(FAR_LOOP, 4, 300, (now + 20u) & 8191u);
    lies_at(FAR_LOOP, 5, 300, (now - 300u) & 8191u);
    lies_at(FAR_PENDING, 6, 40, (now - 19u) & 8191u);
    wait(5);
    int32_t late = place_now(3), ahead = place_now(4), far_off = place_now(5), left = (int32_t)(in.far.pending_at - far_count(&in.far, in.ms));
    EXPECT("what came late is where it is by now", late >= 317 && late <= 323);
    EXPECT("a little ahead counts as now", ahead >= 300 && ahead <= 303);
    EXPECT("more than two beats counts from arrival", far_off >= 300 && far_off <= 303);
    EXPECT("what is left is less", left >= 17 && left <= 22);
}

static void own_loops_in_its_take(void)
{
    fresh(0);
    tap_pad(0);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    tap_pad(0);
    talks = 3;
    wait(DEAD_MS + 1500);
    looks();
    EXPECT("nothing to say while it records nothing", !view.notice);
    state(0, FAR_RECORDS);
    wait(100);
    looks();
    EXPECT("own loops sound into its take", view.notice && !strcmp(view.notice, "SMK IN TAKE") && view.alarm);
    tap(SEQ);
    wait(2300);
    looks();
    EXPECT("taken out", !view.notice && !view.alarm);
}

static void sustains(void)
{
    fresh(0);
    in.now.sound = in.route.sound = SOUND_PAD;
    instrument_pedal(&in, 1);
    key(20, 100);
    wait(2500);
    loudest = 0.0f;
    wait(200);
    float held = loudest;
    instrument_pedal(&in, 0);
    wait(12000);
    loudest = 0.0f;
    wait(200);
    EXPECT("the pedal holds and lets go", held > 0.002f && loudest < held / 4.0f);
}

static void crowded(void)
{
    fresh(1);
    tap(BT);
    clear();
    holds_back = 1;
    for (uint32_t n = 0; n < 60; n++) { key(12 + n % 25u, 5); turn_knob(K4, 160); }
    EXPECT("a stuck radio loses, never grows", in.link.w - in.link.r <= LINK_QUEUE);
    holds_back = 0;
    wait(200);
    EXPECT("and no note stays down", !still_down());
}

static void nothing_hangs(void)
{
    static const uint8_t CHORD[4] = {12, 16, 19, 23};
    fresh(1);
    tap(BT);
    for (uint32_t n = 0; n < 4; n++) instrument_key(&in, CHORD[n], 100);
    wait(50);
    EXPECT("four are down", still_down() == 4);
    holds_back = 1;
    for (uint32_t n = 0; n < 76; n++) { instrument_key(&in, 24 + n % 10u, 100); wait(32); instrument_key(&in, 24 + n % 10u, 0); wait(32); }
    for (uint32_t n = 0; n < 4; n++) instrument_key(&in, CHORD[n], 0);
    wait(100);
    holds_back = 0;
    wait(200);
    EXPECT("a chord let go at a port that stood still ends", !still_down());
    holds_back = 1;
    for (uint32_t n = 0; n < 4; n++) instrument_key(&in, CHORD[n], 100);
    wait(20);
    told(FAR_BYE, "");
    talks = 2;
    wait(50);
    clear();
    holds_back = 0;
    wait(200);
    EXPECT("nothing is struck after BYE", !still_down() && !count_of(9, MC_KEYS_CHANNEL, 255));
    for (uint32_t n = 0; n < 4; n++) instrument_key(&in, CHORD[n], 0);
    fresh(1);
    tap(BT);
    instrument_pad(&in, 5, 100);
    wait(50);
    EXPECT("a pad is down", still_down() == 1);
    talks = 2;
    wait(FAR_SILENCE_MS + 200);
    EXPECT("silence ends the link and lets the pad go", !in.far.there && !still_down());
    instrument_pad(&in, 5, 0);
    talks = 3;
    wait(1500);
    EXPECT("back again, nothing down", in.far.there && !still_down());
    tap(BT);
    wait(DEAD_MS + 100);
    if (!in.controls.side) tap(BT);
    press(REC);
    EXPECT("REC is down there", still_down() == 1);
    press(SEQ);
    let(REC);
    wait(50);
    EXPECT("REC let go under SEQ is let go there", !still_down());
    let(SEQ);
}

static void hostile(uint32_t seed)
{
    srand(seed);
    fresh(1);
    for (uint32_t n = 0; n < 60000 && bad < 20; n++) {
        uint32_t what = (uint32_t)rand() % 24u;
        if (what < 6) { uint8_t body[36]; uint32_t count = (uint32_t)rand() % 36u; for (uint32_t k = 0; k < count; k++) body[k] = (uint8_t)(rand() & (rand() % 50 ? 127 : 255)); tells((uint32_t)rand() % 40u, body, count); }
        else if (what < 8) for (uint32_t k = 0; k < 20; k++) link_in_byte(&in.link_in[(uint32_t)rand() % LINK_PORTS], (uint32_t)rand() & 255u);
        else if (what < 12) instrument_key(&in, (uint32_t)rand() % KEY_COUNT, rand() & 1 ? 100 : 0);
        else if (what < 14) instrument_pad(&in, (uint32_t)rand() % PAD_COUNT, rand() & 1 ? 100 : 0);
        else if (what < 18) { uint32_t b = (uint32_t)rand() % BUTTON_COUNT; instrument_button(&in, b, rand() & 1); }
        else if (what < 20) instrument_turn(&in, (uint32_t)rand() % 8u, rand() % 2000 - 1000);
        else if (what < 21) instrument_fader(&in, (uint32_t)rand() % 4u, (uint32_t)rand() % 1024u);
        else if (what < 22) instrument_pedal(&in, rand() & 1);
        else if (what < 23 && !(rand() % 40)) talks = talks ? 0 : 3;
        turn();
        looks();
    }
    EXPECT("a take stays a pad", in.loops.take == NO_PAD || in.loops.take < LOOP_COUNT);
    for (uint32_t k = 0; k < KEY_COUNT; k++) instrument_key(&in, k, 0);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) instrument_button(&in, b, 0);
    for (uint32_t p = 0; p < PAD_COUNT; p++) instrument_pad(&in, p, 0);
    if (in.controls.side || in.loops.take != NO_PAD) wait(100);
    talks = 0;
    wait(100);
    EXPECT("whatever was said, the keyboard is itself again", !in.controls.side && !in.route.far && !in.controls.far_holds && !in.out.linked && !in.far_pads);
}

static uint32_t heard_at(uint32_t type, uint32_t channel, uint32_t one) { for (uint32_t n = 0; n < heards; n++) if (heard[n].type == type && heard[n].channel == channel && heard[n].one == one) return n + 1u; return 0; }
static void automation_over_there(void)
{
    for (uint32_t side = 0; side < 2; side++) {
        fresh(1);
        if (side) tap(BT);
        for (uint32_t n = 0; n < 4; n++) state(n, FAR_PLAYS);
        wait(50);
        clear();
        tap(FADER_BANK);
        wait(50);
        EXPECT("tapped: the live effects of the side in hand", count_of(9, 16, 124) == side && in.automation == !side);
        clear();
        press(FADER_BANK);
        instrument_pad(&in, 2, 100);
        wait(30);
        EXPECT("held, then the loop that is meant", heard_at(9, 16, 48) && heard_at(9, 10, 66) > heard_at(9, 16, 48) && !count_of(9, 10, 38));
        clear();
        instrument_turn(&in, K2, 300);
        wait(40);
        EXPECT("the knob is its GATE", steps_of(16, 21) > 0);
        uint8_t volumes[9] = {0, 99, 98, 97, 96, 95, 94, 93, 92};
        int32_t reverb = far_value(&in.far, NO_HOLD, K1);
        tells(FAR_VALUES, volumes, 9);
        wait(700);
        EXPECT("the loop's own values under the knobs", far_value(&in.far, FADER_BANK, K3) == far_wide(97));
        EXPECT("REVERB is none of them", far_value(&in.far, NO_HOLD, K1) == reverb && reverb != far_wide(99));
        instrument_pad(&in, 2, 0);
        wait(500);
        EXPECT("touched, it stays in hand", held_notes[10][66]);
        instrument_pad(&in, 3, 100);
        wait(30);
        EXPECT("another takes over", !held_notes[10][66] && held_notes[10][67]);
        instrument_pad(&in, 1, 100);
        wait(30);
        EXPECT("two at once", held_notes[10][65] && held_notes[10][67]);
        clear();
        press(KNOB_BANK);
        instrument_turn(&in, K3, 300);
        wait(40);
        EXPECT("with KNOB BANK the whole loop", held_notes[16][49] && !held_notes[16][109] && steps_of(16, 22) > 0);
        let(KNOB_BANK);
        instrument_pad(&in, 1, 0);
        instrument_pad(&in, 3, 0);
        let(FADER_BANK);
        wait(40);
        EXPECT("all let go", !held_notes[16][49] && !held_notes[16][48] && !held_notes[10][65] && !held_notes[10][66] && !held_notes[10][67]);
        press(KNOB_BANK);
        wait(30);
        EXPECT("KNOB BANK alone", held_notes[16][109] && !held_notes[16][49]);
        press(FADER_BANK);
        wait(30);
        EXPECT("both: flat", !held_notes[16][109] && held_notes[16][49]);
        let(FADER_BANK);
        wait(30);
        EXPECT("back to KNOB BANK", held_notes[16][109] && !held_notes[16][49] && !held_notes[16][48]);
        let(KNOB_BANK);
        press(FADER_BANK);
        instrument_pad(&in, 0, 100);
        wait(20);
        let(FADER_BANK);
        wait(30);
        EXPECT("meant until its own release", held_notes[10][64] && !held_notes[16][48]);
        instrument_pad(&in, 0, 0);
        wait(30);
        EXPECT("and then not", !held_notes[10][64]);
    }
}

static void ends_are_owed_and_paid(void)
{
    static link_t l;
    link_start(&l);
    l.port = 0;
    link_note(&l, 1, 60, 100);
    link_note(&l, 2, 61, 100);
    link_lets_go(&l);
    uint32_t begins = 0, ends = 0;
    for (uint32_t at = l.r; at != l.w; at++) { begins += (l.packet[at % LINK_QUEUE] & 15u) == 9u; ends += (l.packet[at % LINK_QUEUE] & 15u) == 8u; }
    EXPECT("letting go starts no note that still waits", !begins && ends >= 2u);
    link_start(&l);
    l.port = 0;
    link_note(&l, 1, 60, 100);
    while (l.w - l.r < LINK_QUEUE) link_put(&l, 0, link_voice(0xB0u, 1, 7, 1));
    link_note(&l, 1, 60, 0);
    l.r = l.w;
    link_pays_owed(&l);
    ends = 0;
    for (uint32_t at = l.r; at != l.w; at++) ends += (l.packet[at % LINK_QUEUE] & 15u) == 8u && (l.packet[at % LINK_QUEUE] >> 16 & 127u) == 60u;
    EXPECT("an end that finds the queue full is sent later", ends == 1u && !l.owes);
}

static void a_strum_ends_with_its_link(void)
{
    fresh(1);
    tap(BT);
    in.now.chords |= 1u << in.now.sound;
    in.now.value[in.now.sound][J_STRUM] = VALUE_TOP;
    clear();
    instrument_key(&in, 23, 100);
    wait(10);
    EXPECT("the first note of a strum is over there", mc_there(&in) && still_down() == 1u);
    told(FAR_BYE, "");
    wait(5);
    EXPECT("the link has ended", !mc_there(&in) && !still_down());
    announces();
    wait(5);
    EXPECT("the link is back before the strum is through", mc_there(&in));
    clear();
    wait(300);
    instrument_key(&in, 23, 0);
    wait(100);
    EXPECT("a strum begun on the old link sounds nothing on the new one", !count_of(9, 13, 255) && !still_down());
}

static void ends_are_paid_after_the_link(void)
{
    fresh(1);
    tap(BT);
    for (uint32_t n = 0; n < 4u; n++) instrument_key(&in, 20 + n, 100);
    wait(50);
    EXPECT("four are down before the link ends", still_down() == 4u);
    holds_back = 1;
    talks = 2;
    wait(5);
    while (in.link.w - in.link.r < LINK_QUEUE - 1u) link_put(&in.link, 0, link_voice(0xB0u, 1, 7, 1));
    told(FAR_BYE, "");
    wait(20);
    EXPECT("the link has ended and ends are owed", !mc_there(&in) && in.link.owes);
    holds_back = 0;
    wait(20);
    EXPECT("ends that found the queue full are sent although the link is gone", !mc_there(&in) && !in.link.owes && !still_down());
}

static void kept_knobs_of_both_sides(void)
{
    fresh(1);
    press(FX); wait(300); turn_knob(K7, 800); clear();
    tap(KNOB_BANK); let(FX); wait(500);
    EXPECT("our own control is kept and the MC-420 hears no press", in.macro[0] == sound_key(0, J_WARBLE) && !count_of(9, MC, MC_BIG) && !count_of(8, MC, MC_BIG));
    tap(BT); wait(500);
    int32_t was = in.now.value[0][J_WARBLE];
    clear();
    turn_knob(K5, 800);
    EXPECT("it stays on hand on the other side", in.now.value[0][J_WARBLE] > was && !on_channel(MC_SYNTH) && !on_channel(MC));
    press(PARA); wait(300); turn_knob(K2, 800); tap(KNOB_BANK); let(PARA); wait(500);
    EXPECT("a control of the MC-420 is kept as its own", far_macro(in.macro[1]) && far_macro_hold(in.macro[1]) == PARA);
    clear();
    press(PARA); wait(300); turn_knob(K2, 800); let(PARA); wait(500);
    int32_t sent_held = 0, sent_kept = 0;
    for (uint32_t n = 0; n < heards; n++) sent_held += heard[n].type == 11u && heard[n].channel == MC_SYNTH ? (int32_t)heard[n].one * 1000 + heard[n].two : 0;
    clear();
    turn_knob(K6, 800); wait(500);
    for (uint32_t n = 0; n < heards; n++) sent_kept += heard[n].type == 11u && heard[n].channel == MC_SYNTH ? (int32_t)heard[n].one * 1000 + heard[n].two : 0;
    EXPECT("with nothing held it sends what the held page sends", sent_held && sent_held == sent_kept);
    EXPECT("and is read where it is", mc_get(&in, NO_HOLD, K6) == far_value(&in.far, PARA, K2));
    tap(BT); wait(500);
    clear();
    turn_knob(K6, 800);
    EXPECT("on our side too", on_channel(MC_SYNTH) != 0u && in.now.value[SOUND_BASS][J_DRIVE] == set_base(&in.now, SOUND_BASS, J_DRIVE));
    clear();
    press(BACK); tap(KNOB_BANK); let(BACK);
    EXPECT("< and KNOB BANK frees both and the MC-420 drops nothing", !macros_any(&in) && !count_of(9, MC, MC_BIG) && !count_of(9, MC, MC_UNDO));
    wait(500); tap(BACK); wait(20);
    EXPECT("< right after it brings both back and the MC-420 undoes nothing", in.macro[0] == sound_key(0, J_WARBLE) && far_macro(in.macro[1]) && !count_of(9, MC, MC_UNDO));
    tap(BACK); wait(20);
    EXPECT("the next < is the MC-420's again", count_of(9, MC, MC_UNDO) == 1u && in.macro[0]);
    press(BACK); tap(KNOB_BANK); let(BACK); wait(500);
    clear();
    turn_knob(K2, 800); tap(BACK); wait(20);
    EXPECT("and so it is after any other move of the hands", count_of(9, MC, MC_UNDO) == 1u && !macros_any(&in));
    press(BT); let(BT); press(PARA); wait(300); turn_knob(K2, 800); tap(KNOB_BANK); let(PARA); tap(BT); wait(500);
    EXPECT("one is kept", far_macro(in.macro[0]));
    told(FAR_BYE, ""); talks = 0; wait(50);
    was = in.now.value[SOUND_BASS][J_RESONANCE];
    turn_knob(K5, 800);
    EXPECT("with the MC-420 gone its knob is the panel's again", in.now.value[SOUND_BASS][J_RESONANCE] != was);
}

int main(void)
{
    kept_knobs_of_both_sides();
    ends_are_owed_and_paid();
    a_strum_ends_with_its_link();
    ends_are_paid_after_the_link();
    automation_over_there();
    session();
    two_ways_at_once();
    whose_side();
    low_keys();
    one_click();
    comes_and_goes();
    ko_starts();
    follows();
    lights();
    pads_rise_and_fall();
    own_loops_in_its_take();
    late_places();
    a_beat_before_the_bar_keeps_the_top_on_a_bar();
    counts_again();
    input_levels();
    station_values();
    input_level_from_our_side();
    inputs_alone_go_through_the_effects_or_plain();
    their_moves();
    sustains();
    crowded();
    nothing_hangs();
    for (uint32_t seed = 1; seed <= 12u && bad < 20u; seed++) hostile(seed * 7919u);
    printf("link: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
