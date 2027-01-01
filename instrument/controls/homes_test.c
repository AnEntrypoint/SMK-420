/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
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

static void press(uint32_t pad) { instrument_pad(&in, pad, 100); wait(20); instrument_pad(&in, pad, 0); wait(20); }
static void hold(uint32_t button, int on) { instrument_button(&in, button, on); wait(on ? 300 : 20); }
static void clicks(uint32_t knob, int32_t way) { for (uint32_t n = 0; n < 4u; n++) { instrument_turn(&in, knob, way * TURN_SLOW); wait(12); } wait(450); }
static void anew(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms = frames = 0;
    wait(3000);
}
static uint32_t number(uint32_t sound) { return (uint32_t)(sound < SOUND_DRUMS ? in.now.value[sound][J_SOUND] : in.now.value[0][J_KIT]); }

static void versions_keep_what_is_yours(void)
{
    anew();
    uint32_t bass = number(SOUND_BASS);
    own_set(&in, NO_HOLD, K4, 3000);
    own_set(&in, NO_HOLD, K1, 5000);
    hold(PATCH, 1); press(0); hold(PATCH, 0);
    EXPECT("the next version is the soft one", number(SOUND_BASS) == snd_version_to(bass, 1));
    EXPECT("what the panel set stays", in.now.value[SOUND_BASS][J_FILTER] == 3000 && in.now.value[SOUND_BASS][J_REVERB] == 5000);
    EXPECT("what is inside is the version's own", in.now.value[SOUND_BASS][J_DECAY] == set_base(&in.now, SOUND_BASS, J_DECAY) && !jobs_away(&in, INSIDE, sizeof INSIDE, 0));
    EXPECT("and in the rig", rig.part[SOUND_BASS].patch.decay == set_sound(&in.now, SOUND_BASS)->patch.decay && rig.part[SOUND_BASS].patch.push == set_sound(&in.now, SOUND_BASS)->patch.push);
    EXPECT("its page of PARA is the same", sound_bank(number(SOUND_BASS)) == sound_bank(bass) && sound_bank(bass));
    hold(PATCH, 1); press(0); press(0); press(5); hold(PATCH, 0);
    EXPECT("another sound has its own", number(SOUND_BASS) == snd_version_to(bass, 3) && in.now.sound == SOUND_LEAD && snd_version_of(number(SOUND_LEAD)) == 0u);
    hold(PATCH, 1); press(0); hold(PATCH, 0);
    EXPECT("coming back to a sound leaves its version", number(SOUND_BASS) == snd_version_to(bass, 3) && in.now.sound == SOUND_BASS);
    hold(BACK, 1); hold(BACK, 0);
    EXPECT("nothing was changed by that", number(SOUND_BASS) == snd_version_to(bass, 1) && in.now.value[SOUND_BASS][J_FILTER] == 3000);
}

static void one_knob_for_all(void)
{
    anew();
    uint32_t were[SOUND_COUNT];
    for (uint32_t s = 0; s < SOUND_COUNT; s++) were[s] = number(s);
    own_set(&in, NO_HOLD, K4, 3000);
    hold(PATCH, 1); clicks(K2, 1);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) EXPECT("one click up: each sound is its hard one", number(s) == snd_version_to(were[s], 2));
    EXPECT("with the filter where it was", in.now.value[SOUND_BASS][J_FILTER] == 3000);
    clicks(K2, 1);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) EXPECT("two: its wild one", number(s) == snd_version_to(were[s], 3));
    clicks(K2, -1); clicks(K2, -1); clicks(K2, -1);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) EXPECT("all the way down: its soft one", number(s) == snd_version_to(were[s], 1));
    EXPECT("the kit has the same version where there is one", number(SOUND_DRUMS) == snd_version_to(were[SOUND_DRUMS], 1) || snd_kit_numbered(snd_version_to(were[SOUND_DRUMS], 1)) >= SND_KITS);
    hold(PATCH, 0);
    hold(BACK, 1); hold(BACK, 0);
    for (uint32_t s = 0; s < SOUND_COUNT; s++) EXPECT("one undo for the whole hold", number(s) == were[s]);
    hold(PATCH, 1); clicks(K2, 1); instrument_button(&in, KNOB_BANK, 1); wait(40); instrument_button(&in, KNOB_BANK, 0); hold(PATCH, 0);
    EXPECT("it can be kept on hand", in.macro[0] == sound_key(0, J_ENERGY));
    clicks(K5, 1);
    EXPECT("and played from there", number(SOUND_PAD) == snd_version_to(were[SOUND_PAD], 3));
}

static void the_build_up(void)
{
    anew();
    hold(KNOB_BANK, 1);
    int32_t last_filter = -1, last_noise = -1;
    uint32_t last_roll = 0, rolls = 0;
    for (int32_t at = 0; at <= VALUE_TOP; at += VALUE_TOP / 64) {
        own_set(&in, KNOB_BANK, K6, at);
        int32_t filter = built(&in.now, J_ALL_FILTER, in.now.value[0][J_ALL_FILTER]), noise = built(&in.now, J_NOISE, in.now.value[0][J_NOISE]);
        uint32_t roll = built_roll(&in.now);
        EXPECT("it only ever rises", filter >= last_filter && noise >= last_noise && roll >= last_roll);
        rolls += roll != last_roll;
        last_filter = filter; last_noise = noise; last_roll = roll;
    }
    EXPECT("the rolls double three times", rolls == 3u && last_roll == 4u);
    EXPECT("the filter stays under half a kilohertz", last_filter > VALUE_MIDDLE + 3000 && last_filter < VALUE_MIDDLE + 5000);
    EXPECT("the knobs it moves with keep their own values", in.now.value[0][J_ALL_FILTER] == VALUE_MIDDLE && !in.now.value[0][J_NOISE] && !in.now.value[0][J_ROLL]);
    own_set(&in, KNOB_BANK, K5, VALUE_TOP);
    EXPECT("a knob that is further stays further", built(&in.now, J_NOISE, VALUE_TOP) == VALUE_TOP);
    hold(KNOB_BANK, 0);
    instrument_button(&in, KNOB_BANK, 1); wait(40); instrument_button(&in, KNOB_BANK, 0); wait(40);
    EXPECT("one tap drops all of it", !in.now.value[0][J_BUILD] && !in.now.value[0][J_NOISE] && built(&in.now, J_ALL_FILTER, VALUE_MIDDLE) == VALUE_MIDDLE && !built_roll(&in.now));
    hold(KNOB_BANK, 1); own_set(&in, KNOB_BANK, K6, VALUE_TOP); wait(200); hold(KNOB_BANK, 0);
    for (uint32_t n = 0; n < 8u; n++) { instrument_key(&in, 1, 100); wait(60); instrument_key(&in, 1, 0); wait(190); }
    EXPECT("what is played rolls", in.again_on && in.again_length == TICKS_A_BEAT / 8u);
}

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
        if (at && in.now.value[pad / 4u][J_SOUND] == at->number) in.now.value[pad / 4u][J_SOUND] = 1 + (int16_t)(pad / 4u * SND_STYLES);
        if (kit < SND_KITS && in.now.value[0][J_KIT] == SND_KIT_NUMBER[kit]) in.now.value[0][J_KIT] = 1;
        instrument_pad(&in, pad, 100);
        wait(5);
        instrument_pad(&in, pad, 0);
        if (at) { sounds++; EXPECT("a passed sound is played", !old_sound(at->number) && in.now.value[pad / 4u][J_SOUND] == at->number && in.now.sound == pad / 4u && at->name[0]); }
        else if (kit < SND_KITS) { kits++; EXPECT("a passed kit is played", !old_kit(SND_KIT_NUMBER[kit]) && in.now.value[0][J_KIT] == SND_KIT_NUMBER[kit]); }
        for (uint32_t version = 1; version < SND_VERSIONS && (at || kit < SND_KITS); version++) {
            uint32_t number = snd_version_to(at ? at->number : SND_KIT_NUMBER[kit], version);
            if (!at && snd_kit_numbered(number) >= SND_KITS) continue;
            instrument_pad(&in, pad, 100);
            wait(5);
            instrument_pad(&in, pad, 0);
            if (at) { sounds++; EXPECT("the same pad again plays its next version", in.now.value[pad / 4u][J_SOUND] == (int32_t)number && snd_sound_numbered(number)->patch.kind == at->patch.kind && snd_sound_numbered(number)->home == at->home); }
            else { kits++; EXPECT("the same pad again plays the kit's next version", in.now.value[0][J_KIT] == (int32_t)number && SND_KIT_HOME[snd_kit_numbered(number)] == SND_KIT_HOME[kit]); }
        }
        if (at || kit < SND_KITS) { instrument_pad(&in, pad, 100); wait(5); instrument_pad(&in, pad, 0); EXPECT("and then the original", (uint32_t)(at ? in.now.value[pad / 4u][J_SOUND] : in.now.value[0][J_KIT]) == (at ? at->number : SND_KIT_NUMBER[kit])); }
        else EXPECT("an empty place does nothing", !memcmp(&was, &in.now, sizeof was) && in.loops.take == NO_PAD);
    }
    in.now.value[0][J_KIT] = 9999;
    EXPECT("a kit that is gone is a real one", set_kit(&in.now) < SND_KITS && SND_KIT_NUMBER[set_kit(&in.now)] != 0);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_SOUND] = 9999; EXPECT("a sound that is gone is a real one", sound_there(s, set_sound(&in.now, s)->number)); }
    EXPECT("all that passed can be reached", sounds == SND_SOUNDS - SND_KINDS * SND_STYLES && kits == SND_PASSED_KITS);
    versions_keep_what_is_yours();
    one_knob_for_all();
    the_build_up();
    printf("homes: %u sounds, %u kits, %u of %u checks failed\n", sounds, kits, bad, checks);
    return bad != 0;
}
