/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "instrument.h"
#include "../screen/live.h"

enum { DARK, FAINT, BRIGHT, PAD_MOST = 48, PAD_LEAST = 6 };
typedef struct { uint8_t red, green, blue; } colour_t;
static const colour_t RED = {48, 0, 0}, GREEN = {0, 48, 4}, YELLOW = {48, 32, 0}, NO_COLOUR = {0, 0, 0};
static const colour_t SOUND_COLOUR[SOUND_COUNT] = {{0, 9, 48}, {48, 0, 28}, {0, 41, 48}, {22, 0, 48}, {48, 41, 38}};
static const uint8_t GREEN_STEP[SCR_STEPS + 1] = {20, 20, 27, 36, 48};

static uint8_t light_part(uint32_t value, uint32_t of256)
{
    uint32_t light = (value * of256 + 128u) >> 8;
    return (uint8_t)(!value ? 0u : light < PAD_LEAST && value * 4u >= PAD_LEAST ? PAD_LEAST : light);
}
static colour_t colour_at(colour_t c, uint32_t of256) { return (colour_t){light_part(c.red, of256), light_part(c.green, of256), light_part(c.blue, of256)}; }
static colour_t colour_to(colour_t c, uint32_t top) { return colour_at(c, (top * 256u + PAD_MOST / 2u) / PAD_MOST); }
static colour_t colour_of_state(uint32_t state, uint32_t loud)
{
    if (state == SCR_PLAYS) return colour_to(GREEN, GREEN_STEP[loud > SCR_STEPS ? SCR_STEPS : loud]);
    return state == SCR_MUTED ? colour_to(YELLOW, 16) : state == SCR_RECORDS ? RED : NO_COLOUR;
}
static int light_turn(const instrument_t *i) { return (int)((instrument_tick(i) - i->loops.top) / TICKS_A_BEAT & 1u); }

static colour_t light_far(const instrument_t *i, const screen_view_t *v, uint32_t pad)
{
    const scr_loop_t *l = &v->loop[pad];
    const far_t *f = &i->far;
    uint32_t hold = controls_hold(&i->controls), told = f->state[pad], holds = f->holds[pad];
    if (hold == BACK) return f->undo && f->undo_loop == pad ? told == FAR_IS_EMPTY ? colour_to(RED, 10) : colour_of_state(l->state, SCR_STEPS) : NO_COLOUR;
    if (told == FAR_RECORDS || told == FAR_FINISHING) return light_turn(i) ? RED : told == FAR_RECORDS ? NO_COLOUR : GREEN;
    if (told == FAR_IS_EMPTY) return pad == v->next_free && v->take == SCR_NOBODY ? colour_to(RED, 10) : NO_COLOUR;
    if (hold == FADER_BANK && holds) {
        colour_t c = holds & FAR_HOLDS_KEYS ? SOUND_COLOUR[SOUND_BASS] : holds & FAR_HOLDS_INPUT ? SOUND_COLOUR[SOUND_LEAD] : SOUND_COLOUR[SOUND_DRUMS];
        return (i->picked_far && pad != f->picked) || told == FAR_MUTED ? colour_to(c, 16) : c;
    }
    colour_t c = colour_of_state(l->state, f->groups[pad] ? l->loud : SCR_STEPS);
    return v->erases == pad ? colour_at(c, 256u - v->progress * 256u / 100u) : c;
}

static uint32_t loop_sound_of(const instrument_t *i, uint32_t pad)
{
    const loop_t *p = &i->loops.loop[pad];
    uint32_t notes[SOUND_COUNT] = {0}, best = SOUND_DRUMS, steps = NOTE_COUNT;
    if (p->chain == NO_CHAIN) return SOUND_DRUMS;
    for (uint32_t n = i->loops.chain[p->chain].head; n != NO_NOTE && steps--; n = i->loops.note[n].next) if (i->loops.note[n].part < SOUND_DRUMS) notes[i->loops.note[n].part]++;
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) if (notes[s] && (best == SOUND_DRUMS || notes[s] > notes[best])) best = s;
    return best;
}

static colour_t light_patch(const instrument_t *i, uint32_t pad)
{
    uint32_t page = patch_page(i), number = patch_number(i), kit = page == PATCHES_KITS ? patch_kit_at(pad / 4u, pad % 4u) : (uint32_t)SND_KITS;
    const snd_sound_t *at = page < PATCHES_KITS ? patch_sound_at(pad / 4u, page, pad % 4u) : 0;
    colour_t c = at ? SOUND_COLOUR[pad / 4u] : SOUND_COLOUR[SOUND_DRUMS];
    if (page == PATCHES_MINE) {
        if (!(patch_mine(i) >> pad & 1u)) return NO_COLOUR;
        const place_t *p = &i->places.place[pad + 1u];
        return p->holds == HOLDS_SOUND ? SOUND_COLOUR[p->tells[0] % SOUND_DRUMS] : c;
    }
    if (!at && kit >= SND_KITS) return NO_COLOUR;
    return (at ? at->number : SND_KIT_NUMBER[kit]) == snd_base_of(number) ? c : colour_to(c, 12);
}

static colour_t light_pad(const instrument_t *i, const screen_view_t *v, uint32_t pad)
{
    if (patches_shown(i)) return light_patch(i, pad);
    const loop_t *p = &i->loops.loop[pad];
    const scr_loop_t *l = &v->loop[pad];
    uint32_t hold = controls_hold(&i->controls);
    if (hold != SEQ && i->loops.take == NO_PAD) {
        if (i->dead) return NO_COLOUR;
        if (mc_there(i)) return light_far(i, v, pad);
    }
    if (hold == BACK) {
        for (uint32_t n = i->loops.backs < BACK_COUNT ? i->loops.backs : BACK_COUNT; n--;) if (i->loops.back[n].pad == pad) {
            uint32_t state = i->loops.back[n].loop.state;
            return state == LOOP_PLAYING ? GREEN : state == LOOP_MUTED ? colour_to(YELLOW, 16) : colour_to(RED, 10);
        }
        return NO_COLOUR;
    }
    if (l->state == SCR_RECORDS) {
        uint32_t tick = instrument_tick(i);
        int opens = pad == i->loops.take && p->state == LOOP_RECORDING && tick - p->origin < TICKS_A_BEAT - (p->origin - i->loops.top) % TICKS_A_BEAT;
        return p->state == LOOP_WAITING || light_turn(i) || opens ? RED : NO_COLOUR;
    }
    if (hold == FADER_BANK || hold == SEQ) {
        uint32_t picked = hold == FADER_BANK ? i->picked_loop : i->picked;
        if (l->state == SCR_EMPTY) return hold == SEQ && pad == v->next_free && i->recents ? colour_to(GREEN, 10) : NO_COLOUR;
        colour_t c = SOUND_COLOUR[loop_sound_of(i, pad)];
        if (hold == SEQ && l->coming != l->state && light_turn(i)) return colour_to(c, 16);
        if (picked < LOOP_COUNT) return pad == picked && l->state != SCR_MUTED ? c : colour_to(c, 16);
        return l->state == SCR_MUTED ? colour_to(c, 16) : c;
    }
    if (l->state == SCR_EMPTY) return pad == v->next_free && i->loops.take == NO_PAD ? colour_to(RED, 10) : NO_COLOUR;
    colour_t c = colour_of_state(l->coming != l->state && light_turn(i) ? l->coming : l->state, l->loud);
    if (i->pads >> pad & 1u && !(i->pads_took >> pad & 1u)) {
        uint32_t held = i->ms - i->pad_ms[pad];
        if (held > LOOP_WARNS_MS) return held < LOOP_ERASE_MS && !(held / BLINK_MS & 1u) ? c : NO_COLOUR;
    }
    return c;
}

static uint32_t lights_share(const instrument_t *i)
{
    uint32_t part = (uint32_t)i->now.value[0][J_LIGHT] >> 6, whole = 128u + part * part / 512u;
    return whole > 256u ? 256u : whole;
}

static void lights_pads(const instrument_t *i, const screen_view_t *v, colour_t pad[PAD_COUNT])
{
    uint32_t whole = lights_share(i);
    for (uint32_t p = 0; p < PAD_COUNT; p++) pad[p] = colour_at(light_pad(i, v, p), whole);
}

static int effects_open(const instrument_t *i)
{
    for (uint32_t s = 0; s < SOUND_COUNT; s++) for (uint32_t n = 0; n < sizeof EFFECTS; n++) if (i->now.value[slot_of(EFFECTS[n], s)][EFFECTS[n]] != set_base(&i->now, s, EFFECTS[n])) return 1;
    for (uint32_t d = 0; d < KIT_DRUMS; d++) for (uint32_t c = K1; c <= K2; c++) if (i->now.drum[d][c] != drum_base(&i->now, d, c)) return 1;
    return (i->choices & 0xFFFu) && controls_hold(&i->controls) == FX;
}
static int inside_open(const instrument_t *i)
{
    if (inside_chosen(&i->now, i->now.sound)) return 1;
    for (uint32_t n = 0; n < sizeof INSIDE; n++) if (i->now.value[i->now.sound][INSIDE[n]] != set_base(&i->now, i->now.sound, INSIDE[n])) return 1;
    return 0;
}

static int far_open(const far_t *f, uint32_t hold)
{
    uint32_t page = far_page_of(hold);
    for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
        uint32_t job = job_at(page, SIDE_MC420, c);
        int32_t away = f->value[page][c] - job_base(job);
        if (job != J_RATE && job != J_MOD_RATE && (away > VALUE_TOP / 64 || away < -VALUE_TOP / 64)) return 1;
    }
    return 0;
}

static void lights_far(const instrument_t *i, uint8_t lit[BUTTON_COUNT])
{
    const far_t *f = &i->far;
    uint32_t records = 0, free = 0, sounds = 0, own = (uint32_t)loops_playing(&i->loops);
    for (uint32_t n = 0; n < LOOP_COUNT; n++) {
        records |= f->state[n] == FAR_RECORDS || f->state[n] == FAR_FINISHING;
        free |= f->state[n] == FAR_IS_EMPTY;
        sounds |= f->state[n] == FAR_PLAYS || f->state[n] == FAR_FINISHING;
    }
    if (!i->drops) lit[KNOB_BANK] = far_open(f, KNOB_BANK) ? BRIGHT : DARK;
    if (i->loops.take == NO_PAD) { lit[REC] = records ? BRIGHT : free ? FAINT : DARK; lit[BACK] = records ? BRIGHT : f->undo ? FAINT : DARK; }
    if (sounds) lit[PLAY] = BRIGHT;
    if (own && !i->loops.waits && lit[SEQ] != BRIGHT) lit[SEQ] = FAINT;
    if (!mc_side(i)) return;
    lit[PATCH] = DARK;
    lit[PARA] = f->station ? BRIGHT : DARK;
    lit[FX] = far_open(f, FX) ? BRIGHT : DARK;
}

static void lights_buttons(const instrument_t *i, const screen_view_t *v, uint8_t lit[BUTTON_COUNT])
{
    uint32_t tick = instrument_tick(i) - i->loops.top, beat = tick % TICKS_A_BEAT, sound = i->now.sound, half = beat < TICKS_A_BEAT / 2u, sounds = 0, free = 0, octave = (uint32_t)(i->route.octave < 0 ? -i->route.octave : i->route.octave);
    for (uint32_t p = 0; p < LOOP_COUNT; p++) { sounds |= (uint32_t)loop_sounds(&i->loops.loop[p]) << p; free |= i->loops.loop[p].state == LOOP_EMPTY; }
    memset(lit, DARK, BUTTON_COUNT);
    lit[KNOB_BANK] = i->drops ? (uint8_t)(half ? BRIGHT : DARK) : big_open(i) ? BRIGHT : DARK;
    uint32_t shaped = 0;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) for (uint32_t k = 0; k < SND_SHAPES; k++) shaped |= loop_full(&i->loops.loop[p]) && i->loops.loop[p].own[OWN_SHAPES + k];
    lit[FADER_BANK] = i->automation ? BRIGHT : shaped ? FAINT : DARK;
    lit[BACK] = i->loops.take != NO_PAD ? BRIGHT : i->loops.backs || i->swapped || i->changes ? FAINT : DARK;
    lit[OUT] = i->route.out ? BRIGHT : i->out.starts && !half ? DARK : i->out.runs ? FAINT : DARK;
    if (octave) lit[i->route.octave < 0 ? OCTAVE_DOWN : OCTAVE_UP] = octave > 1u ? BRIGHT : FAINT;
    lit[ARP] = i->now.arps >> sound & 1u ? i->arp[sound].latch && i->arp[sound].count && !i->arp[sound].down && !half ? DARK : BRIGHT : i->now.arps ? FAINT : DARK;
    lit[CHORD] = i->now.chords >> sound & 1u ? BRIGHT : i->now.chords ? FAINT : DARK;
    lit[NOTE_REPEAT] = i->now.repeats ? i->repeat.latched && !i->repeat.down && !half ? DARK : BRIGHT : DARK;
    lit[SCALE] = i->now.scales ? BRIGHT : DARK;
    if (i->tempo_set || i->beat.follows || loops_playing(&i->loops)) lit[GLOBE] = beat < TICKS_A_STEP / 2u ? tick % BAR_TICKS < TICKS_A_STEP / 2u ? BRIGHT : FAINT : DARK;
    lit[BT] = i->controls.side ? BRIGHT : v->link == SCR_LINK_THERE ? FAINT : DARK;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) if (sounds >> p & 1u && v->loop[p].sign == "BLSP"[sound]) lit[PATCH] = FAINT;
    lit[PARA] = i->station ? BRIGHT : inside_open(i) ? FAINT : DARK;
    lit[FX] = effects_open(i) ? BRIGHT : DARK;
    lit[SEQ] = i->loops.waits ? half ? BRIGHT : DARK : !sounds && i->out_mask ? BRIGHT : DARK;
    lit[PLAY] = i->loops.stopped ? FAINT : loops_playing(&i->loops) ? i->out.starts && !half ? DARK : BRIGHT : DARK;
    lit[REC] = i->loops.take != NO_PAD ? BRIGHT : free ? FAINT : DARK;
    if (mc_there(i)) lights_far(i, lit);
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (i->controls.held >> b & 1u) lit[b] = BRIGHT;
    if (i->store.both_ms && i->store.state == STORE_CLOSED) lit[OCTAVE_DOWN] = lit[OCTAVE_UP] = (i->ms - i->store.both_ms) / 125u & 1u ? DARK : BRIGHT;
}
