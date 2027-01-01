/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

static int far_macro(uint32_t key) { return (key & MACRO_FAR) != 0u; }
static uint32_t far_macro_hold(uint32_t key) { uint32_t hold = key >> 8 & 31u; return hold < BUTTON_COUNT ? hold : (uint32_t)NO_HOLD; }

static __attribute__((noinline)) uint32_t macro_of(const instrument_t *i, uint32_t hold, uint32_t control)
{
    uint32_t place = control - K5, key = hold == NO_HOLD && place < MACROS ? i->macro[place] : 0u;
    if (!key || (far_macro(key) && !mc_there(i)) || strip_pad(i, hold, control) != NOBODY || drum_in_hand(i) != NOBODY) return 0;
    return key;
}

static what_t what_of(uint32_t key)
{
    if (key < KEY_DRUMS) return (what_t){WHAT_VALUE, (uint8_t)(key / JOB_ROOM), (uint8_t)(key % JOB_ROOM), 0};
    if (key < KEY_LOOPS) return (what_t){WHAT_DRUM, 0, (uint8_t)((key - KEY_DRUMS) % CONTROL_COUNT), (uint8_t)((key - KEY_DRUMS) / CONTROL_COUNT)};
    return (what_t){WHAT_PADS, 0, (uint8_t)job_of_key(key), (uint8_t)((key - KEY_LOOPS) / OWN_ROOM)};
}

SND_RARE static uint32_t macro_offers(const instrument_t *i)
{
    uint32_t hold = controls_hold(&i->controls), control = i->hand_control - 1u, pad = pad_in_hand(i), drum = drum_in_hand(i);
    if (control >= CONTROL_COUNT || hold == BACK || (hold == NO_HOLD && pad == NOBODY && drum == NOBODY)) return 0;
    uint32_t from = hold != NO_HOLD ? i->controls.since[hold] : pad != NOBODY ? i->pad_ms[pad] : i->drum_held_ms;
    if ((int32_t)(i->hand_turned_ms - from) < 0) return 0;
    if (mc_has(i, hold, control)) {
        if (hold == FADER_BANK || (control >= CONTROL_KNOBS && hold != PARA) || far_missing(&i->far, hold, mc_control(i, hold, control))) return 0;
        return MACRO_FAR | (hold == NO_HOLD ? 31u : hold) << 8 | control;
    }
    what_t w = what_at(i, hold, control);
    uint32_t key = key_of(i, &w, control);
    if (key == NO_KEY || key >= KEY_LIVE) return 0;
    return key < KEY_DRUMS && (!w.job || w.job == J_FAMILY || w.job == J_SOUND || w.job == J_KIT || w.job >= J_IN_SET) ? 0u : key;
}

static uint32_t macro_place(const instrument_t *i, uint32_t key) { uint32_t n = 0; while (n < MACROS && i->macro[n] != key) n++; return n; }
static int macros_any(const instrument_t *i) { return (i->macro[0] | i->macro[1] | i->macro[2] | i->macro[3]) != 0; }

SND_RARE static void macro_put(instrument_t *i, uint32_t place, uint32_t key)
{
    change_keep(i, KEY_MACRO + place, NO_PAD, (int16_t)i->macro[place]);
    i->macro[place] = (uint16_t)key;
}

SND_RARE static void macro_keeps(instrument_t *i, uint32_t key, uint32_t stays)
{
    uint32_t there = macro_place(i, key), free = macro_place(i, 0);
    i->macro_key = (uint16_t)key;
    i->macro_stays = (uint8_t)(stays + 1u);
    i->macro_asks = i->macro_new = 0;
    if (there >= MACROS && free >= MACROS) { i->macro_asks = 1; says(i, SAYS_KNOBS_FULL, NOBODY); return; }
    i->loops.step++;
    i->macro_last = 1;
    if (there < MACROS) { macro_put(i, there, 0); says(i, SAYS_KNOB_FREED, there); return; }
    macro_put(i, free, key);
    i->macro_new = (uint8_t)(free + 1u);
    says(i, SAYS_KNOB_KEPT, free);
}

SND_RARE static void macros_clear(instrument_t *i, uint32_t only)
{
    for (uint32_t n = 0; n < MACROS; n++) if (i->macro[n] && (only == NOBODY || only == n)) macro_put(i, n, 0);
    says(i, only == NOBODY ? SAYS_KNOBS_FREED : SAYS_KNOB_FREED, only);
}

static void macros_aside(instrument_t *i) { for (uint32_t n = 0; n < MACROS; n++) { i->macro_aside[n] = i->macro[n]; i->macro[n] = 0; } }
static void macros_swap(instrument_t *i) { for (uint32_t n = 0; n < MACROS; n++) { uint16_t was = i->macro[n]; i->macro[n] = i->macro_aside[n]; i->macro_aside[n] = was; } }

SND_RARE static void macro_pressed(instrument_t *i, uint32_t button)
{
    uint32_t hold = controls_hold(&i->controls), pair = button == FADER_BANK ? hold == KNOB_BANK : button == KNOB_BANK && hold == FADER_BANK, key;
    i->macro_waits = 0;
    if (button != KNOB_BANK && !pair) return;
    if (hold == BACK) {
        uint32_t turned = (uint32_t)i->hand_control - 1u - K5;
        if (!macros_any(i)) return;
        i->macro_took = i->macro_last = 1;
        i->loops.step++;
        macros_clear(i, turned < MACROS && i->macro[turned] && (int32_t)(i->hand_turned_ms - i->controls.since[BACK]) >= 0 ? turned : (uint32_t)NOBODY);
        return;
    }
    key = macro_offers(i);
    if (!key) return;
    if (pair) { i->macro_key = (uint16_t)key; i->macro_waits = (uint8_t)(button + 1u); return; }
    i->macro_took = 1;
    macro_keeps(i, key, hold == NO_HOLD || macro_place(i, key) < MACROS || macro_place(i, 0) < MACROS ? (uint32_t)KNOB_BANK : hold);
}

SND_RARE static void macro_let_go(instrument_t *i, uint32_t button)
{
    uint32_t waits = i->macro_waits;
    i->macro_waits = 0;
    if (button == KNOB_BANK) i->macro_took = 0;
    if (i->macro_stays == button + 1u) i->macro_stays = i->macro_new = i->macro_asks = 0;
    if (waits == button + 1u) macro_keeps(i, i->macro_key, button == KNOB_BANK ? FADER_BANK : KNOB_BANK);
}

SND_RARE static void macro_goes(instrument_t *i, uint32_t to)
{
    uint32_t from = i->macro_new - 1u, was = i->macro[to];
    if (from == to) return;
    if (i->macro_asks ? macro_place(i, i->macro_key) < MACROS : i->macro[from] != i->macro_key) { i->macro_asks = i->macro_new = 0; return; }
    if (i->macro_asks) { i->loops.step++; macro_put(i, to, i->macro_key); }
    else { macro_put(i, to, i->macro_key); macro_put(i, from, was); }
    i->macro_asks = 0;
    i->macro_last = 1;
    i->macro_new = (uint8_t)(to + 1u);
    says(i, SAYS_KNOB_KEPT, to);
}

static int macro_chosen(instrument_t *i, uint32_t knob)
{
    if (!(i->macro_new || i->macro_asks) || knob < K5 || (knob + 1u == i->hand_control && knob_turns(i, knob))) return 0;
    macro_goes(i, knob - K5);
    return 1;
}

SND_RARE static int turn_places(instrument_t *i, uint32_t hold, uint32_t knob, int32_t by);
SND_RARE static void macro_turns(instrument_t *i, uint32_t hold, uint32_t knob, int32_t by, uint32_t key)
{
    uint32_t of = far_macro_hold(key), control = key & 15u;
    controls_touch(&i->controls, hold);
    if (far_macro(key)) {
        if (hold != BACK) { mc_knob(i, of, control, by); return; }
        uint32_t shown = mc_control(i, of, control), job = job_at(far_page_of(of), SIDE_MC420, control);
        int32_t back = (shown & FAR_OF_STATION ? VALUE_MIDDLE : job_base(job)) - far_value(&i->far, of, shown);
        if (back && !far_missing(&i->far, of, shown)) { mc_turned(i, of, control, back); mc_sends_turn(i, of, control, back); }
        return;
    }
    if (of_loop(key) && !loop_full(&i->loops.loop[(key - KEY_LOOPS) / OWN_ROOM])) return;
    if (turn_places(i, hold, knob, by)) return;
    int32_t value = own_get(i, NO_HOLD, knob) + by, most = key == J_FEEDBACK ? FEEDBACK_FALLS_TO : VALUE_TOP;
    own_set(i, hold, knob, value < 0 ? 0 : value > most ? most : value);
}
