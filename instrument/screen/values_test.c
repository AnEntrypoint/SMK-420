/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sound/rig.h"
#include "shown.h"

enum { TAPE = 28672 };
static unsigned long checks, bad;
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];

static void expect(int right, const char *what, int32_t value, const char *said, float is)
{
    checks++;
    if (!right && ++bad <= 40) printf("%s at %d: the screen says %s and the sound has %g\n", what, value, said, (double)is);
}

static float number_in(const char *said)
{
    while (*said == 'x' || *said == '+') said++;
    char *end;
    float number = strtof(said, &end);
    return *end == 'k' ? number * 1000.0f : *end == 's' ? number * 1000.0f : number;
}

static const char *says(uint32_t job, uint32_t shows, int32_t value)
{
    static char text[16];
    scr_say_value(text, sizeof text, shows, scr_places(job), value, 0);
    return text;
}

static void near(const char *what, uint32_t job, uint32_t shows, int32_t value, float is, float share, float least)
{
    const char *said = says(job, shows, value);
    float room = snd_abs(is) * share;
    expect(snd_abs(number_in(said) - is) <= room + least + (strlen(said) > 1u && said[strlen(said) - 1u] == 's' && said[strlen(said) - 2u] != 'm' ? 51.0f : 0.0f), what, value, said, is);
}

static float decibels(float gain) { return 6.0206f * snd_octaves(gain); }

static void levels(int32_t value)
{
    snd_rig_set(&rig, SND_BASS, SND_TRACK_LEVEL, value);
    float is = rig.level[SND_BASS];
    if (value < 370) { expect(!strcmp(says(J_KEYS, SCR_LEVEL, value), "OFF"), "a level near nothing", value, says(J_KEYS, SCR_LEVEL, value), is); return; }
    if (value > 380) near("LEVEL in dB", J_KEYS, SCR_LEVEL, value, decibels(is), 0.0f, 0.56f);
    if (value > 520) near("OUTPUT in dB below the most", J_OUTPUT, SCR_OUTPUT, value, decibels(is / 1.7777778f), 0.0f, 0.56f);
}

static float corner(const snd_filter_t *f) { return f->position < 0.0f ? 18000.0f * snd_pow2(-f->down * f->position) : 20.0f * snd_pow2(f->up * f->position); }

static void filters(int32_t value)
{
    static const uint8_t KIND[SND_TRACKS] = {SCR_FILTER_BASS, SCR_FILTER, SCR_FILTER, SCR_FILTER_PAD, SCR_FILTER_DRUMS};
    for (uint32_t track = 0; track < SND_TRACKS; track++) {
        snd_rig_set(&rig, track, SND_FILTER, value);
        const char *said = says(J_FILTER, KIND[track], value);
        float place = snd_two_sided(value);
        if (place == 0.0f) expect(!strcmp(said, "OPEN"), "an open filter", value, said, 0.0f);
        else if (snd_abs(place) < 0.01f) continue;
        else if (place > 0.0f || track == SND_TRACK_DRUMS) near("the filter's corner", J_FILTER, KIND[track], value, corner(&rig.filter[track]), 0.07f, 1.0f);
        else near("how far a sound is closed", J_FILTER, KIND[track], value, 100.0f * rig.part[track].target[SND_FILTER], 0.0f, 1.0f);
    }
    snd_rig_shared(&rig, SND_SHARED_FILTER, value);
    if (snd_abs(rig.all.position) >= 0.01f) near("the corner over everything", J_ALL_FILTER, SCR_JOB[J_ALL_FILTER].shows, value, corner(&rig.all), 0.07f, 1.0f);
}

static void insides(int32_t value)
{
    snd_part_set(&rig.part[SND_LEAD], SND_ATTACK, value);
    snd_part_set(&rig.part[SND_LEAD], SND_DECAY, value);
    snd_part_set(&rig.part[SND_LEAD], SND_RELEASE, value);
    snd_part_set(&rig.part[SND_LEAD], SND_SUSTAIN, value);
    snd_part_set(&rig.part[SND_LEAD], SND_GLIDE, value);
    snd_part_set(&rig.part[SND_LEAD], SND_LENGTH, value);
    near("ATTACK in ms", J_ATTACK, SCR_JOB[J_ATTACK].shows, value, 1000.0f * rig.part[SND_LEAD].patch.attack, 0.03f, 0.55f);
    near("DECAY in ms", J_DECAY, SCR_JOB[J_DECAY].shows, value, 1000.0f * rig.part[SND_LEAD].patch.decay, 0.03f, 0.55f);
    near("RELEASE in ms", J_RELEASE, SCR_JOB[J_RELEASE].shows, value, 1000.0f * rig.part[SND_LEAD].patch.release, 0.03f, 0.55f);
    near("SUSTAIN in percent", J_SUSTAIN, SCR_JOB[J_SUSTAIN].shows, value, 100.0f * rig.part[SND_LEAD].patch.sustain, 0.0f, 0.6f);
    near("LENGTH in times", J_LENGTH, SCR_JOB[J_LENGTH].shows, value, rig.part[SND_LEAD].target[SND_LENGTH], 0.09f, 0.06f);
    if (rig.part[SND_LEAD].patch.glide > 0.0f) near("GLIDE in ms", J_GLIDE, SCR_GLIDE, value, 1000.0f * rig.part[SND_LEAD].patch.glide, 0.02f, 6.0f);
    else expect(!strcmp(says(J_GLIDE, SCR_GLIDE, value), "ON"), "no glide", value, says(J_GLIDE, SCR_GLIDE, value), 0.0f);
    snd_rig_shared(&rig, SND_SHARED_TAIL, value);
    snd_rig_shared(&rig, SND_SHARED_FEEDBACK, value);
    near("TAIL in ms", J_TAIL, SCR_JOB[J_TAIL].shows, value, 1000.0f * rig.reverb.asked.tail, 0.04f, 1.0f);
    near("FEEDBACK in percent", J_FEEDBACK, SCR_JOB[J_FEEDBACK].shows, value, 100.0f * rig.delay.target[SND_DELAY_FEEDBACK], 0.0f, 1.2f);
}

static void plain_ones(int32_t value)
{
    near("TEMPO", J_TEMPO, SCR_TEMPO, value, 40.0f + 200.0f * snd_part_of(value), 0.0f, 0.06f);
    near("STRUM in ms", J_STRUM, SCR_MILLISECONDS, value, 120.0f * snd_part_of(value), 0.0f, 1.0f);
    near("SWING", J_GROOVE, SCR_SWING, value, 50.0f + 25.0f * snd_part_of(value), 0.0f, 1.0f);
    near("a share", J_REVERB, SCR_PERCENT, value, 100.0f * snd_part_of(value), 0.0f, 0.51f);
    near("a two-way share", J_SHAPE, SCR_TWO_WAY, value, 100.0f * snd_two_sided(value), 0.0f, 1.0f);
    near("a share without its side", J_PHASER, SCR_PHASER, value, 100.0f * snd_abs(snd_two_sided(value)), 0.0f, 1.0f);
    near("the light", J_LIGHT, SCR_BRIGHTNESS, value, 50.0f + 50.0f * snd_part_of(value), 0.0f, 1.0f);
    expect(!strcmp(says(J_ARP_LATCH, SCR_ON, value), job_place(J_ARP_LATCH, value) ? "ON" : "OFF"), "a switch", value, says(J_ARP_LATCH, SCR_ON, value), (float)job_place(J_ARP_LATCH, value));
    float sent = (float)(value >> 7) / 127.0f;
    if (!(value & 127)) near("the MC-420's cutoff", SCR_CUTOFF, SCR_CUT, value * 127 / 16256 * VALUE_TOP / 127, 440.0f * snd_pow2((110.5f * sent - 40.5f) * (1.0f / 12.0f)), 0.06f, 1.0f);
}

static void places(void)
{
    static const char *const SPEED[5] = {"x1/4", "x1/2", "x1", "x2", "x4"};
    for (uint32_t job = 0; job < J_COUNT; job++) {
        uint32_t count = scr_places(job), shows = SCR_JOB[job].shows;
        for (uint32_t place = 0; count > 1u && place < count; place++) {
            int32_t value = (int32_t)((place * (uint32_t)VALUE_TOP + (count - 1u) / 2u) / (count - 1u));
            const char *said = says(job, shows, value);
            expect(job_place(job, value) == place, "a place's value", value, JOB[job].name, (float)job_place(job, value));
            if (shows == SCR_SEMITONES) expect((int32_t)number_in(said) == (int32_t)place - (int32_t)(count - 1u) / 2, JOB[job].name, value, said, (float)place);
            if (job == J_INTERVAL) {
                snd_part_set(&rig.part[SND_LEAD], SND_INTERVAL, value);
                expect(number_in(said) == rig.part[SND_LEAD].target[SND_INTERVAL], "TUNE 2 in semitones", value, said, rig.part[SND_LEAD].target[SND_INTERVAL]);
            }
            if (shows == SCR_BARS) expect((uint32_t)number_in(said) == place + 1u, JOB[job].name, value, said, (float)place);
            if (shows == SCR_COUNT) expect((uint32_t)number_in(said) == place, JOB[job].name, value, said, (float)place);
            if (shows == SCR_SPEED) expect(place < 5u && !strcmp(said, SPEED[place]), JOB[job].name, value, said, (float)place);
        }
    }
}

static void drum_pitch(void)
{
    for (int32_t value = 0; value <= VALUE_TOP; value++) {
        snd_drum_set(&rig.drums, SND_KICK, SND_DRUM_TUNE, value);
        near("a drum's PITCH in semitones", J_COUNT, SCR_TWO_OCTAVES, value, rig.drums.voice[SND_KICK].target[SND_DRUM_TUNE], 0.0f, 1.2f);
    }
}

static void taken(void)
{
    screen_view_t view;
    memset(&view, 0, sizeof view);
    view.take = 2;
    for (uint32_t length = 0; length <= 4u * SCR_BAR; length += 2u * SCR_BAR) for (uint32_t beats = 0; beats < 40u; beats++) {
        char said[12] = "", is[12];
        uint32_t inside = length ? beats % (length / SCR_BEAT) : beats;
        view.loop[2] = (scr_loop_t){.start = 3000, .length = (uint16_t)length};
        view.beat = 3000u + beats * SCR_BEAT + beats % SCR_BEAT;
        scr_say_taken(&view, said, sizeof said);
        snprintf(is, sizeof is, "%u.%u", inside / 4u + 1u, inside % 4u + 1u);
        expect(!strcmp(said, is), "the bar and beat of a take, inside its loop when it has one", (int32_t)beats, said, (float)inside);
    }
}

static void sides(void)
{
    static const uint8_t LEVELS[] = {J_KEYS, J_LOOPS, J_DRUMS, J_LEVEL_1, J_LEVEL_4, J_LOOP_LEVEL};
    screen_view_t view;
    memset(&view, 0, sizeof view);
    view.filters = SCR_FILTER_BASS;
    for (uint32_t side = 0; side < 2u; side++) for (uint32_t n = 0; n < sizeof LEVELS; n++) {
        view.side = (uint8_t)side;
        expect(scr_shows(&view, LEVELS[n]) == (side ? SCR_PERCENT : SCR_LEVEL), "a level of the MC-420 is a share of its full level", LEVELS[n], side ? "MC-420" : "SMK", (float)scr_shows(&view, LEVELS[n]));
        expect(scr_shows(&view, J_FILTER) == SCR_FILTER_BASS, "the filter in hand", 0, "", 0.0f);
    }
}

static void numbers(void)
{
    static const struct { int32_t value; uint32_t shows; const char *text; } WORDS[] = {{12288, SCR_LEVEL, "0"}, {16383, SCR_LEVEL, "+5"}, {0, SCR_LEVEL, "OFF"}, {16383, SCR_OUTPUT, "0"}, {12288, SCR_OUTPUT, "-5"}, {0, SCR_OUTPUT, "OFF"}, {8192, SCR_FILTER, "OPEN"}, {0, SCR_FILTER, "-100"}, {0, SCR_FILTER_ALL, "150"}, {0, SCR_FILTER_DRUMS, "60"}, {0, SCR_LOW_CUT, "OPEN"}, {16383, SCR_HIGH_CUT, "OPEN"}};
    for (uint32_t n = 0; n < sizeof WORDS / sizeof *WORDS; n++) expect(!strcmp(says(J_KEYS, WORDS[n].shows, WORDS[n].value), WORDS[n].text), WORDS[n].text, WORDS[n].value, says(J_KEYS, WORDS[n].shows, WORDS[n].value), 0.0f);
    char text[16];
    scr_say_value(text, sizeof text, SCR_PERCENT, 0, 0, "GIVEN");
    expect(!strcmp(text, "GIVEN"), "a given text", 0, text, 0.0f);
}

int main(void)
{
    snd_rig_start(&rig, tape, TAPE, room);
    for (int32_t value = 0; value <= VALUE_TOP; value++) { levels(value); filters(value); insides(value); plain_ones(value); }
    places();
    drum_pitch();
    taken();
    sides();
    numbers();
    printf("%lu numbers compared with the sound, %lu wrong\n", checks, bad);
    return bad != 0;
}
