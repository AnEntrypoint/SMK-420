/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>

enum { KEY_COUNT = 37, LOW_KEYS = 12, OCTAVES_MOST = 3, KEY_BASE = 24, GOES_NOWHERE = 0, GOES_SOUND, GOES_DRUM, GOES_KO, GOES_FAR_KEYS, GOES_FAR_DRUMS };

typedef struct { uint8_t goes, note, sound; } went_t;
typedef struct {
    went_t went[KEY_COUNT];
    int8_t octave;
    uint8_t drums_low, out, far, last_was_out, sound;
} route_t;

static void route_start(route_t *r) { *r = (route_t){.drums_low = 1}; }

static went_t route_key(const route_t *r, uint32_t key)
{
    if (r->drums_low && key < LOW_KEYS) {
        if (r->out) return (went_t){GOES_KO, (uint8_t)(36u + key), 0};
        if (r->far) return (went_t){GOES_FAR_DRUMS, (uint8_t)(52u + key), 0};
        return (went_t){GOES_DRUM, (uint8_t)key, 0};
    }
    int32_t note = KEY_BASE + (int32_t)key + 12 * r->octave;
    if (!r->drums_low && r->out && (!r->far || r->last_was_out)) {
        note += 12;
        return note < 0 || note > 127 ? (went_t){0, 0, 0} : (went_t){GOES_KO, (uint8_t)note, 0};
    }
    if (note < 0 || note > 127) return (went_t){0, 0, 0};
    return r->far ? (went_t){GOES_FAR_KEYS, (uint8_t)note, 0} : (went_t){GOES_SOUND, (uint8_t)note, r->sound};
}

static went_t route_press(route_t *r, uint32_t key) { return r->went[key] = route_key(r, key); }
static went_t route_release(route_t *r, uint32_t key) { went_t w = r->went[key]; r->went[key] = (went_t){0, 0, 0}; return w; }
static void route_out(route_t *r, int on) { r->out = on != 0; if (on) r->last_was_out = 1; }
static void route_far(route_t *r, int on) { r->far = on != 0; if (on) r->last_was_out = 0; }
static void route_octave(route_t *r, int by) { int to = r->octave + by; if (to >= -OCTAVES_MOST && to <= OCTAVES_MOST) r->octave = (int8_t)to; }
