/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include "../sound/rig.h"

static uint16_t kit_echo[SND_KITS][3];
static uint8_t faked, there[SND_FAMILIES][SND_FAMILY_PLACES];
static int fake_there(uint32_t family, uint32_t place) { return family < SND_FAMILIES && place < SND_FAMILY_PLACES && there[family][place]; }
static const snd_sound_t *fake_sound_at(uint32_t kind, uint32_t family, uint32_t place)
{
    if (!faked) return snd_sound_at(kind, family, place);
    return fake_there(family, place) ? snd_sound(kind, family * SND_FAMILY_PLACES + place) : 0;
}
static uint32_t fake_kit_at(uint32_t family, uint32_t place)
{
    if (!faked) return snd_kit_at(family, place);
    return fake_there(family, place) ? (family * SND_FAMILY_PLACES + place) % SND_KITS : (uint32_t)SND_KITS;
}
#define SOUND_AT fake_sound_at
#define KIT_AT fake_kit_at
#define KIT_ECHO kit_echo
#include "values.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static int near_to(float a, float b, float by) { return a - b <= by && b - a <= by; }

static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static set_t s, was;

static void fresh_rig(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
}

static void fresh_set(uint32_t kit_number)
{
    memset(&s, 0, sizeof s);
    s.value[0][J_KIT] = (int16_t)kit_number;
}

static void numbers(void)
{
    EXPECT("log of a half", near_to(log2_of(0.5f), -1.0f, 0.02f));
    EXPECT("log of one and a half", near_to(log2_of(1.5f), 0.585f, 0.02f));
    EXPECT("log of five", near_to(log2_of(5.0f), 2.322f, 0.02f));
    EXPECT("log of much", near_to(log2_of(1000.0f), 9.966f, 0.02f));
    EXPECT("nothing has the log of the floor", near_to(log2_of(0.0f), -29.897f, 0.05f) && near_to(log2_of(-5.0f), -29.897f, 0.05f));
    EXPECT("roots", near_to(root_of(4.0f), 2.0f, 0.001f) && near_to(root_of(0.25f), 0.5f, 0.0001f));
    EXPECT("a small root", near_to(root_of(0.0001f), 0.01f, 0.00001f));
    EXPECT("at the floor and below the root is nothing", root_of(1e-9f) == 0.0f && root_of(0.0f) == 0.0f && root_of(-1.0f) == 0.0f);
    EXPECT("a part becomes a value", value_of(0.0f) == 0 && value_of(-1.0f) == 0 && value_of(0.05f) == 819 && value_of(0.5f) == 8192);
    EXPECT("all and more than all is the top", value_of(1.0f) == VALUE_TOP && value_of(1.1f) == VALUE_TOP);
    EXPECT("two sides: the ends", value_two_sided(1.0f) == VALUE_TOP && value_two_sided(-1.0f) == 0);
    EXPECT("two sides: half", value_two_sided(0.5f) == 12411 && value_two_sided(-0.5f) == 3973);
    EXPECT("within a thousandth is the middle", value_two_sided(0.0f) == VALUE_MIDDLE && value_two_sided(0.0009f) == VALUE_MIDDLE && value_two_sided(-0.0009f) == VALUE_MIDDLE);
    EXPECT("beyond it is not", value_two_sided(0.0011f) == 8447 && value_two_sided(-0.0011f) == 7937);
    EXPECT("a thousandth is already beyond", value_two_sided(0.001f) == 8446 && value_two_sided(-0.001f) == 7938);
    EXPECT("a value is read back", value_two_sided(snd_two_sided(12000)) == 12000);
}

static void patches(void)
{
    snd_patch_t p;
    memset(&p, 0, sizeof p);
    p.resonance = 0.25f;
    p.sustain = 0.75f;
    p.width = 4;
    p.motion = 0.25f;
    p.tone.bite = 0.25f;
    EXPECT("resonance", sound_base(&p, J_RESONANCE) == 4096);
    EXPECT("sustain", sound_base(&p, J_SUSTAIN) == 12287);
    EXPECT("four voices of seven is the middle", sound_base(&p, J_WIDTH) == 8192);
    p.width = 1;
    EXPECT("one voice", sound_base(&p, J_WIDTH) == 0);
    p.width = 7;
    EXPECT("seven voices", sound_base(&p, J_WIDTH) == VALUE_TOP);
    EXPECT("motion is read by its root", near_to((float)sound_base(&p, J_MOTION), 8192.0f, 1.0f));
    EXPECT("bite is read by its root", near_to((float)sound_base(&p, J_BITE), 8192.0f, 1.0f));
    p.speed = 1.0f;
    EXPECT("two beats", sound_base(&p, J_SPEED) == 5461);
    p.speed = 3.0f;
    EXPECT("two thirds of a beat", sound_base(&p, J_SPEED) == 9556);
    p.speed = 0.001f;
    EXPECT("the slowest", sound_base(&p, J_SPEED) == 0);
    p.speed = 100.0f;
    EXPECT("the fastest", sound_base(&p, J_SPEED) == VALUE_TOP);
    EXPECT("no envelope", sound_base(&p, J_ENVELOPE) == VALUE_MIDDLE);
    p.contour = 72.0f;
    EXPECT("envelope up", sound_base(&p, J_ENVELOPE) == VALUE_TOP);
    p.contour = -72.0f;
    EXPECT("envelope down", sound_base(&p, J_ENVELOPE) == 0);
    EXPECT("no interval", sound_base(&p, J_INTERVAL) == 8191);
    p.interval = 7.0f;
    EXPECT("a fifth", sound_base(&p, J_INTERVAL) == 10580);
    p.interval = -12.0f;
    EXPECT("an octave down", sound_base(&p, J_INTERVAL) == 4095);
    p.interval = -30.0f;
    EXPECT("two octaves down at most", sound_base(&p, J_INTERVAL) == 0);
    p.interval = 30.0f;
    EXPECT("two octaves up at most", sound_base(&p, J_INTERVAL) == VALUE_TOP);
    EXPECT("many voices glide nowhere", sound_base(&p, J_GLIDE) == VALUE_MIDDLE);
    p.mono = 1;
    EXPECT("one voice without glide", sound_base(&p, J_GLIDE) == VALUE_MIDDLE + 1);
    p.glide = 0.125f;
    EXPECT("one voice gliding", sound_base(&p, J_GLIDE) == 12411);
    p.attack = 0.064f;
    p.decay = 0.32f;
    p.release = 0.16f;
    EXPECT("attack", near_to((float)sound_base(&p, J_ATTACK), 8215.0f, 3.0f));
    EXPECT("decay", near_to((float)sound_base(&p, J_DECAY), 8964.0f, 3.0f));
    EXPECT("release", near_to((float)sound_base(&p, J_RELEASE), 7470.0f, 3.0f));
    EXPECT("what a patch does not say is the job's own", sound_base(&p, J_SUB_NOISE) == VALUE_MIDDLE);
}

static void firsts(void)
{
    faked = 1;
    memset(there, 0, sizeof there);
    EXPECT("with no place filled the style's sound", sound_first(SND_LEAD, 2) == snd_sound(SND_LEAD, 2)->number);
    EXPECT("with no place filled a kit by the family", kit_first(2) == SND_KIT_NUMBER[2] && kit_first(2 + SND_KITS) == SND_KIT_NUMBER[2]);
    there[1][2] = there[2][0] = 1;
    EXPECT("the family's own first", sound_first(SND_LEAD, 1) == snd_sound(SND_LEAD, 6)->number && sound_first(SND_LEAD, 2) == snd_sound(SND_LEAD, 8)->number);
    EXPECT("then the next families, round", sound_first(SND_LEAD, 3) == snd_sound(SND_LEAD, 6)->number);
    EXPECT("kits the same", kit_first(1) == SND_KIT_NUMBER[6] && kit_first(2) == SND_KIT_NUMBER[8] && kit_first(3) == SND_KIT_NUMBER[6]);

    memset(there, 0, sizeof there);
    there[0][3] = 1;
    uint32_t lead = snd_sound(SND_LEAD, 2)->number, bass = snd_sound(SND_BASS, 2)->number, lost = 0;
    EXPECT("a sound of its kind is kept", sound_or_first(SND_LEAD, lead, &lost) == lead && !lost);
    EXPECT("another kind's is not", sound_or_first(SND_LEAD, bass, &lost) == snd_sound(SND_LEAD, 3)->number && lost);
    lost = 0;
    EXPECT("a kit that is there is kept", kit_or_first(SND_KIT_NUMBER[1], &lost) == SND_KIT_NUMBER[1] && !lost);
    EXPECT("one that is not gives the first", kit_or_first(30000, &lost) == SND_KIT_NUMBER[3] && lost);
    fresh_set(30000);
    EXPECT("an unknown kit plays as the first", set_kit(&s) == 3);
    s.value[SOUND_LEAD][J_SOUND] = 30000;
    EXPECT("an unknown sound plays as the first", set_sound(&s, SOUND_LEAD) == snd_sound_numbered(snd_sound(SND_LEAD, 3)->number));
    s.value[SOUND_LEAD][J_SOUND] = (int16_t)lead;
    EXPECT("a known one as itself", set_sound(&s, SOUND_LEAD) == snd_sound_numbered(lead));

    there[0][3] = 0;
    there[1][1] = 1;
    set_make(&s, 1);
    choice_t37 c = set_choice(&s);
    EXPECT("a made set has the family's kit", c.kit == SND_KIT_NUMBER[5]);
    for (uint32_t n = 0; n < SOUND_DRUMS; n++) EXPECT("and its sounds", c.sound[n] == snd_sound(n, 5)->number);
    faked = 0;
}

static void chosen(void)
{
    choice_t37 c = {.kit = SND_KIT_NUMBER[0]};
    for (uint32_t n = 0; n < SOUND_DRUMS; n++) c.sound[n] = snd_sound(n, 0)->number;
    memset(&s, 0x55, sizeof s);
    set_chosen(&s, &c);
    EXPECT("every pad plays", s.playing == 0xFFFF && s.used == 1);
    for (uint32_t i = 0; i < LEVELS; i++) EXPECT("levels", s.level[i] == 96);
    for (uint32_t n = 0; n < SOUND_DRUMS; n++) EXPECT("the sounds chosen, moving and waving as they come", s.value[n][J_SOUND] == c.sound[n] && s.moves[n] == SND_MOVED && s.wave[n] == SND_WAVES);
    EXPECT("drums have no sound of this kind", s.value[SOUND_DRUMS][J_SOUND] == job_base(J_SOUND) && s.moves[SOUND_DRUMS] == 0);
    EXPECT("the bass arp is one octave of sixteenths", s.value[SOUND_BASS][J_ARP_RATE] == 0 && s.value[SOUND_BASS][J_ARP_OCTAVES] == 0);
    EXPECT("the others keep theirs", s.value[SOUND_LEAD][J_ARP_RATE] == job_base(J_ARP_RATE) && s.value[SOUND_LEAD][J_ARP_OCTAVES] == job_base(J_ARP_OCTAVES));
    for (uint32_t d = 0; d < KIT_DRUMS; d++) EXPECT("drum levels", s.drum[d][F3] == 12288 && s.drum[d][K7] == VALUE_MIDDLE);

    memcpy(&was, &s, sizeof s);
    set_inside(&s, SOUND_DRUMS);
    EXPECT("the drums have no inside", !memcmp(&s, &was, sizeof s));
    s.value[SOUND_LEAD][J_REVERB] = 999;
    s.value[SOUND_LEAD][J_PITCH] = 1;
    s.value[SOUND_LEAD][J_SUB_NOISE] = 1;
    s.value[SOUND_LEAD][J_RESONANCE] = 1;
    s.moves[SOUND_LEAD] = 0;
    s.wave[SOUND_LEAD] = 0;
    set_fresh(&s, SOUND_LEAD);
    EXPECT("fresh takes the outside back", s.value[SOUND_LEAD][J_REVERB] == job_base(J_REVERB) && s.value[SOUND_LEAD][J_PITCH] == job_base(J_PITCH));
    EXPECT("and the inside", s.value[SOUND_LEAD][J_SUB_NOISE] == VALUE_MIDDLE && s.value[SOUND_LEAD][J_RESONANCE] == was.value[SOUND_LEAD][J_RESONANCE] && s.moves[SOUND_LEAD] == SND_MOVED && s.wave[SOUND_LEAD] == SND_WAVES);
}

static void kits(void)
{
    static const kit_start_t FAMILY[SND_FAMILIES] = {[SND_FAMILY_PSY] = {7400, 0, 0}, [SND_FAMILY_PSYDUB] = {6500, 8192, 3500}, [SND_FAMILY_ROOTS] = {8500, 6083, 5000}, [SND_FAMILY_DEEP] = {11500, 8192, 8500}};
    static const kit_start_t STYLE[SND_STYLES] = {
        [SND_TECHNO] = {11500, 8192, 8500}, [SND_PSYTRANCE] = {7400, 0, 0}, [SND_DUB] = {8500, 6083, 5000},
        [SND_BROKEN] = {9000, 6900, 0}, [SND_PERCUSSIVE] = {10000, 8192, 0}, [SND_PSYDUB] = {6500, 8192, 3500},
    };
    for (uint32_t k = 0; k < SND_KITS; k++) {
        uint32_t home = SND_KIT_HOME[k];
        kit_start_t want = home ? FAMILY[(home - 1u) / SND_FAMILY_PLACES % SND_FAMILIES] : STYLE[k % SND_STYLES];
        if (home && (SND_KIT_START[k][0] || SND_KIT_START[k][1])) { want.rumble = (int16_t)SND_KIT_START[k][0]; want.duck = (int16_t)SND_KIT_START[k][1]; }
        fresh_set(SND_KIT_NUMBER[k]);
        kit_start_t got = set_start(&s);
        EXPECT("each kit starts as it says, or as its family or style does", got.duck == want.duck && got.duck_length == want.duck_length && got.rumble == want.rumble);
        set_drums(&s);
        EXPECT("the pump dial shows the kit's own", s.value[0][J_GATE_PUMP] == VALUE_MIDDLE + want.duck / 2);
        for (uint32_t d = 0; d < KIT_DRUMS; d++) if (home) EXPECT("sends as the kit has them", s.drum[d][K1] == SND_KIT[k][d].reverb && s.drum[d][K2] == SND_KIT[k][d].delay);
    }

    fresh_set(SND_KIT_NUMBER[0]);
    set_drums(&s);
    for (uint32_t d = 0; d < KIT_DRUMS; d++) {
        int kick = d == SND_KICK || d == SND_KICK_SHORT;
        int32_t send = d == SND_SECOND ? 6345 : d == SND_LOW_PERC || d == SND_HIGH_PERC ? 7327 : 0;
        const int32_t want[CONTROL_COUNT] = {send, SND_KIT[0][d].delay, kick ? 8500 : VALUE_MIDDLE, VALUE_MIDDLE, 0, d == SND_KICK ? 2458 : 0, VALUE_MIDDLE, VALUE_MIDDLE, VALUE_MIDDLE, VALUE_MIDDLE, 12288, VALUE_MIDDLE};
        for (uint32_t control = 0; control < CONTROL_COUNT; control++) {
            EXPECT("a drum of a built-in kit starts as the sound engine does", s.drum[d][control] == want[control]);
            int turns = control == K3 ? kick : control != F1 && control != F2;
            EXPECT("which dials turn a drum", drum_turns(&s, d, control) == turns);
        }
    }

    memset(kit_echo, 0, sizeof kit_echo);
    kit_echo[1][0] = 5;
    kit_echo[1][1] = 321;
    kit_echo[1][2] = 1000;
    fresh_set(SND_KIT_NUMBER[0]);
    s.value[0][J_TIME] = (int16_t)job_base(J_TIME);
    EXPECT("a kit with no echo of its own keeps the usual time", set_echo(&s) == job_base(J_TIME));
    set_kit_to(&s, SND_KIT_NUMBER[1]);
    EXPECT("a resting time follows the kit", s.value[0][J_KIT] == SND_KIT_NUMBER[1] && s.value[0][J_TIME] == 5461 && set_echo(&s) == 5461);
    s.value[0][J_TIME] = 100;
    set_kit_to(&s, SND_KIT_NUMBER[0]);
    EXPECT("a time set by hand stays", s.value[0][J_TIME] == 100);
}

static void pitches(void)
{
    static const int8_t WANT[25] = {-12, -12, -12, -7, -7, -7, -7, -5, -5, -5, -5, 0, 0, 0, 5, 5, 5, 5, 7, 7, 7, 7, 12, 12, 12};
    fresh_set(1);
    for (uint32_t place = 0; place < 25; place++) EXPECT("without a scale only octaves, fourths and fifths", pitch_steps(&s, place) == WANT[place]);
    s.scales = 1;
    EXPECT("in minor: the ends and the middle", pitch_steps(&s, 0) == -12 && pitch_steps(&s, 12) == 0 && pitch_steps(&s, 24) == 12);
    EXPECT("in minor: a step outside falls to the one below", pitch_steps(&s, 13) == 0 && pitch_steps(&s, 15) == 3 && pitch_steps(&s, 16) == 3);
}

static void pumps(void)
{
    fresh_set(SND_KIT_NUMBER[0]);
    s.value[0][J_GATE_PUMP] = VALUE_MIDDLE;
    EXPECT("in the middle nothing ducks or gates", kick_ducks(&s) == 0 && pulse_value(&s) == VALUE_MIDDLE);
    s.value[0][J_GATE_PUMP] = 4000;
    EXPECT("back of the middle gates", kick_ducks(&s) == 0 && pulse_value(&s) == 4000);
    s.value[0][J_GATE_PUMP] = 13942;
    EXPECT("up to the kit's value only the kick pushes", kick_ducks(&s) == 11500 && pulse_value(&s) == VALUE_MIDDLE);
    s.value[0][J_GATE_PUMP] = 13943;
    EXPECT("beyond it the pump comes in", kick_ducks(&s) == 11502 && pulse_value(&s) == 8195);
    s.value[0][J_GATE_PUMP] = VALUE_TOP;
    EXPECT("to the end", kick_ducks(&s) == 16382 && pulse_value(&s) == 16381);

    fresh_rig();
    s.value[0][J_RATE] = 12742;
    rig_apply(&rig, &s, 0, J_GATE_PUMP, 0.5f);
    EXPECT("duck as deep as the dial", near_to(rig.duck.depth, 16382.0f / 16383.0f, 0.0001f));
    EXPECT("as long as the kit has it", near_to(rig.duck_beats, 1.0f, 0.002f));
    EXPECT("pump all the way, no gate", rig.pulse.pump > 0.99f && rig.pulse.gate == 0.0f && rig.pulse.pulse == 7);
    s.value[0][J_GATE_PUMP] = 4000;
    rig_apply(&rig, &s, 0, J_RATE, 0.5f);
    EXPECT("gate, no duck", rig.duck.depth == 0.0f && rig.pulse.pump == 0.0f && near_to(rig.pulse.gate, 0.4966f, 0.001f));
}

static void to_the_rig(void)
{
    fresh_rig();
    fresh_set(SND_KIT_NUMBER[0]);
    rig.past[0].level[SND_LIVE] = rig.past[0].level[SND_LOOPS] = 3.0f;
    s.value[0][J_KEYS] = 12288;
    s.value[0][J_LOOPS] = VALUE_TOP;
    rig_apply(&rig, &s, 0, J_KEYS, 0.5f);
    rig_apply(&rig, &s, 0, J_LOOPS, 0.5f);
    for (uint32_t k = 0; k < SND_KINDS; k++) EXPECT("keys and loops levels", near_to(rig.part[k].level[SND_LIVE], 1.0f, 0.001f) && near_to(rig.part[k].level[SND_LOOPS], 1.7778f, 0.001f));
    EXPECT("and nothing else", rig.past[0].level[SND_LIVE] == 3.0f && rig.past[0].level[SND_LOOPS] == 3.0f);
    s.value[0][J_DRUMS] = 12288;
    rig_apply(&rig, &s, 0, J_DRUMS, 0.5f);
    EXPECT("drum level", near_to(rig.level[SND_TRACK_DRUMS], 1.0f, 0.001f));
    s.value[SOUND_LEAD][J_DELAY] = VALUE_MIDDLE;
    rig_apply(&rig, &s, SOUND_LEAD, J_DELAY, 0.5f);
    EXPECT("a sound's send", near_to(rig.to_delay[SOUND_LEAD].target, 0.25f, 0.001f));
    fresh_set(SND_KIT_NUMBER[0]);
    const snd_sound_t *delay_own = set_sound(&s, SOUND_LEAD);
    EXPECT("a sound starts with its patch's delay", s.value[SOUND_LEAD][J_DELAY] == delay_own->patch.delay && sound_base(&delay_own->patch, J_DELAY) == delay_own->patch.delay);
    s.value[SOUND_LEAD][J_DELAY] = 777;
    rig_sound(&rig, &s, SOUND_LEAD);
    float delay_part = snd_part_of(777);
    EXPECT("a sound's patch delay is applied when it opens", near_to(rig.to_delay[SOUND_LEAD].target, delay_part * delay_part, 0.001f));
    s.value[0][J_ALL_FILTER] = VALUE_TOP;
    rig_apply(&rig, &s, SOUND_LEAD, J_ALL_FILTER, 0.5f);
    EXPECT("the whole mix's filter", near_to(rig.all.position, 1.0f, 0.001f));
    s.value[0][J_MOD_RATE] = 11702;
    rig_apply(&rig, &s, SOUND_LEAD, J_MOD_RATE, 0.5f);
    EXPECT("rate of the movement", rig.mod == 5);

    static const float BEATS[SPEED_PLACES] = {32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.3333333f, 1.0f, 0.6666667f, 0.5f, 0.3333333f, 0.25f, 0.1666667f, 0.125f};
    rig.past[0].patch.speed = 3.5f;
    for (uint32_t place = 0; place < SPEED_PLACES; place++) {
        s.value[SOUND_LEAD][J_SPEED] = (int16_t)place_value(J_SPEED, place);
        rig_apply(&rig, &s, SOUND_LEAD, J_SPEED, 0.5f);
        float want = 1.0f / (BEATS[place] * 0.5f);
        EXPECT("speed of motion locked to the beat, 8 bars to 1/32", near_to(rig.part[SOUND_LEAD].patch.speed, want, want * 0.0001f));
    }
    s.value[SOUND_DRUMS][J_SPEED] = 0;
    rig_apply(&rig, &s, SOUND_DRUMS, J_SPEED, 0.5f);
    EXPECT("drums have no motion", rig.past[0].patch.speed == 3.5f);

    s.value[SOUND_LEAD][J_PITCH] = 12969;
    rig_apply(&rig, &s, SOUND_LEAD, J_PITCH, 0.5f);
    EXPECT("a sound's pitch in steps", rig.part[SOUND_LEAD].target[SND_PITCH] == 7.0f);
    rig.past[0].target[SND_PITCH] = 3.5f;
    s.value[SOUND_DRUMS][J_PITCH] = VALUE_TOP;
    rig_apply(&rig, &s, SOUND_DRUMS, J_PITCH, 0.5f);
    for (uint32_t d = 0; d < SND_DRUMS; d++) EXPECT("the drums' tune is smooth", near_to(rig.drums.voice[d].target[SND_DRUM_TUNE], 24.0f, 0.001f));
    EXPECT("and theirs alone", rig.past[0].target[SND_PITCH] == 3.5f);

    memset(kit_echo, 0, sizeof kit_echo);
    kit_echo[1][0] = 5;
    kit_echo[1][1] = 321;
    kit_echo[1][2] = 1000;
    s.value[0][J_KIT] = (int16_t)SND_KIT_NUMBER[1];
    s.value[0][J_TIME] = 5461;
    s.value[0][J_GATE_PUMP] = VALUE_TOP;
    rig_apply(&rig, &s, 0, J_KIT, 0.5f);
    EXPECT("the kit is loaded", rig.drums.kit == SND_KIT[1]);
    EXPECT("with its duck", near_to(rig.duck.depth, 16382.0f / 16383.0f, 0.0001f));
    EXPECT("its echo", near_to(rig.delay.fixed, 0.321f, 0.0001f) && rig.place == 4 && near_to(rig.delay.target[SND_DELAY_THIN], 1000.0f / 16383.0f, 0.0001f));
    s.value[0][J_TIME] = 0;
    rig_apply(&rig, &s, SOUND_PAD, J_TIME, 0.5f);
    EXPECT("a time by hand is by the beat", rig.delay.fixed == 0.0f && rig.place == 0);

    rig.drums.rumble.amount = 0.25f;
    s.drum[SND_KICK][K3] = VALUE_TOP;
    rig_drum(&rig, &s, SND_SNARE, K3);
    EXPECT("only the kick has a rumble", rig.drums.rumble.amount == 0.25f);
    rig_drum(&rig, &s, SND_KICK, K3);
    EXPECT("its rumble", near_to(rig.drums.rumble.amount, 1.0f, 0.001f));
    s.drum[SND_SNARE][K1] = VALUE_TOP;
    rig_drum(&rig, &s, SND_SNARE, K1);
    EXPECT("a drum's send", near_to(rig.drums.voice[SND_SNARE].target[SND_DRUM_REVERB], 1.0f, 0.001f));
    rig.drums.voice[SND_SNARE].turned = 0;
    rig_drum(&rig, &s, SND_SNARE, F1);
    EXPECT("a fader with no drum control touches no drum", rig.drums.voice[SND_SNARE].turned == 0);
}

static void sounds_to_the_rig(void)
{
    const snd_sound_t *moving = 0, *waving = 0;
    for (uint32_t number = 1; number < 4000 && !(moving && waving); number++) {
        const snd_sound_t *at = snd_sound_numbered(number);
        if (!at || at->patch.kind >= SND_KINDS) continue;
        if (at->patch.motion_open != 0.0f || at->patch.motion_pitch != 0.0f || at->patch.motion_duty != 0.0f) moving = at;
        if (at->patch.wave) waving = at;
    }
    EXPECT("there are sounds that move and wave of themselves", moving && waving);
    if (!moving || !waving) return;

    fresh_rig();
    fresh_set(SND_KIT_NUMBER[0]);
    uint32_t kind = moving->patch.kind;
    s.value[kind][J_SOUND] = (int16_t)moving->number;
    s.moves[kind] = SND_MOVED;
    s.wave[kind] = SND_WAVES;
    rig_sound(&rig, &s, kind);
    EXPECT("a sound moves as it comes", rig.part[kind].patch.motion_open == moving->patch.motion_open && rig.part[kind].patch.motion_pitch == moving->patch.motion_pitch && rig.part[kind].patch.motion_duty == moving->patch.motion_duty);
    s.moves[kind] = SND_MOVES_OPEN;
    s.wave[kind] = SND_WAVE_SQUARE;
    rig_sound(&rig, &s, kind);
    EXPECT("or as chosen", rig.part[kind].patch.motion_open == 30.0f && rig.part[kind].patch.wave == SND_WAVE_SQUARE);

    kind = waving->patch.kind;
    s.value[kind][J_SOUND] = (int16_t)waving->number;
    s.moves[kind] = SND_MOVED;
    s.wave[kind] = SND_WAVES;
    rig_sound(&rig, &s, kind);
    EXPECT("and waves as it comes", rig.part[kind].patch.wave == waving->patch.wave);

    static snd_part_t before;
    memcpy(&before, &rig.past[0], sizeof before);
    s.value[SOUND_DRUMS][J_SOUND] = (int16_t)moving->number;
    rig_sound(&rig, &s, SOUND_DRUMS);
    EXPECT("the drums take no sound", !memcmp(&before, &rig.past[0], sizeof before));
}

int main(void)
{
    numbers();
    patches();
    firsts();
    chosen();
    kits();
    pitches();
    pumps();
    to_the_rig();
    sounds_to_the_rig();
    printf("values audit: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}
