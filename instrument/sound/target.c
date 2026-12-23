/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "rig.h"

void sound_start(snd_rig_t *r, uint8_t *tape, uint32_t bytes, int16_t *room) { snd_rig_start(r, tape, bytes, room); }
void sound_track(snd_rig_t *r, uint32_t track, uint32_t frames) { snd_rig_track(r, track, frames); }
void sound_mix(snd_rig_t *r, float *left, float *right, uint32_t frames) { snd_rig_mix(r, left, right, frames); }
void sound_effects(snd_rig_t *r, uint32_t frames) { snd_rig_effects(r, frames); }
void sound_mix_apart(snd_rig_t *r, float *left, float *right, uint32_t frames) { snd_rig_mix_apart(r, left, right, frames); }
void sound_set(snd_rig_t *r, uint32_t track, uint32_t control, int32_t value) { snd_rig_set(r, track, control, value); }
void sound_shared(snd_rig_t *r, uint32_t control, int32_t value) { snd_rig_shared(r, control, value); }
void sound_on(snd_rig_t *r, uint32_t kind, uint32_t note, uint32_t velocity) { snd_part_on(&r->part[kind], note, velocity); }
void sound_off(snd_rig_t *r, uint32_t kind, uint32_t note) { snd_part_off(&r->part[kind], note); }
void sound_hit(snd_rig_t *r, uint32_t drum, uint32_t velocity) { snd_rig_hit(r, drum, velocity); }
void sound_choose(snd_rig_t *r, uint32_t kind, uint32_t style) { snd_rig_sound(r, kind, style); snd_rig_kit(r, style); }
void sound_throw(snd_rig_t *r, uint32_t what, uint32_t kind, int on) { snd_rig_throw(r, what, kind, on); }
void sound_moves(snd_rig_t *r, uint32_t kind, uint32_t what, uint32_t wave) { snd_part_moves(&r->part[kind], what); snd_part_wave(&r->part[kind], wave); }
void sound_tempo(snd_rig_t *r, float beat) { snd_rig_tempo(r, beat); }
