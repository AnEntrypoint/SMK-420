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
    return failed != 0;
}
