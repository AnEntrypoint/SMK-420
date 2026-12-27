#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rumble.h"
#include "kits.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_drums_t drums;
static float left[SND_BLOCK], right[SND_BLOCK], kick[SND_BLOCK], wet[SND_BLOCK], echo[SND_BLOCK];
static double heard_sum, kick_sum, wet_sum, echo_sum;

static void begin(void) { snd_drums_start(&drums, SND_KIT[0], 1); }

static void run(uint32_t blocks)
{
    heard_sum = kick_sum = wet_sum = echo_sum = 0.0;
    for (uint32_t block = 0; block < blocks; block++) {
        for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = right[i] = kick[i] = wet[i] = echo[i] = 0.0f;
        snd_drums_block(&drums, left, right, kick, wet, echo, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) {
            heard_sum += fabs((double)left[i]);
            kick_sum += fabs((double)kick[i]);
            wet_sum += fabs((double)wet[i]);
            echo_sum += fabs((double)echo[i]);
        }
    }
}

static void knobs_and_roles(void)
{
    begin();
    snd_drum_set(&drums, SND_SNARE, SND_DRUM_LEVEL, 12288);
    CHECK(fabsf(drums.voice[SND_SNARE].target[SND_DRUM_LEVEL] - 1.0f) < 1e-3f, "three quarters of the level knob is %g", (double)drums.voice[SND_SNARE].target[SND_DRUM_LEVEL]);
    snd_drum_set(&drums, SND_SNARE, SND_DRUM_TUNE, SND_TOP);
    snd_drum_set(&drums, SND_SNARE, SND_DRUM_DECAY, 0);
    snd_drum_set(&drums, SND_SNARE, SND_DRUM_REVERB, SND_TOP / 2);
    CHECK(fabsf(drums.voice[SND_SNARE].target[SND_DRUM_TUNE] - 24.0f) < 1e-3f && fabsf(drums.voice[SND_SNARE].target[SND_DRUM_DECAY] + 3.0f) < 1e-3f, "tune and decay ends");
    CHECK(fabsf(drums.voice[SND_SNARE].target[SND_DRUM_REVERB] - 0.25f) < 1e-3f, "half a send is %g", (double)drums.voice[SND_SNARE].target[SND_DRUM_REVERB]);
    snd_drums_rumble(&drums, SND_TOP / 2);
    CHECK(fabsf(drums.rumble.amount - 0.25f) < 1e-3f, "half a rumble is %g", (double)drums.rumble.amount);
    CHECK(drums.kicks == (1u << SND_KICK | 1u << SND_KICK_SHORT), "kicks %x", drums.kicks);
    CHECK(drums.closes == 1u << SND_CLOSED_HAT && drums.closed == 1u << SND_OPEN_HAT, "hats %x %x", drums.closes, drums.closed);
    CHECK(drums.throws == (1u << SND_RIM | 1u << SND_SNARE | 1u << SND_SECOND), "thrown drums %x", drums.throws);
}

static void healing(void)
{
    begin();
    for (uint32_t d = 0; d < SND_DRUMS; d++) snd_drum_hit(&drums, d, 127);
    run(2);
    for (uint32_t d = 0; d < SND_DRUMS; d++) for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) drums.voice[d].target[c] = NAN;
    drums.voice[SND_TOM].target[SND_DRUM_TUNE] = 5.0f;
    drums.voice[SND_TOM].target[SND_DRUM_LEVEL] = 0.5f;
    drums.fall = NAN;
    for (uint32_t i = 0; i < 4; i++) drums.rest[i] = NAN;
    snd_drums_heal(&drums);
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        CHECK(!drums.voice[d].sounds, "drum %u still sounds", d);
        for (uint32_t c = 0; c < SND_DRUM_CONTROLS; c++) {
            float want = d == SND_TOM && c == SND_DRUM_TUNE ? 5.0f : d == SND_TOM && c == SND_DRUM_LEVEL ? 0.5f : c == SND_DRUM_LEVEL ? 1.0f : 0.0f;
            CHECK(drums.voice[d].target[c] == want && drums.voice[d].heard[c] == want, "drum %u control %u heals to %g and %g", d, c, (double)drums.voice[d].target[c], (double)drums.voice[d].heard[c]);
        }
    }
    CHECK(drums.fall == 0.0f && drums.rest[0] == 0.0f && drums.rest[1] == 0.0f && drums.rest[2] == 0.0f && drums.rest[3] == 0.0f, "what rang on survives");
}

static void what_a_control_aims_at(void)
{
    static snd_dials_t own[SND_SHAPED_LOOPS];
    begin();
    drums.thrown[0] = 1u << SND_SNARE;
    CHECK(snd_drum_goal(&drums, SND_SNARE, SND_DRUM_REVERB) == 1.0f && snd_drum_goal(&drums, SND_SNARE, SND_DRUM_DELAY) == 0.0f, "a thrown drum");
    CHECK(snd_drum_goal(&drums, SND_RIM, SND_DRUM_REVERB) == 0.0f, "another drum is thrown along");
    drums.thrown[0] = 0;
    memset(own, 0, sizeof own);
    drums.own = own;
    drums.voice[SND_TOM].shaped = 0;
    own[0].of[SND_OWN_REVERB] = 2.0f;
    own[0].of[SND_OWN_FILTER] = -2.0f;
    own[0].of[SND_OWN_DECAY] = 0.5f;
    CHECK(snd_drum_goal(&drums, SND_TOM, SND_DRUM_REVERB) == 1.0f, "a send past full");
    CHECK(snd_drum_goal(&drums, SND_TOM, SND_DRUM_COLOUR) == -1.0f, "a colour past its end %g", (double)snd_drum_goal(&drums, SND_TOM, SND_DRUM_COLOUR));
    CHECK(snd_drum_goal(&drums, SND_TOM, SND_DRUM_DECAY) == 1.5f, "the loop's decay %g", (double)snd_drum_goal(&drums, SND_TOM, SND_DRUM_DECAY));
    CHECK(snd_drum_goal(&drums, SND_TOM, SND_DRUM_TUNE) == 0.0f, "the loop tunes what it has no dial for");
}

static void the_filter_and_drive_knobs(void)
{
    static snd_drum_voice_t v;
    float low = -1.0f, high = -1.0f;
    for (float colour = -1.0f; colour <= 1.0f; colour += 0.125f) {
        v.heard[SND_DRUM_COLOUR] = colour;
        snd_drum_plan_colour(&v);
        CHECK(v.plan.goal[SND_RAMP_LOW] >= low && v.plan.goal[SND_RAMP_HIGH] >= high, "the colour turns back at %g", (double)colour);
        low = v.plan.goal[SND_RAMP_LOW];
        high = v.plan.goal[SND_RAMP_HIGH];
        if (colour == -1.0f) CHECK(low < 0.02f && high == 0.0f, "all the way back %g %g", (double)low, (double)high);
        if (colour == 0.0f) CHECK(low == 1.0f && high == 0.0f, "the middle filters %g %g", (double)low, (double)high);
        if (colour == 1.0f) CHECK(low == 1.0f && high > 0.3f, "all the way forward %g %g", (double)low, (double)high);
    }
    v.heard[SND_DRUM_DRIVE] = 0.0f;
    snd_drum_plan_drive(&v);
    CHECK(v.plan.goal[SND_RAMP_WET] == 0.0f && v.plan.goal[SND_RAMP_FOLD] == 0.0f, "no drive drives");
    v.heard[SND_DRUM_DRIVE] = 0.6f;
    snd_drum_plan_drive(&v);
    CHECK(v.plan.goal[SND_RAMP_WET] == 1.0f && v.plan.goal[SND_RAMP_FOLD] < 1e-4f, "it folds early");
    v.heard[SND_DRUM_DRIVE] = 1.0f;
    snd_drum_plan_drive(&v);
    CHECK(fabsf(v.plan.goal[SND_RAMP_FOLD] - 1.0f) < 1e-4f && fabsf(v.plan.goal[SND_RAMP_HOT] - 16.0f) < 0.05f, "full drive %g %g", (double)v.plan.goal[SND_RAMP_FOLD], (double)v.plan.goal[SND_RAMP_HOT]);
}

static void a_strike(void)
{
    begin();
    snd_drum_hit(&drums, SND_SNARE, 127);
    CHECK(drums.voice[SND_SNARE].sounds && fabsf(drums.voice[SND_SNARE].velocity - 1.0f) < 1e-5f, "the hardest hit %g", (double)drums.voice[SND_SNARE].velocity);
    snd_drum_hit(&drums, SND_TOM, 1);
    CHECK(fabsf(drums.voice[SND_TOM].velocity - 0.2f) < 1e-3f, "the softest hit %g", (double)drums.voice[SND_TOM].velocity);
    snd_drum_voice_t *v = &drums.voice[SND_SNARE];
    v->last = 0.5f;
    v->heard[SND_DRUM_REVERB] = 0.5f;
    v->heard[SND_DRUM_DELAY] = 0.25f;
    v->band[0] = v->band[1] = v->colour[0] = v->colour[1] = 3.0f;
    for (uint32_t i = 0; i < 4; i++) drums.rest[i] = 0.0f;
    snd_drum_hit(&drums, SND_SNARE, 100);
    CHECK(drums.rest[0] == 0.5f && drums.rest[2] == 0.25f && drums.rest[3] == 0.125f, "what sounded is cut: %g %g %g", (double)drums.rest[0], (double)drums.rest[2], (double)drums.rest[3]);
    CHECK(drums.rest[1] == 0.5f * SND_KIT[0][SND_SNARE].side, "its side is cut: %g", (double)drums.rest[1]);
    CHECK(v->last == 0.0f && v->band[0] == 0.0f && v->band[1] == 0.0f && v->colour[0] == 0.0f && v->colour[1] == 0.0f, "the new strike starts in the old state");
    snd_drum_hit(&drums, SND_OPEN_HAT, 100);
    snd_drum_hit(&drums, SND_CLOSED_HAT, 100);
    CHECK(drums.voice[SND_OPEN_HAT].choke == 0.0f && drums.voice[SND_CLOSED_HAT].choke == 1.0f && drums.voice[SND_SNARE].choke == 1.0f, "the closed hat chokes the open one only");
    CHECK(snd_drum_gap(v, &(snd_drum_t){.burst_gap = 0.0f}) == 440u, "a gap of none");
    CHECK(snd_drum_gap(v, &(snd_drum_t){.burst_gap = 9.0f}) == 8820u, "the longest gap");
    CHECK(snd_drum_gap(v, &(snd_drum_t){.burst_gap = 1e-6f}) == 32u, "the shortest gap");
}

static void where_a_drum_goes(void)
{
    begin();
    snd_drums_rumble(&drums, SND_TOP);
    snd_drum_hit(&drums, SND_KICK, 127);
    run(100);
    CHECK(heard_sum > 1.0 && kick_sum > 1.0 && wet_sum == 0.0 && echo_sum == 0.0, "kick %g %g %g %g", heard_sum, kick_sum, wet_sum, echo_sum);
    begin();
    snd_drum_hit(&drums, SND_TOM, 127);
    run(100);
    CHECK(heard_sum > 1.0 && kick_sum == 0.0 && wet_sum == 0.0 && echo_sum == 0.0, "tom %g %g %g %g", heard_sum, kick_sum, wet_sum, echo_sum);
    double full_wet, full_echo;
    begin();
    snd_drum_set(&drums, SND_TOM, SND_DRUM_REVERB, SND_TOP);
    snd_drum_set(&drums, SND_TOM, SND_DRUM_DELAY, SND_TOP);
    snd_drum_hit(&drums, SND_TOM, 127);
    run(100);
    full_wet = wet_sum;
    full_echo = echo_sum;
    CHECK(full_wet > 1.0 && full_echo > 1.0, "no send %g %g", full_wet, full_echo);
    begin();
    snd_drum_set(&drums, SND_TOM, SND_DRUM_REVERB, SND_TOP / 2);
    snd_drum_set(&drums, SND_TOM, SND_DRUM_DELAY, SND_TOP);
    snd_drum_hit(&drums, SND_TOM, 127);
    run(100);
    CHECK(fabs(wet_sum / full_wet - 0.25) < 0.02 && fabs(echo_sum / full_echo - 1.0) < 0.02, "half a send gives %g and %g", wet_sum / full_wet, echo_sum / full_echo);
}

static void every_drum_ends(void)
{
    begin();
    for (uint32_t d = 0; d < SND_DRUMS; d++) snd_drum_hit(&drums, d, 127);
    run(100);
    CHECK(heard_sum > 1.0, "nothing sounds");
    run(14000);
    run(100);
    CHECK(heard_sum == 0.0, "something sounds after ten seconds: %g", heard_sum);
    for (uint32_t d = 0; d < SND_DRUMS; d++) CHECK(!drums.voice[d].sounds && drums.voice[d].last == 0.0f, "drum %u does not end", d);
}

int main(void)
{
    knobs_and_roles();
    healing();
    what_a_control_aims_at();
    the_filter_and_drive_knobs();
    a_strike();
    where_a_drum_goes();
    every_drum_ends();
    return failed != 0;
}
