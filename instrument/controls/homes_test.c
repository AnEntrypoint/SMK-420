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

static void the_next_sound_keeps_what_is_yours(void)
{
    anew();
    uint32_t bass = number(SOUND_BASS);
    own_set(&in, NO_HOLD, K4, 3000);
    own_set(&in, NO_HOLD, K1, 5000);
    hold(PATCH, 1); press(0); hold(PATCH, 0);
    EXPECT("the next sound of the pad is its second", number(SOUND_BASS) == snd_version_to(bass, 1));
    EXPECT("what the panel set stays", in.now.value[SOUND_BASS][J_FILTER] == 3000 && in.now.value[SOUND_BASS][J_REVERB] == 5000);
    EXPECT("what is inside is the new sound's own", in.now.value[SOUND_BASS][J_DECAY] == set_base(&in.now, SOUND_BASS, J_DECAY) && !jobs_away(&in, INSIDE, sizeof INSIDE, 0));
    EXPECT("and in the rig", rig.part[SOUND_BASS].patch.decay == set_sound(&in.now, SOUND_BASS)->patch.decay && rig.part[SOUND_BASS].patch.push == set_sound(&in.now, SOUND_BASS)->patch.push);
    EXPECT("its page of PARA is there", sound_bank(number(SOUND_BASS)) && sound_bank(bass));
    hold(PATCH, 1); press(0); press(0); press(5); hold(PATCH, 0);
    EXPECT("another sound has its own", number(SOUND_BASS) == snd_version_to(bass, 3) && in.now.sound == SOUND_LEAD && snd_version_of(number(SOUND_LEAD)) == 0u);
    hold(PATCH, 1); press(0); hold(PATCH, 0);
    EXPECT("coming back to a sound leaves it as it is", number(SOUND_BASS) == snd_version_to(bass, 3) && in.now.sound == SOUND_BASS);
    hold(BACK, 1); hold(BACK, 0);
    EXPECT("nothing was changed by that", number(SOUND_BASS) == snd_version_to(bass, 1) && in.now.value[SOUND_BASS][J_FILTER] == 3000);
}

static void the_next_kit_brings_its_own(void)
{
    anew();
    uint32_t kit = number(SOUND_DRUMS), second = snd_kit_numbered(snd_version_to(kit, 1));
    EXPECT("there is a second kit", second < SND_KITS);
    if (second >= SND_KITS) return;
    own_set(&in, NO_HOLD, K3, VALUE_TOP);
    in.now.drum[SND_RIM][K7] = 3000;
    set_t was = in.now;
    version_goes(&in, SOUND_DRUMS, 1);
    EXPECT("its pump and its rumble are its own", in.now.value[0][J_GATE_PUMP] == set_base(&in.now, 0, J_GATE_PUMP) && in.now.drum[SND_KICK][RUMBLE_KNOB] == drum_base(&in.now, SND_KICK, RUMBLE_KNOB));
    EXPECT("what the hand set stays", in.now.value[0][J_TIME] == was.value[0][J_TIME] && in.now.drum[SND_RIM][K7] == 3000);
    in.now.value[0][J_GATE_PUMP] = 1234;
    version_goes(&in, SOUND_DRUMS, 2);
    EXPECT("a pump of your own too", in.now.value[0][J_GATE_PUMP] == 1234 && number(SOUND_DRUMS) == snd_version_to(kit, 2));
}

static int leans(uint32_t sound) { for (uint32_t l = 0; l < SND_LEANS; l++) if (rig.part[sound].lean[l]) return 1; return 0; }

static void one_knob_for_all(void)
{
    anew();
    set_t was = in.now;
    own_set(&in, NO_HOLD, K4, 3000);
    EXPECT("in the middle nothing leans", in.now.value[0][J_ENERGY] == VALUE_MIDDLE && !leans(SOUND_BASS) && !rig.drums.energy);
    hold(PATCH, 1); own_set(&in, PATCH, K2, VALUE_TOP);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) EXPECT("wild: every sound bites more or opens", leans(s) && rig.part[s].lean[SND_LEAN_BITE] >= 0 && rig.part[s].lean[SND_LEAN_FILTER] >= 0);
    EXPECT("the drums are driven", rig.drums.energy == 127 && snd_drum_goal(&rig.drums, SND_SNARE, SND_DRUM_DRIVE) > 0.3f);
    EXPECT("the sounds you picked and your knobs stay", number(SOUND_BASS) == (uint32_t)was.value[SOUND_BASS][J_SOUND] && number(SOUND_DRUMS) == (uint32_t)was.value[0][J_KIT] && in.now.value[SOUND_BASS][J_FILTER] == 3000 && in.now.value[SOUND_BASS][J_BITE] == was.value[SOUND_BASS][J_BITE]);
    int most = rig.part[SOUND_LEAD].lean[SND_LEAN_BITE] + rig.part[SOUND_LEAD].lean[SND_LEAN_FILTER];
    own_set(&in, PATCH, K2, VALUE_TOP * 3 / 4);
    int some = rig.part[SOUND_LEAD].lean[SND_LEAN_BITE] + rig.part[SOUND_LEAD].lean[SND_LEAN_FILTER];
    EXPECT("half way is between", some > 0 && some < most);
    own_set(&in, PATCH, K2, 0);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) EXPECT("calm: every sound bites less or closes", leans(s) && rig.part[s].lean[SND_LEAN_BITE] <= 0 && rig.part[s].lean[SND_LEAN_FILTER] <= 0);
    EXPECT("the drums are shorter and darker", rig.drums.energy == -127 && snd_drum_goal(&rig.drums, SND_SNARE, SND_DRUM_DECAY) < 0.0f && snd_drum_goal(&rig.drums, SND_SNARE, SND_DRUM_COLOUR) < 0.0f && snd_drum_goal(&rig.drums, SND_SNARE, SND_DRUM_DRIVE) == 0.0f);
    press(0);
    EXPECT("the next sound is as calm", number(SOUND_BASS) != (uint32_t)was.value[SOUND_BASS][J_SOUND] && leans(SOUND_BASS) && in.now.value[0][J_ENERGY] == 0);
    hold(PATCH, 0);
    hold(BACK, 1); hold(BACK, 0);
    EXPECT("one undo for the whole hold", in.now.value[0][J_ENERGY] == VALUE_MIDDLE && !leans(SOUND_PAD) && !rig.drums.energy);
    hold(PATCH, 1); clicks(K2, 1); instrument_button(&in, KNOB_BANK, 1); wait(40); instrument_button(&in, KNOB_BANK, 0); hold(PATCH, 0);
    EXPECT("it can be kept on hand", in.macro[0] == sound_key(0, J_ENERGY));
    clicks(K5, 1);
    EXPECT("and played from there", in.now.value[0][J_ENERGY] > VALUE_MIDDLE && leans(SOUND_PAD));
    for (uint32_t n = 0; n < SND_VERSIONS * SND_PASSED_COUNT; n++) {
        const snd_sound_t *at = snd_sound_numbered(n / SND_PASSED_COUNT * SND_A_VERSION + SND_BANK_FIRST + n % SND_PASSED_COUNT);
        if (!at) continue;
        uint32_t s = at->patch.kind;
        in.now.value[s][J_SOUND] = (int16_t)at->number;
        for (uint32_t end = 0; end < 2u; end++) { in.now.value[0][J_ENERGY] = (int16_t)(end * VALUE_TOP); rig_sound(&rig, &in.now, s);
            int16_t was[SND_LEANS];
            memcpy(was, rig.part[s].lean, sizeof was);
            rig_energy(&rig, &in.now, s);
            EXPECT("energy reaches every sound at both ends, each in its own ranges", leans(s) && !memcmp(was, rig.part[s].lean, sizeof was));
        }
    }
}

static void steps_switch_all_on_the_beat(void)
{
    anew();
    uint32_t bass = number(SOUND_BASS);
    hold(PATCH, 1); own_set(&in, PATCH, K3, VALUE_TOP);
    EXPECT("with no loop a step is there at once", in.now.value[0][J_ENERGY] == VALUE_TOP && leans(SOUND_BASS) && rig.drums.energy == 127);
    EXPECT("the sounds stay the ones you picked", number(SOUND_BASS) == bass);
    own_set(&in, PATCH, K3, 0);
    EXPECT("soft", in.now.value[0][J_ENERGY] == 0 && rig.drums.energy == -127);
    own_set(&in, PATCH, K3, VALUE_MIDDLE);
    EXPECT("medium is the sound as it is", in.now.value[0][J_ENERGY] == VALUE_MIDDLE && !leans(SOUND_BASS) && !rig.drums.energy);
    own_set(&in, PATCH, K2, VALUE_TOP);
    EXPECT("the smooth knob takes the steps with it", job_place(J_STEPS, in.now.value[0][J_STEPS]) == 2u);
    hold(PATCH, 0);
    hold(BACK, 1); hold(BACK, 0);
    EXPECT("one undo for both", in.now.value[0][J_ENERGY] == VALUE_MIDDLE && job_place(J_STEPS, in.now.value[0][J_STEPS]) == 1u && !leans(SOUND_BASS));
    press(0); instrument_key(&in, 0, 100); wait(60); instrument_key(&in, 0, 0); wait(900); press(0);
    wait(1200);
    EXPECT("a loop plays", plays(&in));
    while ((instrument_tick(&in) - in.loops.top) % TICKS_A_BEAT < TICKS_A_BEAT / 4u || (instrument_tick(&in) - in.loops.top) % TICKS_A_BEAT > TICKS_A_BEAT / 2u) wait(5);
    hold(PATCH, 1);
    while ((instrument_tick(&in) - in.loops.top) % TICKS_A_BEAT < TICKS_A_BEAT / 4u || (instrument_tick(&in) - in.loops.top) % TICKS_A_BEAT > TICKS_A_BEAT / 2u) wait(5);
    own_set(&in, PATCH, K3, VALUE_TOP);
    uint32_t beat = (instrument_tick(&in) - in.loops.top) / TICKS_A_BEAT;
    EXPECT("while it plays a step waits", in.now.value[0][J_ENERGY] == VALUE_MIDDLE && !leans(SOUND_BASS));
    while ((instrument_tick(&in) - in.loops.top) / TICKS_A_BEAT == beat) { EXPECT("until the beat", !leans(SOUND_BASS) || (instrument_tick(&in) - in.loops.top) % TICKS_A_BEAT > TICKS_A_BEAT * 9u / 10u); wait(5); }
    wait(10);
    EXPECT("and lands on it", in.now.value[0][J_ENERGY] == VALUE_TOP && leans(SOUND_BASS) && leans(SOUND_PAD) && rig.drums.energy == 127);
    own_set(&in, PATCH, K3, 0); own_set(&in, PATCH, K2, 12000);
    wait(1500);
    EXPECT("the smooth knob wins over a step that waits", in.now.value[0][J_ENERGY] == 12000);
    hold(PATCH, 0);
    hold(PATCH, 1); clicks(K3, 1); instrument_button(&in, KNOB_BANK, 1); wait(40); instrument_button(&in, KNOB_BANK, 0); hold(PATCH, 0);
    EXPECT("the switch can be kept on hand", in.macro[0] == sound_key(0, J_STEPS));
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
            if (at) { sounds++; EXPECT("the same pad again plays its next sound", in.now.value[pad / 4u][J_SOUND] == (int32_t)number && snd_sound_numbered(number)->patch.kind == at->patch.kind && snd_sound_numbered(number)->home == at->home); }
            else { kits++; EXPECT("the same pad again plays its next kit", in.now.value[0][J_KIT] == (int32_t)number && SND_KIT_HOME[snd_kit_numbered(number)] == SND_KIT_HOME[kit]); }
        }
        if (at || kit < SND_KITS) { instrument_pad(&in, pad, 100); wait(5); instrument_pad(&in, pad, 0); EXPECT("and then the original", (uint32_t)(at ? in.now.value[pad / 4u][J_SOUND] : in.now.value[0][J_KIT]) == (at ? at->number : SND_KIT_NUMBER[kit])); }
        else EXPECT("an empty place does nothing", !memcmp(&was, &in.now, sizeof was) && in.loops.take == NO_PAD);
    }
    in.now.value[0][J_KIT] = 9999;
    EXPECT("a kit that is gone is a real one", set_kit(&in.now) < SND_KITS && SND_KIT_NUMBER[set_kit(&in.now)] != 0);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) { in.now.value[s][J_SOUND] = 9999; EXPECT("a sound that is gone is a real one", sound_there(s, set_sound(&in.now, s)->number)); }
    EXPECT("all that passed can be reached", sounds == SND_SOUNDS - SND_KINDS * SND_STYLES && kits == SND_PASSED_KITS);
    the_next_sound_keeps_what_is_yours();
    the_next_kit_brings_its_own();
    one_knob_for_all();
    steps_switch_all_on_the_beat();
    the_build_up();
    printf("homes: %u sounds, %u kits, %u of %u checks failed\n", sounds, kits, bad, checks);
    return bad != 0;
}
