/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once

enum { LINK_IN_NEAR = BEAT_TICKS / 8, LINK_IN_JUMPS = BEAT_TICKS / 16 };

static void link_in_shows(instrument_t *i, uint32_t bpm)
{
    i->now.value[0][J_TEMPO] = (int16_t)((bpm - BPM_LOWEST) * (uint32_t)VALUE_TOP / (BPM_HIGHEST - BPM_LOWEST));
    if (bpm == i->follow.bpm) return;
    i->follow.bpm = bpm;
    tempo_apply(i);
    i->revision++;
}

static void link_in_yields(instrument_t *i)
{
    follow_t *f = &i->follow;
    if (!f->on) return;
    f->on = 0;
    f->bpm = f->asked = 0;
    i->out.hears = 0;
    if (i->beat.follows) beat_alone(&i->beat);
    i->revision++;
}

static void link_in_hand_tempo(instrument_t *i)
{
    follow_t *f = &i->follow;
    if (!f->views || !f->view.valid || mc_there(i)) return;
    link_in_asks(f, i->beat.bpm);
    if (!f->on) return;
    f->asked = i->beat.bpm;
    f->asked_over = f->session;
    f->asked_at = f->frames;
    i->beat.far_bpm = i->beat.bpm;
    i->beat.steer = 0;
    beat_speed(&i->beat);
    link_in_shows(i, i->beat.bpm);
}

static int32_t link_in_late(const instrument_t *i, uint32_t beat_1024) { return beat_apart((int32_t)(instrument_tick(i) - i->beat.bar) % BAR_TICKS - (int32_t)(beat_1024 * 15u / 16u)); }

static uint32_t link_in_own_pulse(const instrument_t *i)
{
    uint32_t since = instrument_tick(i) - i->loops.top;
    since = (int32_t)since < 0 ? (LINK_IN_PHRASE - (0u - since) % LINK_IN_PHRASE) % LINK_IN_PHRASE : since % LINK_IN_PHRASE;
    return (since + PULSE_TICKS / 2u) / PULSE_TICKS;
}

static void link_in_top(instrument_t *i, int64_t beat)
{
    uint32_t into = link_in_mod(beat, 16000000u) * 96u / 100000u;
    int32_t from_bar = (int32_t)(instrument_tick(i) - into - i->beat.bar) + BAR_TICKS / 2;
    int32_t bars = from_bar / BAR_TICKS - (from_bar % BAR_TICKS < 0 ? 1 : 0);
    int32_t off = (int32_t)(i->beat.bar + (uint32_t)(bars * BAR_TICKS) - i->loops.top) % LINK_IN_PHRASE;
    off = off >= LINK_IN_PHRASE / 2 ? off - LINK_IN_PHRASE : off < -LINK_IN_PHRASE / 2 ? off + LINK_IN_PHRASE : off;
    if (off) loops_top_moves(&i->loops, i->loops.top + (uint32_t)off);
}

SND_RARE static void link_in_looks(instrument_t *i)
{
    follow_t *f = &i->follow;
    f->looked = f->frames;
    if (mc_there(i)) { link_in_yields(i); return; }
    uint32_t bpm = 0;
    int64_t beat = 0;
    uint32_t source = link_in_source(f, link_in_own_pulse(i), &bpm, &beat);
    if (source == LINK_IN_NOTHING) { link_in_yields(i); return; }
    f->on = 1;
    f->session = bpm;
    i->out.hears = source == LINK_IN_MIDI_CLOCK ? f->clock.port : 0u;
    if (f->asked && (bpm != f->asked_over || f->frames - f->asked_at >= LINK_IN_ASK_HOLD)) f->asked = 0;
    if (f->asked) { link_in_shows(i, f->asked); return; }
    int rests = own_rests(i) && !i->out.runs;
    uint32_t beat_1024 = link_in_mod(beat, 4000000u) * 1024u / 1000000u;
    int32_t late = link_in_late(i, beat_1024);
    if (rests && (late > LINK_IN_JUMPS || late < -LINK_IN_JUMPS)) i->beat.lates = i->beat.late_at = 0;
    beat_heard(&i->beat, bpm, beat_1024, rests);
    link_in_shows(i, bpm);
    late = link_in_late(i, beat_1024);
    if (rests || (late < LINK_IN_NEAR && late > -LINK_IN_NEAR)) link_in_top(i, beat);
    if (rests) i->out.top = i->loops.top;
}

static void link_in_run(instrument_t *i, uint32_t frames)
{
    follow_t *f = &i->follow;
    f->frames += frames;
    link_in_takes(f);
    if ((f->on || f->views || f->clock.count) && f->frames - f->looked >= LINK_IN_LOOK) link_in_looks(i);
}
