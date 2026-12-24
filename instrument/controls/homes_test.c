/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "test_homes.h"
#include "instrument.h"
#include <stdio.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms, frames, checks, bad;
static float left[SND_BLOCK], right[SND_BLOCK];
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static void wait(uint32_t more) { for (uint32_t until = ms + more; ms < until;) { frames += SND_BLOCK; ms = (uint32_t)((uint64_t)frames * 17u / 750u); instrument_run(&in, ms, SND_BLOCK); snd_rig_block(&rig, left, right, SND_BLOCK); } }
static int old_sound(uint32_t number) { return number <= SND_KINDS * SND_STYLES; }
static int old_kit(uint32_t number) { return number <= SND_STYLES; }

int main(void)
{
    uint32_t sounds = 0, kits = 0;
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    wait(3000);
    for (uint32_t place = 0; place < 4u; place++) {
        for (uint32_t s = 0; s < SOUND_DRUMS; s++) EXPECT("A1 to A4 hold no old sound", !old_sound((uint32_t)in.moment[place].value[s][J_SOUND]) && sound_there(s, (uint32_t)in.moment[place].value[s][J_SOUND]));
        EXPECT("and a real kit", SND_KIT_NUMBER[set_kit(&in.moment[place])] != 0);
        for (uint32_t s = 0; s < SOUND_DRUMS; s++) { const snd_sound_t *own = snd_sound_at(s, place, 0); EXPECT("the family's own first when it is there", !own || own->number == in.moment[place].value[s][J_SOUND]); }
    }
    in.now.value[0][J_FAMILY] = 0;
    EXPECT("PATCH opens on a family with sounds", in.families >> patch_page(&in) & 1u);
    instrument_button(&in, PATCH, 1);
    for (uint32_t page = 0; page <= PATCHES_KITS; page++) for (uint32_t pad = 0; pad < PAD_COUNT; pad++) {
        in.now.value[0][J_FAMILY] = (int16_t)place_value(J_FAMILY, page);
        if (patch_page(&in) != page) {
            uint32_t filled = 0;
            for (uint32_t p = 0; p < PAD_COUNT; p++) filled += page < PATCHES_KITS && snd_sound_at(p / 4u, page, p % 4u) != 0;
            EXPECT("only an empty family is left out", page < PATCHES_KITS && !filled);
            break;
        }
        set_t was = in.now;
        const snd_sound_t *at = page < PATCHES_KITS ? snd_sound_at(pad / 4u, page, pad % 4u) : 0;
        uint32_t kit = page == PATCHES_KITS ? snd_kit_at(pad / 4u, pad % 4u) : (uint32_t)SND_KITS;
        instrument_pad(&in, pad, 100);
        wait(5);
        instrument_pad(&in, pad, 0);
        if (at) { sounds++; EXPECT("a passed sound is played", !old_sound(at->number) && in.now.value[pad / 4u][J_SOUND] == at->number && in.now.sound == pad / 4u && at->name[0]); }
        else if (kit < SND_KITS) { kits++; EXPECT("a passed kit is played", !old_kit(SND_KIT_NUMBER[kit]) && in.now.value[0][J_KIT] == SND_KIT_NUMBER[kit]); }
        else EXPECT("an empty place does nothing", !memcmp(&was, &in.now, sizeof was) && in.loops.take == NO_PAD);
    }
    in.now.value[0][J_KIT] = 9999;
    EXPECT("a kit that is gone is a real one", set_kit(&in.now) < SND_KITS && SND_KIT_NUMBER[set_kit(&in.now)] != 0);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_SOUND] = 9999; EXPECT("a sound that is gone is a real one", sound_there(s, set_sound(&in.now, s)->number)); }
    EXPECT("all that passed can be reached", sounds == SND_SOUNDS - SND_KINDS * SND_STYLES && kits == SND_PASSED_KITS);
    printf("homes: %u sounds, %u kits, %u of %u checks failed\n", sounds, kits, bad, checks);
    return bad != 0;
}
