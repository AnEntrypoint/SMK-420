/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

enum { MC_LOOPS = 36, MC_DRUMS = 52, MC_KEYS_CHANNEL = 13, MC_PADS_CHANNEL = 10, MC_SYNTH = 15, MC = 16 };
enum { MC_REC = 95, MC_PLAY = 81, MC_UNDO = 94, MC_CLEAR = 91, MC_TAP = 88, MC_SAVE = 93, MC_FX = 110, MC_BIG = 109, MC_KNOBS = 20, MC_LEVELS = 36, MC_TEMPO = 56, MC_LOAD = 113 };
enum { MC_CUTOFF = 12, MC_FILTER_TYPE = 34, MC_SOUND = 115, MC_NEXT_SOUND = 1, MC_AS_IT_CAME = 2, MC_WANTS_BEAT = 8, MC_TICKS = TICKS_A_BEAT / 64, DEAD_MS = 2000, FAR_OPEN_MS = 10000 };
enum { MC_ROLLS = 5, MC_RATES = 5, MC_MOD_RATES = 8, MC_FILTERS = 8, MC_ROLL_OFF = 492 };
enum { MC_MEANS = 64, MC_AUTOMATION = 48, MC_FLAT = 49, MC_LIVE_SHAPES = 124 };
enum { FROM_FAR = 0x17 };

static int32_t clicks_of(instrument_t *i, uint32_t knob, uint32_t job, int32_t by);
static int mc_there(const instrument_t *i) { return i->far.there && i->link.port < LINK_PORTS; }
static int mc_side(const instrument_t *i) { return i->controls.side == SIDE_MC420; }

static void mc_tells(instrument_t *i, uint32_t port, uint32_t type)
{
    link_t *l = &i->link;
    uint32_t state = (uint32_t)mc_side(i) | MC_WANTS_BEAT, session = !i->far.there ? 0u : port == l->port ? i->far.session : l->session[port];
    uint32_t bpm = (i->beat.bpm + 50u) / 100u;
    uint8_t p[4] = {0, 0, 0, 0};
    if (type == LINK_REFRESH) far_moves_end(&i->far);
    if (type == LINK_HELLO) { p[0] = LINK_ELITE; p[1] = session & 127u; p[2] = (uint8_t)(session >> 7); p[3] = (uint8_t)state; }
    if (type == LINK_MODE) p[0] = (uint8_t)state;
    if (type == LINK_TEMPO) { p[0] = bpm & 127u; p[1] = (uint8_t)(bpm >> 7); p[2] = (uint8_t)plays(i); }
    if (type == LINK_PLACES) for (uint32_t f = 0; f < CONTROL_FADERS; f++) p[f] = (uint8_t)(i->controls.place[f] < 0 ? 0 : i->controls.place[f] >> 7);
    link_frame(l, port, type, p);
}

static void mc_aims(instrument_t *i)
{
    if (i->link.undo_down) return;
    i->link.undo_down = 1;
    link_note(&i->link, MC, MC_UNDO, 127);
}

static void mc_note_is(instrument_t *i, uint32_t note, int on) { if (link_down(&i->link, MC, note) != on) link_note(&i->link, MC, note, on ? 127 : 0); }
static void mc_shows(instrument_t *i) { far_held(&i->far, controls_hold(&i->controls), i->ms); }
static void mc_means(instrument_t *i, uint32_t pads)
{
    for (uint32_t pad = 0, gone = i->far_means & ~pads; gone; pad++, gone >>= 1) if (gone & 1u) link_note(&i->link, MC_PADS_CHANNEL, MC_MEANS + pad, 0);
    for (uint32_t pad = 0, new = pads & ~i->far_means; new; pad++, new >>= 1) if (new & 1u) link_note(&i->link, MC_PADS_CHANNEL, MC_MEANS + pad, 127);
    i->far_means = (uint16_t)pads;
    i->far.shapes = pads != 0;
    mc_shows(i);
}
static void mc_banks(instrument_t *i)
{
    uint32_t held = i->controls.held;
    int levels = (int)(held >> FADER_BANK & 1u), big = (int)(held >> KNOB_BANK & 1u) && !i->macro_took;
    if (!mc_there(i)) return;
    if (!levels) mc_means(i, i->far_means & i->far_touch);
    mc_note_is(i, MC_BIG, big && !levels);
    mc_note_is(i, MC_AUTOMATION, levels);
    mc_note_is(i, MC_FLAT, big && levels);
}

static void mc_chooses(instrument_t *i, int kit, uint32_t number) { if (number) link_put(&i->link, i->link.port, link_voice(0xB0u, MC_SYNTH, MC_SOUND + (kit ? 1u : 0u), number)); }
static int mc_shapes(instrument_t *i) { if (!mc_there(i) || !mc_side(i)) return 0; link_tap(&i->link, MC, MC_LIVE_SHAPES); return 1; }


static void mc_bends(instrument_t *i, int32_t value) { i->link.bends = 1; i->link.bend_low = (uint8_t)(value & 127); i->link.bend_high = (uint8_t)(value >> 7 & 127); }
static void mc_wheels(instrument_t *i, int32_t value) { uint8_t seven = (uint8_t)(value >> 7 & 127); if (seven != i->link.wheel) { i->link.wheel = seven; i->link.wheels = 1; } }
static void mc_pedals(instrument_t *i, int down)
{
    if (!mc_there(i) || (down != 0) == i->link.pedal) return;
    i->link.pedal = down != 0;
    link_put(&i->link, i->link.port, link_voice(0xB0u, MC_KEYS_CHANNEL, 64, down ? 127 : 0));
}

SND_RARE static void mc_goes_to(instrument_t *i, uint32_t side)
{
    if (side == i->controls.side) return;
    if (!side && mc_there(i)) { mc_bends(i, VALUE_MIDDLE); mc_wheels(i, 0); }
    controls_side(&i->controls, side);
    route_far(&i->route, side == SIDE_MC420);
    i->chosen = NOBODY;
    if (!mc_there(i)) return;
    mc_tells(i, i->link.port, LINK_MODE);
    if (side) mc_tells(i, i->link.port, LINK_PLACES);
    mc_shows(i);
}

SND_RARE static void mc_begins(instrument_t *i, uint32_t port)
{
    link_in_yields(i);
    i->link.port = (uint8_t)port;
    i->out.far_port = port ? PORT_RADIO : PORT_USB;
    i->mc_seen = i->mc_played = 0;
    i->far.station = 0;
    i->far.inputs = 0;
    i->far.sound_number = i->far.kit_number = FAR_NONE_OF_THESE;
    i->far_open = 0;
    says(i, SAYS_PADS, 1);
    i->dead_ms = i->ms + DEAD_MS;
    i->dead = 1;
    controls_far(&i->controls, 1u << KNOB_BANK | 1u << GLOBE);
    mc_tells(i, port, LINK_TEMPO);
    mc_tells(i, port, LINK_PLACES);
    i->link.tempo_ms = i->ms;
    mc_shows(i);
    i->revision++;
}

SND_RARE static void mc_ends(instrument_t *i)
{
    i->far_open = 0;
    for (uint32_t n = 0; n < LOOP_COUNT; n++) if (i->far.state[n] == FAR_RECORDS) i->far_open |= (uint16_t)(1u << n);
    i->far_open_ms = i->ms;
    i->far.there = 0;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) if (i->arps_far >> s & 1u) { i->last_struck_part = (uint8_t)s; arp_clear(&i->arp[s], instrument_tick(i), arp_strikes, i); }
    i->repeat.down &= (uint16_t)~i->repeats_far;
    i->repeat.latched &= (uint16_t)~i->repeats_far;
    i->arps_far = 0;
    i->repeats_far = 0;
    for (uint32_t q = 0; q < LATER_COUNT; q++) if (i->later[q].part >= FAR_KEYS_PART) i->later[q].waits = 0;
    for (uint32_t k = 0; k < KEY_COUNT; k++) if (i->route.went[k].goes == GOES_FAR_KEYS || i->route.went[k].goes == GOES_FAR_DRUMS) i->route.went[k] = (went_t){0, 0, 0};
    controls_far(&i->controls, 0);
    mc_goes_to(i, SIDE_SMK);
    link_forgets(&i->link);
    memset(i->mc_choice, 0, sizeof i->mc_choice);
    i->far_pads = i->far_means = i->far_touch = 0;
    i->far.shapes = 0;
    i->far.station = 0;
    i->far.inputs = 0;
    i->picked_far = 0;
    says(i, SAYS_PADS, 0);
    i->dead_ms = i->ms + DEAD_MS;
    i->dead = 1;
    if (i->beat.follows) { beat_alone(&i->beat); tempo_set(i, i->beat.bpm); }
    i->revision++;
}

static int mc_plays(const instrument_t *i) { for (uint32_t n = 0; n < FAR_LOOPS; n++) if (i->far.state[n] == FAR_PLAYS || i->far.state[n] == FAR_FINISHING) return 1; return 0; }

static int own_rests(const instrument_t *i) { return !plays(i) && i->loops.take == NO_PAD && !fingers(i) && !i->again_on; }

static void mc_beat(instrument_t *i, const uint8_t *b)
{
    uint32_t bpm = b[0] | (uint32_t)b[1] << 7 | (uint32_t)b[2] << 14, place = b[3] | (uint32_t)b[4] << 7 | (uint32_t)b[5] << 14, was = i->beat.far_bpm;
    int free = own_rests(i) && !i->out.runs, follows = i->beat.follows;
    if (bpm < BPM_LOWEST || bpm > BPM_HIGHEST) return;
    beat_heard(&i->beat, bpm, place, free);
    far_beat(&i->far, bpm, place, i->ms);
    if (free) {
        int32_t since = (int32_t)(beat_now(&i->beat) - i->beat.bar);
        loops_top_moves(&i->loops, i->beat.bar + (uint32_t)(since < 0 ? -((BAR_TICKS - 1 - since) / BAR_TICKS) : since / BAR_TICKS) * BAR_TICKS);
        i->out.top = i->loops.top;
    }
    uint32_t moved = bpm > was ? bpm - was : was - bpm;
    if (!follows || moved >= 50u) tempo_apply(i);
}

static void mc_first_loop(instrument_t *i)
{
    int now = mc_plays(i);
    if (!i->mc_seen) return;
    if (now && !i->mc_played && !i->out.runs) {
        int counts = i->far.pending == 1u && i->far.pending_loop < FAR_LOOPS && i->far.state[i->far.pending_loop] == FAR_FINISHING;
        int32_t left = (int32_t)(i->far.pending_at - far_count(&i->far, i->ms));
        int sounds = 0;
        for (uint32_t n = 0; n < FAR_LOOPS; n++) sounds |= i->far.state[n] == FAR_PLAYS;
        if (!sounds && !counts) return;
        out_first_loop(&i->out, instrument_tick(i) + (sounds || left < 0 ? 0u : (uint32_t)left * MC_TICKS));
        i->far.beats = 0;
        if (own_rests(i) && i->beat.follows) {
            beat_top_at(&i->beat, i->out.start_at);
            loops_top_moves(&i->loops, i->beat.bar);
        }
    }
    i->mc_played = (uint8_t)now;
}

static void mc_hears(instrument_t *i, uint32_t port, const uint8_t *frame, uint32_t count)
{
    far_t *f = &i->far;
    uint32_t type = frame[5], there = mc_there(i), named = 0, kept = 0;
    if (type == FAR_ANNOUNCE && far_ours(frame, count) && count >= FAR_HEAD + 6u) named = far_two(frame + FAR_HEAD + 1);
    if (named) { kept = i->link.session[port] == named; i->link.session[port] = (uint16_t)named; }
    if (there && port != i->link.port) return;
    if (!there && type != FAR_ANNOUNCE) return;
    if (!far_message(f, frame, count, i->ms)) return;
    if (!there) { if (f->there) { mc_begins(i, port); if (kept) mc_tells(i, port, LINK_REFRESH); } return; }
    if (!f->there) { mc_ends(i); return; }
    if (f->lost) { f->lost = 0; mc_tells(i, port, LINK_REFRESH); }
    if (type == FROM_FAR && count >= FAR_HEAD + 7u) mc_beat(i, frame + FAR_HEAD);
    if (type == FAR_TIME && !(f->flags & 1u) && i->beat.follows) beat_alone(&i->beat);
    if (type == FAR_STATES && !i->mc_seen) { i->mc_seen = 1; i->mc_played = (uint8_t)mc_plays(i); }
    i->revision++;
}

static void mc_run(instrument_t *i)
{
    link_t *l = &i->link;
    uint32_t bpm = (i->beat.bpm + 50u) / 100u;
    for (uint32_t port = 0; port < LINK_PORTS; port++) {
        uint32_t up = l->up >> port & 1u, was = l->was_up >> port & 1u, count;
        if (!up) {
            link_in_forget(&i->link_in[port]);
            l->session[port] = 0;
            if (port == l->port) mc_ends(i);
            continue;
        }
        if (!was || i->ms - l->hello_ms >= LINK_HELLO_MS) mc_tells(i, port, LINK_HELLO);
        for (const uint8_t *frame; (frame = link_in_frame(&i->link_in[port], &count)); link_in_done(&i->link_in[port])) mc_hears(i, port, frame, count);
    }
    if (i->ms - l->hello_ms >= LINK_HELLO_MS) l->hello_ms = i->ms;
    l->was_up = l->up;
    if (i->dead && (int32_t)(i->ms - i->dead_ms) >= 0) { i->dead = 0; i->revision++; }
    out_link(&i->out, mc_there(i), i->far.flags >> 4 & 1u, i->ms);
    if (l->port >= LINK_PORTS) { link_pays_owed(l); return; }
    far_turn(&i->far, i->ms);
    if (!i->far.there) { mc_ends(i); out_link(&i->out, 0, i->far.flags >> 4 & 1u, i->ms); return; }
    mc_first_loop(i);
    if ((!i->beat.follows && bpm != l->tempo) || plays(i) != l->plays || i->ms - l->tempo_ms >= LINK_TEMPO_MS) {
        l->tempo = (uint16_t)bpm;
        l->plays = (uint8_t)plays(i);
        l->tempo_ms = i->ms;
        mc_tells(i, l->port, LINK_TEMPO);
    }
    link_flush(l, i->ms);
}

static int mc_has(const instrument_t *i, uint32_t hold, uint32_t control)
{
    if (!mc_there(i)) return 0;
    switch (hold) {
    case SEQ: case ARP: case NOTE_REPEAT: case SCALE: case CHORD: return 0;
    case KNOB_BANK: return control < CONTROL_KNOBS || control == F2 || mc_side(i);
    case GLOBE: return control == K3 || (control == K1 && i->far.inputs) || (mc_side(i) && control != K4 && control != K6 && control != K8 && control != F4);
    case FADER_BANK: return control >= F1 ? i->picked_far || (i->picked_loop >= LOOP_COUNT && i->picked_drum >= LOW_KEYS && (control == F2 || mc_side(i))) : mc_side(i) || i->far_means;
    case PARA: return mc_side(i);
    case PATCH: return control != K1 && (control == F2 || mc_side(i));
    default: return control == F2 || mc_side(i);
    }
}

static uint32_t mc_control(const instrument_t *i, uint32_t hold, uint32_t control)
{
    uint32_t page = far_page_of(hold);
    return i->far.station && !i->far_means && control < CONTROL_KNOBS && page != PAGE_PARA && page != PAGE_BIG && page != PAGE_FX ? control | FAR_OF_STATION : control;
}

static uint32_t far_macro_hold(uint32_t key);
static int32_t mc_get(void *self, uint32_t hold, uint32_t control)
{
    const instrument_t *i = self;
    uint32_t kept = macro_of(i, hold, control);
    if (kept) return kept & MACRO_FAR ? far_value(&i->far, far_macro_hold(kept), mc_control(i, far_macro_hold(kept), kept & 15u)) : own_get(self, hold, control);
    return mc_has(i, hold, control) ? far_value(&i->far, hold, mc_control(i, hold, control)) : own_get(self, hold, control);
}

static void mc_turned(instrument_t *i, uint32_t hold, uint32_t control, int32_t by)
{
    uint32_t shown = mc_control(i, hold, control);
    far_turned(&i->far, hold, shown, far_value(&i->far, hold, shown) + by, i->ms);
}

static void mc_sends_turn(instrument_t *i, uint32_t hold, uint32_t control, int32_t by)
{
    link_t *l = &i->link;
    uint32_t page = far_page_of(hold);
    if (page == PAGE_PARA) link_turns(l, MC_SYNTH, control, by, LINK_STEP);
    else if (page == PAGE_LOOPS && control >= F1 && i->far.picked < LOOP_COUNT) link_turns(l, MC, MC_LEVELS + i->far.picked / 4u * 4u + control - F1, by, LINK_STEP);
    else if (page == PAGE_GLOBE && control == K3) link_turns(l, MC, MC_TEMPO, by, 8);
    else if (control >= F1) return;
    else if (mc_control(i, hold, control) & FAR_OF_STATION) link_turns(l, MC_SYNTH, FAR_STATION[control], by, LINK_STEP);
    else link_turns(l, MC, MC_KNOBS + control, by, LINK_STEP);
}

static void mc_set(void *self, uint32_t hold, uint32_t control, int32_t value)
{
    instrument_t *i = self;
    if (!mc_has(i, hold, control)) { own_set(self, hold, control, value); return; }
    int32_t by = value - mc_get(i, hold, control);
    if (far_missing(&i->far, hold, mc_control(i, hold, control))) return;
    mc_turned(i, hold, control, by);
    mc_sends_turn(i, hold, control, by);
}

static uint32_t mc_places(uint32_t hold, uint32_t knob)
{
    uint32_t page = far_page_of(hold);
    if (page == PAGE_PATCH) return knob == K4 ? MC_FILTERS : 0u;
    if (page == PAGE_BIG) return knob == K2 ? MC_ROLLS : knob == K3 ? MC_RATES : 0u;
    if (page == PAGE_FX) return knob == K3 ? MC_MOD_RATES : 0u;
    return 0;
}

SND_RARE static void mc_knob(instrument_t *i, uint32_t hold, uint32_t knob, int32_t by)
{
    link_t *l = &i->link;
    uint32_t page = far_page_of(hold), places = mc_places(hold, knob);
    controls_touch(&i->controls, hold);
    if (far_missing(&i->far, hold, page == PAGE_PATCH && knob == K4 ? (uint32_t)CONTROL_COUNT : mc_control(i, hold, knob))) return;
    if (hold == BACK) mc_aims(i);
    if (!places) { mc_turned(i, hold, knob, by); mc_sends_turn(i, hold, knob, by); return; }
    int32_t clicks = clicks_of(i, knob, J_COUNT + page, by) * (by < 0 ? -1 : 1);
    if (!clicks) return;
    int32_t here = far_value(&i->far, hold, knob), rolls = page == PAGE_BIG && knob == K2, low = rolls ? MC_ROLL_OFF : 0, wide = VALUE_TOP + 1 - low, count = (int32_t)places - rolls;
    int32_t place = here < low ? -1 : (here - low) * count / wide, to = place + clicks, least = rolls ? -1 : 0;
    to = to < least ? least : to >= count ? count - 1 : to;
    int32_t units = (to < 0 ? 0 : low + (2 * to + 1) * wide / (2 * count)) - here;
    if (to == place) return;
    if (page == PAGE_PATCH) { link_turns(l, MC_SYNTH, MC_FILTER_TYPE, units, LINK_STEP); i->far.number[FAR_NUMBER_TYPE] = (uint8_t)((here + units) >> 7); return; }
    mc_turned(i, hold, knob, units);
    mc_sends_turn(i, hold, knob, units);
}

static void mc_fader(instrument_t *i, uint32_t hold, uint32_t fader, int32_t place)
{
    uint32_t page = far_page_of(hold);
    if (page == PAGE_PARA || (page == PAGE_LOOPS && i->picked_far)) { controls_fader_to(&i->controls, fader, place, SIDE_MC420); return; }
    int32_t from = i->controls.place[fader];
    i->controls.place[fader] = place;
    if (from < 0 || from == place) return;
    controls_touch(&i->controls, hold);
    if (hold == BACK) mc_aims(i);
    i->link.fader[fader] = (uint16_t)place;
    i->link.faders |= (uint8_t)(1u << fader);
    far_turned(&i->far, NO_HOLD, F1 + fader, fader_glide(far_value(&i->far, NO_HOLD, F1 + fader) << VALUE_BITS, from, place) >> VALUE_BITS, i->ms);
}

static void mc_hold(void *self, uint32_t button, int on)
{
    instrument_t *i = self;
    link_t *l = &i->link;
    uint32_t under = i->controls.depth > 1u ? i->controls.order[i->controls.depth - 2u] : NO_HOLD;
    if (!mc_there(i)) return;
    mc_shows(i);
    if (button == KNOB_BANK && i->macro_took) return;
    if (on) i->chosen = NOBODY;
    if (on && under == BACK) {
        if (button == PATCH) { link_tap(l, MC_SYNTH, MC_AS_IT_CAME); return; }
        if (button == FX || button == KNOB_BANK || button == GLOBE) mc_aims(i);
    }
    if (button == FX) link_note(l, MC, MC_FX, on ? 127 : 0);
    else if (button == KNOB_BANK) mc_banks(i);
    else if (button != PATCH && button != PARA) own_hold(i, button, on);
}

static void mc_tap(void *self, uint32_t button)
{
    instrument_t *i = self;
    if (!mc_there(i)) return;
    if (button == PATCH) link_tap(&i->link, MC_SYNTH, MC_NEXT_SOUND);
    else if (button == PARA) { i->far.station ^= 1u; i->far.revision++; }
    else if (button == GLOBE) link_tap(&i->link, MC, MC_TAP);
    else if (button == FX) says(i, SAYS_CLEAN, 0);
    else own_tap(i, button);
}

static uint32_t mc_note_of(const instrument_t *i, uint32_t hold, uint32_t key)
{
    static const uint8_t FXS[LOW_KEYS] = {40, 82, 41, 83, 42, 43, 84, 44, 85, 45, 86, 46}, GLOBES[CHOICES] = {123, 125, 47, 124, 70, 71, 98, 64, 126, MC_LOAD, 127, [RESET] = MC_CLEAR};
    static const uint8_t PATCHES[LOW_KEYS] = {0, 1, 8, 9, 16, 17, 24, 25, 32, 33, 66, 65};
    if (!mc_there(i)) return 0;
    if (hold == FX) return (key == LOW_C || key == LOW_D) && !mc_side(i) ? 0u : FXS[key] + 1u;
    if (hold == GLOBE && (key == LOW_B || key == LOW_DS || (key == LOW_G && !mc_side(i)))) return 0;
    if (hold == GLOBE) return GLOBES[key] + (key == LOW_A ? job_place(J_SET, i->now.value[0][J_SET]) : 0u) + 1u;
    return hold == PATCH && mc_side(i) ? PATCHES[key] + 1u : 0u;
}

static int mc_choice(instrument_t *i, uint32_t hold, uint32_t key, int on)
{
    uint32_t note = on ? mc_note_of(i, hold, key) : i->mc_choice[key], throws = key == LOW_C || key == LOW_D;
    i->mc_choice[key] = (uint8_t)(on ? note : 0u);
    if (note && mc_there(i)) link_note(&i->link, MC, note - 1u, on ? 127 : 0);
    if (on ? hold == GLOBE && note && (key == LOW_GS || key == LOW_AS) : (key == LOW_GS || key == LOW_AS)) far_input(&i->far, key == LOW_GS ? 1u : 2u, on, i->ms);
    if (on) i->chosen = (uint8_t)key;
    if (on && hold == PARA && mc_there(i) && mc_side(i)) { says(i, SAYS_NOT_THERE, NOBODY); return 1; }
    return note && !(hold == FX && !throws) && !(hold == GLOBE && key == LOW_D);
}

static int mc_pad(instrument_t *i, uint32_t pad, uint32_t velocity)
{
    uint32_t hold = controls_hold(&i->controls), bit = 1u << pad;
    if (!velocity) {
        if (i->far_touch & bit) {
            i->far_touch &= (uint16_t)~bit;
            if (i->far_touch) mc_means(i, i->far_touch);
            mc_banks(i);
            return 1;
        }
        if (!(i->far_pads & bit)) return 0;
        i->far_pads &= (uint16_t)~bit;
        if (mc_there(i)) link_note(&i->link, MC_PADS_CHANNEL, MC_LOOPS + pad, 0);
        return 1;
    }
    if (hold == SEQ || i->loops.take == pad) return 0;
    if (i->dead || (i->far_open & bit && i->ms - i->far_open_ms < FAR_OPEN_MS)) return 1;
    if (!mc_there(i)) return 0;
    controls_touch(&i->controls, hold);
    if (hold == FADER_BANK) {
        if (i->far.state[pad] < FAR_PLAYS) return 1;
        i->far.picked = (uint8_t)pad;
        i->picked_far = 1;
        i->picked_drum = i->picked_loop = NOBODY;
        i->far_touch |= (uint16_t)bit;
        mc_means(i, i->far_touch);
        return 1;
    }
    if (hold == BACK) mc_aims(i);
    i->far_pads |= (uint16_t)bit;
    if (i->far.state[pad] != FAR_IS_EMPTY) i->far.picked = (uint8_t)pad;
    link_note(&i->link, MC_PADS_CHANNEL, MC_LOOPS + pad, velocity);
    return 1;
}

static int mc_transport(instrument_t *i, uint32_t button, int down)
{
    link_t *l = &i->link;
    uint32_t hold = controls_hold(&i->controls);
    if (!mc_there(i)) return 0;
    if (button == REC) {
        if (!down && link_down(l, MC, MC_REC)) { link_note(l, MC, MC_REC, 0); return 1; }
        if (hold == SEQ || i->loops.take != NO_PAD) return 0;
        link_note(l, MC, MC_REC, down ? 127 : 0);
        return 1;
    }
    if (hold == BACK) { if (down) { mc_aims(i); link_tap(l, MC, MC_PLAY); } return 0; }
    if (!down) return 1;
    int ours = plays(i) || i->loops.take != NO_PAD, theirs = mc_plays(i), stops = ours || theirs;
    if (theirs || !stops) link_tap(l, MC, MC_PLAY);
    if (ours || (!stops && i->loops.stopped)) play_pressed(i);
    else if (stops) { out_stop(&i->out, instrument_tick(i)); says(i, SAYS_STOP, 0); }
    if (stops) { i->mc_played = 0; i->mc_seen = !theirs; }
    return 1;
}

static int mc_undo(instrument_t *i)
{
    if (!mc_there(i) || i->loops.take != NO_PAD) return 0;
    link_tap(&i->link, MC, MC_UNDO);
    return 1;
}
static void mc_back_released(instrument_t *i) { if (i->link.undo_down) { i->link.undo_down = 0; if (mc_there(i)) link_note(&i->link, MC, MC_UNDO, 0); } }

static void mc_strikes(instrument_t *i, uint32_t part, uint32_t note, uint32_t velocity) { if (mc_there(i)) link_note(&i->link, part == FAR_DRUM_PART ? MC_PADS_CHANNEL : MC_KEYS_CHANNEL, part == FAR_DRUM_PART ? MC_DRUMS + note : note, velocity); }
