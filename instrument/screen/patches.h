/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "live.h"

#if defined SND_LOOKS && defined SEEN_PATCHES
enum { PATCH_KITS = SND_FAMILIES, PATCH_MINE, PATCH_PAGES, PATCH_MINES = 6 };
_Static_assert(SND_FAMILIES == 4 && SND_FAMILY_PLACES == 4 && SCREEN_PATCHES == 16, "a page has sixteen places");
_Static_assert(SND_DRUMS == 12 && (uint32_t)SND_KINDS == 4u, "twelve drums, four kinds of sound");
#ifndef ZEROED_AT_START
#define ZEROED_AT_START ".pool"
#endif
static struct { screen_patch_t patch[SCREEN_PATCHES]; screen_drum_t drum[12]; const char *of_pad[SND_VERSIONS]; uint32_t kit, named; } screen_kept __attribute__((section(ZEROED_AT_START)));

static void screen_patch_is(uint32_t place, const char *name, const uint8_t look[3], char sign)
{
    screen_patch_t *to = &screen_kept.patch[place];
    memset(to, 0, sizeof *to);
    scr_say(to->name, sizeof to->name, name);
    to->bright = look[0];
    to->lasts = look[1];
    to->moves = look[2];
    to->sign = (uint8_t)sign;
}

static void screen_patches(const instrument_t *i, screen_view_t *v)
{
    static const char PAGE_NAME[PATCH_PAGES][8] = {"PSY", "PSYDUB", "ROOTS", "DEEP", "KITS", "MINE"}, SIGN_OF_KIND[4] = {'B', 'L', 'S', 'P'}, MINE_NAME[PATCH_MINES][8] = {"MINE 1", "MINE 2", "MINE 3", "MINE 4", "MINE 5", "MINE 6"};
    static const uint8_t PLAIN[3] = {128, 100, 0};
    uint32_t kit = kit_now(i);
    if (kit < SND_KITS && screen_kept.kit != kit + 1u) {
        screen_kept.named = 0;
        for (uint32_t d = 0; d < 12u; d++) {
            const snd_drum_t *from = &SND_KIT[kit][d];
            memset(&screen_kept.drum[d], 0, sizeof screen_kept.drum[d]);
            scr_say(screen_kept.drum[d].name, sizeof screen_kept.drum[d].name, from->name);
            screen_kept.named += from->name[0] != 0;
            screen_kept.drum[d].kind = from->stuff;
            screen_kept.drum[d].lasts = from->lasts;
        }
        screen_kept.kit = kit + 1u;
    }
    v->drum = screen_kept.kit && screen_kept.named ? screen_kept.drum : 0;
    v->patch = 0;
    if (v->page != PAGE_PATCH || v->side) return;
    uint32_t page = patch_page(i) % PATCH_PAGES, number = patch_number(i), mine = patch_mine(i);
    v->patch = screen_kept.patch;
    v->patches = SCREEN_PATCHES;
    v->patch_now = SCR_NOBODY;
    v->version = (uint8_t)snd_version_of(number);
    v->of_pad = 0;
    v->family_now = (uint8_t)__builtin_popcount(patch_there(i) & ((1u << page) - 1u));
    v->families = (uint8_t)patch_pages(i);
    v->family_name = PAGE_NAME[page];
    for (uint32_t p = 0; p < SCREEN_PATCHES; p++) {
        const snd_sound_t *sound = page < PATCH_KITS ? patch_sound_at(p / 4u, page, p % 4u) : 0;
        uint32_t of = page == PATCH_KITS ? patch_kit_at(p / 4u, p % 4u) : SND_KITS;
        if (sound) screen_patch_is(p, sound->name, sound->look, SIGN_OF_KIND[p / 4u]);
        else if (of < SND_KITS) screen_patch_is(p, SND_KIT_NAME[of], SND_KIT_LOOK[of], 'D');
        else if (page == PATCH_MINE && p < PATCH_MINES && mine >> p & 1u) screen_patch_is(p, MINE_NAME[p], PLAIN, 'L');
        else memset(&screen_kept.patch[p], 0, sizeof screen_kept.patch[p]);
        if (!((sound && sound->number == snd_base_of(number)) || (of < SND_KITS && SND_KIT_NUMBER[of] == snd_base_of(number)))) continue;
        v->patch_now = (uint8_t)p;
        for (uint32_t version = 0; version < SND_VERSIONS; version++) {
            const snd_sound_t *at = sound ? snd_sound_numbered(snd_version_to(number, version)) : 0;
            uint32_t beside = sound ? (uint32_t)SND_KITS : snd_kit_numbered(snd_version_to(number, version));
            screen_kept.of_pad[version] = at ? at->name : beside < SND_KITS ? SND_KIT_NAME[beside] : "";
        }
        v->of_pad = screen_kept.of_pad;
    }
}
#else
static void screen_patches(const instrument_t *i, screen_view_t *v) { (void)i; (void)v; }
#endif
