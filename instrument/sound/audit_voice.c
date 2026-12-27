#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sounds.h"
#include "voice.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_part_t part, past;
static snd_voice_t voices[8];
static snd_desk_t desk;

static void begin(uint32_t kind, int mono)
{
    snd_patch_t patch = snd_sound(kind, SND_TECHNO)->patch;
    patch.mono = (uint8_t)mono;
    patch.glide = 0.0f;
    patch.strum = 0.0f;
    snd_part_start(&part, voices, 4, &patch, 7);
    part.past = &past;
}

static int voice_of_key(uint32_t key)
{
    for (int i = 0; i < 4; i++) if (voices[i].part_of_loud && voices[i].key == key) return i;
    return -1;
}

static void a_new_note_takes_the_voice_missed_least(void)
{
    begin(SND_PAD, 0);
    static const uint32_t chord[4] = {60, 64, 67, 71};
    for (uint32_t i = 0; i < 4; i++) snd_part_on(&part, chord[i], 100);
    for (uint32_t i = 0; i < 4; i++) CHECK(voice_of_key(chord[i]) >= 0, "note %u has no voice of its own", chord[i]);
    for (uint32_t i = 1; i < 4; i++) CHECK(voices[voice_of_key(chord[i])].age > voices[voice_of_key(chord[i - 1])].age, "note %u is not the younger", chord[i]);
    int second = voice_of_key(64);
    snd_part_on(&part, 64, 100);
    CHECK(voice_of_key(64) == second && voice_of_key(60) >= 0 && voice_of_key(71) >= 0, "the same key takes another voice");
    for (uint32_t i = 0; i < 4; i++) voices[i].loud = 0.5f;
    int let_go = voice_of_key(67);
    snd_part_off(&part, 67);
    CHECK(!voices[let_go].gate, "a note let go stays held");
    snd_part_on(&part, 72, 100);
    CHECK(voice_of_key(72) == let_go, "a held note is taken while one rings out");
    int oldest = voice_of_key(60);
    snd_part_on(&part, 74, 100);
    CHECK(voice_of_key(74) == oldest, "the oldest held note is not the one taken");
    snd_part_all_off(&part);
    for (uint32_t i = 0; i < 4; i++) CHECK(!voices[i].gate, "voice %u stays held", i);
    CHECK(part.held == 0, "keys stay held");
}

static void a_single_voice_goes_back_to_the_key_still_held(void)
{
    begin(SND_BASS, 1);
    snd_part_on(&part, 36, 100);
    snd_part_on(&part, 43, 100);
    CHECK(voices[0].key == 43 && voices[0].gate && !voices[1].gate, "the last key does not sound");
    snd_part_off(&part, 43);
    CHECK(voices[0].key == 36 && voices[0].gate && voices[0].target == 36.0f && voices[0].note == 36.0f, "it does not go back: %u %g", voices[0].key, (double)voices[0].note);
    snd_part_off(&part, 36);
    CHECK(!voices[0].gate && part.held == 0, "it does not end");
    for (uint32_t i = 0; i < SND_KEYS + 3u; i++) snd_part_on(&part, 30 + i, 100);
    CHECK(part.held == SND_KEYS && part.keys[0] == 33 && part.keys[SND_KEYS - 1] == 30 + SND_KEYS + 2, "too many keys: %u held from %u", part.held, part.keys[0]);
}

static void a_strike_does_not_cut_what_sounded(void)
{
    begin(SND_PAD, 0);
    voices[0].last[0] = 0.3f;
    voices[0].last[1] = 0.2f;
    snd_voice_on(&part, &voices[0], 60, 127);
    CHECK(voices[0].rest[0] == 0.3f && voices[0].rest[1] == 0.2f && voices[0].last[0] == 0.0f && voices[0].last[1] == 0.0f, "what sounded is cut: %g %g", (double)voices[0].rest[0], (double)voices[0].rest[1]);
    CHECK(voices[0].velocity == 1.0f || fabsf(voices[0].velocity - 1.0f) < 1e-5f, "velocity %g", (double)voices[0].velocity);
    float mid[32] = {0}, side[32] = {0};
    voices[0].rest[0] = voices[0].rest[1] = 0.5f;
    desk.sided = 0;
    snd_voice_rests(&part, &voices[0], &desk, mid, side, 32);
    CHECK(mid[0] > 0.48f && mid[0] < 0.5f && side[0] == mid[0] && mid[31] < mid[0] && desk.sided == 1, "the tail of a cut note: %g %g", (double)mid[0], (double)mid[31]);
    CHECK(fabsf(voices[0].rest[0] - mid[31]) < 1e-6f, "the tail does not go on from where it was");
    for (uint32_t i = 0; i < 40; i++) snd_voice_rests(&part, &voices[0], &desk, mid, side, 32);
    CHECK(voices[0].rest[0] == 0.0f && voices[0].rest[1] == 0.0f, "the tail never ends");
    static float left[32], right[32];
    begin(SND_PAD, 0);
    snd_part_on(&part, 60, 127);
    for (uint32_t block = 0; block < 400; block++) snd_part_block(&part, left, right, 32);
    CHECK(voices[0].last[0] != 0.0f, "a sounding voice does not remember where it stood");
}

static void healing(void)
{
    begin(SND_PAD, 0);
    snd_part_on(&part, 60, 100);
    memset(voices, 0xFF, 4 * sizeof voices[0]);
    for (uint32_t c = 0; c < SND_CONTROLS; c++) part.target[c] = part.heard[c] = NAN;
    for (uint32_t s = 0; s < SND_SOURCES; s++) part.level[s] = part.level_heard[s] = NAN;
    for (uint32_t i = 0; i < 2; i++) part.before[i] = part.block_dc[i] = 3.0f;
    for (uint32_t o = 0; o < SND_OSCILLATORS; o++) part.share[o] = 3.0f;
    for (uint32_t i = 0; i < SND_LATE; i++) part.low_was[0][i] = part.low_was[1][i] = part.full_was[0][i] = part.full_was[1][i] = 3.0f;
    part.fall = part.soiled = 3.0f;
    part.paced = 5;
    snd_part_heal(&part);
    CHECK(part.held == 0 && part.paced == 0 && part.fall == 0.0f && part.soiled == 0.0f, "held %u paced %u", part.held, part.paced);
    for (uint32_t i = 0; i < 4; i++) CHECK(!voices[i].part_of_loud && !voices[i].gate && voices[i].rest[0] == 0.0f, "voice %u survives", i);
    for (uint32_t c = 0; c < SND_CONTROLS; c++) {
        float want = c == SND_LENGTH ? 1.0f : c == SND_WIDTH ? snd_voices_of(&part.patch) : 0.0f;
        CHECK(part.target[c] == want && part.heard[c] == want, "control %u heals to %g", c, (double)part.target[c]);
    }
    for (uint32_t s = 0; s < SND_SOURCES; s++) CHECK(part.level[s] == 1.0f && part.level_heard[s] == 1.0f, "level %u", s);
    for (uint32_t i = 0; i < 2; i++) CHECK(part.before[i] == 0.0f && part.block_dc[i] == 0.0f, "filter %u survives", i);
    for (uint32_t o = 0; o < SND_OSCILLATORS; o++) CHECK(part.share[o] == 0.0f, "share %u survives", o);
    for (uint32_t i = 0; i < SND_LATE; i++) CHECK(part.low_was[0][i] == 0.0f && part.low_was[1][i] == 0.0f && part.full_was[0][i] == 0.0f && part.full_was[1][i] == 0.0f, "late sample %u survives", i);
}

static void the_wheel_moves_one_thing(void)
{
    begin(SND_PAD, 0);
    for (uint32_t what = 0; what < SND_MOVED; what++) {
        snd_part_moves(&part, what);
        const snd_patch_t *patch = &part.patch;
        const float moved[SND_MOVED] = {patch->motion_open, patch->motion_shape, patch->motion_pitch, patch->motion_level, patch->motion_pan, patch->motion_bite, patch->motion_width};
        for (uint32_t i = 0; i < SND_MOVED; i++) CHECK((moved[i] > 0.0f) == (i == what), "moving %u moves %u by %g", what, i, (double)moved[i]);
        CHECK(patch->motion_duty == 0.0f, "the width of the pulse still moves");
    }
}

static void knobs_have_their_ranges(void)
{
    begin(SND_PAD, 0);
    snd_part_set(&part, SND_PITCH, SND_TOP);
    CHECK(fabsf(part.target[SND_PITCH] - 24.0f) < 1e-3f, "pitch up %g", (double)part.target[SND_PITCH]);
    snd_part_set(&part, SND_LENGTH, 0);
    CHECK(fabsf(part.target[SND_LENGTH] - 0.125f) < 1e-3f, "shortest %g", (double)part.target[SND_LENGTH]);
    snd_part_set(&part, SND_LENGTH, SND_MIDDLE);
    CHECK(fabsf(part.target[SND_LENGTH] - 1.0f) < 1e-3f, "middle length %g", (double)part.target[SND_LENGTH]);
    snd_part_set(&part, SND_INTERVAL, 0);
    CHECK(part.target[SND_INTERVAL] == -24.0f, "lowest interval %g", (double)part.target[SND_INTERVAL]);
    snd_part_set(&part, SND_INTERVAL, SND_TOP);
    CHECK(part.target[SND_INTERVAL] == 24.0f, "highest interval %g", (double)part.target[SND_INTERVAL]);
    snd_part_set(&part, SND_INTERVAL, SND_MIDDLE);
    CHECK(part.target[SND_INTERVAL] == 0.0f, "middle interval %g", (double)part.target[SND_INTERVAL]);
    snd_part_set(&part, SND_GLIDE, SND_TOP);
    CHECK(part.patch.mono && fabsf(part.patch.glide - 0.5f) < 1e-3f, "glide forward %u %g", part.patch.mono, (double)part.patch.glide);
    snd_part_set(&part, SND_GLIDE, 0);
    CHECK(!part.patch.mono && part.patch.glide == 0.0f, "glide back %u %g", part.patch.mono, (double)part.patch.glide);
    snd_part_set(&part, SND_ATTACK, 0);
    CHECK(fabsf(part.patch.attack - 0.001f) < 1e-5f, "shortest attack %g", (double)part.patch.attack);
    snd_part_set(&part, SND_ATTACK, SND_TOP);
    CHECK(fabsf(part.patch.attack - 4.0f) < 0.01f, "longest attack %g", (double)part.patch.attack);
    snd_part_set(&part, SND_DECAY, SND_TOP);
    snd_part_set(&part, SND_RELEASE, 0);
    CHECK(fabsf(part.patch.decay - 10.0f) < 0.02f && fabsf(part.patch.release - 0.005f) < 1e-5f, "decay %g release %g", (double)part.patch.decay, (double)part.patch.release);
    snd_part_pitch(&part, 99.0f);
    CHECK(part.target[SND_PITCH] == 24.0f, "pitch past the end %g", (double)part.target[SND_PITCH]);
    snd_part_level(&part, SND_LOOPS, 99.0f);
    snd_part_level(&part, SND_LIVE, -1.0f);
    CHECK(part.level[SND_LOOPS] == 4.0f && part.level[SND_LIVE] == 0.0f, "levels %g %g", (double)part.level[SND_LIVE], (double)part.level[SND_LOOPS]);
    part.patch.beats = 2.0f;
    snd_part_tempo(&part, 0.5f);
    CHECK(part.patch.speed == 1.0f, "a sweep of two beats at %g Hz", (double)part.patch.speed);
}

static void envelopes(void)
{
    uint8_t stage = 1;
    float level = 0.0f;
    uint32_t steps = 0;
    while (stage == 1 && steps++ < 1000) level = snd_contour(level, &stage, 1, 0.1f, 0.9f, 0.5f, 0.8f);
    CHECK(stage == 2 && level == 1.0f, "the attack ends at %g in stage %u", (double)level, stage);
    for (uint32_t i = 0; i < 200; i++) level = snd_contour(level, &stage, 1, 0.1f, 0.9f, 0.5f, 0.8f);
    CHECK(stage == 2 && fabsf(level - 0.5f) < 1e-4f, "it does not sustain: %g", (double)level);
    level = snd_contour(level, &stage, 0, 0.1f, 0.9f, 0.5f, 0.8f);
    CHECK(stage == 3 && fabsf(level - 0.4f) < 1e-4f, "release starts at %g", (double)level);
    for (uint32_t i = 0; i < 100; i++) level = snd_contour(level, &stage, 0, 0.1f, 0.9f, 0.5f, 0.8f);
    CHECK(stage == 0 && level == 0.0f, "it never ends: %g stage %u", (double)level, stage);
    CHECK(snd_contour(0.7f, &stage, 1, 0.1f, 0.9f, 0.5f, 0.8f) == 0.0f, "a finished envelope sounds");
}

static float wave_at(uint8_t wave, float seconds)
{
    static snd_voice_t v;
    memset(&v, 0, sizeof v);
    part.patch.wave = wave;
    part.patch.speed = 1.0f;
    float x = 0.0f;
    for (uint32_t i = 0; i < (uint32_t)(seconds * 44100.0f / 32.0f); i++) x = snd_voice_wave(&part, &v, 32);
    return x;
}

static void the_motion_has_its_shapes(void)
{
    begin(SND_PAD, 0);
    float sine = wave_at(SND_WAVE_SINE, 0.25f), up = wave_at(SND_WAVE_UP, 0.25f), down = wave_at(SND_WAVE_DOWN, 0.25f);
    float early = wave_at(SND_WAVE_SQUARE, 0.25f), late = wave_at(SND_WAVE_SQUARE, 0.75f);
    CHECK(sine > 0.99f, "sine at a quarter %g", (double)sine);
    CHECK(fabsf(up + 0.5f) < 0.03f && fabsf(down - 0.5f) < 0.03f, "ramps at a quarter %g %g", (double)up, (double)down);
    CHECK(early > 0.99f && late < -0.99f, "square %g %g", (double)early, (double)late);
    static snd_voice_t v;
    memset(&v, 0, sizeof v);
    v.seed = 99;
    part.patch.wave = SND_WAVE_RANDOM;
    part.patch.speed = 1.0f;
    float x = 0.0f;
    for (uint32_t i = 0; i < 300; i++) x = snd_voice_wave(&part, &v, 32);
    float first = v.chance;
    CHECK(first != 0.0f && fabsf(x - first) < 1e-4f, "a step does not reach its value: %g %g", (double)x, (double)first);
    for (uint32_t i = 0; i < 1400; i++) x = snd_voice_wave(&part, &v, 32);
    CHECK(v.chance != first && fabsf(x - v.chance) < 1e-4f, "no new step after a turn: %g %g", (double)x, (double)v.chance);
}

static void sounding(uint32_t note)
{
    static float left[32], right[32];
    begin(SND_PAD, 0);
    snd_part_on(&part, note, 127);
    snd_part_block(&part, left, right, 32);
    part.halved = part.turned = 0;
    part.patch.motion_shape = part.patch.motion_bite = part.patch.puff = part.patch.vowel = 0.0f;
}

static float mid_of[32], side_of[32];

static void voice_once(const snd_tone_t *tone)
{
    memset(mid_of, 0, sizeof mid_of);
    memset(side_of, 0, sizeof side_of);
    desk.sided = 0;
    snd_voice_block(&part, &voices[0], &desk, tone, mid_of, side_of, 32, 32);
}

static void the_places_of_beats_and_the_mouth(void)
{
    for (uint32_t place = 0; place < SND_BEAT_PLACES; place++) CHECK(snd_beat_place((int32_t)(place * SND_TOP / (SND_BEAT_PLACES - 1u))) == place, "place %u", place);
    begin(SND_PAD, 0);
    uint32_t lips = part.lips;
    snd_part_set(&part, SND_MOUTH_TO_HIGH, SND_TOP);
    CHECK(part.lips == lips + 1u && part.patch.mouth_to[1] == 132.0f, "the mouth is not told %u %g", part.lips - lips, (double)part.patch.mouth_to[1]);
    part.patch.motion_mouth = 1.0f;
    part.patch.vowel = 0.5f;
    part.rate[SND_RATE_MOUTH] = 1.0f;
    part.stacked = 2;
    static float mid[32], side[32];
    for (uint32_t i = 0; i < 32; i++) side[i] = 1.0f;
    voices[0].said = 0.5f;
    snd_voice_speaks(&part, &voices[0], mid, side, 0.2f, 1, 32);
    CHECK(fabsf(voices[0].turned - 0.7f) < 1e-5f && side[0] == 0.5f && side[31] == 0.5f, "the mouth turns to %g, the side %g", (double)voices[0].turned, (double)side[0]);
    voices[0].said = 1.0f;
    snd_voice_speaks(&part, &voices[0], mid, side, 0.05f, 1, 32);
    CHECK(fabsf(voices[0].turned - 0.05f) < 1e-6f, "a small turn %g", (double)voices[0].turned);
}

static void a_new_strike_forgets_the_last(void)
{
    begin(SND_PAD, 0);
    part.patch.vary = 0.0f;
    part.patch.wander = 1.0f;
    voices[0].own_open = voices[0].own_bite = 5.0f;
    voices[0].roam_was = voices[0].roam_goal = 9.0f;
    snd_voice_on(&part, &voices[0], 60, 100);
    CHECK(voices[0].own_open == 0.0f && voices[0].own_bite == 0.0f, "its own open and bite stay %g %g", (double)voices[0].own_open, (double)voices[0].own_bite);
    CHECK(voices[0].roam_was == 0.0f && voices[0].roam_goal == 0.0f, "it roams on from %g %g", (double)voices[0].roam_was, (double)voices[0].roam_goal);
}

static void a_moved_shape_is_the_shape(void)
{
    begin(SND_PAD, 0);
    float heard[SND_CONTROLS] = {0.0f};
    part.patch.motion_bite = 0.0f;
    part.patch.motion_shape = 1.0f;
    snd_tone_t moved = snd_tone_now(&part.patch, heard, 0.5f);
    heard[SND_SHAPE] = 0.5f;
    part.patch.motion_shape = 0.0f;
    snd_tone_t turned = snd_tone_now(&part.patch, heard, 0.5f);
    CHECK(!memcmp(&moved, &turned, sizeof moved), "a moved shape %g is not the turned shape %g", (double)moved.saw, (double)turned.saw);
}

static void the_voice_keeps_its_bounds(void)
{
    sounding(36);
    snd_voice_t *v = &voices[0];
    snd_tone_t tone = v->tone;
    part.patch.motion_duty = 1.0f;
    part.patch.wave = SND_WAVE_SQUARE;
    part.patch.speed = 0.005f;
    part.heard[SND_MOTION] = 1.0f;
    part.patch.grow = 0.0f;
    v->wobble = 0;
    v->moved = 1.0f;
    tone.duty = 0.5f;
    v->tone = tone;
    v->tone.duty = 0.8f;
    voice_once(&tone);
    CHECK(fabsf(v->tone.duty - 0.8f) < 1e-3f, "the motion moves the pulse to %g", (double)v->tone.duty);
    part.patch.motion_duty = 0.0f;
    tone.duty = 0.96f;
    v->tone = tone;
    v->tone.duty = 0.04f;
    voice_once(&tone);
    CHECK(v->tone.duty < 0.2f, "a pulse that jumps %g", (double)v->tone.duty);
    part.patch.sync = 0;
    part.patch.strike = 0.5f;
    tone.sine = 0.0f;
    tone.bite = 1.0f;
    v->fresh = 1;
    voice_once(&tone);
    CHECK(fabsf(v->mixed[2] - 0.3f) < 1e-5f, "the bite brings %g of the sine", (double)v->mixed[2]);
}

static void noise_runs_and_fades(void)
{
    sounding(60);
    snd_voice_t *v = &voices[0];
    snd_tone_t tone = v->tone;
    tone.sine = tone.saw = tone.pulse = tone.sub = tone.bite = tone.noise = 0.0f;
    part.patch.cutoff = 134.0f;
    part.patch.track = 0.0f;
    part.patch.sustain = 1.0f;
    part.patch.band = 0.0f;
    part.patch.squelch = 0.0f;
    part.patch.spread = part.patch.motion_pan = 0.0f;
    part.heard[SND_RESONANCE] = part.heard[SND_ENVELOPE] = 0.0f;
    part.stacked = 1;
    v->tone = tone;
    v->mixed[0] = v->mixed[1] = v->mixed[2] = 0.0f;
    tone.noise = 0.5f;
    uint32_t seed = v->seed;
    voice_once(&tone);
    CHECK(v->seed != seed, "noise that begins draws nothing");
    for (uint32_t block = 0; block < 4; block++) voice_once(&tone);
    tone.noise = 0.0f;
    voice_once(&tone);
    float first = 0.0f, last = 0.0f;
    for (uint32_t i = 0; i < 8; i++) { first += mid_of[i] * mid_of[i]; last += mid_of[24 + i] * mid_of[24 + i]; }
    CHECK(last < first * 0.25f, "noise taken away does not fade: %g then %g", (double)first, (double)last);
}

static void a_width_opens_the_sides(void)
{
    sounding(60);
    snd_voice_t *v = &voices[0];
    snd_tone_t tone = v->tone;
    tone.saw = 1.0f;
    part.stacked = 3;
    part.patch.motion_width = 0.0f;
    part.patch.motion_pan = 0.0f;
    for (uint32_t block = 0; block < 4; block++) voice_once(&tone);
    float loud = v->loud_heard;
    part.patch.spread = 0.05f / 0.7f;
    v->wide = 0.05f / (loud > 0.0f ? loud : 1.0f);
    v->side[0] = v->side[1] = 0.0f;
    voice_once(&tone);
    CHECK(desk.sided && side_of[31] != 0.0f, "a narrow width has no sides");
    part.patch.spread = 0.1f;
    v->wide = 0.0f;
    v->side[0] = v->side[1] = 0.0f;
    voice_once(&tone);
    CHECK(desk.sided && side_of[31] != 0.0f, "a width that opens has no sides");
    part.patch.spread = 0.5f;
    part.patch.motion_width = 1.0f;
    part.patch.wave = SND_WAVE_SQUARE;
    part.patch.speed = 0.005f;
    part.patch.grow = 0.0f;
    part.heard[SND_MOTION] = 1.0f;
    v->wobble = 0;
    v->moved = 1.0f;
    voice_once(&tone);
    CHECK(fabsf(v->wide - 0.7f) < 1e-3f, "the motion widens to %g", (double)v->wide);
}

static void the_quickest_attack_has_a_floor(void)
{
    begin(SND_PAD, 0);
    static const float ask[2] = {0.0001f, 0.00055f};
    for (uint32_t n = 0; n < 2; n++) {
        part.patch.attack = ask[n];
        part.paced = 0;
        snd_part_rates(&part, 32);
        float want = 1.0f - snd_pow2(-2.321928f / SND_RATE * 32.0f / (ask[n] < 0.0005f ? 0.0005f : ask[n]));
        CHECK(fabsf(part.rate[SND_RATE_ATTACK] - want) < 1e-6f, "attack %g is taken as %g", (double)ask[n], (double)part.rate[SND_RATE_ATTACK]);
    }
}

static void brightness_is_told(void)
{
    begin(SND_PAD, 0);
    memset(voices, 0, 4 * sizeof voices[0]);
    memset(part.heard, 0, sizeof part.heard);
    part.halved = part.anew = 0;
    part.patch.cutoff = part.patch.contour = part.patch.bend = part.patch.track = part.patch.press = part.patch.full = 0.0f;
    part.patch.motion_open = part.patch.motion_shape = part.patch.motion_bite = part.patch.motion_pitch = part.patch.squelch = 0.0f;
    part.patch.sync = 0;
    part.patch.ratio = 4.0f;
    snd_tone_t tone = {0};
    voices[0].part_of_loud = 1;
    voices[0].note = voices[0].target = 130.0f;
    float excess = snd_part_excess(&part, &tone);
    CHECK(fabsf(excess - 40.0f) < 1e-3f, "a high note alone is %g over", (double)excess);
    part.patch.cutoff = 100.0f;
    part.patch.track = 1.0f;
    part.patch.ratio = 0.0f;
    part.heard[SND_PITCH] = 10.0f;
    voices[0].note = voices[0].target = 60.0f;
    excess = snd_part_excess(&part, &tone);
    CHECK(fabsf(excess - 11.0f) < 1e-3f, "a bent filter is %g over", (double)excess);
    voices[0].loud = 0.02f;
    CHECK(!snd_part_holds(&part), "a voice almost gone holds the rate");
    voices[0].loud = 0.03f;
    CHECK(snd_part_holds(&part), "a voice still heard does not hold the rate");
}

static void the_shares_follow_the_width(void)
{
    begin(SND_PAD, 0);
    part.share[0] = 0.0f;
    part.heard[SND_WIDTH] = 3.0f;
    snd_part_shares(&part);
    CHECK(part.stack == 3.0f, "shares for three %g", (double)part.stack);
    part.heard[SND_WIDTH] = 5.0f;
    snd_part_shares(&part);
    CHECK(part.stack == 5.0f, "shares for five %g", (double)part.stack);
}

static void the_old_sound_rings_with_the_hands(void)
{
    static float left[32], right[32];
    sounding(60);
    for (uint32_t block = 0; block < 8; block++) snd_part_block(&part, left, right, 32);
    snd_part_keep(&part);
    part.heard[SND_PITCH] = 5.0f;
    for (uint32_t s = 0; s < SND_SOURCES; s++) part.level_heard[s] = 0.5f;
    part.fall = 3.0f;
    part.halved = 1;
    snd_part_t *old = snd_part_past(&part, 32);
    CHECK(old == &past, "the old sound is not kept ringing");
    CHECK(past.heard[SND_PITCH] == 5.0f && past.level_heard[0] == 0.5f && past.level_heard[1] == 0.5f && past.fall == 3.0f && past.halved == 1, "the old sound misses the hands: %g %g %g %u", (double)past.heard[SND_PITCH], (double)past.level_heard[0], (double)past.fall, past.halved);
    part.halved = 0;
    past.turned = 7;
    snd_part_open(&part, 32);
    CHECK(past.turned == part.turned && past.round == part.round && past.stacked == part.stacked, "the old sound runs apart: %u %u, %u %u", past.turned, part.turned, past.round, part.round);
}

static void dirt_takes_a_level_of_its_own(void)
{
    begin(SND_PAD, 0);
    static const float level[3] = {0.005f, 0.01f, 0.012f};
    static float x[3][32];
    part.patch.dirt = part.dirt = part.dirt_was = 1.0f;
    for (uint32_t n = 0; n < 3; n++) {
        part.patch.level = level[n];
        part.soiled = 0.0f;
        for (uint32_t i = 0; i < 32; i++) x[n][i] = 0.003f;
        snd_part_soils(&part, x[n], 32);
    }
    CHECK(!memcmp(x[0], x[1], sizeof x[0]) && memcmp(x[1], x[2], sizeof x[1]), "the quietest level is not one hundredth: %g %g %g", (double)x[0][0], (double)x[1][0], (double)x[2][0]);
    float still[32] = {0.0f};
    part.patch.level = 0.5f;
    part.soiled = 0.0f;
    for (uint32_t block = 0; block < 200; block++) {
        for (uint32_t i = 0; i < 32; i++) still[i] = 0.3f;
        snd_part_soils(&part, still, 32);
    }
    CHECK(fabsf(still[31]) < 0.001f, "a still level is not taken out: %g", (double)still[31]);
}

static void four_voices_and_no_more(void)
{
    static snd_voice_t four[4];
    static snd_part_t small;
    static float left[32], right[32];
    snd_patch_t patch = snd_sound(SND_PAD, SND_TECHNO)->patch;
    patch.strum = 0.0f;
    snd_part_start(&small, four, 4, &patch, 7);
    for (uint32_t i = 0; i < 4; i++) snd_part_on(&small, 60 + i * 4, 100);
    for (uint32_t block = 0; block < 4; block++) snd_part_block(&small, left, right, 32);
    CHECK(four[3].last[0] != 0.0f, "the fourth voice is silent");
}

int main(void)
{
    a_new_note_takes_the_voice_missed_least();
    a_single_voice_goes_back_to_the_key_still_held();
    a_strike_does_not_cut_what_sounded();
    healing();
    the_wheel_moves_one_thing();
    knobs_have_their_ranges();
    envelopes();
    the_motion_has_its_shapes();
    the_places_of_beats_and_the_mouth();
    a_new_strike_forgets_the_last();
    a_moved_shape_is_the_shape();
    the_voice_keeps_its_bounds();
    noise_runs_and_fades();
    a_width_opens_the_sides();
    the_quickest_attack_has_a_floor();
    brightness_is_told();
    the_shares_follow_the_width();
    the_old_sound_rings_with_the_hands();
    dirt_takes_a_level_of_its_own();
    four_voices_and_no_more();
    return failed != 0;
}
