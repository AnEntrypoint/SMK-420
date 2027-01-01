/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "beat.h"
#include "far.h"
#include "lines.h"
#include "link.h"
#include "link_in.h"
#include "loops.h"
#include "out.h"
#include "phrase.h"
#include "places.h"
#include "route.h"
#include "values.h"

enum {
    KO_PART = 5, FAR_KEYS_PART = 6, FAR_DRUM_PART = 7, MOMENTS = 10, RECENT_COUNT = 192, LATER_COUNT = 24, AGAIN_COUNT = 48, NOBODY = 255, NO_JOB = 0,
    HOLD_MS = 350, STRUCK_MS = 500, DRUMMING_MS = 2000, TOGETHER_MS = 30, EARLY_MS = 60, SHOWN_MS = 200, STRUCK_WAIT_MS = 200, ERASE_MS = 1000, LOOP_ERASE_MS = 2000, LOOP_WARNS_MS = 1000, BLINK_MS = 125, NOTICE_MS = 1500, PAD_COUNT = 16, APPLIES_A_TURN = 12, BASS_LOWER = 12, CLICK_EDGES = 4, FAMILY_EDGES = 13, CLICK_REST_MS = 400, MANY_PLACES = 25, PLACES_A_CLICK = 4, TWICE_MS = 400, DRUM_RINGS_MS = 3000
};
enum {
    KNOB_RESTS_MS = 400, JOB_ROOM = 128, OWN_ROOM = 32, KEY_DRUMS = SOUND_COUNT * JOB_ROOM, KEY_LOOPS = KEY_DRUMS + KIT_DRUMS * CONTROL_COUNT, KEY_LIVE = KEY_LOOPS + LOOP_COUNT * OWN_ROOM, KEY_AUTOMATION = KEY_LIVE + SND_SHAPES, KEY_MACRO, MACROS = 4, MACRO_FAR = 0x8000,
    NO_KEY = 0xFFFF, CHANGE_COUNT = 64, BRIEF_COUNT = 24, SLIDE_BLOCKS = 7,
    HANDS_ROOM = 230, HIT_COSTS = 12, MOVE_COSTS = 13, SHAPE_COSTS = 5, CURVE_COSTS = 2, ACT_HITS = 25, SOUND_HITS = 3, REFRESH_COSTS = 68, REST_COSTS = 5, WALK_COSTS = 28, ROOM_TO_SPARE = 130, MOVES_REST = 64, KNOB_SLIPS_MS = 150, TAP_SLIPS_MS = 60, RELEASE_SEEN_MS = 20, SHAPES_AT_ONCE = 6
};
enum { LOW_C, LOW_CS, LOW_D, LOW_DS, LOW_E, LOW_F, LOW_FS, LOW_G, LOW_GS, LOW_A, LOW_AS, LOW_B, RESET, CHOICES, FIRST_RATE_KEY = 24, RESET_KEY = 36 };
enum { SAYS_NOTHING, SAYS_FULL, SAYS_ALONE, SAYS_CLEAN, SAYS_DROP, SAYS_STOP, SAYS_PLAY, SAYS_BACK, SAYS_THROWN, SAYS_STORED, SAYS_CALLED, SAYS_EMPTIED, SAYS_KEPT, SAYS_NOT_THERE, SAYS_CLEARED, SAYS_DROPPED, SAYS_LOADED, SAYS_ARP_LATCHED, SAYS_REPEAT_LATCHED, SAYS_SCALE, SAYS_PADS, SAYS_DRUM, SAYS_PHRASE, SAYS_PHRASE_OFF, SAYS_FLAT, SAYS_AUTOMATION, SAYS_SOUND_GONE, SAYS_RESAMPLE, SAYS_PLAIN_TAKE, SAYS_KNOB_KEPT, SAYS_KNOB_FREED, SAYS_KNOBS_FREED, SAYS_KNOBS_FULL };
enum { SWAPPED_NOTHING, SWAPPED_SET, SWAPPED_ALL, SWAPPED_LOOPS, SWAPPED_MOMENT, SWAPPED_PHRASE, SWAPPED_CHOICE };
enum { STORE_CLOSED, STORE_OPEN, STORE_WRITES, STORE_DONE, STORE_FAILED };
enum { BRING_NONE, BRING_ASKED, BRING_READY, BRING_LOOPS, BRING_LINES, BRING_PLACES };

typedef struct { uint32_t tick, length; uint8_t part, note, velocity, source; } recent_t;
enum { RECENT_GATED = 255 };
typedef struct { uint32_t tick; uint8_t part, note, velocity, waits, source; } later_t;
typedef struct { uint16_t key, step; int16_t before; uint8_t pad; } change_t;
typedef struct { uint8_t count, sound, goes, note[CHORD_NOTES]; } key_t37;
typedef struct { uint8_t kind, sound, job, drum; } what_t;
typedef struct { uint16_t key, left; int16_t was, from; uint8_t hold; } brief_t;
enum { WHAT_VALUE, WHAT_DRUM, WHAT_LOOP, WHAT_LEVEL, WHAT_PADS, WHAT_LIVE };
typedef struct { volatile uint8_t state; uint8_t what, place, full, told, wants, frees; uint32_t both_ms, touched_ms, empties_ms, weighed; } store_t;
typedef struct { volatile uint8_t state; uint8_t place, holds, pad, any_beat, line, lost, kind; uint16_t pads, notes, tail, nodes; int16_t value; uint32_t bpm, at; loop_t loop[LOOP_COUNT]; cursor_t before[LOOP_COUNT]; reader_t reader; } bring_t;

typedef struct {
    snd_rig_t *rig;
    set_t now, was, coming;
    _Alignas(4) set_t moment[MOMENTS], aside[MOMENTS];
    store_t store;
    bring_t bring;
    places_t places;
    loops_t loops;
    lines_t lines;
    beat_t beat;
    controls_t controls;
    provider_t own, other;
    far_t far;
    link_t link;
    link_in_t link_in[LINK_PORTS];
    follow_t follow;
    route_t route;
    out_t out;
    arp_t arp[SOUND_DRUMS];
    repeat_t repeat;
    recent_t recent[RECENT_COUNT];
    later_t later[LATER_COUNT], sung[KIT_DRUMS];
    phrase_t phrase, phrase_aside;
    phrase_player_t phrases[PHRASE_PLAYERS];
    recent_t again[AGAIN_COUNT];
    key_t37 key[KEY_COUNT];
    fader_t fader[CONTROL_FADERS];
    uint32_t revision, turns, turned, ms, pad_ms[PAD_COUNT], choice_ms[CHOICES], button_ms[BUTTON_COUNT], struck_ms, notice_ms, taps_ms[4], drop_at, top_at, steps_at, taken_until, struck_was, cut_since, again_at, again_length;
    uint32_t keys_step, recents, agains, phrase_from;
    int32_t loop_value[CONTROL_KNOBS];
    uint32_t knob_ms[CONTROL_KNOBS], let_ms, slip_ms;
    uint8_t knobs_keep, nth, knob_hold[CONTROL_KNOBS];
    int32_t bend, wheel;
    uint16_t pads, pads_took, pads_chose, choices, waiting_pads, out_mask, moments_done;
    struct { uint32_t at_ms; uint8_t button; } tapped_once;
    struct { uint32_t at_ms; int16_t edges; int8_t heading; uint8_t knob, job; } clicks;
    change_t change[CHANGE_COUNT];
    brief_t brief[BRIEF_COUNT];
    uint8_t briefs;
    int16_t shape[SND_SHAPES];
    uint32_t hand_ms, moves_turn, drum_held_ms, hits, shapes_late, moves_scene, moves_bpm, knob_from[CONTROL_KNOBS], repeat_off[DRUM_KEYS];
    uint16_t repeat_offs, speeds, speeds_seen;
    uint16_t hand_key, hand_step;
    uint8_t changes, automation, shaped, took, drum_held;
    uint8_t picked, picked_drum, picked_loop, picked_was, last_struck_part;
    uint8_t station, tempo_set, tapped, notice, notice_with, swapped, sustain, half_double, echo_thrown, drops, tops, steps_wait, again_on, chosen, refresh_sound, refresh_job, refreshing, loop_place[CONTROL_KNOBS], loop_seen;
    uint16_t swapped_step, called_step;
    uint8_t tries, hand_was;
    uint32_t touched_ms, drum_ms, dead_ms, far_open_ms, sustained[SOUND_DRUMS][4];
    uint16_t far_pads, far_means, far_touch, far_open, repeats_far;
    uint32_t hand_turned_ms;
    uint16_t macro[MACROS], macro_aside[MACROS], macro_key;
    uint8_t hand_control, macro_new, macro_asks, macro_stays, macro_took, macro_waits, macro_last;
    uint8_t slips, acting, act_waits, act_place, drum_by[DRUM_KEYS], families, moves_at, anew, struck_key, struck_hard, live, takes_note, next_sung, next_note, takes_phrase, outside, arps_far, dead, mc_seen, mc_played, picked_far, mc_choice[CHOICES], resample, resample_take, inputs_fx;
} instrument_t;

enum { FEEDBACK_RUNS_AWAY = VALUE_TOP * 100 / 110, FEEDBACK_FALLS_TO = (VALUE_TOP * 95 + 55) / 110 };
static void feedback_held(instrument_t *i, int32_t may_stay);

static const uint32_t OWN_HOLDS = 1u << SEQ | 1u << BACK | 1u << ARP | 1u << NOTE_REPEAT | 1u << SCALE | 1u << CHORD | 1u << FADER_BANK | 1u << OCTAVE_DOWN | 1u << OCTAVE_UP;

static uint32_t instrument_tick(const instrument_t *i) { return beat_now(&i->beat); }
static void touched(instrument_t *i) { i->revision++; i->touched_ms = i->ms; }
static float beat_seconds(const instrument_t *i) { return 60000.0f / (float)(i->beat.follows ? i->beat.far_bpm : i->beat.bpm); }
static void says(instrument_t *i, uint32_t what, uint32_t with) { i->notice = (uint8_t)what; i->notice_with = (uint8_t)with; i->notice_ms = i->ms; }

static void mc_strikes(instrument_t *i, uint32_t part, uint32_t note, uint32_t velocity);
static int mc_pad(instrument_t *i, uint32_t pad, uint32_t velocity);
static int mc_choice(instrument_t *i, uint32_t hold, uint32_t key, int on);
static int mc_there(const instrument_t *i);
static int mc_side(const instrument_t *i);
static void mc_chooses(instrument_t *i, int kit, uint32_t number);
static int mc_undo(instrument_t *i);
static void mc_back_released(instrument_t *i);
static void link_in_hand_tempo(instrument_t *i);
static void link_in_yields(instrument_t *i);
enum { LINK_IN_PHRASE = 16 * BEAT_TICKS };

static void ko_byte(instrument_t *i, uint32_t tick, uint8_t byte) { i->out.send(i->out.self, PORT_JACK | out_aside(&i->out), tick, byte); }
static void ko_note(instrument_t *i, uint32_t tick, uint32_t note, uint32_t velocity)
{
    ko_byte(i, tick, velocity ? 0x90 : 0x80);
    ko_byte(i, tick, (uint8_t)note);
    ko_byte(i, tick, (uint8_t)velocity);
}

static void again_keep(instrument_t *i, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t source)
{
    i->again[i->agains++ % AGAIN_COUNT] = (recent_t){tick, 0, (uint8_t)part, (uint8_t)note, (uint8_t)velocity, (uint8_t)source};
}

static void sound_anew(instrument_t *i, uint32_t sound)
{
    if (!(i->anew >> sound & 1u)) return;
    i->anew &= (uint8_t)~(1u << sound);
    i->hits += SOUND_HITS;
    rig_sound(i->rig, &i->now, sound);
}

static void sung_ends(instrument_t *i, uint32_t drum)
{
    later_t *l = &i->sung[drum];
    if (l->waits) snd_part_off_from(&i->rig->part[l->part], l->note, l->source);
    l->waits = 0;
}

static void drum_struck(instrument_t *i, uint32_t tick, uint32_t drum, uint32_t velocity, uint32_t source)
{
    uint32_t sung = drum < KIT_DRUMS ? i->now.sung[drum] : 0u;
    if (drum < DRUM_KEYS) { i->repeat_offs &= (uint16_t)~(1u << drum); i->drum_by[drum] = (uint8_t)source; }
    if (!sung) { snd_rig_hit_from(i->rig, drum, velocity, source); return; }
    sung_ends(i, drum);
    i->sung[drum] = (later_t){tick + TICKS_A_STEP, (uint8_t)(sung - 1u), i->now.sung_note[drum], 0, 1, (uint8_t)source};
    sound_anew(i, sung - 1u);
    snd_part_on_from(&i->rig->part[sung - 1u], i->now.sung_note[drum], velocity, source);
}

static void sung_run(instrument_t *i, uint32_t to) { for (uint32_t d = 0; d < KIT_DRUMS; d++) if (i->sung[d].waits && (int32_t)(i->sung[d].tick - to) < 0) sung_ends(i, d); }

static void strike(instrument_t *i, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t source)
{
    if (part == KO_PART) { ko_note(i, tick, note, velocity); return; }
    if (part >= FAR_KEYS_PART) { mc_strikes(i, part, note, velocity); return; }
    i->hits += velocity ? 2u : 1u;
    if (part == DRUM_PART) { if (velocity) drum_struck(i, tick, note, velocity, source); return; }
    if (part >= SND_KINDS) return;
    if (velocity) sound_anew(i, part);
    if (velocity) snd_part_on_later(&i->rig->part[part], note, velocity, source, i->nth);
    else snd_part_off_from(&i->rig->part[part], note, source);
}

SND_RARE static void drum_gated(instrument_t *i, uint32_t drum)
{
    if (drum < KIT_DRUMS && i->sung[drum].waits) sung_ends(i, drum);
    else i->rig->drums.voice[drum].choke = 0.0f;
}

static int again_holds(const instrument_t *i, uint32_t tick) { return i->again_on && (int32_t)(tick - i->again_at) >= (int32_t)i->again_length; }

static void recent_keep(instrument_t *i, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity);
static void resample_hears(instrument_t *i, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    uint32_t take = i->loops.take;
    if (!i->resample || pad >= LOOP_COUNT || part >= FAR_KEYS_PART) return;
    if (i->resample_take && (take == NO_PAD || take + 1u != i->resample_take)) { i->resample = i->resample_take = 0; return; }
    if (!velocity || pad == take) return;
    if (part < KO_PART) velocity = (velocity * (uint32_t)i->loops.loop[pad].own[OWN_LEVEL] + OWN_NO_GAIN / 2u) / OWN_NO_GAIN;
    if (!velocity) return;
    if (velocity > 127u) velocity = 127u;
    if (i->resample_take) { loops_gather(&i->loops, part, note, velocity); return; }
    recent_keep(i, tick, part, note, velocity);
    recent_t *r = &i->recent[(i->recents - 1u) % RECENT_COUNT];
    r->length = i->loops.heard_held;
    if (i->loops.heard_gate) r->source = RECENT_GATED;
}

static void loop_plays(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    instrument_t *i = self;
    if (part & GATED) { if (note < DRUM_KEYS && i->drum_by[note] == SND_LOOPS + pad) drum_gated(i, note); return; }
    if (velocity && pad < LOOP_COUNT && part >= KO_PART) velocity = (velocity * (uint32_t)i->loops.loop[pad].own[OWN_LEVEL] + OWN_NO_GAIN / 2u) / OWN_NO_GAIN;
    if (velocity > 127u) velocity = 127u;
    if (velocity && (i->cut_since || again_holds(i, tick))) return;
    if (velocity) again_keep(i, tick, part, note, velocity, SND_LOOPS + pad);
    resample_hears(i, tick, part, note, velocity, pad);
    strike(i, tick, part, note, velocity, SND_LOOPS + pad);
}

static void recent_keep(instrument_t *i, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity)
{
    if (velocity) { i->recent[i->recents++ % RECENT_COUNT] = (recent_t){.tick = tick, .part = (uint8_t)part, .note = (uint8_t)note, .velocity = (uint8_t)velocity}; return; }
    for (uint32_t n = 1; n <= RECENT_COUNT && n <= i->recents; n++) {
        recent_t *r = &i->recent[(i->recents - n) % RECENT_COUNT];
        if (r->part != part || r->note != note || r->length) continue;
        r->length = tick - r->tick ? tick - r->tick : 1u;
        return;
    }
}

static void played(instrument_t *i, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity)
{
    if (part >= FAR_KEYS_PART) { mc_strikes(i, part, note, velocity); return; }
    if (velocity && i->cut_since) return;
    strike(i, tick, part, note, velocity, SND_LIVE);
    recent_keep(i, tick, part, note, velocity);
    if (velocity) again_keep(i, tick, part, note, velocity, SND_LIVE);
    (void)loops_note(&i->loops, part, note, velocity, tick);
}

static void take_begins(instrument_t *i, uint32_t tick)
{
    if (i->loops.take == NO_PAD || i->loops.loop[i->loops.take].state != LOOP_WAITING) return;
    i->loops.loop[i->loops.take].state = LOOP_RECORDING;
    i->loops.loop[i->loops.take].origin = tick;
}

static void arp_strikes(void *self, uint32_t tick, uint32_t note, uint32_t velocity) 
{
    instrument_t *i = self;
    uint32_t part = i->last_struck_part;
    played(i, tick, i->arps_far >> part & 1u ? (uint32_t)FAR_KEYS_PART : part, note, velocity);
}
static void repeat_strikes(void *self, uint32_t tick, uint32_t drum, uint32_t velocity)
{
    instrument_t *i = self;
    uint32_t far = i->repeats_far >> drum & 1u, part = far ? (uint32_t)FAR_DRUM_PART : (uint32_t)DRUM_PART, gate = (uint32_t)i->now.value[0][J_REPEAT_GATE];
    uint32_t off = tick + (gate < VALUE_TOP ? REPEAT_TICKS[i->repeat.rate] * (VALUE_TOP / 20u + gate * 19u / 20u) / VALUE_TOP : (uint32_t)TICKS_A_STEP / 4u);
    played(self, tick, part, drum, velocity);
    if (gate < VALUE_TOP && !far && !i->cut_since) { i->repeat_offs |= (uint16_t)(1u << drum); i->repeat_off[drum] = off; loops_gated(&i->loops, drum); if (i->recents) i->recent[(i->recents - 1u) % RECENT_COUNT].source = RECENT_GATED; }
    played(self, off, part, drum, 0);
}

static void repeat_gates(instrument_t *i, uint32_t to)
{
    for (uint32_t offs = i->repeat_offs; offs; offs &= offs - 1u) {
        uint32_t drum = (uint32_t)__builtin_ctz(offs);
        if ((int32_t)(i->repeat_off[drum] - to) >= 0) continue;
        i->repeat_offs &= (uint16_t)~(1u << drum);
        drum_gated(i, drum);
    }
}

static int plays(const instrument_t *i) { return loops_playing(&i->loops); }
static int first_take(const instrument_t *i) { for (uint32_t p = 0; p < LOOP_COUNT; p++) if (loop_full(&i->loops.loop[p])) return 0; return 1; }
static uint32_t next_grid(const instrument_t *i, uint32_t every)
{
    uint32_t now = instrument_tick(i), since = now - i->loops.top;
    return (int32_t)since < 0 ? i->loops.top : i->loops.top + (since + every - 1u) / every * every;
}
static int grid_passes(const instrument_t *i, uint32_t from, uint32_t to, uint32_t every)
{
    int32_t before = (int32_t)(from - i->loops.top), after = (int32_t)(to - i->loops.top);
    if (before < 0) return after >= 0;
    return (before + (int32_t)every - 1) / (int32_t)every * (int32_t)every < after;
}
static uint32_t link_in_resumes(const instrument_t *i)
{
    uint32_t now = instrument_tick(i), since = now - i->loops.top;
    if (!i->follow.on) return now;
    return (int32_t)since < 0 ? i->loops.top - LINK_IN_PHRASE : i->loops.top + since / LINK_IN_PHRASE * LINK_IN_PHRASE;
}
static uint32_t link_in_starts(const instrument_t *i, uint32_t otherwise)
{
    uint32_t now = instrument_tick(i);
    return i->follow.on ? now + (uint32_t)(((int32_t)(i->loops.top - now) % BAR_TICKS + BAR_TICKS) % BAR_TICKS) : otherwise;
}

static int inside_untouched(const instrument_t *i, uint32_t sound, uint32_t job);
SND_RARE static void patch_goes_back(instrument_t *i, uint32_t sound, uint32_t job)
{
    const snd_patch_t *own = &set_sound(&i->now, sound)->patch;
    snd_part_t *part = &i->rig->part[sound];
    if (job == J_INTERVAL) { part->target[SND_INTERVAL] = part->patch.interval = own->interval; return; }
    if (job == J_BEND_TIME) { part->patch.bend_time = own->bend_time; return; }
    part->patch.speed = own->speed;
    snd_part_tempo(part, beat_seconds(i));
}

static void instrument_apply(instrument_t *i, uint32_t sound, uint32_t job)
{
    if (sound < SOUND_DRUMS && (job == J_INTERVAL || job == J_SPEED || job == J_BEND_TIME) && inside_untouched(i, sound, job)) patch_goes_back(i, sound, job);
    else rig_apply(i->rig, &i->now, sound, job, beat_seconds(i));
}

static void arps_set(instrument_t *i, uint32_t sound)
{
    const int16_t *v = i->now.value[sound];
    arp_t *a = &i->arp[sound];
    uint32_t on = i->now.arps >> sound & 1u, latch = job_place(J_ARP_LATCH, v[J_ARP_LATCH]);
    a->latch = (uint8_t)latch;
    if (!latch && !a->down) a->count = 0;
    a->octaves = (uint8_t)(1u + job_place(J_ARP_OCTAVES, v[J_ARP_OCTAVES]));
    a->rate = (uint8_t)job_place(J_ARP_RATE, v[J_ARP_RATE]);
    a->gate = (uint16_t)(13 + v[J_ARP_GATE] * 371 / VALUE_TOP);
    a->accent = (uint8_t)(v[J_ARP_ACCENT] * 127 / VALUE_TOP);
    int32_t swing = v[J_ARP_SWING] > i->now.value[0][J_GROOVE] ? v[J_ARP_SWING] : i->now.value[0][J_GROOVE];
    a->swing = (uint8_t)(swing * 120 / VALUE_TOP);
    a->transpose = (int8_t)((int32_t)job_place(J_ARP_TRANSPOSE, v[J_ARP_TRANSPOSE]) - 24);
    a->direction = (uint8_t)job_place(J_ARP_DIRECTION, v[J_ARP_DIRECTION]);
    if (a->on && !on) { i->last_struck_part = (uint8_t)sound; arp_clear(a, instrument_tick(i), arp_strikes, i); }
    a->on = (uint8_t)on;
}

static void repeat_set(instrument_t *i)
{
    const int16_t *v = i->now.value[0];
    int32_t swing = v[J_REPEAT_SWING] > v[J_GROOVE] ? v[J_REPEAT_SWING] : v[J_GROOVE];
    uint32_t kit = set_kit(&i->now);
    for (uint32_t d = 0; d < DRUM_KEYS; d++) i->repeat.steps[d] = SND_KIT[kit][d].pulse;
    i->repeat.on = i->now.repeats;
    i->repeat.latch = (uint8_t)job_place(J_REPEAT_LATCH, v[J_REPEAT_LATCH]);
    if (!i->repeat.latch) i->repeat.latched = 0;
    i->repeat.rate = (uint8_t)job_place(J_REPEAT_RATE, v[J_REPEAT_RATE]);
    i->repeat.accent = (uint8_t)(v[J_REPEAT_ACCENT] * 127 / VALUE_TOP);
    i->repeat.swing = (uint8_t)(swing * 120 / VALUE_TOP);
    loops_groove(&i->loops, (uint32_t)v[J_GROOVE] * 120u / VALUE_TOP, instrument_tick(i));
}

static int inside_untouched(const instrument_t *i, uint32_t sound, uint32_t job)
{
    for (uint32_t n = 0; n < sizeof INSIDE; n++) if (INSIDE[n] == job) return i->now.value[sound][job] == set_base(&i->now, sound, job);
    return job == J_RESONANCE && i->now.value[sound][job] == set_base(&i->now, sound, job);
}

static void tempo_apply(instrument_t *i)
{
    snd_rig_tempo(i->rig, beat_seconds(i));
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) if (!inside_untouched(i, s, J_SPEED)) instrument_apply(i, s, J_SPEED);
}

static void tempo_set(instrument_t *i, uint32_t bpm)
{
    beat_tempo(&i->beat, bpm);
    i->now.value[0][J_TEMPO] = (int16_t)((i->beat.bpm - BPM_LOWEST) * (uint32_t)VALUE_TOP / (BPM_HIGHEST - BPM_LOWEST));
    i->tempo_set = 1;
    tempo_apply(i);
}

static void instrument_everything(instrument_t *i)
{
    i->steps_wait = 0;
    i->now.value[0][J_STEPS] = (int16_t)place_value(J_STEPS, job_place(J_STEPS, i->now.value[0][J_ENERGY]));
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) arps_set(i, s);
    i->anew = (1u << SOUND_DRUMS) - 1u;
    repeat_set(i);
    i->refreshing = 1;
    i->refresh_sound = i->refresh_job = 0;
}

SND_RARE static void instrument_refresh(instrument_t *i)
{
    for (uint32_t n = 0; i->refreshing && n < APPLIES_A_TURN; n++) {
        uint32_t s = i->refresh_sound, j = i->refresh_job;
        if (s < SOUND_COUNT) {
            if (slot_of(j, s) == s && j != J_TEMPO && !(s < SOUND_DRUMS && inside_untouched(i, s, j))) instrument_apply(i, s, j);
            if (++i->refresh_job == J_IN_SET) { i->refresh_job = 0; i->refresh_sound++; }
        } else {
            uint32_t d = s - SOUND_COUNT;
            if (d == KIT_DRUMS) { i->refreshing = 0; return; }
            rig_drum(i->rig, &i->now, d, j);
            if (++i->refresh_job == CONTROL_COUNT) { i->refresh_job = 0; i->refresh_sound++; }
        }
    }
}

static void levels_out(const instrument_t *i, set_t *to) { for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) to->level[pad] = (uint8_t)(i->loops.loop[pad].own[OWN_LEVEL] >> 7); }
static void levels_in(instrument_t *i) { for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_full(&i->loops.loop[pad])) { i->loops.loop[pad].own[OWN_LEVEL] = (int16_t)(i->now.level[pad] << 7); snd_rig_level(i->rig, pad, i->now.level[pad] << 7); } }
static void briefs_settle(instrument_t *i);
SND_RARE static void act_ends(instrument_t *i);
static void swap_keeps(instrument_t *i) { i->hits += ACT_HITS; briefs_settle(i); levels_out(i, &i->now); i->was = i->now; i->swapped = SWAPPED_SET; i->swapped_step = ++i->loops.step; }
static void swap_keep(instrument_t *i) { if (i->acting) act_ends(i); swap_keeps(i); }

static uint32_t drum_in_hand(const instrument_t *i) { return i->drum_held < KIT_DRUMS && !i->now.repeats && i->ms - i->drum_held_ms >= HOLD_MS ? i->drum_held : (uint32_t)NOBODY; }
static uint32_t held_pads(const instrument_t *i) { uint32_t pads = 0; for (uint32_t pad = 0; pad < PAD_COUNT; pad++) pads |= (uint32_t)(((uint32_t)(i->pads & ~i->pads_chose) >> pad & 1u) && loop_full(&i->loops.loop[pad])) << pad; return pads; }
static uint32_t pad_in_hand(const instrument_t *i) { uint32_t pads = held_pads(i); return pads ? (uint32_t)__builtin_ctz(pads) : (uint32_t)NOBODY; }

static int knob_turns(const instrument_t *i, uint32_t knob) { return i->knob_ms[knob] && i->ms - i->knob_ms[knob] < KNOB_RESTS_MS; }
static uint32_t strip_pad(const instrument_t *i, uint32_t hold, uint32_t control)
{
    if (control >= CONTROL_KNOBS) return NOBODY;
    if (hold == FADER_BANK) return held_pads(i) || i->picked_loop >= LOOP_COUNT || !loop_full(&i->loops.loop[i->picked_loop]) ? (uint32_t)NOBODY : i->picked_loop;
    return hold == NO_HOLD && !(knob_turns(i, control) && i->knobs_keep >> control & 1u) ? pad_in_hand(i) : (uint32_t)NOBODY;
}

static int brief_at(const instrument_t *i, uint32_t hold, uint32_t control)
{
    enum { HOLDS = 1 << ARP | 1 << NOTE_REPEAT | 1 << SCALE | 1 << CHORD | 1 << PATCH | 1 << FX | 1 << SEQ | 1 << KNOB_BANK | 1 << GLOBE };
    return hold < BUTTON_COUNT && !i->controls.side && (uint32_t)HOLDS >> hold & 1u && !MAP[PAGE_OF[hold]][SIDE_SMK][control];
}

static uint32_t macro_of(const instrument_t *i, uint32_t hold, uint32_t control);
static what_t what_of(uint32_t key);
static what_t what_at(const instrument_t *i, uint32_t hold, uint32_t control)
{
    uint32_t strip = strip_pad(i, hold, control);
    if (strip != NOBODY) return (what_t){WHAT_PADS, 0, (uint8_t)job_at(PAGE_STRIP, SIDE_SMK, control), (uint8_t)strip};
    uint32_t kept = macro_of(i, hold, control);
    if (kept && kept < KEY_LIVE) return what_of(kept);
    uint32_t page = hold == NO_HOLD ? PAGE_FIXED : PAGE_OF[hold], sound = i->now.sound, held_drum = drum_in_hand(i), drum = held_drum == NOBODY && page == PAGE_LOOPS ? i->picked_drum : held_drum;
    if (page == PAGE_LOOPS && control < CONTROL_KNOBS && held_pads(i)) return (what_t){WHAT_PADS, 0, (uint8_t)(J_PUMP + control), (uint8_t)pad_in_hand(i)};
    if ((page == PAGE_LOOPS || hold == NO_HOLD) && drum != NOBODY && drum_turns(&i->now, drum, control)) return (what_t){WHAT_DRUM, 0, (uint8_t)control, control == RUMBLE_KNOB ? (uint8_t)SND_KICK : (uint8_t)drum};
    if (hold == NO_HOLD && i->automation && control < CONTROL_KNOBS) return (what_t){WHAT_LIVE, (uint8_t)sound, (uint8_t)(J_PUMP + control), 0};
    if (page == PAGE_FIXED && i->station && hold == NO_HOLD && control < CONTROL_KNOBS) page = PAGE_PARA;
    const uint8_t *bank = page == PAGE_PARA ? sound_bank(set_sound(&i->now, sound)->number) : 0;
    if (page == PAGE_LOOPS) {
        if (i->picked_loop == NOBODY) return (what_t){WHAT_VALUE, (uint8_t)sound, (uint8_t)job_at(PAGE_FIXED, SIDE_SMK, control), 0};
        if (control >= CONTROL_KNOBS) return (what_t){WHAT_LEVEL, 0, (uint8_t)(i->picked_loop / 4u * 4u + control - CONTROL_KNOBS), 0};
        return (what_t){WHAT_VALUE, (uint8_t)sound, (uint8_t)job_at(PAGE_FIXED, SIDE_SMK, control), 0};
    }
    uint32_t job = job_banked(page, SIDE_SMK, control, bank);
    if (hold == NOTE_REPEAT && control < CONTROL_KNOBS && brief_at(i, hold, control)) sound = SOUND_DRUMS;
    if (page == PAGE_SEQ && control < CONTROL_KNOBS) return (what_t){WHAT_LOOP, 0, (uint8_t)job, 0};
    return (what_t){WHAT_VALUE, (uint8_t)sound, (uint8_t)job, 0};
}

static uint32_t loop_place_of(const loop_t *p, uint32_t job) { return job == J_ROOM ? p->room / BAR_TICKS : p->copied <= BAR_TICKS ? 0u : (p->copied + BAR_TICKS - 1u) / BAR_TICKS - 1u; }
static int32_t loop_value_of(const loop_t *p, uint32_t job) { uint32_t place = loop_place_of(p, job); return place_value(job, place < JOB[job].places ? place : JOB[job].places - 1u); }
static int32_t loop_own(const instrument_t *i, uint32_t pad, uint32_t own);
static uint32_t own_of(uint32_t job);
static brief_t *brief_of(instrument_t *i, uint32_t key);
static void brief_settles(instrument_t *i, brief_t *b);

static int32_t own_get(void *self, uint32_t hold, uint32_t control)
{
    const instrument_t *i = self;
    what_t w = what_at(i, hold, control);
    if (w.kind == WHAT_DRUM) return i->now.drum[w.drum][w.job];
    if (w.kind == WHAT_LEVEL) return loop_own(i, w.job, OWN_LEVEL);
    if (w.kind == WHAT_PADS) return loop_own(i, w.drum, own_of(w.job));
    if (w.kind == WHAT_LIVE) return i->shape[control];
    if (w.kind == WHAT_LOOP) {
        if (i->picked >= LOOP_COUNT || !loop_full(&i->loops.loop[i->picked])) return job_base(w.job);
        if (w.job != J_COPY && w.job != J_ROOM) return loop_own(i, i->picked, control == K7 ? OWN_PITCH : control == K8 ? OWN_START : OWN_SPEED + control - K3);
        loop_t p = loop_wanted(&i->loops, i->picked);
        if (i->loop_seen == i->picked && i->loop_place[control] == (uint8_t)loop_place_of(&p, w.job)) return i->loop_value[control];
        return loop_value_of(&p, w.job);
    }
    return i->now.value[slot_of(w.job, w.sound)][w.job];
}

static void loop_set(instrument_t *i, uint32_t control, uint32_t job, int32_t value)
{
    uint32_t pad = i->picked;
    if (pad >= LOOP_COUNT || !loop_full(&i->loops.loop[pad])) return;
    loop_t was = loop_wanted(&i->loops, pad), p = was;
    uint32_t place = JOB[job].places ? job_place(job, value) : 0u;
    switch (job) {
    case J_COPY: p.copied = (uint16_t)(place ? (place + 1u) * BAR_TICKS : p.content < BAR_TICKS && was.copied <= p.content ? p.content : BAR_TICKS); break;
    case J_ROOM: p.room = (uint16_t)(place * BAR_TICKS); break;
    default: return;
    }
    if (p.copied + p.room > 16u * BAR_TICKS) p.room = (uint16_t)(p.copied < 16u * BAR_TICKS ? 16u * BAR_TICKS - p.copied : 0u);
    if (i->loop_seen != pad) memset(i->loop_place, 0xEE, sizeof i->loop_place);
    i->loop_seen = (uint8_t)pad;
    if (p.copied != was.copied || p.room != was.room) loop_change(&i->loops, pad, p);
    i->loop_value[control] = value;
    i->loop_place[control] = (uint8_t)loop_place_of(&p, job);
}

static void choice_keeps(instrument_t *i);
static int32_t value_at(const instrument_t *i, uint32_t key);
static int32_t value_rests(const instrument_t *i, uint32_t key);
static void lines_rest_anew(instrument_t *i, uint32_t from, uint32_t to, int bases)
{
    for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && e->key >= from && e->key < to) e->before = (int16_t)(bases ? value_rests(i, e->key) : value_at(i, e->key));
}

static void rig_anew(instrument_t *i) { i->refreshing = 1; i->refresh_sound = i->refresh_job = 0; }

static void sound_is_new(instrument_t *i, uint32_t sound)
{
    set_fresh(&i->now, sound);
    lines_rest_anew(i, sound * JOB_ROOM, (sound + 1u) * JOB_ROOM, 1);
    i->anew |= (uint8_t)(1u << sound);
    sound_anew(i, sound);
    rig_anew(i);
}

SND_RARE static void kit_is_new(instrument_t *i)
{
    for (uint32_t d = 0; d < KIT_DRUMS; d++) if (i->now.sung[d]) { sung_ends(i, d); i->now.sung[d] = i->now.sung_note[d] = 0; }
    set_drums(&i->now);
    lines_rest_anew(i, KEY_DRUMS, KEY_LOOPS, 1);
    instrument_apply(i, 0, J_KIT);
    instrument_apply(i, 0, J_GATE_PUMP);
    repeat_set(i);
    rig_anew(i);
}

SND_RARE static void version_goes(instrument_t *i, uint32_t sound, uint32_t version)
{
    uint32_t drums = sound >= SOUND_DRUMS, was = (uint32_t)(drums ? i->now.value[0][J_KIT] : i->now.value[sound][J_SOUND]), number = snd_version_to(was, version);
    int there = drums ? snd_kit_numbered(number) < SND_KITS : snd_sound_numbered(number) != 0;
    if (number != was && there && drums) {
        set_kit_beside(&i->now, number);
        lines_rest_anew(i, KEY_DRUMS, KEY_LOOPS, 1);
        instrument_apply(i, 0, J_KIT);
        instrument_apply(i, 0, J_GATE_PUMP);
        repeat_set(i);
    } else if (number != was && there) {
        i->now.value[sound][J_SOUND] = (int16_t)number;
        set_inside(&i->now, sound);
        lines_rest_anew(i, sound * JOB_ROOM, (sound + 1u) * JOB_ROOM, 1);
        i->anew |= (uint8_t)(1u << sound);
    }
    if (number != was && there) { rig_anew(i); i->hits += ACT_HITS; }
}

static void steps_land(instrument_t *i)
{
    i->steps_wait = 0;
    i->now.value[0][J_ENERGY] = (int16_t)(job_place(J_STEPS, i->now.value[0][J_STEPS]) * (uint32_t)VALUE_MIDDLE < (uint32_t)VALUE_TOP ? job_place(J_STEPS, i->now.value[0][J_STEPS]) * (uint32_t)VALUE_MIDDLE : (uint32_t)VALUE_TOP);
    instrument_apply(i, 0, J_ENERGY);
}

static void value_changed(instrument_t *i, uint32_t sound, uint32_t job)
{
    if (job == J_FAMILY) return;
    if (job == J_STEPS) { i->steps_at = next_grid(i, TICKS_A_BEAT); i->steps_wait = 1; if (!plays(i)) steps_land(i); return; }
    if (job == J_ENERGY) { i->steps_wait = 0; i->now.value[0][J_STEPS] = (int16_t)place_value(J_STEPS, job_place(J_STEPS, i->now.value[0][J_ENERGY])); }
    if (job == J_SOUND) sound_is_new(i, sound);
    else if (job >= J_ARP_LATCH && job <= J_ARP_DIRECTION) {
        if (job == J_ARP_LATCH && job_place(job, i->now.value[sound][job])) i->now.arps |= (uint8_t)(1u << sound);
        arps_set(i, sound);
    } else if (job >= J_REPEAT_LATCH && job <= J_REPEAT_SWING) {
        if (job == J_REPEAT_LATCH && job_place(job, i->now.value[0][job])) i->now.repeats = 1;
        repeat_set(i);
    }
    else if (job == J_GROOVE) { repeat_set(i); for (uint32_t s = 0; s < SOUND_DRUMS; s++) arps_set(i, s); }
    else if (job == J_TEMPO) { beat_tempo(&i->beat, BPM_LOWEST + 100u * job_place(J_TEMPO, i->now.value[0][J_TEMPO])); i->tempo_set = 1; tempo_apply(i); }
    else if (job == J_KIT) kit_is_new(i);
    else if (job == J_LIGHT || job == J_OUTPUT) return;
    else instrument_apply(i, sound, job);
}

static void value_put(instrument_t *i, uint32_t sound, uint32_t job, int32_t value)
{
    int16_t *there = &i->now.value[slot_of(job, sound)][job];
    if (*there == value) return;
    int same_place = JOB[job].places && job_place(job, *there) == job_place(job, value);
    *there = (int16_t)value;
    if (!same_place) value_changed(i, sound, job);
}

#include "moves.h"

static int32_t loop_own(const instrument_t *i, uint32_t pad, uint32_t own) { loop_t p = loop_wanted(&i->loops, pad); return p.own[own]; }

static void value_back(instrument_t *i, uint32_t sound, uint32_t job)
{
    line_t *e = lines_find(&i->lines, sound_key(sound, job));
    if (e) line_sleeps(e, i->loops.step);
    value_put(i, sound, job, set_base(&i->now, sound, job));
}

static int value_away(instrument_t *i, uint32_t sound, uint32_t job)
{
    return i->now.value[slot_of(job, sound)][job] != set_base(&i->now, sound, job) || lines_find(&i->lines, sound_key(sound, job)) != 0;
}

static int drum_away(const instrument_t *i, uint32_t drum, uint32_t from, uint32_t to)
{
    for (uint32_t c = from; c < to; c++) if (i->now.drum[drum][c] != drum_base(&i->now, drum, c)) return 1;
    return 0;
}

static void phrase_plays(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity) { played(self, tick, part, note, velocity); }
static void phrases_end(instrument_t *i) { for (uint32_t y = 0; y < PHRASE_PLAYERS; y++) if (i->phrases[y].on) phrase_lets_go(&i->phrase, &i->phrases[y], instrument_tick(i), phrase_plays, i); }

SND_RARE static void phrases_swap(instrument_t *i)
{
    phrases_end(i);
    i->takes_phrase = 0;
    uint8_t *a = (uint8_t *)&i->phrase, *b = (uint8_t *)&i->phrase_aside;
    for (uint32_t n = 0; n < sizeof i->phrase; n++) { uint8_t was = a[n]; a[n] = b[n]; b[n] = was; }
}

static uint32_t ticks_of(const instrument_t *i, uint32_t ms) { return (uint32_t)((float)ms * 0.001f / beat_seconds(i) * (float)TICKS_A_BEAT); }
static uint32_t struck_together(const instrument_t *i)
{
    uint32_t within = ticks_of(i, TOGETHER_MS), now = instrument_tick(i), most = i->recents < RECENT_COUNT ? i->recents : (uint32_t)RECENT_COUNT, n = 0;
    while (n < most && i->recent[(i->recents - n - 1u) % RECENT_COUNT].part == i->now.sound && now - i->recent[(i->recents - n - 1u) % RECENT_COUNT].tick <= within) n++;
    return n;
}

SND_RARE static void phrase_opens(instrument_t *i)
{
    if (i->bring.state != BRING_NONE) { says(i, SAYS_NOT_THERE, NOBODY); return; }
    swap_keep(i);
    i->swapped = SWAPPED_PHRASE;
    phrases_swap(i);
    memset(&i->phrase, 0, sizeof i->phrase);
    i->phrase_from = i->recents - struck_together(i);
    i->takes_phrase = (uint8_t)(i->now.sound + 1u);
}

SND_RARE static void phrase_closes(instrument_t *i)
{
    uint32_t sound = i->takes_phrase - 1u, now = instrument_tick(i), first = 0;
    if (!i->takes_phrase) return;
    i->takes_phrase = 0;
    uint32_t count = i->recents - i->phrase_from;
    for (uint32_t n = count < RECENT_COUNT ? count : RECENT_COUNT; n; n--) {
        const recent_t *r = &i->recent[(i->recents - n) % RECENT_COUNT];
        if (r->part != sound) continue;
        if (!i->phrase.count) first = r->tick;
        (void)phrase_add(&i->phrase, r->tick - first, r->length ? r->length : now - r->tick, r->note, r->velocity);
    }
    i->phrase.sound = (uint8_t)sound;
    says(i, i->phrase.count ? SAYS_PHRASE : SAYS_PHRASE_OFF, sound);
}

static uint32_t key_of(const instrument_t *i, const what_t *w, uint32_t control)
{
    if (w->kind == WHAT_VALUE) return sound_key(w->sound, w->job);
    if (w->kind == WHAT_DRUM) return KEY_DRUMS + w->drum * CONTROL_COUNT + w->job;
    if (w->kind == WHAT_LEVEL) return own_key(w->job, OWN_LEVEL);
    if (w->kind == WHAT_PADS) return own_key(w->drum, own_of(w->job));
    if (w->kind == WHAT_LIVE) return KEY_LIVE + control;
    return i->picked < LOOP_COUNT && own_of(w->job) < OWN_COUNT ? own_key(i->picked, own_of(w->job)) : (uint32_t)NO_KEY;
}

static void own_back(instrument_t *i, const what_t *w, uint32_t control)
{
    uint32_t key = key_of(i, w, control);
    if (w->kind == WHAT_VALUE) { if (value_away(i, w->sound, w->job)) { swap_keep(i); value_back(i, w->sound, w->job); } return; }
    if (key == NO_KEY || (of_loop(key) && !loop_full(&i->loops.loop[(key - KEY_LOOPS) / OWN_ROOM]))) return;
    line_t *e = lines_find(&i->lines, key);
    if (!e && value_at(i, key) == value_rests(i, key)) return;
    i->loops.step++;
    change_keep(i, key, of_loop(key) ? (key - KEY_LOOPS) / OWN_ROOM : (uint32_t)NO_PAD, value_at(i, key));
    if (e) line_sleeps(e, i->loops.step);
    value_to(i, key, value_rests(i, key));
}

static void own_set(void *self, uint32_t hold, uint32_t control, int32_t value)
{
    instrument_t *i = self;
    what_t w = what_at(i, hold == BACK ? NO_HOLD : hold, control);
    uint32_t key = key_of(i, &w, control);
    i->chosen = NOBODY;
    if (hold == BACK) { own_back(i, &w, control); if (w.kind == WHAT_VALUE && w.job == J_TEMPO) link_in_hand_tempo(i); return; }
    if (w.kind == WHAT_VALUE && brief_at(i, hold, control)) { brief_sets(i, hold, control, &w, value); return; }
    brief_settles(i, brief_of(i, key));
    if (w.kind == WHAT_VALUE && (w.job == J_ENERGY || w.job == J_STEPS) && hold == PATCH && own_get(i, hold, control) != value) choice_keeps(i);
    if (w.kind == WHAT_LOOP && key == NO_KEY) { loop_set(i, control, w.job, value); return; }
    if (w.kind == WHAT_LIVE) {
        value_to(i, key, value);
        if (i->took) hand_turns(i, own_key(i->took - 1u, OWN_SHAPES + control), value);
        return;
    }
    if (w.kind == WHAT_PADS) {
        uint32_t own = own_of(w.job), step = i->loops.step, pads = macro_of(i, hold, control) ? 0u : held_pads(i);
        int again = same_hand(i, key), flat = controls_pair(&i->controls) || !key_repeats(key);
        for (pads = pads ? pads : 1u << w.drum; pads; pads &= pads - 1u) {
            uint32_t pad = (uint32_t)__builtin_ctz(pads);
            if (own != OWN_PITCH || loop_sings(&i->loops, pad)) hand_moves(i, own_key(pad, own), value, flat, again || i->loops.step != step);
        }
        i->hand_step = i->loops.step;
        return;
    }
    if (of_loop(key) && !loop_full(&i->loops.loop[(key - KEY_LOOPS) / OWN_ROOM])) return;
    if ((w.job == J_SCATTER || w.job == J_SHIMMER) && w.kind == WHAT_VALUE && value && !i->now.value[0][J_CLOUD]) value_put(i, 0, J_CLOUD, VALUE_TOP / 3);
    if (key_repeats(key)) hand_turns(i, key, value); else value_to(i, key, value);
    if (w.kind == WHAT_VALUE && w.job == J_TEMPO) link_in_hand_tempo(i);
}

static int jobs_away(instrument_t *i, const uint8_t *jobs, uint32_t count, int all_sounds)
{
    for (uint32_t n = 0; n < count; n++)
        for (uint32_t s = all_sounds ? 0u : i->now.sound; s < (all_sounds ? (uint32_t)SOUND_COUNT : i->now.sound + 1u); s++) if (value_away(i, s, jobs[n])) return 1;
    return 0;
}

static void jobs_back(instrument_t *i, const uint8_t *jobs, uint32_t count, int all_sounds)
{
    for (uint32_t n = 0; n < count; n++)
        for (uint32_t s = all_sounds ? 0u : i->now.sound; s < (all_sounds ? (uint32_t)SOUND_COUNT : i->now.sound + 1u); s++) if (slot_of(jobs[n], s) == s || !all_sounds) value_back(i, s, jobs[n]);
}

SND_RARE static void effects_clean(instrument_t *i)
{
    int away = jobs_away(i, EFFECTS, sizeof EFFECTS, 1);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) away |= drum_away(i, d, K1, K2 + 1u);
    if (!away) return;
    swap_keep(i);
    jobs_back(i, EFFECTS, sizeof EFFECTS, 1);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = K1; c <= K2; c++) if (i->now.drum[d][c] != drum_base(&i->now, d, c)) { i->now.drum[d][c] = (int16_t)drum_base(&i->now, d, c); rig_drum(i->rig, &i->now, d, c); }
}

static int big_open(const instrument_t *i) { for (uint32_t n = 0; n < sizeof BIG; n++) if (BIG[n] != J_RATE && i->now.value[0][BIG[n]] != set_base(&i->now, 0, BIG[n])) return 1; return 0; }
static int big_away(instrument_t *i) { return jobs_away(i, BIG, sizeof BIG, 1); }
SND_RARE static void drop(instrument_t *i) { if (big_away(i)) swap_keep(i); jobs_back(i, BIG, sizeof BIG, 1); rig_pulse(i->rig, &i->now); says(i, SAYS_DROP, 0); }

static void loop_starts_ko(instrument_t *i, uint32_t pad)
{
    const loop_t *p = &i->loops.loop[pad];
    uint32_t now = instrument_tick(i), period = loop_ticks(p, loop_period(p)), since = now - p->origin;
    if (!i->out.runs && !i->loops.stopped) out_first_loop(&i->out, (int32_t)since <= 0 ? p->origin : p->origin + (since + period - 1u) / period * period);
}

static uint32_t take_ends(instrument_t *i)
{
    loops_t *l = &i->loops;
    uint32_t pad = l->take, now = instrument_tick(i);
    if (pad == NO_PAD) return NO_PAD;
    if (i->resample_take == pad + 1u) i->resample = i->resample_take = 0;
    i->taken_until = now;
    int fresh = !loop_full(&l->loop[pad]), first = first_take(i);
    uint32_t since = now - l->loop[pad].origin;
    int sets = first && !i->tempo_set && !i->beat.follows && since >= SHORTEST * 71u / 100u;
    uint32_t length = loops_finish(l, now, (uint32_t)sets);
    if (length && fresh) loops_settle(i, l->step, since, sets);
    if (!length || !fresh) return pad;
    if (sets) { tempo_set(i, (uint32_t)long_divided((uint64_t)i->beat.bpm * length, since)); link_in_hand_tempo(i); }
    else if (first && !i->out.runs && !i->beat.follows) loops_top_moves(l, l->loop[pad].origin);
    loop_starts_ko(i, pad);
    return pad;
}

static void take_begins_before(instrument_t *i, uint32_t now)
{
    uint32_t most = i->recents < RECENT_COUNT ? i->recents : (uint32_t)RECENT_COUNT, n = 0;
    while (n < most) { uint32_t since = now - i->recent[(i->recents - n - 1u) % RECENT_COUNT].tick; if (since > ticks_of(i, EARLY_MS) || since >= now - i->taken_until) break; n++; }
    int first = i->loops.loop[i->loops.take].state == LOOP_WAITING;
    for (; n; n--) {
        const recent_t *r = &i->recent[(i->recents - n) % RECENT_COUNT];
        uint32_t at = first ? r->tick : now;
        (void)loops_note(&i->loops, r->part, r->note, r->velocity, at);
        if (r->length) (void)loops_note(&i->loops, r->part, r->note, 0, at + r->length);
    }
}

static void take_opens(instrument_t *i, uint32_t pad)
{
    loops_t *l = &i->loops;
    if (l->stopped && first_take(i)) l->stopped = 0;
    if (l->stopped && l->loop[pad].state == LOOP_EMPTY) {
        for (uint32_t p = 0; p < LOOP_COUNT; p++) if (loop_sounds(&l->loop[p])) l->loop[p].state = LOOP_MUTED;
        l->waits = 0;
        loops_resume(l, link_in_resumes(i));
    }
    if (!loops_record(l, pad, instrument_tick(i), first_take(i))) return;
    if (i->resample_take) i->resample = i->resample_take = 0;
    if (i->resample) i->resample_take = (uint8_t)(pad + 1u);
    i->picked = (uint8_t)pad;
    take_begins_before(i, instrument_tick(i));
}

static void rec_pressed(instrument_t *i)
{
    if (i->loops.take != NO_PAD) { (void)take_ends(i); return; }
    uint32_t pad = loops_offer(&i->loops, i->picked);
    if (pad == NO_PAD) says(i, SAYS_FULL, 0);
    else take_opens(i, pad);
}

static void later_ends(instrument_t *i, uint32_t now)
{
    for (uint32_t q = 0; q < LATER_COUNT; q++) if (i->later[q].waits == 2u) { i->later[q].waits = 0; strike(i, now, i->later[q].part, i->later[q].note, 0, i->later[q].source); }
}

static void everything_quiet(instrument_t *i, uint32_t now)
{
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { i->last_struck_part = (uint8_t)s; arp_clear(&i->arp[s], now, arp_strikes, i); }
    i->repeat.latched = 0;
    i->again_on = 0;
    i->agains = 0;
    later_ends(i, now);
}

SND_RARE static void play_pressed(instrument_t *i)
{
    uint32_t now = instrument_tick(i);
    out_play_pressed(&i->out, i->ms);
    if (i->loops.stopped) {
        if (first_take(i)) return;
        moves_resume(i);
        loops_resume(&i->loops, link_in_resumes(i));
        out_first_loop(&i->out, link_in_starts(i, i->loops.top + BAR_TICKS));
        says(i, SAYS_PLAY, 0);
        return;
    }
    if (i->loops.take != NO_PAD) (void)take_ends(i);
    if (!plays(i)) return;
    loops_stop(&i->loops, now);
    out_stop(&i->out, now);
    everything_quiet(i, now);
    says(i, SAYS_STOP, 0);
}

SND_RARE static void just_played(instrument_t *i, uint32_t pad)
{
    loops_t *l = &i->loops;
    uint32_t now = instrument_tick(i), bar = l->top + (now - l->top) / BAR_TICKS * BAR_TICKS, bars = 0;
    if ((int32_t)(now - l->top) < 0 || l->take != NO_PAD) return;
    for (uint32_t back = 0; back < 4u; back++) {
        uint32_t found = 0;
        for (uint32_t n = 1; n <= RECENT_COUNT && n <= i->recents; n++) {
            uint32_t since = i->recent[(i->recents - n) % RECENT_COUNT].tick - (bar - back * BAR_TICKS);
            found |= since < BAR_TICKS;
        }
        if (found) bars = back + 1u;
        else if (back) break;
    }
    if (!bars) { says(i, SAYS_NOT_THERE, pad); return; }
    uint32_t length = bars > 2u ? 4u : bars, from = bar + BAR_TICKS - length * BAR_TICKS;
    if (!loops_record(l, pad, from, 0)) return;
    for (uint32_t n = i->recents < RECENT_COUNT ? i->recents : RECENT_COUNT; n; n--) {
        const recent_t *r = &i->recent[(i->recents - n) % RECENT_COUNT];
        uint32_t at = r->tick - from;
        if (at < length * BAR_TICKS) (void)chain_add(l, l->loop[pad].chain, (note_t){(uint16_t)at, (uint16_t)(r->length ? r->length : TICKS_A_STEP), 0, r->note, r->velocity, r->part, (uint8_t)(r->source == RECENT_GATED ? BY_GATE : 0)});
    }
    (void)loops_finish(l, from + length * BAR_TICKS, 0);
    i->picked = (uint8_t)pad;
    says(i, SAYS_KEPT, pad);
    loop_starts_ko(i, pad);
}

static void lines_stop_coming(instrument_t *i)
{
    if (i->bring.state != BRING_LINES) return;
    i->bring.state = BRING_NONE;
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (i->lines.line[n].state == LINE_COMING) line_drop(&i->lines, &i->lines.line[n]);
}

static void lines_aside(instrument_t *i, int brings);
static void moments_swap(instrument_t *i);

static void loops_become(instrument_t *i, uint32_t playing)
{
    uint32_t next = next_grid(i, TICKS_A_BEAT);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &i->loops.loop[pad];
        if (loop_full(p) && ((uint32_t)loop_sounds(p) ^ (i->loops.waits >> pad & 1u)) != (playing >> pad & 1u)) loop_mute_at(&i->loops, pad, next);
    }
}

static uint32_t loops_heard_next(const instrument_t *i)
{
    uint32_t playing = i->loops.waits;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) playing ^= (uint32_t)loop_sounds(&i->loops.loop[pad]) << pad;
    return playing;
}
static void bring_asks(instrument_t *i, uint32_t place);
static int32_t clicks_of(instrument_t *i, uint32_t knob, uint32_t job, int32_t by);

static int nearer(uint32_t a, uint32_t b) { return (int16_t)(uint16_t)(a - b) >= 0; }

enum { ACT_NONE, ACT_KEEP, ACT_CALL, ACT_TURN, ACT_CALLED, ACT_UNDO, ACT_TAKEN_BACK, ACT_BUSY_HITS = 2, ACT_LEAVES = 4 };
static void act_later(instrument_t *i, uint32_t what, uint32_t place) { i->acting = (uint8_t)what; i->act_waits = ACT_LEAVES - 1u; i->act_place = (uint8_t)place; }
static void act_asked(instrument_t *i, uint32_t what, uint32_t place) { if (i->acting) act_ends(i); act_later(i, what, place); i->act_waits = ACT_LEAVES; }

static void sets_change_places(set_t *a, set_t *b)
{
    _Static_assert(sizeof(set_t) % 4u == 0u && _Alignof(set_t) >= 4u, "a set is whole words");
    typedef uint32_t __attribute__((may_alias)) word_t;
    word_t *x = (word_t *)a, *y = (word_t *)b;
    for (uint32_t n = 0; n < sizeof(set_t) / 4u; n++) { uint32_t was = x[n]; x[n] = y[n]; y[n] = was; }
}

static void macros_swap(instrument_t *i);
SND_RARE static void swap_returns(instrument_t *i)
{
    briefs_settle(i);
    uint32_t what = i->swapped;
    if (what == SWAPPED_LOOPS) { int16_t tempo = i->was.value[0][J_TEMPO]; i->was = i->now; i->now.value[0][J_TEMPO] = tempo; }
    else sets_change_places(&i->now, &i->was);
    const set_t *here = &i->was;
    i->swapped = 0;
    i->now.value[0][J_FAMILY] = here->value[0][J_FAMILY];
    if (what != SWAPPED_CHOICE && what != SWAPPED_ALL) i->now.sound = here->sound;
    i->route.sound = i->now.sound;
    if (what == SWAPPED_MOMENT) { loops_become(i, i->now.playing); i->now.playing = here->playing; levels_in(i); }
    else if (what == SWAPPED_PHRASE) phrases_swap(i);
    else if (what == SWAPPED_ALL || what == SWAPPED_LOOPS) { (void)loops_undo(&i->loops, NO_PAD, instrument_tick(i)); lines_stop_coming(i); lines_aside(i, 0); }
    if (what == SWAPPED_ALL) { moments_swap(i); phrases_swap(i); macros_swap(i); }
    instrument_everything(i);
    act_later(i, ACT_TAKEN_BACK, 0);
}

static void swap_back(instrument_t *i) { if (i->acting) act_ends(i); swap_returns(i); }

SND_RARE static void lines_taken_back(instrument_t *i)
{
    const set_t *here = &i->was;
    steps_back(i, i->swapped_step, ~0u);
    uint32_t others = (uint32_t)(i->now.value[0][J_KIT] != here->value[0][J_KIT]) << SOUND_COUNT;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) others |= (uint32_t)(i->now.value[s][J_SOUND] != here->value[s][J_SOUND]) << s;
    if (others) for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) if (e->state == LINE_ON && e->key < KEY_LOOPS && others >> (e->key < KEY_DRUMS ? e->key / JOB_ROOM : (uint32_t)SOUND_COUNT) & 1u) e->before = (int16_t)value_rests(i, e->key);
    if (i->now.value[0][J_TEMPO] != here->value[0][J_TEMPO]) tempo_set(i, BPM_LOWEST + 100u * job_place(J_TEMPO, i->now.value[0][J_TEMPO]));
}

SND_RARE static void undo(instrument_t *i)
{
    i->hits += ACT_HITS;
    loops_t *l = &i->loops;
    uint32_t now = instrument_tick(i), step = 0, newest = 0, back = l->backs != 0, turned = changes_newest(i, NO_PAD, &step);
    if (l->take != NO_PAD && !loop_full(&l->loop[l->take])) { uint32_t pad = l->take; loops_throw(l, now); loops_settle(i, l->step, 0, 0); i->picked = (uint8_t)pad; says(i, SAYS_THROWN, pad); return; }
    for (uint32_t n = l->backs; n-- && back;) if (!l->back[n].thrown) { newest = l->back[n].step; break; } else if (!n) back = 0;
    if (i->swapped && (!back || nearer(i->swapped_step, newest)) && (!turned || nearer(i->swapped_step, step))) {
        swap_returns(i);
        says(i, SAYS_BACK, NOBODY);
        return;
    }
    if (!back && !turned) return;
    if (!turned || (back && nearer(newest, step))) step = newest;
    uint32_t done = back && newest == step ? loops_undo(l, NO_PAD, now) : 0u;
    done |= changes_undo(i, step, NO_PAD);
    steps_back(i, step, ~0u);
    if (done && i->picked >= LOOP_COUNT) i->picked = i->picked_was;
    says(i, SAYS_BACK, done ? (uint32_t)__builtin_ctz(done) : (uint32_t)NOBODY);
}

static uint32_t pad_undo(instrument_t *i, uint32_t pad)
{
    loops_t *l = &i->loops;
    uint32_t step = 0, newest = 0, back = 0, turned = changes_newest(i, pad, &step);
    for (uint32_t n = l->backs; n-- && !back;) if (l->back[n].pad == pad) { newest = l->back[n].step; back = 1; }
    if (!back && !turned) return 0;
    if (!turned || (back && nearer(newest, step))) step = newest;
    if (back && newest == step) (void)loops_undo(l, pad, instrument_tick(i));
    (void)changes_undo(i, step, pad);
    steps_back(i, step, 1u << pad);
    return 1;
}

static int macros_any(const instrument_t *i);
static void macro_put(instrument_t *i, uint32_t place, uint32_t key);
static int anything_to_clear(const instrument_t *i)
{
    const loops_t *l = &i->loops;
    uint32_t any = i->automation || macros_any(i) || (l->take != NO_PAD && l->loop[l->take].state == LOOP_RECORDING);
    for (uint32_t k = 0; k < SND_SHAPES; k++) any |= i->shape[k] != 0;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) any |= (uint32_t)loop_full(&l->loop[pad]);
    return any != 0;
}

SND_RARE static void clear_all(instrument_t *i)
{
    loops_t *l = &i->loops;
    uint32_t now = instrument_tick(i), take = l->take;
    int any = anything_to_clear(i);
    i->resample = i->resample_take = 0;
    if (take != NO_PAD && l->loop[take].state == LOOP_RECORDING && l->chain[l->loop[take].chain].count) { uint32_t since = now - l->loop[take].origin; if (loops_finish(l, now, 0)) loops_settle(i, l->step, since, 0); }
    if (l->take != NO_PAD && !loop_full(&l->loop[l->take])) { loops_throw(l, now); loops_settle(i, l->step, 0, 0); }
    if (i->echo_thrown) { i->echo_thrown = 0; snd_rig_throw(i->rig, SND_THROW_DELAY, i->now.sound, 0); feedback_held(i, FEEDBACK_FALLS_TO); }
    if (!any) return;
    loops_clear(l, now);
    for (uint32_t key = KEY_LIVE; key <= KEY_AUTOMATION; key++) if (value_at(i, key)) { change_keep(i, key, NO_PAD, value_at(i, key)); value_to(i, key, 0); }
    for (uint32_t n = 0; n < MACROS; n++) if (i->macro[n]) macro_put(i, n, 0);
    loops_settle(i, l->step, 0, 0);
    i->picked_was = i->picked;
    i->picked = LOOP_COUNT;
    says(i, SAYS_CLEARED, 0);
}

static void tap_tempo(instrument_t *i, uint32_t at_ms)
{
    if (i->tapped && at_ms - i->taps_ms[(i->tapped - 1u) & 3u] > 1500u) i->tapped = 0;
    i->taps_ms[i->tapped++ & 3u] = at_ms;
    if (i->tapped < 4u) return;
    uint32_t span = at_ms - i->taps_ms[i->tapped & 3u];
    if (i->tapped >= 252u) i->tapped = 4u + (i->tapped & 3u);
    if (span) { tempo_set(i, 3u * 60000u * 1000u / span); link_in_hand_tempo(i); }
}

SND_RARE static void speed_all(instrument_t *i, int32_t by)
{
    uint32_t now = instrument_tick(i);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        loop_t *p = &i->loops.loop[pad];
        if (!by) i->loops.coming[pad] = loop_unheld(i->loops.coming[pad]);
        if (!by) *p = loop_unheld(*p);
        if (!loop_full(p) || (by && ((int32_t)(p->origin - now) > 0 || p->speed + by > 3 || p->speed + by < -3))) continue;
        if (by) {
            uint32_t at = loop_position(p, now);
            p->before = p->origin;
            p->held = (int8_t)by;
            p->speed = (int8_t)(p->speed + by);
            p->origin = now - loop_ticks(p, at);
            if (i->loops.changes >> pad & 1u) {
                loop_t *c = &i->loops.coming[pad];
                if (loop_full(c) && (int32_t)(c->origin - now) <= 0 && c->speed + by <= 3 && c->speed + by >= -3) {
                    uint32_t cat = loop_position(c, now);
                    c->before = c->origin;
                    c->held = (int8_t)by;
                    c->speed = (int8_t)(c->speed + by);
                    c->origin = now - loop_ticks(c, cat);
                }
            }
        }
        i->loops.cursor[pad].ready = 0;
        loop_quiet(&i->loops, pad, now);
    }
    for (uint32_t n = 0; !by && n < i->loops.backs; n++) i->loops.back[n].loop = loop_unheld(i->loops.back[n].loop);
    i->half_double = (uint8_t)(by ? by + 2 : 0);
}

static int line_of_setup(const line_t *e) { return e->key < KEY_LOOPS || (of_loop(e->key) && (e->key - KEY_LOOPS) % OWN_ROOM == OWN_LEVEL); }
static int line_runs_in(const instrument_t *i, const line_t *e, uint32_t place) { return line_kept(e) && e->kept >> place & 1u && loop_full(&i->loops.loop[e->pad]) && i->loops.loop[e->pad].born == e->loop_born; }
SND_RARE static void lines_keep(instrument_t *i, uint32_t place, int keeps)
{
    for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) {
        if (e->kept & KEPT_ASIDE) continue;
        e->kept &= (uint16_t)~(1u << place);
        if (keeps && e->state == LINE_ON && line_of_setup(e)) e->kept |= (uint16_t)(1u << place);
    }
}

SND_RARE static void moment_opens(instrument_t *i)
{
    swap_keeps(i);
    i->swapped = SWAPPED_MOMENT;
    i->was.playing = (uint16_t)loops_heard_next(i);
    lines_stop_coming(i);
}

SND_RARE static void moment_turns(instrument_t *i, uint32_t place)
{
    const set_t *m = &i->moment[place];
    uint8_t sound = i->now.sound;
    uint16_t playing = i->now.playing;
    int16_t light = i->now.value[0][J_LIGHT], output = i->now.value[0][J_OUTPUT], tempo = i->now.value[0][J_TEMPO], page = i->now.value[0][J_FAMILY];
    i->now = *m;
    i->now.sound = sound;
    i->now.value[0][J_LIGHT] = light;
    i->now.value[0][J_OUTPUT] = output;
    i->now.value[0][J_TEMPO] = tempo;
    i->now.value[0][J_FAMILY] = page;
    i->now.playing = playing;
    levels_in(i);
    instrument_everything(i);
    loops_become(i, m->playing);
    act_later(i, ACT_CALLED, place);
}

SND_RARE static void moment_call(instrument_t *i, uint32_t place)
{
    moment_opens(i);
    moment_turns(i, place);
}

SND_RARE static void moment_kept(instrument_t *i, uint32_t key)
{
    briefs_settle(i);
    levels_out(i, &i->now);
    i->moment[key] = i->now;
    i->moment[key].used = 1;
    i->moment[key].playing = 0;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) i->moment[key].playing |= (uint16_t)((uint32_t)loop_sounds(&i->loops.loop[pad]) << pad);
    lines_keep(i, key, 1);
    i->moments_done |= (uint16_t)(1u << key);
    says(i, SAYS_STORED, key);
}

SND_RARE static void lines_called(instrument_t *i, uint32_t place)
{
    for (line_t *e = i->lines.line; e < i->lines.line + LINE_COUNT; e++) {
        if (e->state == LINE_ON && line_of_setup(e)) line_sleeps(e, i->swapped_step);
        if (e->state == LINE_ASLEEP && line_runs_in(i, e, place)) line_wakes(e, i->swapped_step);
    }
}

SND_RARE static void act_step(instrument_t *i)
{
    uint32_t what = i->acting, place = i->act_place;
    i->acting = ACT_NONE;
    i->hits += ACT_HITS;
    switch (what) {
    case ACT_KEEP: moment_kept(i, place); return;
    case ACT_CALL: moment_opens(i); i->called_step = i->swapped_step; says(i, SAYS_CALLED, place); act_later(i, ACT_TURN, place); return;
    case ACT_TURN: moment_turns(i, place); return;
    case ACT_CALLED: lines_called(i, place); return;
    case ACT_UNDO: undo(i); return;
    default: lines_taken_back(i); return;
    }
}

SND_RARE static void act_ends(instrument_t *i) { while (i->acting) act_step(i); }

static void act_goes_on(instrument_t *i)
{
    uint32_t waited = i->act_waits;
    if (waited == ACT_LEAVES || (waited && i->hits > ACT_BUSY_HITS)) { i->act_waits--; return; }
    act_step(i);
}

static void feedback_held(instrument_t *i, int32_t may_stay)
{
    int held = (i->controls.held >> FX & 1u) || i->echo_thrown;
    snd_rig_shared(i->rig, SND_SHARED_FEEDBACK_HELD, held);
    if (!held && i->now.value[0][J_FEEDBACK] > may_stay) value_put(i, 0, J_FEEDBACK, FEEDBACK_FALLS_TO);
}

SND_RARE static void again_begins(instrument_t *i, uint32_t length)
{
    uint32_t now = instrument_tick(i);
    if (!i->agains) return;
    if (!i->again_on || !i->again_length) {
        uint32_t last = i->again[(i->agains - 1u) % AGAIN_COUNT].tick;
        i->again_at = now - last > BAR_TICKS ? now : last;
    }
    i->again_length = length;
    i->again_on = 1;
}
static void again_ends(instrument_t *i) { i->again_on = 0; loop_quiet(&i->loops, NO_PAD, instrument_tick(i)); }

static void again_run(instrument_t *i, uint32_t from, uint32_t to)
{
    if (!i->again_on) return;
    for (uint32_t n = AGAIN_COUNT < i->agains ? AGAIN_COUNT : i->agains; n; n--) {
        recent_t r = i->again[(i->agains - n) % AGAIN_COUNT];
        uint32_t inside = r.tick - i->again_at;
        if (inside >= i->again_length) continue;
        uint32_t since = from - i->again_at, turn = since / i->again_length, at = i->again_at + turn * i->again_length + inside;
        if ((int32_t)(at - from) < 0) { at += i->again_length; turn++; }
        if (!turn || (int32_t)(at - to) >= 0) continue;
        uint32_t q = LATER_COUNT;
        if (r.part != DRUM_PART) for (q = 0; q < LATER_COUNT && i->later[q].waits; q++) ;
        if (r.part != DRUM_PART && q == LATER_COUNT) continue;
        uint32_t source = r.source;
        for (uint32_t pad = 0; source < SND_LOOPS && pad < LOOP_COUNT; pad++) if (!(i->rig->shapes.used >> pad & 1u)) source = SND_LOOPS + pad;
        if (source < SND_LOOPS) source = SND_LOOPS;
        strike(i, at, r.part, r.note, 0, source);
        strike(i, at, r.part, r.note, r.velocity, source);
        if (q < LATER_COUNT) i->later[q] = (later_t){at + i->again_length / 2u, r.part, r.note, 0, 2, (uint8_t)source};
    }
}

static void fx_choice(instrument_t *i, uint32_t key, int on)
{
    static const uint16_t LENGTHS[LOW_KEYS] = {[LOW_CS] = 960, [LOW_DS] = 480, [LOW_FS] = 240, [LOW_GS] = 120, [LOW_AS] = 60};
    if (LENGTHS[key]) {
        if (on) again_begins(i, LENGTHS[key]);
        else if (i->again_length == LENGTHS[key]) again_ends(i);
        return;
    }
    switch (key) {
    case LOW_C: snd_rig_throw(i->rig, SND_THROW_REVERB, i->now.sound, on); return;
    case LOW_D: i->echo_thrown = on != 0; snd_rig_throw(i->rig, SND_THROW_DELAY, i->now.sound, on); feedback_held(i, FEEDBACK_RUNS_AWAY); return;
    case LOW_E: snd_rig_throw(i->rig, SND_THROW_FREEZE, i->now.sound, on); return;
    case LOW_F: snd_rig_shared(i->rig, SND_SHARED_LOW_CUT, on); return;
    case LOW_G: snd_rig_shared(i->rig, SND_SHARED_SWEEP, on); return;
    case LOW_A: snd_rig_shared(i->rig, SND_SHARED_CHOP, on); return;
    default: snd_rig_shared(i->rig, SND_SHARED_TAPE_STOP, on); return;
    }
}

static void globe_choice(instrument_t *i, uint32_t key, int on)
{
    switch (key) {
    case LOW_C: if (on) { i->top_at = next_grid(i, TICKS_A_BEAT); i->tops = 1; } return;
    case LOW_CS: if (on) i->loops.any_beat ^= 1u; return;
    case LOW_D: if (on) { i->cut_since = i->ms | 1u; loop_quiet(&i->loops, NO_PAD, instrument_tick(i)); for (uint32_t s = 0; s < SND_KINDS; s++) snd_part_all_off(&i->rig->part[s]); } else i->cut_since = 0; return;
    case LOW_DS: if (on) i->route.drums_low ^= 1u; return;
    case LOW_E: case LOW_F: if (on && !i->half_double) speed_all(i, key == LOW_E ? -1 : 1); else if (!on && i->half_double == (key == LOW_E ? 1u : 3u)) speed_all(i, 0); return;
    case LOW_FS:
        if (!on) return;
        if (i->resample_take && i->loops.take + 1u != i->resample_take) i->resample = i->resample_take = 0;
        i->resample ^= 1u;
        i->resample_take = i->resample && i->loops.take != NO_PAD ? (uint8_t)(i->loops.take + 1u) : 0u;
        says(i, i->resample ? SAYS_RESAMPLE : SAYS_PLAIN_TAKE, NOBODY);
        return;
    case LOW_G: i->live = on != 0; i->loops.moved = 0; return;
    case LOW_A: if (on) bring_asks(i, 1u + job_place(J_SET, i->now.value[0][J_SET])); return;
    case LOW_B: return;
    case LOW_GS: case LOW_AS: if (on) i->inputs_fx ^= key == LOW_GS ? 1u : 2u; return;
    case RESET: if (on) clear_all(i); return;
    default: if (on) says(i, SAYS_NOT_THERE, NOBODY); return;
    }
}

SND_RARE static void choice(instrument_t *i, uint32_t hold, uint32_t key, int on)
{
    static const uint8_t MOVES_TO[LOW_KEYS] = {[LOW_C] = SND_MOVES_OPEN, [LOW_D] = SND_MOVES_SHAPE, [LOW_E] = SND_MOVES_PITCH, [LOW_F] = SND_MOVES_LEVEL, [LOW_G] = SND_MOVES_PAN, [LOW_A] = SND_MOVES_BITE, [LOW_B] = SND_MOVES_WIDTH};
    static const uint8_t WAVE_AT[LOW_KEYS] = {[LOW_CS] = 1, [LOW_DS] = 2, [LOW_FS] = 3, [LOW_GS] = 4, [LOW_AS] = 5};
    if (on) i->chosen = (uint8_t)key;
    if (mc_choice(i, hold, key, on)) return;
    switch (hold) {
    case FX: fx_choice(i, key, on); return;
    case GLOBE: globe_choice(i, key, on); return;
    case SCALE: if (on) { i->now.root = (uint8_t)key; i->now.scales = 1; } return;
    case CHORD: if (on) { i->now.chord[i->now.sound] = (uint8_t)key; i->now.chords |= (uint8_t)(1u << i->now.sound); } return;
    case PARA:
        if (!on) return;
        if (WAVE_AT[key]) i->now.wave[i->now.sound] = WAVE_OF[WAVE_AT[key] - 1u];
        else i->now.moves[i->now.sound] = MOVES_TO[key];
        if (WAVE_AT[key]) snd_part_wave(&i->rig->part[i->now.sound], i->now.wave[i->now.sound]);
        else snd_part_moves(&i->rig->part[i->now.sound], i->now.moves[i->now.sound]);
        return;
    case PATCH:
        if (key == LOW_AS) {
            uint32_t before = on ? struck_together(i) : 0u;
            i->takes_note = on != 0;
            if (before) { i->next_sung = (uint8_t)(i->now.sound + 1u); i->next_note = i->recent[(i->recents - before) % RECENT_COUNT].note; }
            return;
        }
        if (key == LOW_B) { if (on) phrase_opens(i); else phrase_closes(i); return; }
        if (on) act_asked(i, i->moment[key].used ? ACT_CALL : ACT_KEEP, key);
        else if (i->acting) act_ends(i);
        if (!on) i->moments_done &= (uint16_t)~(1u << key);
        return;
    default: return;
    }
}

static int settled(const instrument_t *i, uint32_t hold)
{
    uint32_t pressed = i->controls.since[hold], calm = hold == FX ? STRUCK_MS : DRUMMING_MS, waits = hold == FX ? STRUCK_WAIT_MS : HOLD_MS;
    int drums = (int32_t)(pressed - i->struck_ms) < (int32_t)calm || (i->repeat.on && i->repeat.down);
    return !drums || i->ms - pressed >= waits || (i->controls.used >> hold & 1u);
}

static int chooses(const instrument_t *i, uint32_t hold)
{
    static const uint32_t ANY = 1u << FX | 1u << PATCH | 1u << PARA | 1u << SCALE | 1u << CHORD | 1u << GLOBE;
    return hold != NO_HOLD && ANY >> hold & 1u && settled(i, hold);
}

static uint32_t strum_ticks(const instrument_t *i) { return (uint32_t)((float)i->now.value[i->now.sound][J_STRUM] * (0.12f / (float)VALUE_TOP) / beat_seconds(i) * (float)TICKS_A_BEAT); }

static void sound_pressed(instrument_t *i, uint32_t key, went_t w, uint32_t velocity)
{
    uint32_t now = instrument_tick(i), far = w.goes == GOES_FAR_KEYS, sound = far ? i->now.sound : w.sound, part = far ? (uint32_t)FAR_KEYS_PART : sound, count = 1;
    key_t37 *k = &i->key[key];
    uint8_t notes[CHORD_NOTES] = {w.note};
    if (!far && sound == SOUND_BASS && notes[0] >= BASS_LOWER) notes[0] = (uint8_t)(notes[0] - BASS_LOWER);
    if (i->now.scales) notes[0] = (uint8_t)scale_fit(job_place(J_SCALE_KIND, i->now.value[0][J_SCALE_KIND]), i->now.root, notes[0]);
    if (i->takes_note && !far) i->next_note = notes[0];
    if (!far && i->phrase.count && i->phrase.sound == sound) {
        *k = (key_t37){.sound = (uint8_t)sound, .goes = w.goes};
        phrase_begins(&i->phrase, i->phrases, key, (int32_t)notes[0] - i->phrase.note[0].note, velocity, now, phrase_plays, i);
        return;
    }
    if (i->now.chords >> sound & 1u) {
        uint32_t root = notes[0];
        count = chord_notes(i->now.chord[sound], job_place(J_INVERSION, i->now.value[sound][J_INVERSION]), job_place(J_CHORD_SPREAD, i->now.value[sound][J_CHORD_SPREAD]), root, notes);
    }
    *k = (key_t37){.count = (uint8_t)count, .sound = (uint8_t)sound, .goes = w.goes};
    memcpy(k->note, notes, sizeof notes);
    if (i->arp[sound].on && (i->arps_far >> sound & 1u) != far) {
        i->last_struck_part = (uint8_t)sound;
        arp_clear(&i->arp[sound], now, arp_strikes, i);
        i->arps_far ^= (uint8_t)(1u << sound);
    }
    uint32_t every = strum_ticks(i) / (count > 1u ? count - 1u : 1u);
    for (uint32_t n = 0; n < count; n++) {
        if (i->arp[sound].on) { arp_press(&i->arp[sound], notes[n], velocity); continue; }
        uint32_t q = LATER_COUNT;
        if (n && every) for (q = 0; q < LATER_COUNT && i->later[q].waits; q++) ;
        if (q < LATER_COUNT) i->later[q] = (later_t){now + n * every, (uint8_t)part, notes[n], (uint8_t)velocity, 1, SND_LIVE};
        else {
            if (!far) i->sustained[sound][notes[n] / 32u] &= ~(1u << notes[n] % 32u);
            i->nth = every ? 0u : (uint8_t)n;
            played(i, now, part, notes[n], velocity);
            i->nth = 0;
        }
    }
}

static void sustain_ends(instrument_t *i, uint32_t now)
{
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) for (uint32_t w = 0; w < 4u; w++) while (i->sustained[s][w]) {
        uint32_t bit = (uint32_t)__builtin_ctz(i->sustained[s][w]);
        i->sustained[s][w] &= ~(1u << bit);
        played(i, now, s, w * 32u + bit, 0);
    }
}

static void later_run(instrument_t *i, uint32_t to)
{
    for (uint32_t q = 0; q < LATER_COUNT; q++) {
        later_t *l = &i->later[q];
        if (!l->waits || (int32_t)(l->tick - to) >= 0) continue;
        uint32_t kind = l->waits;
        l->waits = 0;
        if (kind == 2u) strike(i, l->tick, l->part, l->note, 0, l->source);
        else played(i, l->tick, l->part, l->note, l->velocity);
    }
}

static int fingers(const instrument_t *i)
{
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) if (i->arp[s].count) return 1;
    return repeat_playing(&i->repeat) != 0;
}

SND_RARE static void rate_choice(instrument_t *i, uint32_t place)
{
    controls_touch(&i->controls, NOTE_REPEAT);
    own_set(i, NOTE_REPEAT, K3, place_value(J_REPEAT_RATE, place));
    i->now.repeats = 1;
    repeat_set(i);
}

static void instrument_key(instrument_t *i, uint32_t key, uint32_t velocity)
{
    uint32_t now = instrument_tick(i), hold = controls_hold(&i->controls);
    if (key >= KEY_COUNT) return;
    if (i->acting && hold != NO_HOLD) act_ends(i);
    i->slips = 0;
    touched(i);
    if (velocity) i->macro_last = 0;
    uint32_t chosen = key == RESET_KEY ? (uint32_t)RESET : key;
    if (chosen < CHOICES && (chosen == key) == (key < LOW_KEYS) && (i->choices >> chosen & 1u) && !velocity) {
        choice(i, i->key[key].sound, chosen, 0);
        i->choices &= (uint16_t)~(1u << chosen);
        return;
    }
    if (velocity && (key < LOW_KEYS ? chooses(i, hold) : key == RESET_KEY && hold == GLOBE)) {
        controls_touch(&i->controls, hold);
        i->choices |= (uint16_t)(1u << chosen);
        i->choice_ms[chosen] = i->ms ? i->ms : 1u;
        i->key[key] = (key_t37){.sound = (uint8_t)hold};
        choice(i, hold, chosen, 1);
        return;
    }
    if (velocity && hold == NOTE_REPEAT && key - FIRST_RATE_KEY < RATE_KEYS) { rate_choice(i, RATE_OF_KEY[key - FIRST_RATE_KEY]); return; }
    if (velocity) {
        went_t w = route_press(&i->route, key);
        if (w.goes == GOES_NOWHERE) return;
        if (i->live && w.goes == GOES_SOUND) { i->key[key] = (key_t37){0}; i->loops.moved = (int8_t)((int32_t)w.note - KEY_BASE - LOW_KEYS); i->revision++; return; }
        if (i->takes_note && w.goes == GOES_SOUND) i->next_sung = (uint8_t)(w.sound + 1u);
        if (i->next_sung && !i->takes_note && w.goes == GOES_DRUM && w.note < KIT_DRUMS) {
            swap_keep(i);
            sung_ends(i, w.note);
            i->now.sung[w.note] = i->next_sung;
            i->now.sung_note[w.note] = i->next_note;
            i->next_sung = 0;
            says(i, SAYS_DRUM, i->now.sung[w.note] - 1u);
        }
        if (hold == FADER_BANK && key < LOW_KEYS && w.goes != GOES_FAR_DRUMS && settled(i, hold)) { i->picked_drum = (uint8_t)key; i->picked_loop = NOBODY; controls_touch(&i->controls, hold); }
        if (hold == BACK && w.goes == GOES_DRUM) {
            if (i->now.sung[w.note] || drum_away(i, w.note, 0, CONTROL_COUNT) || (is_kick(&i->now, w.note) && drum_away(i, SND_KICK, RUMBLE_KNOB, RUMBLE_KNOB + 1u))) swap_keep(i);
            i->now.sung[w.note] = i->now.sung_note[w.note] = 0;
            for (uint32_t c = 0; c < CONTROL_COUNT; c++) { uint32_t d = c == RUMBLE_KNOB && is_kick(&i->now, w.note) ? (uint32_t)SND_KICK : w.note; i->now.drum[d][c] = (int16_t)drum_base(&i->now, d, c); rig_drum(i->rig, &i->now, d, c); }
            controls_touch(&i->controls, hold);
        }
        if (hold == SEQ) {
            controls_touch(&i->controls, hold);
            i->out_mask = 0;
            if (i->loops.take == NO_PAD && i->picked < LOOP_COUNT) (void)loops_overdub(&i->loops, i->picked);
            i->waiting_pads = 0;
        }
        if (w.goes == GOES_DRUM ? i->now.repeats : w.goes == GOES_SOUND && i->arp[w.sound].on) {
            if (!i->beat.follows && !plays(i) && !fingers(i) && (i->loops.take == NO_PAD || i->loops.loop[i->loops.take].state == LOOP_WAITING)) loops_top_moves(&i->loops, now);
            i->tempo_set = 1;
        }
        if (w.goes != GOES_FAR_KEYS && w.goes != GOES_FAR_DRUMS) take_begins(i, now);
        if (key < LOW_KEYS && i->route.drums_low) { i->struck_was = i->struck_ms; i->struck_ms = i->ms; i->struck_key = (uint8_t)key; i->struck_hard = (uint8_t)velocity; }
        if (w.goes == GOES_FAR_DRUMS) {
            if (hold == BACK) controls_touch(&i->controls, hold);
            if (i->now.repeats) { i->repeats_far |= (uint16_t)(1u << key); repeat_press(&i->repeat, key, velocity); } else mc_strikes(i, FAR_DRUM_PART, key, velocity);
            return;
        }
        if (w.goes == GOES_DRUM && w.note < KIT_DRUMS) { i->drum_held = w.note; i->drum_held_ms = i->ms; }
        if (w.goes == GOES_DRUM) i->repeats_far &= (uint16_t)~(1u << w.note);
        if (w.goes == GOES_DRUM) { if (i->now.repeats) repeat_press(&i->repeat, w.note, velocity); else played(i, now, DRUM_PART, w.note, velocity); }
        else if (w.goes == GOES_KO) played(i, now, KO_PART, w.note, velocity);
        else if (w.goes == GOES_SOUND || w.goes == GOES_FAR_KEYS) sound_pressed(i, key, w, velocity);
        return;
    }
    went_t w = route_release(&i->route, key);
    if (w.goes == GOES_DRUM && w.note == i->drum_held) i->drum_held = NOBODY;
    if (w.goes == GOES_DRUM) { repeat_release(&i->repeat, w.note); if (!i->now.repeats) played(i, now, DRUM_PART, w.note, 0); }
    else if (w.goes == GOES_FAR_DRUMS) { repeat_release(&i->repeat, key); mc_strikes(i, FAR_DRUM_PART, key, 0); }
    else if (w.goes == GOES_KO) played(i, now, KO_PART, w.note, 0);
    else if (w.goes == GOES_SOUND || w.goes == GOES_FAR_KEYS) {
        key_t37 *k = &i->key[key];
        uint32_t part = w.goes == GOES_SOUND ? k->sound : (uint32_t)FAR_KEYS_PART;
        for (uint32_t n = 0; n < k->count; n++) {
            if (i->arp[k->sound].on) arp_release(&i->arp[k->sound], k->note[n]);
            for (uint32_t q = 0; q < LATER_COUNT; q++) if (i->later[q].waits == 1u && i->later[q].part == part && i->later[q].note == k->note[n]) i->later[q].waits = 0;
            if (part < SOUND_DRUMS && i->sustain && !i->arp[part].on) { i->sustained[part][k->note[n] / 32u] |= 1u << k->note[n] % 32u; continue; }
            played(i, now, part, k->note[n], 0);
        }
        k->count = 0;
        for (uint32_t y = 0; y < PHRASE_PLAYERS; y++) if (i->phrases[y].on && i->phrases[y].key == key) phrase_lets_go(&i->phrase, &i->phrases[y], now, phrase_plays, i);
    }
}

enum { PATCHES_KITS = FAMILIES, PATCHES_MINE };
static const snd_sound_t *patch_sound_at(uint32_t kind, uint32_t family, uint32_t place) { return SOUND_AT(kind, family, place); }
static uint32_t patch_kit_at(uint32_t family, uint32_t place) { return KIT_AT(family, place); }
static uint32_t patch_mine(const instrument_t *i)
{
    uint32_t mine = 0;
    for (uint32_t p = 1; p <= PLACE_LAST; p++) mine |= (uint32_t)(i->places.place[p].holds == HOLDS_SOUND || i->places.place[p].holds == HOLDS_KIT) << (p - 1u);
    return mine;
}
SND_RARE static uint32_t families_filled(void)
{
    uint32_t filled = 0;
    for (uint32_t n = 0; n < FAMILIES * SND_KINDS * SND_FAMILY_PLACES; n++) {
        uint32_t family = n / (SND_KINDS * SND_FAMILY_PLACES);
        if (patch_sound_at(n / SND_FAMILY_PLACES % SND_KINDS, family, n % SND_FAMILY_PLACES)) filled |= 1u << family;
    }
    return filled;
}
static uint32_t patch_there(const instrument_t *i) { return i->families | 1u << PATCHES_KITS | (uint32_t)(patch_mine(i) && !(mc_there(i) && mc_side(i))) << PATCHES_MINE; }
static uint32_t patch_pages(const instrument_t *i) { return (uint32_t)__builtin_popcount(patch_there(i)); }
static uint32_t patch_page(const instrument_t *i)
{
    uint32_t page = job_place(J_FAMILY, i->now.value[0][J_FAMILY]), there = patch_there(i);
    if (page > PATCHES_KITS && !(there >> page & 1u)) return PATCHES_KITS;
    while (!(there >> page & 1u)) page++;
    return page;
}
static int32_t patch_page_from(const instrument_t *i, int32_t clicks, int32_t way)
{
    int32_t at = (int32_t)patch_page(i);
    uint32_t there = patch_there(i);
    for (int32_t next = at + way; clicks && next >= 0 && next <= PATCHES_MINE; next += way) if (there >> next & 1u) { at = next; clicks--; }
    return at;
}

static void choice_keeps(instrument_t *i)
{
    if (i->tries && i->swapped == SWAPPED_CHOICE && i->swapped_step == i->loops.step) { briefs_settle(i); return; }
    swap_keep(i);
    i->swapped = SWAPPED_CHOICE;
    if (!(i->controls.held >> PATCH & 1u)) return;
    i->was.sound = i->hand_was;
    i->tries = 1;
}

SND_RARE static void patch_pad(instrument_t *i, uint32_t pad)
{
    uint32_t page = patch_page(i), kit = page == PATCHES_KITS ? patch_kit_at(pad / 4u, pad % 4u) : (uint32_t)SND_KITS, kind = pad / 4u;
    const snd_sound_t *at = page < PATCHES_KITS ? patch_sound_at(kind, page, pad % 4u) : 0;
    if (mc_there(i) && mc_side(i)) { mc_chooses(i, at ? 0u : 1u, at ? at->number : kit < SND_KITS ? SND_KIT_NUMBER[kit] : 0u); return; }
    if (page == PATCHES_MINE) { if (patch_mine(i) >> pad & 1u) bring_asks(i, pad + 1u); return; }
    uint32_t has = (uint32_t)(at ? i->now.value[kind][J_SOUND] : i->now.value[0][J_KIT]), of = at ? at->number : kit < SND_KITS ? SND_KIT_NUMBER[kit] : 0u;
    if (of && snd_base_of(has) == of) {
        uint32_t version = snd_version_of(has), sound = at ? kind : (uint32_t)SOUND_DRUMS;
        if (at && i->now.sound != kind) { i->now.sound = i->route.sound = (uint8_t)kind; return; }
        do version = (version + 1u) % SND_VERSIONS; while (!at && version && snd_kit_numbered(snd_version_to(has, version)) >= SND_KITS);
        if (version == snd_version_of(has)) return;
        choice_keeps(i);
        version_goes(i, sound, version);
        return;
    }
    if (kit < SND_KITS && i->now.value[0][J_KIT] != (int16_t)SND_KIT_NUMBER[kit]) {
        choice_keeps(i);
        set_kit_to(&i->now, SND_KIT_NUMBER[kit]);
        kit_is_new(i);
    }
    if (!at) return;
    if (i->now.value[kind][J_SOUND] != (int16_t)at->number) {
        choice_keeps(i);
        i->now.value[kind][J_SOUND] = (int16_t)at->number;
        sound_is_new(i, kind);
    }
    i->now.sound = i->route.sound = (uint8_t)kind;
}

static void instrument_pad(instrument_t *i, uint32_t pad, uint32_t velocity)
{
    if (i->acting) act_ends(i);
    loops_t *l = &i->loops;
    uint32_t hold = controls_hold(&i->controls), now = instrument_tick(i), bit = 1u << pad;
    if (pad >= PAD_COUNT) return;
    touched(i);
    if (velocity) i->macro_last = 0;
    if (velocity && hold == PATCH) {
        i->pads |= (uint16_t)bit;
        i->pads_took |= (uint16_t)bit;
        i->pads_chose |= (uint16_t)bit;
        controls_touch(&i->controls, hold);
        patch_pad(i, pad);
        return;
    }
    if (!velocity && i->pads_chose & bit) { i->pads &= (uint16_t)~bit; i->pads_took &= (uint16_t)~bit; i->pads_chose &= (uint16_t)~bit; return; }
    if (mc_pad(i, pad, velocity)) return;
    if (!velocity) { i->pads &= (uint16_t)~bit; i->pads_took &= (uint16_t)~bit; return; }
    if (i->pads & bit) return;
    i->pads |= (uint16_t)bit;
    i->pad_ms[pad] = i->ms;
    i->pads_took |= (uint16_t)bit;
    if (hold == FADER_BANK) {
        controls_touch(&i->controls, hold);
        if (loop_full(&l->loop[pad])) { i->picked_loop = i->picked = (uint8_t)pad; i->picked_drum = NOBODY; }
        return;
    }
    if (hold == SEQ) {
        controls_touch(&i->controls, hold);
        if (l->take != NO_PAD) return;
        if (l->loop[pad].state == LOOP_EMPTY) { just_played(i, pad); i->waiting_pads = 0; }
        else { i->picked = (uint8_t)pad; i->waiting_pads = (uint16_t)bit; }
        return;
    }
    if (hold == BACK) {
        controls_touch(&i->controls, hold);
        if (pad_undo(i, pad)) says(i, SAYS_BACK, pad);
        return;
    }
    controls_touch(&i->controls, hold);
    if (l->take == pad) { (void)take_ends(i); i->picked = (uint8_t)pad; return; }
    if (l->loop[pad].state == LOOP_EMPTY) { if (l->take != NO_PAD) (void)take_ends(i); take_opens(i, pad); return; }
    i->pads_took &= (uint16_t)~bit;
    i->picked = (uint8_t)pad;
    loop_mute(l, pad, now);
}

static int sound_away(instrument_t *i)
{
    uint32_t s = i->now.sound;
    for (uint32_t j = J_REVERB; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND && j != J_SOUND && value_away(i, s, j)) return 1;
    return inside_chosen(&i->now, s);
}

SND_RARE static void arp_twice(instrument_t *i)
{
    i->now.arps |= (uint8_t)(1u << i->now.sound);
    i->now.value[i->now.sound][J_ARP_LATCH] = VALUE_TOP;
    arps_set(i, i->now.sound);
    says(i, SAYS_ARP_LATCHED, NOBODY);
}
SND_RARE static void repeat_twice(instrument_t *i)
{
    i->now.repeats = 1;
    i->now.value[0][J_REPEAT_LATCH] = VALUE_TOP;
    repeat_set(i);
    says(i, SAYS_REPEAT_LATCHED, NOBODY);
}
SND_RARE static void scale_twice(instrument_t *i)
{
    i->now.scales = 1;
    value_put(i, 0, J_SCALE_KIND, place_value(J_SCALE_KIND, (job_place(J_SCALE_KIND, i->now.value[0][J_SCALE_KIND]) + 1u) % SCALES));
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) instrument_apply(i, s, J_PITCH);
    says(i, SAYS_SCALE, NOBODY);
}

SND_RARE static int tapped_twice(instrument_t *i, uint32_t button)
{
    static const struct { uint8_t button; void (*does)(instrument_t *i); } TWICE[] = {{ARP, arp_twice}, {NOTE_REPEAT, repeat_twice}, {SCALE, scale_twice}};
    if (i->tapped_once.button != button || i->ms - i->tapped_once.at_ms > TWICE_MS) return 0;
    i->tapped_once.button = NOBODY;
    for (uint32_t n = 0; n < sizeof TWICE / sizeof TWICE[0]; n++) if (TWICE[n].button == button) { TWICE[n].does(i); return 1; }
    return 0;
}

SND_RARE static void inside_back(instrument_t *i)
{
    uint32_t s = i->now.sound;
    int chosen = inside_chosen(&i->now, s);
    if (chosen || jobs_away(i, INSIDE, sizeof INSIDE, 0)) swap_keep(i);
    jobs_back(i, INSIDE, sizeof INSIDE, 0);
    if (!chosen) return;
    i->now.moves[s] = SND_MOVED;
    i->now.wave[s] = SND_WAVES;
    i->anew |= (uint8_t)(1u << s);
}

SND_RARE static void own_hold(void *self, uint32_t button, int on)
{
    instrument_t *i = self;
    uint32_t under = i->controls.depth > 1u ? i->controls.order[i->controls.depth - 2u] : NO_HOLD, now = instrument_tick(i);
    if (on) i->chosen = NOBODY;
    if (button == BACK && !on) mc_back_released(i);
    if (on && under == BACK) {
        switch (button) {
        case PATCH: if (sound_away(i)) swap_keep(i); for (uint32_t j = J_REVERB; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND && j != J_SOUND) value_back(i, i->now.sound, j); set_inside(&i->now, i->now.sound); instrument_everything(i); break;
        case PARA: inside_back(i); break;
        case FX: effects_clean(i); break;
        case KNOB_BANK: if (!i->macro_took) drop(i); break;
        case SEQ: lines_stop_coming(i); swap_keep(i); lines_leave(i, i->swapped_step, KEY_LIVE); break;
        case OCTAVE_DOWN: case OCTAVE_UP: i->route.octave = 0; break;
        case GLOBE: if (i->beat.bpm != 120000) swap_keep(i); tempo_set(i, 120000); link_in_hand_tempo(i); break;
        default: break;
        }
        return;
    }
    if (!on) briefs_go(i, button);
    if (on && under == NO_HOLD && tapped_twice(i, button)) i->controls.used |= 1u << button;
    if (button == FX) feedback_held(i, FEEDBACK_RUNS_AWAY);
    if (button == FADER_BANK && on) { i->picked_drum = i->picked_loop = NOBODY; i->picked_far = 0; }
    if (button == SEQ && !on) {
        if (i->loops.take != NO_PAD && loop_full(&i->loops.loop[i->loops.take])) loops_overdub_end(&i->loops, now);
        if (i->waiting_pads) loop_mute_at(&i->loops, (uint32_t)__builtin_ctz(i->waiting_pads), next_grid(i, BAR_TICKS));
        i->waiting_pads = 0;
    }
}

SND_RARE static int mc_shapes(instrument_t *i);
static void own_tap(void *self, uint32_t button)
{
    instrument_t *i = self;
    uint32_t sound = i->now.sound, now = instrument_tick(i);
    i->tapped_once.button = (uint8_t)button;
    i->tapped_once.at_ms = i->controls.since[button];
    switch (button) {
    case BACK: if (i->macro_last || !mc_undo(i)) act_asked(i, ACT_UNDO, 0); i->macro_last = 0; return;
    case OCTAVE_DOWN: route_octave(&i->route, -1); return;
    case OCTAVE_UP: route_octave(&i->route, 1); return;
    case PATCH: i->now.sound = i->route.sound = (uint8_t)((sound + 1u) % SOUND_DRUMS); return;
    case PARA: if (i->automation) { i->station = 1; i->automation = 0; live_shapes(i); } else i->station ^= 1u; return;
    case FADER_BANK:
        if (mc_shapes(i)) return;
        i->automation ^= 1u; live_shapes(i); says(i, SAYS_AUTOMATION, i->automation); return;
    case ARP: i->now.arps ^= (uint8_t)(1u << sound); if (!(i->now.arps >> sound & 1u)) i->now.value[sound][J_ARP_LATCH] = 0; arps_set(i, sound); if (plays(i)) i->tempo_set = 1; else if (i->now.arps && !i->beat.follows) loops_top_moves(&i->loops, now); return;
    case NOTE_REPEAT: i->now.repeats ^= 1u; if (!i->now.repeats) { i->repeat.latched = 0; i->now.value[0][J_REPEAT_LATCH] = 0; } repeat_set(i); return;
    case SCALE: i->now.scales ^= 1u; instrument_apply(i, 0, J_PITCH); for (uint32_t s = 1; s < SOUND_DRUMS; s++) instrument_apply(i, s, J_PITCH); return;
    case CHORD: i->now.chords ^= (uint8_t)(1u << sound); return;
    case FX: effects_clean(i); says(i, SAYS_CLEAN, 0); return;
    case GLOBE: tap_tempo(i, i->controls.since[GLOBE]); return;
    case KNOB_BANK: {
        uint32_t next = next_grid(i, TICKS_A_BEAT);
        if (plays(i) && next - now <= TICKS_A_STEP / 4u) { i->drop_at = next; i->drops = 1; } else drop(i);
        return;
    }
    case SEQ: {
        uint32_t sounds = 0, bar = next_grid(i, BAR_TICKS);
        for (uint32_t p = 0; p < LOOP_COUNT; p++) sounds |= (uint32_t)loop_sounds(&i->loops.loop[p]) << p;
        uint32_t turn = sounds ? sounds : i->out_mask;
        if (sounds) i->out_mask = (uint16_t)sounds;
        for (uint32_t p = 0; p < LOOP_COUNT; p++) if (turn >> p & 1u) loop_mute_at(&i->loops, p, bar);
        return;
    }
    default: return;
    }
}

#include "seen.h"
#include "linked.h"
#include "macros.h"
#include "followed.h"
#include "store.h"

SND_RARE static void key_with_button(instrument_t *i, uint32_t button)
{
    uint32_t key = i->struck_key;
    if (controls_hold(&i->controls) != button || i->drum_held != key || i->ms - i->struck_ms > TOGETHER_MS || i->struck_ms - i->struck_was < DRUMMING_MS) return;
    if (button == FADER_BANK) { i->picked_drum = (uint8_t)key; i->picked_loop = NOBODY; controls_touch(&i->controls, button); return; }
    i->struck_ms = i->struck_was;
    if (!chooses(i, button)) return;
    if (i->recents && i->recent[(i->recents - 1u) % RECENT_COUNT].part == DRUM_PART && i->recent[(i->recents - 1u) % RECENT_COUNT].note == key) i->recents--;
    loops_unstrike(&i->loops, DRUM_PART, key, first_take(i));
    instrument_key(i, key, 0);
    instrument_key(i, key, i->struck_hard);
}

SND_RARE static void instrument_button(instrument_t *i, uint32_t button, int down)
{
    if (i->acting) act_ends(i);
    if (button >= BUTTON_COUNT) return;
    i->hits += ACT_HITS;
    if (!down) {
        i->let_ms = i->ms;
        if (i->slips == button + 1u && i->ms - i->slip_ms < TAP_SLIPS_MS) i->controls.used &= ~(1u << button);
        i->slips = 0;
        for (uint32_t knob = 0; knob < CONTROL_KNOBS; knob++) if (i->knob_hold[knob] == button && i->ms - i->knob_from[knob] < RELEASE_SEEN_MS) i->knob_hold[knob] = NO_HOLD;
    }
    touched(i);
    if (down && button != BACK) i->macro_last = 0;
    if (store_button(i, button, down)) return;
    if ((button == PLAY || button == REC) && mc_transport(i, button, down)) return;
    if (button == PLAY) {
        if (!down) return;
        if (controls_hold(&i->controls) == BACK) {
            controls_touch(&i->controls, BACK);
            everything_quiet(i, instrument_tick(i));
            for (uint32_t s = 0; s < SND_KINDS; s++) snd_part_all_off(&i->rig->part[s]);
            for (uint32_t key = 0; key < KEY_COUNT; key++) if (i->route.went[key].goes == GOES_KO) ko_note(i, instrument_tick(i), i->route.went[key].note, 0);
            ko_byte(i, instrument_tick(i), 0xB0);
            ko_byte(i, instrument_tick(i), 123);
            ko_byte(i, instrument_tick(i), 0);
            return;
        }
        play_pressed(i);
        return;
    }
    if (button == REC) { if (down) rec_pressed(i); return; }
    if (button == OUT) {
        if (down) { i->button_ms[OUT] = i->ms; route_out(&i->route, !i->route.out); }
        else if (i->ms - i->button_ms[OUT] >= HOLD_MS) route_out(&i->route, !i->route.out);
        return;
    }
    if (button == BT) {
        if (down && !mc_there(i)) says(i, SAYS_ALONE, 0);
        if (!mc_there(i)) return;
        if (down) { i->button_ms[BT] = i->ms; mc_goes_to(i, !i->controls.side); }
        else if (i->ms - i->button_ms[BT] >= HOLD_MS) mc_goes_to(i, !i->controls.side);
        return;
    }
    if (button == PATCH) { i->tries = 0; i->hand_was = i->now.sound; }
    if (down) macro_pressed(i, button);
    controls_button(&i->controls, button, down, i->ms);
    if (i->macro_took) i->controls.used |= 1u << KNOB_BANK;
    if (!down) macro_let_go(i, button);
    mc_banks(i);
    if (down) key_with_button(i, button);
}

static int32_t clicks_of(instrument_t *i, uint32_t knob, uint32_t job, int32_t by)
{
    int32_t size = by < 0 ? -by : by, edges = (size + TURN_FAST - 1) / TURN_FAST;
    int8_t heading = by < 0 ? -1 : 1;
    if (i->clicks.knob != knob || i->clicks.job != job || i->clicks.heading != heading || i->ms - i->clicks.at_ms >= CLICK_REST_MS) i->clicks.edges = 0;
    i->clicks.knob = (uint8_t)knob;
    i->clicks.job = (uint8_t)job;
    i->clicks.heading = heading;
    i->clicks.at_ms = i->ms;
    i->clicks.edges = (int16_t)(i->clicks.edges + edges);
    int32_t a_place = job == J_FAMILY ? FAMILY_EDGES : CLICK_EDGES, clicks = (i->clicks.edges + 1) / a_place;
    if (clicks <= 0) return 0;
    i->clicks.edges = (int16_t)(i->clicks.edges - clicks * a_place);
    return clicks;
}

SND_RARE static int turn_places(instrument_t *i, uint32_t hold, uint32_t knob, int32_t by)
{
    if (hold == BACK) return 0;
    what_t w = what_at(i, hold, knob);
    if ((w.kind != WHAT_VALUE && w.kind != WHAT_LOOP && w.kind != WHAT_PADS) || !JOB[w.job].places || w.job == J_TEMPO) return 0;
    uint32_t of = w.kind == WHAT_PADS ? w.drum : i->picked;
    if (w.job == J_START && (of >= LOOP_COUNT || !loop_full(&i->loops.loop[of]))) return 0;
    int32_t clicks = clicks_of(i, knob, w.job, by), size = by < 0 ? -by : by, fast = size / ((size + TURN_FAST - 1) / TURN_FAST), places = w.job == J_START ? (int32_t)start_steps(&i->loops.loop[of]) : (int32_t)JOB[w.job].places;
    controls_touch(&i->controls, hold);
    if (!clicks) return 1;
    if (places >= MANY_PLACES && fast > TURN_SLOW) clicks *= 1 + (fast - TURN_SLOW) * (PLACES_A_CLICK - 1) / (TURN_FAST - TURN_SLOW);
    int32_t to = (int32_t)job_place(w.job, own_get(i, hold, knob)), way = by < 0 ? -1 : 1;
    if (w.job == J_FAMILY) to = patch_page_from(i, clicks, way);
    else if (w.kind != WHAT_VALUE || w.job != J_PITCH || w.sound >= SOUND_DRUMS || !i->now.scales) to += way * clicks;
    else while (clicks-- && to + way >= 0 && to + way < places) do to += way; while (to > 0 && to < places - 1 && pitch_steps(&i->now, (uint32_t)to) != to - 12);
    own_set(i, hold, knob, place_value(w.job, (uint32_t)(to < 0 ? 0 : to >= places ? places - 1 : to)));
    return 1;
}

SND_RARE static void pads_shape(instrument_t *i)
{
    for (uint32_t pads = held_pads(i) & ~(uint32_t)i->pads_took; pads; pads &= pads - 1u) loop_mute(&i->loops, (uint32_t)__builtin_ctz(pads), instrument_tick(i));
    i->pads_took |= i->pads;
}

static void instrument_turn(instrument_t *i, uint32_t knob, int32_t by)
{
    if (i->acting) act_ends(i);
    uint32_t hold = controls_hold(&i->controls);
    if (!by || knob >= CONTROL_KNOBS) return;
    touched(i);
    i->turned = knob;
    i->turns++;
    if (store_knob(i, knob, by) || macro_chosen(i, knob)) return;
    i->macro_waits = i->macro_last = 0;
    if (!knob_turns(i, knob)) { i->knob_hold[knob] = (uint8_t)hold; i->knob_from[knob] = i->ms; }
    else if (i->knob_hold[knob] != (uint8_t)hold) {
        uint32_t began = i->knob_hold[knob];
        int let_go = began != (uint8_t)NO_HOLD && !(i->controls.held >> began & 1u);
        if (let_go && i->ms - i->let_ms >= KNOB_SLIPS_MS) i->knob_hold[knob] = (uint8_t)hold;
        else if (let_go && (began == BACK || brief_at(i, began, knob))) { i->knob_ms[knob] = i->ms ? i->ms : 1u; return; }
        else hold = began == (uint8_t)NO_HOLD ? (uint32_t)NO_HOLD : began;
    }
    if (hold == SEQ) i->waiting_pads = 0;
    if (!knob_turns(i, knob)) i->knobs_keep = (uint8_t)((i->knobs_keep & ~(1u << knob)) | (uint32_t)!held_pads(i) << knob);
    i->knob_ms[knob] = i->ms ? i->ms : 1u;
    if (hold == controls_hold(&i->controls) || i->hand_control != knob + 1u) { i->hand_control = (uint8_t)(hold == controls_hold(&i->controls) ? knob + 1u : 0u); i->hand_turned_ms = i->ms; }
    uint32_t kept = macro_of(i, hold == BACK ? (uint32_t)NO_HOLD : hold, knob);
    if (kept) { macro_turns(i, hold, knob, by, kept); return; }
    if (mc_has(i, hold, knob)) { mc_knob(i, hold, knob, by); return; }
    if (hold == NO_HOLD && what_at(i, hold, knob).kind == WHAT_PADS) pads_shape(i);
    uint32_t used = i->controls.used;
    if (!turn_places(i, hold, knob, by)) controls_knob_in(&i->controls, hold, knob, by);
    if (hold == FX) feedback_held(i, FEEDBACK_FALLS_TO);
    if (!brief_at(i, hold, knob) || used >> hold & 1u) return;
    i->slip_ms = i->ms;
    i->slips = (uint8_t)(hold + 1u);
}
static void instrument_fader(instrument_t *i, uint32_t fader, uint32_t raw)
{
    if (i->acting) act_ends(i);
    int32_t place = fader_place(&i->fader[fader], raw);
    if (place != i->controls.place[fader]) { uint32_t hold = controls_hold(&i->controls); touched(i); i->macro_waits = i->macro_last = 0; i->hand_control = (uint8_t)(F1 + fader + 1u); i->hand_turned_ms = i->ms; if (mc_has(i, hold, F1 + fader)) mc_fader(i, hold, fader, place); else controls_fader_to(&i->controls, fader, place, SIDE_SMK); }
}

static uint32_t wheels_go(const instrument_t *i) { return i->route.out && !i->route.drums_low && (!i->route.far || i->route.last_was_out) ? GOES_KO : i->route.far ? GOES_FAR_KEYS : GOES_SOUND; }

static void instrument_bend(instrument_t *i, int32_t value)
{
    if (value == i->bend) return;
    uint32_t goes = wheels_go(i);
    i->bend = value;
    i->touched_ms = i->ms;
    if (goes == GOES_KO) { uint32_t t = instrument_tick(i); ko_byte(i, t, 0xE0); ko_byte(i, t, (uint8_t)(value & 127)); ko_byte(i, t, (uint8_t)(value >> 7)); return; }
    if (goes == GOES_FAR_KEYS) { mc_bends(i, value); return; }
    for (uint32_t s = 0; s < SND_KINDS; s++) snd_part_set(&i->rig->part[s], SND_BEND, s == i->now.sound ? value : VALUE_MIDDLE);
}

static void instrument_pedal(instrument_t *i, int down)
{
    if ((down != 0) == i->sustain) return;
    uint32_t t = instrument_tick(i), goes = wheels_go(i);
    i->sustain = down != 0;
    i->touched_ms = i->ms;
    if (!down) sustain_ends(i, t);
    if (goes == GOES_KO) { ko_byte(i, t, 0xB0); ko_byte(i, t, 64); ko_byte(i, t, down ? 127 : 0); }
    if (goes == GOES_FAR_KEYS || !down) mc_pedals(i, down);
}

static void instrument_wheel(instrument_t *i, int32_t value)
{
    if (value == i->wheel) return;
    i->wheel = value;
    if (wheels_go(i) == GOES_FAR_KEYS) { mc_wheels(i, value); return; }
    snd_part_set(&i->rig->part[i->now.sound], SND_WHEEL, value);
}

SND_RARE static void pads_held(instrument_t *i)
{
    uint32_t now = instrument_tick(i);
    for (uint32_t pad = 0; pad < PAD_COUNT && i->pads; pad++) {
        if (!(i->pads >> pad & 1u) || i->pads_took >> pad & 1u) continue;
        if (controls_hold(&i->controls) != NO_HOLD) { i->pads_took |= (uint16_t)(1u << pad); continue; }
        if (i->ms - i->pad_ms[pad] < LOOP_ERASE_MS) continue;
        i->pads_took |= (uint16_t)(1u << pad);
        loop_t *p = &i->loops.loop[pad];
        if (!loop_full(p)) continue;
        p->state = p->state == LOOP_PLAYING ? LOOP_MUTED : LOOP_PLAYING;
        loops_erase(&i->loops, pad, now);
        loops_settle(i, i->loops.step, 0, 0);
        i->picked = (uint8_t)pad;
        i->revision++;
    }
    for (uint32_t key = 0; key < MOMENTS && i->choices; key++) {
        if (!(i->choices >> key & 1u) || i->key[key].sound != PATCH || i->moments_done >> key & 1u || i->ms - i->choice_ms[key] < ERASE_MS) continue;
        if (i->mc_choice[key]) continue;
        if (i->swapped == SWAPPED_MOMENT && i->swapped_step == i->called_step && i->loops.step == i->called_step) swap_back(i);
        i->moment[key].used = 0;
        lines_keep(i, key, 0);
        i->moments_done |= (uint16_t)(1u << key);
        says(i, SAYS_EMPTIED, key);
    }
}

#ifndef HANDS_TOOK
#define HANDS_TOOK(part)
#endif
enum { HANDS_COME, HANDS_BEFORE, HANDS_MOVES, HANDS_SHAPES, HANDS_LOOPS, HANDS_PLAYERS, HANDS_REFRESH, HANDS_WAYS, HANDS_EARLY, HANDS_SUBMIT, HANDS_LINKS, HANDS_MIDI, HANDS_KEYS, HANDS_EVENTS, HANDS_PARTS };

SND_RARE static void all_to_the_top(instrument_t *i, uint32_t from)
{
    i->tops = 0;
    if (!i->out.runs && !i->out.linked && !i->beat.follows) loops_top_moves(&i->loops, i->top_at);
    for (uint32_t p = 0; p < LOOP_COUNT; p++) if (loop_full(&i->loops.loop[p])) { i->loops.loop[p].origin = i->loops.loop[p].before = i->top_at; i->loops.cursor[p].ready = 0; }
    moves_wake(i);
    loop_quiet(&i->loops, NO_PAD, from);
    i->revision++;
}

static void instrument_run(instrument_t *i, uint32_t now_ms, uint32_t frames)
{
    i->ms = now_ms;
    store_run(i);
    if (i->store.state == STORE_WRITES) return;
    mc_run(i);
    link_in_run(i, frames);
    uint32_t from = instrument_tick(i), to = beat_run(&i->beat, frames);
    if (i->pads || i->choices) pads_held(i);
    if (i->bring.state != BRING_NONE) bring_run(i);
    if (i->tops && (int32_t)(i->top_at - to) < 0) all_to_the_top(i, from);
    if (i->steps_wait && (int32_t)(i->steps_at - to) < 0) steps_land(i);
    if (i->drops && (int32_t)(i->drop_at - to) < 0) { i->drops = 0; drop(i); }
    if (i->acting && i->loops.fresh) act_ends(i);
    moves_begin(i, to - from);
    HANDS_TOOK(HANDS_BEFORE);
    uint32_t waits = i->loops.waits, take = i->loops.take;
    loops_run(&i->loops, from, to);
    if (waits != i->loops.waits || take != i->loops.take) i->revision++;
    HANDS_TOOK(HANDS_LOOPS);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { i->last_struck_part = (uint8_t)s; arp_run(&i->arp[s], i->loops.top, from, to, arp_strikes, i); }
    if (i->repeat_offs) repeat_gates(i, to);
    repeat_run(&i->repeat, i->loops.top, from, to, repeat_strikes, i);
    later_run(i, to);
    phrase_run(&i->phrase, i->phrases, from, to, phrase_plays, i);
    sung_run(i, to);
    again_run(i, from, to);
    uint32_t roll = built_roll(&i->now);
    if (roll && !i->again_on && i->agains && (int32_t)(from - i->again[(i->agains - 1u) % AGAIN_COUNT].tick) <= (int32_t)BAR_TICKS && grid_passes(i, from, to, TICKS_A_BEAT)) again_begins(i, TICKS_A_BEAT >> (roll - 1u));
    if (roll && i->again_on && !(i->choices & 0x54Au)) i->again_length = TICKS_A_BEAT >> (roll - 1u);
    if (!roll && i->again_on && !(i->choices & 0x54Au)) again_ends(i);
    out_run(&i->out, from, to);
    snd_rig_clock(i->rig, (float)((to - i->loops.top) % (256u * TICKS_A_BEAT)) * (1.0f / (float)TICKS_A_BEAT));
    HANDS_TOOK(HANDS_PLAYERS);
    if (i->acting) act_goes_on(i);
    HANDS_TOOK(HANDS_COME);
    uint32_t hits = i->hits * HIT_COSTS, room = hits < HANDS_ROOM ? HANDS_ROOM - hits : 0u;
    i->hits = 0;
    if (i->refreshing) room = room > REFRESH_COSTS ? room - REFRESH_COSTS : 0u;
    room = shapes_go(i, from, to, room);
    HANDS_TOOK(HANDS_SHAPES);
    (void)moves_read(i, from, to, room);
    HANDS_TOOK(HANDS_MOVES);
    if (hits < HANDS_ROOM - REFRESH_COSTS) { if (i->anew) sound_anew(i, (uint32_t)__builtin_ctz(i->anew)); else if (i->refreshing) instrument_refresh(i); }
    HANDS_TOOK(HANDS_REFRESH);
}

static void instrument_begin(instrument_t *i, snd_rig_t *rig, out_byte_t send, void *self)
{
    memset(i, 0, sizeof *i);
    i->rig = rig;
    i->own = (provider_t){i, own_get, own_set, own_hold, own_tap};
    i->other = (provider_t){i, mc_get, mc_set, mc_hold, mc_tap};
    far_start(&i->far);
    link_start(&i->link);
    controls_start(&i->controls, &i->own, &i->other, OWN_HOLDS);
    i->controls.modifiers = 1u << BACK;
    beat_start(&i->beat);
    loops_start(&i->loops, loop_plays, i);
    i->loops.top = instrument_tick(i);
    lines_start(&i->lines);
    route_start(&i->route);
    out_start(&i->out, send, self, instrument_tick(i));
    i->controls.pair = 1u << KNOB_BANK | 1u << FADER_BANK;
    i->drum_held = NOBODY;
    i->hand_key = NO_KEY;
    for (uint32_t n = 0; n < BRIEF_COUNT; n++) i->brief[n].key = NO_KEY;
    for (uint32_t f = 0; f < FAMILIES; f++) set_make(&i->moment[f], f);
    i->now = i->moment[0];
    i->families = (uint8_t)families_filled();
    i->tapped_once.button = NOBODY;
    i->picked = i->picked_was = LOOP_COUNT;
    i->picked_drum = i->picked_loop = i->chosen = i->loop_seen = NOBODY;
    i->struck_ms = 0u - DRUMMING_MS;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) arp_start(&i->arp[s], s ? 7 : 0);
    instrument_everything(i);
    tempo_apply(i);
}
