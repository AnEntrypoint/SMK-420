/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include "player.h"
#include "far.h"

enum { TAPE = 66400, FRAMES = 32, DOTS_A_BEAT = 64, DOTS_A_BAR = 256 };
static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static screen_live_t live;
static screen_far_t far_live;
static screen_view_t view;
static uint64_t frames;
static uint32_t dice = 1, bad, checks, seen_hold = NO_HOLD, since_ms, said[64];

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static uint32_t ms(void) { return (uint32_t)(frames * 10u / 441u); }
static uint32_t any(uint32_t of) { dice = dice * 1103515245u + 12345u; return (dice >> 16) * of >> 16; }

static void same(uint32_t line, const char *what, int32_t got, int32_t wanted)
{
    checks++;
    if (got == wanted) return;
    bad++;
    if (said[line % 64u]++ < 4u) printf("line %u, %u ms: %s is %d instead of %d\n", line, ms(), what, got, wanted);
}
#define SAME(what, got, wanted) same(__LINE__, what, (int32_t)(got), (int32_t)(wanted))

static void words(uint32_t line, const char *what, const char *got, const char *wanted)
{
    checks++;
    if (!strcmp(got ? got : "", wanted)) return;
    bad++;
    if (said[line % 64u]++ < 4u) printf("line %u, %u ms: %s is \"%s\" instead of \"%s\"\n", line, ms(), what, got ? got : "", wanted);
}
#define WORDS(what, got, wanted) words(__LINE__, what, got, wanted)

static uint32_t lasts(const loop_t *p)
{
    uint32_t inside = (uint32_t)p->copied + p->room;
    if (!inside) inside = p->content;
    return p->speed < 0 ? inside << -p->speed : inside >> p->speed;
}

static char holds_most(const loops_t *l, const loop_t *p)
{
    uint32_t many[5] = {0}, best = 4;
    if (p->chain >= CHAIN_COUNT || !l->chain[p->chain].count) return 0;
    for (uint32_t n = l->chain[p->chain].head, left = NOTE_COUNT; n < NOTE_COUNT && left; n = l->note[n].next, left--) many[l->note[n].part % 5u]++;
    for (uint32_t part = 0; part < 4u; part++) if (many[part] && (best == 4u || many[part] > many[best])) best = part;
    return "BLSPD"[best];
}

static void sees_the_loops(void)
{
    const loops_t *l = &in.loops;
    uint32_t now = instrument_tick(&in), longest = 0, at = 0, empty = 0;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &l->loop[pad];
        const scr_loop_t *s = &view.loop[pad];
        int takes = l->take == pad || p->state == LOOP_WAITING || p->state == LOOP_RECORDING, full = p->state == LOOP_PLAYING || p->state == LOOP_MUTED;
        uint32_t state = takes ? SCR_RECORDS : p->state == LOOP_PLAYING ? SCR_PLAYS : p->state == LOOP_MUTED ? SCR_MUTED : SCR_EMPTY, ticks = full ? lasts(p) : 0u;
        empty += p->state == LOOP_EMPTY;
        SAME("a loop's state", s->state, state);
        SAME("what it will be", s->coming, full && !takes && l->waits >> pad & 1u ? state == SCR_PLAYS ? SCR_MUTED : SCR_PLAYS : (int)state);
        SAME("its level", s->level, p->own[OWN_LEVEL] * 128 / (VALUE_TOP + 1));
        SAME("its length", s->length, ticks * DOTS_A_BEAT / TICKS_A_BEAT);
        SAME("its steps are four at most", s->loud <= 4u, 1);
        if (full) SAME("what it holds most of", s->sign, holds_most(l, p));
        if (!full || !s->length || takes) continue;
        int64_t place = ((int64_t)(int32_t)(now - p->origin) % ticks + ticks) % ticks;
        int32_t away = (int32_t)((view.beat - s->start) % s->length) - (int32_t)(place * DOTS_A_BEAT / TICKS_A_BEAT);
        SAME("where it is", away >= -1 && away <= 1 ? 1 : away >= s->length - 1 || away <= 1 - s->length, 1);
        if (s->length > longest) { longest = s->length; at = (uint32_t)(place * DOTS_A_BEAT / TICKS_A_BEAT); }
    }
    if (in.loops.take >= LOOP_COUNT) {
        SAME("the bars of the longest", view.bars_of, longest > DOTS_A_BAR ? (longest + DOTS_A_BAR - 1u) / DOTS_A_BAR : 0u);
        if (longest) SAME("the bar it is in", view.bars_at == at / DOTS_A_BAR + 1u || at % DOTS_A_BAR < 2u || at % DOTS_A_BAR > DOTS_A_BAR - 3u, 1);
    }
    SAME("the next free loop is free", view.next_free < LOOP_COUNT ? l->loop[view.next_free].state == LOOP_EMPTY : !empty, 1);
    SAME("the loop that takes", view.take < LOOP_COUNT, l->take < LOOP_COUNT);
    if (l->take < LOOP_COUNT) SAME("which one takes", view.take, l->take);
    SAME("it runs", view.runs, !l->stopped);
    if (view.take_length && view.take_length < 960u && !l->any_beat && l->loop[l->take % LOOP_COUNT].state == LOOP_RECORDING) SAME("a take is a power of two long", view.take_length & (view.take_length - 1u), 0);
    if (view.take_length && l->loop[l->take % LOOP_COUNT].state == LOOP_RECORDING) SAME("a take is not stretched to more than twice", (now - l->loop[l->take].origin) * DOTS_A_BEAT / TICKS_A_BEAT * 2u + DOTS_A_BEAT >= view.take_length, 1);
}

static void sees_the_hold(void)
{
    static uint32_t busy_ms;
    if (ms() < busy_ms) busy_ms = 0;
    if (view.touched < CONTROL_COUNT || in.choices || held_pads(&in)) busy_ms = ms();
    uint32_t hold = controls_hold(&in.controls), page = hold == NO_HOLD ? PAGE_FIXED : PAGE_OF[hold];
    if (page == PAGE_FIXED) hold = NO_HOLD;
    if (hold != seen_hold) { seen_hold = hold; since_ms = ms(); }
    SAME("held is a page of its own", view.held, view.page != PAGE_FIXED);
    if (hold == NO_HOLD) SAME("let go is let go at once", ms() == since_ms ? view.held : view.page == PAGE_FIXED ? 0 : 1, ms() == since_ms ? view.held : 0);
    if (ms() - since_ms < 230u) return;
    SAME("the page of the hold", view.page, page);
    SAME("the lower keys come late", view.lower && !(page == PAGE_PARA || page == PAGE_FX || page == PAGE_GLOBE), 0);
    if (ms() - since_ms > 1750u && ms() - busy_ms > 1750u && view.touched >= CONTROL_COUNT) SAME("the lower keys come", view.lower, page == PAGE_PARA || page == PAGE_FX || page == PAGE_GLOBE);
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) SAME("a value", view.value[c], own_get(&in, hold, c));
}

static void sees_the_rest(void)
{
    uint32_t sound = in.now.sound % SOUND_COUNT, hold = controls_hold(&in.controls);
    SAME("the tempo", view.tempo, (in.beat.follows ? in.beat.far_bpm : in.beat.bpm) / 100u);
    WORDS("the sound", view.sound, set_sound(&in.now, sound)->name);
    SAME("LIVE is said", strstr(view.flags, "LIVE") != 0, in.live != 0);
    SAME("ARP is said", strstr(view.flags, "ARP") != 0, !in.route.out && in.now.arps >> sound & 1u);
    SAME("CHORD is said", strstr(view.flags, "CHORD") != 0, !in.route.out && in.now.chords >> sound & 1u);
    SAME("the KO is said", strstr(view.flags, "KO") != 0, in.route.out != 0);
    SAME("the low keys", view.modes[SCR_MODE_LOW_KEYS][0], in.route.drums_low ? 'D' : 'K');
    SAME("the lengths", view.modes[SCR_MODE_LENGTHS][0], in.loops.any_beat ? 'A' : 'P');
    SAME("the envelope", view.envelope[0] == in.now.value[sound][J_ATTACK] && view.envelope[1] == in.now.value[sound][J_DECAY] && view.envelope[2] == in.now.value[sound][J_SUSTAIN] && view.envelope[3] == in.now.value[sound][J_RELEASE], 1);
    SAME("the filter's corner", view.cutoff, in.now.value[sound][J_FILTER]);
    SAME("its peak", view.resonance, in.now.value[sound][J_RESONANCE]);
    SAME("the shown page's extra is its own", view.extra == &live.extra, 1);
    if (hold == SCALE) SAME("the root is lit", view.choices, in.now.scales ? 1u << in.now.root : 0u);
    if (hold == CHORD) SAME("the chord is lit", view.choices, in.now.chords >> sound & 1u ? 1u << in.now.chord[sound] : 0u);
    for (uint32_t k = 0; k < SCREEN_VOLUMES; k++) for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        int32_t away = view.extra->volumes[pad][k] - in.loops.loop[pad].own[OWN_SHAPES + k] * 1024 / VALUE_TOP;
        SAME("a volume effect", away >= -1 && away <= 1, 1);
    }
    uint32_t erases = SCR_NOBODY, held = 0;
    for (uint32_t pad = 0; pad < PAD_COUNT; pad++) if (in.pads >> pad & 1u && !(in.pads_took >> pad & 1u) && in.ms - in.pad_ms[pad] > 1000u) { erases = pad; held = in.ms - in.pad_ms[pad]; }
    SAME("which loop goes", view.erases, erases);
    if (erases != SCR_NOBODY && view.store == SCR_STORE_CLOSED) SAME("how far it has gone", view.progress, held >= 2000u ? 100u : (held - 1000u) / 10u);
}

static void look(void)
{
    screen_player(&live, &in, ms(), &view);
    sees_the_loops();
    sees_the_hold();
    sees_the_rest();
}

static void pass(uint32_t for_ms)
{
    for (uint32_t until = ms() + for_ms; ms() < until;) {
        instrument_run(&in, ms(), FRAMES);
        frames += FRAMES;
        if (frames / FRAMES % 14u == 0) look();
    }
    look();
}

static void starts(void)
{
    memset(&rig, 0, sizeof rig);
    memset(&live, 0, sizeof live);
    memset(&view, 0, sizeof view);
    frames = 0;
    seen_hold = NO_HOLD;
    since_ms = 0;
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    pass(2000);
}

static void tap(uint32_t which) { instrument_button(&in, which, 1); pass(40); instrument_button(&in, which, 0); pass(60); }
static void key(uint32_t which, uint32_t for_ms) { instrument_key(&in, which, 100); pass(for_ms); instrument_key(&in, which, 0); pass(20); }

static void a_take_gets_the_length_it_promised(void)
{
    static const uint16_t LASTS[] = {900, 1700, 2600, 3900, 5200};
    for (uint32_t any_beat = 0; any_beat < 2u; any_beat++) {
        starts();
        in.loops.any_beat = (uint8_t)any_beat;
        for (uint32_t n = 0; n < sizeof LASTS / sizeof *LASTS; n++) {
            tap(REC);
            key(20, 80);
            pass(LASTS[n]);
            uint32_t pad = view.take, promised = view.take_length;
            SAME("a take runs", pad < LOOP_COUNT && promised, 1);
            instrument_button(&in, REC, 1);
            instrument_button(&in, REC, 0);
            pass(20);
            SAME("the length it promised", view.loop[pad % LOOP_COUNT].length, promised);
            pass(300);
        }
    }
}

static void what_was_pressed_is_named(void)
{
    static const struct { uint8_t button, key; char name[12]; } PRESSED[] = {{GLOBE, LOW_C, "TO THE TOP"}, {GLOBE, LOW_D, "CUT"}, {GLOBE, LOW_E, "HALF"}, {GLOBE, LOW_F, "DOUBLE"}, {GLOBE, LOW_G, "LIVE"}, {GLOBE, LOW_CS, "ANY BEAT"}, {GLOBE, LOW_DS, "KEYS"}};
    for (uint32_t n = 0; n < sizeof PRESSED / sizeof *PRESSED; n++) {
        starts();
        instrument_button(&in, PRESSED[n].button, 1); pass(300);
        instrument_key(&in, PRESSED[n].key, 100); pass(40);
        WORDS("the key pressed", view.chosen, PRESSED[n].name);
        SAME("it counts as touched", view.touched, SCR_LOW_KEY + PRESSED[n].key);
        SAME("its keys are shown", view.lower, 1);
        instrument_key(&in, PRESSED[n].key, 0);
        instrument_button(&in, PRESSED[n].button, 0); pass(100);
        WORDS("let go", view.chosen, "");
    }
    starts();
    instrument_button(&in, PARA, 1); pass(300);
    for (uint32_t k = 0; k < LOW_KEYS; k++) {
        if (k == LOW_B) continue;
        instrument_key(&in, k, 100); pass(40); instrument_key(&in, k, 0); pass(20);
        if (0x54Au >> k & 1u ? k != LOW_AS : 1) SAME("the key chosen inside the sound is lit", view.choices >> k & 1u, 1);
        SAME("one wave and one way it moves at most", __builtin_popcount(view.choices & 0x54Au) <= 1 && __builtin_popcount(view.choices & ~0x54Au) <= 1, 1);
    }
    instrument_button(&in, PARA, 0); pass(100);
}

static void what_was_done_is_said(void)
{
    static const struct { uint8_t says, with; char what[12], value[12]; } SAID[] = {
        {SAYS_FULL, 0, "FULL", ""}, {SAYS_ALONE, 0, "ALONE", ""}, {SAYS_BACK, 2, "BACK", "LOOP 3"}, {SAYS_BACK, 15, "BACK", "LOOP 16"}, {SAYS_BACK, 16, "BACK", "SOUNDS"}, {SAYS_THROWN, 0, "THROWN", "LOOP 1"},
        {SAYS_KEPT, 4, "KEPT", "LOOP 5"}, {SAYS_CLEARED, 0, "ALL CLEAR", ""}, {SAYS_DROPPED, 0, "DROPPED", ""}, {SAYS_ARP_LATCHED, 0, "LATCHED", ""}, {SAYS_REPEAT_LATCHED, 0, "LATCHED", ""}, {SAYS_PADS, 0, "PADS", "SMK-420"}, {SAYS_PADS, 1, "PADS", "MC-420"},
    };
    for (uint32_t n = 0; n < sizeof SAID / sizeof *SAID; n++) {
        says(&in, SAID[n].says, SAID[n].with); look();
        WORDS("what is said", view.notice, SAID[n].what);
        WORDS("of whom", view.notice_value, SAID[n].value);
        SAME("no alarm", view.alarm, 0);
    }
    pass(1600);
    WORDS("it is said for a moment", view.notice, "");
    in.now.scales = 1; in.now.root = 3;
    says(&in, SAYS_SCALE, 0); look();
    SAME("the scale and its root", view.notice_value && !strncmp(view.notice_value, "D# ", 3), 1);
    in.now.scales = 0;
    pass(1600);
}

static void who_is_picked(void)
{
    starts();
    tap(REC); key(20, 100); pass(1500); tap(REC); pass(200);
    instrument_button(&in, FADER_BANK, 1); pass(300);
    SAME("nobody yet", view.picks, SCR_PICKS_NOTHING);
    key(LOW_C, 40);
    SAME("the first drum is a kick", view.picks, SCR_PICKS_KICK);
    SAME("it is lit", view.choices, 1);
    key(LOW_D, 40);
    SAME("the third is none", view.picks, SCR_PICKS_DRUM);
    SAME("it is lit", view.choices, 4);
    instrument_pad(&in, 0, 100); pass(40); instrument_pad(&in, 0, 0); pass(40);
    SAME("a loop", view.picks, SCR_PICKS_LOOP);
    WORDS("its name", view.state, "LOOP 1");
    instrument_button(&in, FADER_BANK, 0); pass(200);
    in.places.place[1].holds = HOLDS_SET;
    in.places.place[1].tells[0] = 5; in.places.place[1].tells[1] = 0; in.places.place[1].tells[2] = 1387 & 255; in.places.place[1].tells[3] = 1387 >> 8;
    store_t kept = in.store;
    in.store = (store_t){.state = STORE_OPEN, .place = 1};
    scr_player_store(&live, &in, &view);
    WORDS("what lies there", view.store_there[0], "5 LOOPS");
    WORDS("its tempo", view.store_there[2], "138.7");
    in.places.place[1].holds = HOLDS_KIT;
    scr_player_store(&live, &in, &view);
    WORDS("a kit lies there", view.store_there[0], "KIT");
    WORDS("which has no tempo", view.store_there[2], "");
    in.places.place[1].holds = HOLDS_NOTHING;
    scr_player_store(&live, &in, &view);
    WORDS("nothing lies there", view.store_there[0], "");
    in.store = kept;
}

static void where_the_keys_go(void)
{
    for (uint32_t n = 0; n < 16u; n++) {
        route_t r = {.drums_low = n & 1u, .out = n >> 1 & 1u, .far = n >> 2 & 1u, .last_was_out = n >> 3 & 1u};
        screen_view_t v = {0};
        screen_route(&r, &v);
        uint32_t others = r.far && !(r.out && r.last_was_out && !r.drums_low) ? SCR_TO_MC420 : r.out && !r.drums_low ? SCR_TO_KO : SCR_TO_SMK;
        SAME("the keys go to", v.keys_to, others);
        SAME("the low keys go to", v.low_to, r.drums_low && r.out ? (uint32_t)SCR_TO_KO : others);
    }
}

#ifdef SEEN_PATCHES
static void the_sounds_to_choose(void)
{
    static const char SIGN[] = "BLSP";
    uint32_t pages = 0, turns = 0;
    starts();
    instrument_button(&in, PATCH, 1); pass(300);
    for (uint32_t before = 99; turns < 12u; turns++) {
        uint32_t page = patch_page(&in);
        if (page == before) break;
        before = page;
        pages++;
        SAME("which page of how many", view.family_now, pages - 1u);
        SAME("no page beyond the last", view.family_now < view.families, 1);
        SAME("sixteen places", view.patches, 16);
        uint32_t there = 0;
        for (uint32_t p = 0; p < 16u; p++) {
            const snd_sound_t *sound = page < PATCH_KITS ? patch_sound_at(p / 4u, page, p % 4u) : 0;
            if (sound) {
                WORDS("a sound", view.patch[p].name, sound->name);
                SAME("its kind", view.patch[p].sign, SIGN[p / 4u]);
                SAME("how bright, how long, how much it moves", view.patch[p].bright == sound->look[0] && view.patch[p].lasts == sound->look[1] && view.patch[p].moves == sound->look[2], 1);
            }
            if (!view.patch[p].name[0]) continue;
            there++;
            instrument_pad(&in, p, 100); pass(60); instrument_pad(&in, p, 0); pass(40);
            SAME("the chosen place is marked", view.patch_now, p);
            if (page < PATCH_KITS) WORDS("and which of its four", view.of_pad ? view.of_pad[view.version] : "", set_sound(&in.now, p / 4u)->name);
            if (page == PATCH_KITS) {
                SAME("a kit is a kit", view.patch[p].sign, 'D');
                WORDS("the kit's name", view.of_pad ? view.of_pad[view.version] : "", SND_KIT_NAME[kit_now(&in)]);
                for (uint32_t d = 0; d < 12u; d++) {
                    WORDS("a drum of the kit", view.drum ? view.drum[d].name : "", SND_KIT[kit_now(&in)][d].name);
                    if (view.drum) SAME("what it is made of, how long", view.drum[d].kind == SND_KIT[kit_now(&in)][d].stuff && view.drum[d].lasts == SND_KIT[kit_now(&in)][d].lasts, 1);
                }
            }
        }
        SAME("a page has sounds, or is the kits page with no passed kit", there > 0 || (page == PATCH_KITS && SND_PASSED_KITS == 0), 1);
        for (uint32_t n = 0; n < 40u && patch_page(&in) == page; n++) { instrument_turn(&in, K1, 200); pass(20); }
    }
    SAME("as many pages as said", pages, view.families);
    instrument_button(&in, PATCH, 0); pass(100);
}
#else
static void the_sounds_to_choose(void) { }
#endif

static void tells(uint32_t type, const uint8_t *payload, uint32_t count)
{
    uint8_t frame[48] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, (uint8_t)type};
    memcpy(frame + 6, payload, count);
    frame[6u + count] = 0xF7;
    SAME("the message is understood", far_message(&in.far, frame, 7u + count, in.ms), 1);
}
#define TELLS(type, ...) tells(type, (const uint8_t[]){__VA_ARGS__}, sizeof (const uint8_t[]){__VA_ARGS__})
static void far_looks(void) { screen_player(&live, &in, in.ms, &view); screen_far(&far_live, &in.far, view.held ? controls_hold(&in.controls) : NO_HOLD, in.ms, &view); }

static void the_other_side(void)
{
    starts();
    in.link.port = 0;
    TELLS(FAR_ANNOUNCE, 0, 12, 1, 0, 0);
    TELLS(FAR_TIME, 1, 1240 & 127, 1240 >> 7, 16, 0, 0, 0);
    TELLS(FAR_STATES, FAR_PLAYS | FAR_MUTED << 3, FAR_PLAYS, 0, 0, 0, 0, 0, 0, 0, 0);
    TELLS(FAR_HOLDS, FAR_HOLDS_DRUMS | FAR_HOLDS_KEYS << 3, FAR_HOLDS_INPUT, 0, 0, 0, 0, 0, 0, 0, 0);
    TELLS(FAR_LOOP, 0, FAR_PLAYS, 100, 1024 & 127, 1024 >> 7, 300 & 127, 300 >> 7);
    TELLS(FAR_LOOP, 1, FAR_MUTED, 90, 512 & 127, 512 >> 7, 0, 0);
    TELLS(FAR_LOOP, 2, FAR_PLAYS, 80, 64, 0, 0, 0);
    in.far.picked = 1;
    far_looks();
    SAME("the drums", view.loop[0].sign, 'D');
    SAME("the keys", view.loop[1].sign, 'K');
    SAME("the input", view.loop[2].sign, 'I');
    SAME("four bars are the longest", view.bars_of, 4);
    SAME("it is in the second", view.bars_at, 2);
    SAME("the first free after the one in hand", view.next_free, 3);
    SAME("it runs", view.runs, 1);
    SAME("its tempo", view.tempo, 1240);
    in.far.picked = 15;
    far_looks();
    SAME("the search goes round", view.next_free, 3);
    TELLS(FAR_STATES, FAR_PLAYS | FAR_MUTED << 3, FAR_PLAYS | FAR_RECORDS << 3, 0, 0, 0, 0, 0, 0, 0, 0);
    far_looks();
    SAME("the one that takes", view.take, 3);
    SAME("a take has no length", view.loop[3].length, 0);
    TELLS(FAR_STATES, FAR_PLAYS | FAR_MUTED << 3, FAR_PLAYS, 0, 0, 0, 0, 0, 0, 0, 0);
    for (uint32_t limits = 0; limits < 2u; limits++) { TELLS(FAR_LIMITING, limits); far_looks(); SAME("it limits", view.limits, limits); }
    TELLS(FAR_LIMITING, 0);
    static const struct { uint8_t kind, loop, held, needed, erases, progress; } GOES[] = {{1, 2, 50, 100, 2, 50}, {1, 2, 0, 100, 2, 0}, {1, 2, 120, 100, 2, 100}, {2, 0, 25, 100, 16, 25}, {0, 2, 0, 0, SCR_NOBODY, 0}, {1, 40, 0, 100, SCR_NOBODY, 0}};
    for (uint32_t n = 0; n < sizeof GOES / sizeof *GOES; n++) {
        TELLS(FAR_HOLD, GOES[n].kind, GOES[n].loop, GOES[n].held, 0, GOES[n].needed, 0);
        far_looks();
        SAME("which loop goes", view.erases, GOES[n].erases);
        if (GOES[n].needed) SAME("how far", view.progress, GOES[n].progress);
    }
    TELLS(FAR_HOLD, 0, 0, 0, 0, 0, 0);
    for (uint32_t switches = 0; switches < 8u; switches++) {
        TELLS(FAR_MODES, 0, switches);
        far_looks();
        SAME("any beat", view.modes[SCR_MODE_LENGTHS][0], switches & 1u ? 'A' : 'P');
        WORDS("input 1", view.modes[SCR_MODE_IN1], switches & 2u ? "FX" : "PLAIN");
        WORDS("input 2", view.modes[SCR_MODE_IN2], switches & 4u ? "FX" : "PLAIN");
    }
    TELLS(FAR_TIME, 0, 0, 0, 16, 0, 0, 0);
    far_looks();
    SAME("it stands", view.runs, 0);
    controls_side(&in.controls, SIDE_MC420);
    uint8_t numbers[1 + 20] = {0};
    for (uint32_t n = 0; n < 20u; n++) numbers[1 + n] = (uint8_t)(5u + n * 3u);
    tells(FAR_SYNTH, numbers, sizeof numbers);
    numbers[0] = 20;
    for (uint32_t n = 0; n < 20u; n++) numbers[1 + n] = (uint8_t)(65u + n * 3u);
    tells(FAR_SYNTH, numbers, sizeof numbers);
    in.far.station = 1;
    for (uint32_t t = 0; t < 40u; t++) { in.ms += 10u; far_turn(&in.far, in.ms); }
    far_looks();
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
        uint32_t number = FAR_STATION[c];
        SAME("a knob of the synth's row", view.value[c], far_wide(number < 20u ? 5u + number * 3u : 65u + (number - 20u) * 3u));
    }
    for (uint32_t n = 0; n < 4u; n++) SAME("the envelope", view.envelope[n], far_wide(5u + (8u + n) * 3u));
    in.far.station = 0;
    controls_side(&in.controls, SIDE_SMK);
    far_start(&in.far);
    in.link.port = LINK_NOWHERE;
}

static void a_take_of_its_own_beside_the_other(void)
{
    starts();
    tap(REC); key(20, 100); pass(700);
    uint32_t pad = in.loops.take;
    SAME("a take runs here", pad < LOOP_COUNT, 1);
    in.link.port = 0;
    TELLS(FAR_ANNOUNCE, 0, 12, 1, 0, 0);
    TELLS(FAR_STATES, FAR_PLAYS | FAR_PLAYS << 3, FAR_PLAYS | FAR_PLAYS << 3, 0, 0, 0, 0, 0, 0, 0, 0);
    for (uint32_t side = 0; side < 2u; side++) {
        controls_side(&in.controls, side ? SIDE_MC420 : SIDE_SMK);
        far_looks();
        SAME("the take shown is the one that runs here", view.take, pad);
        SAME("and it is shown as taking", view.loop[pad % LOOP_COUNT].state, SCR_RECORDS);
    }
    controls_side(&in.controls, SIDE_SMK);
    far_start(&in.far);
    in.link.port = LINK_NOWHERE;
}

static void plays_at_random(uint32_t seed, uint32_t for_ms)
{
    uint32_t held = 0, keys = 0, pads = 0;
    starts();
    dice = seed * 7919u + 1u;
    for (uint32_t until = ms() + for_ms; ms() < until;) {
        uint32_t what = any(100), which = any(BUTTON_COUNT), at = any(KEY_COUNT), pad = any(any(3) ? 4u : 16u);
        if (what < 20u && which != BT) { held ^= 1u << which; instrument_button(&in, which, held >> which & 1u); }
        else if (what < 40u) { for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (held >> b & 1u) instrument_button(&in, b, 0); held = 0; }
        else if (what < 60u) { keys ^= 1u << at % 32u; instrument_key(&in, at % 32u, keys >> at % 32u & 1u ? 1u + any(127) : 0u); }
        else if (what < 78u) { pads ^= 1u << pad; instrument_pad(&in, pad, pads >> pad & 1u ? 1u + any(127) : 0u); }
        else if (what < 92u) { uint32_t k = any(CONTROL_KNOBS); instrument_turn(&in, k, (int32_t)any(4000) - 2000); screen_touch(&live, k, ms()); }
        else instrument_fader(&in, any(CONTROL_FADERS), any(1024));
        pass(any(4) ? 1u + any(120) : any(3) ? any(700) : any(3000));
        if (in.store.state == STORE_WRITES) { in.store.told = 0; in.store.state = STORE_DONE; }
    }
}

int main(int count, char **given)
{
    (void)count; (void)given;
    a_take_gets_the_length_it_promised();
    what_was_pressed_is_named();
    what_was_done_is_said();
    who_is_picked();
    where_the_keys_go();
    the_sounds_to_choose();
    the_other_side();
    a_take_of_its_own_beside_the_other();
    for (uint32_t seed = 1; seed <= 4u; seed++) plays_at_random(seed, 30000);
    printf("what the screen is told against the instrument: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}
