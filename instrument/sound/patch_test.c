/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "sounds.h"
#include "voice.h"

enum { FRAMES = 44096, VOICES = 5 };
static snd_part_t part;
static snd_voice_t voices[VOICES];

static const snd_patch_t PLAIN = {.tone = {.sine = 0.9f, .saw = 0.2f, .bite = 0.5f}, .kind = SND_LEAD, .width = 1, .restart = 1, .cutoff = 70.0f, .resonance = 0.3f, .contour = 30.0f, .track = 0.5f,
    .attack = 0.001f, .decay = 3.0f, .sustain = 0.9f, .release = 0.1f, .open_attack = 0.001f, .open_decay = 0.15f, .ratio = 3.0f, .push = 1.0f, .level = 0.4f};

static void start(const snd_patch_t *patch) { snd_part_start(&part, voices, VOICES, patch, 3); }
static void run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) {
        for (uint32_t i = 0; i < SND_BLOCK; i++) heard_left[at + i] = heard_right[at + i] = 0.0f;
        (void)snd_part_block(&part, heard_left + at, heard_right + at, SND_BLOCK);
    }
}
static double bright(uint32_t from, uint32_t frames)
{
    double steps = 0, all = 1e-18;
    for (uint32_t i = from + 1; i < from + frames; i++) { double d = (double)heard_left[i] - (double)heard_left[i - 1]; steps += d * d; all += (double)heard_left[i] * (double)heard_left[i]; }
    return sqrt(steps / all);
}
static double hertz(uint32_t from, uint32_t frames)
{
    uint32_t first = 0, last = 0, turns = 0;
    for (uint32_t i = from + 1; i < from + frames; i++) if (heard_left[i - 1] < 0.0f && heard_left[i] >= 0.0f) { if (!first) first = i; else turns++; last = i; }
    return turns ? 44100.0 * turns / (last - first) : 0.0;
}
static void play(const snd_patch_t *patch, uint32_t velocity) { start(patch); snd_part_on(&part, 48, velocity); run(0, FRAMES); }

static void strength_is_a_colour(void)
{
    snd_patch_t p = PLAIN;
    double soft[2], hard[2];
    for (uint32_t on = 0; on < 2; on++) {
        p.press = on ? 1.0f : 0.0f;
        play(&p, 40);
        soft[on] = bright(2000, 8000);
        play(&p, 120);
        hard[on] = bright(2000, 8000);
    }
    printf("press: soft to hard %.3f to %.3f at rest, %.3f to %.3f at full\n", soft[0], hard[0], soft[1], hard[1]);
    CHECK(hard[1] / soft[1] > 1.3 * hard[0] / soft[0], "press makes no other colour");
}

static void fm_dies_away(void)
{
    snd_patch_t p = PLAIN;
    p.contour = 0.0f;
    p.cutoff = 105.0f;
    p.tone.saw = 0.0f;
    play(&p, 100);
    double stays = bright(35000, 8000);
    p.strike = 1.0f;
    play(&p, 100);
    double early = bright(200, 2000), late = bright(35000, 8000);
    printf("strike: %.3f at the start, %.3f after 0.8 s, %.3f without\n", early, late, stays);
    CHECK(late < 0.6 * stays && late < 0.6 * early, "the FM does not die away: %.3f of %.3f", late, stays);
}

static void noise_is_a_breath(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.noise = 0.8f};
    p.contour = 0.0f;
    p.cutoff = 100.0f;
    play(&p, 100);
    double stays = rms_of(heard_left + 35000, 8000);
    p.puff = 1.0f;
    play(&p, 100);
    double late = rms_of(heard_left + 35000, 8000), early = rms_of(heard_left + 200, 1500);
    CHECK(late < 0.05 * stays && early > 0.3 * stays, "puff: noise %.4f early, %.4f late, %.4f without", early, late, stays);
}

static void pitch_bends(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.sine = 1.0f};
    for (int32_t way = -1; way <= 1; way += 2) {
        p.bend = 12.0f * (float)way;
        p.bend_time = 0.8f;
        play(&p, 100);
        double early = hertz(300, 2500), late = hertz(30000, 12000);
        CHECK(fabs(late - 130.81) < 1.0, "a bent note does not end on its pitch: %.2f Hz", late);
        CHECK(way < 0 ? early < 0.75 * late : early > 1.35 * late, "bend %d: %.1f Hz early, %.1f late", way, early, late);
    }
}

static void resonance_moves(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.saw = 1.0f};
    p.contour = 0.0f;
    p.resonance = 0.1f;
    p.squelch_time = 0.2f;
    double early[2], late[2];
    for (uint32_t on = 0; on < 2; on++) {
        p.squelch = on ? 0.8f : 0.0f;
        play(&p, 100);
        early[on] = bright(1000, 3000);
        late[on] = bright(35000, 8000);
    }
    printf("squelch: %.3f early with, %.3f without; %.3f and %.3f late\n", early[1], early[0], late[1], late[0]);
    CHECK(early[1] > 1.15 * early[0] && fabs(late[1] / late[0] - 1.0) < 0.05, "the resonance does not fall back");
    CHECK(peak_of(heard_left, FRAMES) < 1.5, "squelch reaches %.2f", peak_of(heard_left, FRAMES));
}

static void band_thins(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.saw = 1.0f};
    p.contour = 0.0f;
    p.cutoff = 84.0f;
    play(&p, 100);
    double low = bright(20000, 16000);
    p.band = 1.0f;
    play(&p, 100);
    double band = bright(20000, 16000);
    printf("band: brightness %.3f to %.3f\n", low, band);
    CHECK(band > 1.5 * low, "the band-pass keeps the low end");
}

static void notes_differ(void)
{
    static float first[8192];
    snd_patch_t p = PLAIN;
    p.track = 0.0f;
    for (uint32_t on = 0; on < 2; on++) {
        p.vary = on ? 1.0f : 0.0f;
        start(&p);
        double most = 0, whole = 0;
        for (uint32_t hit = 0; hit < 8; hit++) {
            snd_part_on(&part, 48, 100);
            run(0, 8192);
            snd_part_all_off(&part);
            run(8192, 32768);
            whole = rms_of(heard_left, 8192);
            for (uint32_t i = 0; i < 8192; i++) { double d = fabs((double)heard_left[i] - (double)first[i]); if (hit && d > most) most = d; }
            if (!hit) memcpy(first, heard_left, sizeof first);
        }
        if (on) CHECK(most > 0.1 * whole, "vary: all notes are the same");
        else CHECK(most < 0.02 * whole, "without vary repeated notes differ by %.4f of %.4f", most, whole);
    }
}

static void wanders_without_a_loop(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.saw = 1.0f};
    p.contour = 0.0f;
    p.sustain = 1.0f;
    double least[2], most[2];
    for (uint32_t on = 0; on < 2; on++) {
        p.wander = on ? 24.0f : 0.0f;
        p.wander_speed = 3.0f;
        play(&p, 100);
        least[on] = 1e9;
        most[on] = 0;
        for (uint32_t at = 8000; at < 42000; at += 2700) { double b = bright(at, 2700); least[on] = fmin(least[on], b); most[on] = fmax(most[on], b); }
    }
    printf("wander: brightness moves by %.2f with, %.2f without\n", most[1] / least[1], most[0] / least[0]);
    CHECK(most[1] / least[1] > 1.15 && most[0] / least[0] < 1.1, "wander does not move the filter");
    CHECK(jolt_of(heard_left + 2000, 40000) < 0.6, "wander clicks: %.3f", jolt_of(heard_left + 2000, 40000));
}

static void motion_grows(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.sine = 1.0f};
    p.motion = 1.0f;
    p.speed = 6.0f;
    p.motion_pitch = 2.0f;
    p.grow = 0.8f;
    play(&p, 100);
    double early = 0, late = 0;
    for (uint32_t at = 500; at < 6000; at += 1000) early = fmax(early, fabs(hertz(at, 1500) - 130.81));
    for (uint32_t at = 34000; at < 41000; at += 1000) late = fmax(late, fabs(hertz(at, 1500) - 130.81));
    CHECK(late > 8.0 && early < 0.5 * late, "grow: the vibrato is %.2f Hz early, %.2f late", early, late);
}

static void band_and_dirt_glide(void)
{
    for (uint32_t which = 0; which < 4; which++) {
        snd_patch_t p = PLAIN;
        p.tone = (snd_tone_t){.saw = 1.0f};
        float *const field = which < 2 ? &p.band : &p.dirt;
        float from = which & 1u ? 1.0f : 0.0f, to = 1.0f - from;
        *field = from;
        start(&p);
        snd_part_on(&part, 48, 100);
        run(0, 22048);
        if (which < 2) part.patch.band = to; else part.patch.dirt = to;
        run(22048, 5 * SND_BLOCK);
        float reached = which < 2 ? part.band : part.dirt;
        CHECK(fabsf(reached - to) <= 0.05f, "%s from %.0f to %.0f under a held note: only %.2f after 3.6 ms", which < 2 ? "band" : "dirt", (double)from, (double)to, (double)reached);
        run(22048 + 5 * SND_BLOCK, 22048 - 5 * SND_BLOCK);
        double before = jolt_of(heard_left + 12000, 10000), after = jolt_of(heard_left + 34000, 10000), most = jolt_of(heard_left + 22044, 1024);
        CHECK(most < 1.6 * fmax(before, after), "%s from %.0f to %.0f under a held note: jolt %.4f, %.4f before and %.4f after", which < 2 ? "band" : "dirt", (double)from, (double)to, most, before, after);
    }
}

static void chord_is_played(void)
{
    snd_patch_t p = PLAIN;
    p.strum = 0.004f;
    p.uneven = 1.0f;
    start(&p);
    for (uint32_t nth = 0; nth < 4; nth++) snd_part_on_later(&part, 48 + 5 * nth, 100, SND_LIVE, nth);
    CHECK(!voices[0].wait, "the first note of a chord waits");
    for (uint32_t nth = 1; nth < 4; nth++) CHECK((float)voices[nth].wait >= 5.51f * ((float)nth - 0.4f) - 1.0f && (float)voices[nth].wait <= 5.52f * ((float)nth + 0.4f) && voices[nth].velocity < voices[0].velocity, "note %u of a chord waits %u blocks at %.2f", nth, voices[nth].wait, (double)voices[nth].velocity);
    run(0, 4096);
    for (uint32_t nth = 0; nth < 4; nth++) CHECK(!voices[nth].wait && voices[nth].loud > 0.1f, "note %u of a chord stays silent", nth);
    snd_part_on(&part, 80, 100);
    uint32_t waits = 0;
    for (uint32_t i = 0; i < VOICES; i++) waits += voices[i].wait;
    CHECK(!waits, "a note by itself waits");
}

static void a_waiting_note_is_free(void)
{
    snd_patch_t p = PLAIN;
    p.strum = 0.02f;
    start(&p);
    for (uint32_t nth = 0; nth < 3; nth++) snd_part_on_later(&part, 48 + 5 * nth, 100, SND_LIVE, nth);
    CHECK(voices[1].wait && voices[2].wait, "no note of the chord waits");
    snd_part_all_off(&part);
    run(0, 32);
    float most = 0.0f;
    for (uint32_t at = 32; at < 8032; at += SND_BLOCK) { run(at, SND_BLOCK); for (uint32_t i = 1; i < 3; i++) most = voices[i].loud > most ? voices[i].loud : most; }
    CHECK(most == 0.0f, "a note let go while it waited sounds late at %.3f", (double)most);
    start(&p);
    for (uint32_t nth = 0; nth < VOICES; nth++) snd_part_on_later(&part, 48 + 2 * nth, 100, SND_LIVE, nth);
    for (uint32_t nth = 0; nth < VOICES; nth++) {
        snd_part_on(&part, 80 + nth, 100);
        for (uint32_t i = 0; i < VOICES; i++) CHECK(voices[i].key != 80 + nth || !voices[i].wait, "a note waits because the voice it took was waiting");
    }
    snd_part_all_off(&part);
    run(0, 16000);
    for (uint32_t i = 0; i < VOICES; i++) CHECK(!voices[i].gate && !voices[i].wait, "voice %u of a chord let go is held or waits", i);
}

static double tone_at(uint32_t from, uint32_t frames, double at)
{
    double c = 0, s = 0;
    for (uint32_t i = 0; i < frames; i++) { double w = 0.5 - 0.5 * cos(6.283185307 * i / frames), a = 6.283185307 * at * i / 44100.0; c += w * (double)heard_left[from + i] * cos(a); s += w * (double)heard_left[from + i] * sin(a); }
    return sqrt(c * c + s * s) / frames;
}

static double loudest(uint32_t from, uint32_t frames, double low, double high)
{
    double best = 0, where = 0;
    for (double at = 65.4064; at < high; at += 65.4064) if (at > low) { double x = tone_at(from, frames, at); if (x > best) { best = x; where = at; } }
    return where;
}

static void a_vowel_turns(void)
{
    snd_patch_t p = PLAIN;
    p.tone = (snd_tone_t){.saw = 1.0f};
    p.contour = 0.0f;
    p.cutoff = 120.0f;
    p.vowel = 1.0f;
    p.mouth[0] = 76.5f;
    p.mouth[1] = 90.2f;
    p.mouth_to[0] = 72.9f;
    p.mouth_to[1] = 86.1f;
    p.mouth_time = 1.4f;
    start(&p);
    snd_part_on(&part, 36, 100);
    run(0, FRAMES);
    double early[2] = {loudest(200, 2700, 300, 950), loudest(200, 2700, 1000, 2000)}, late[2] = {loudest(36000, 5400, 300, 950), loudest(36000, 5400, 1000, 2000)};
    printf("vowel: %.0f and %.0f Hz turn to %.0f and %.0f\n", early[0], early[1], late[0], late[1]);
    CHECK(fabs(early[0] - 678) < 70 && fabs(early[1] - 1493) < 100 && fabs(late[0] - 551) < 40 && fabs(late[1] - 1179) < 40, "the vowel does not turn from 678 and 1493 to 551 and 1179 Hz");
}

static void any_mixture_stays_in_bounds(void)
{
    uint32_t seed = 9;
    double most = 0;
    for (uint32_t round = 0; round < 400; round++) {
        snd_patch_t p = PLAIN;
        float *const field[] = {&p.press, &p.strike, &p.puff, &p.bend, &p.bend_time, &p.band, &p.squelch, &p.squelch_time, &p.vary, &p.wander, &p.wander_speed, &p.grow, &p.strum, &p.uneven, &p.resonance, &p.tone.saw, &p.tone.noise, &p.tone.bite};
        static const float widest[] = {1, 1, 1, 24, 1, 1, 1, 2, 1, 24, 12, 2, 0.02f, 1, 1, 1, 1, 1};
        for (uint32_t f = 0; f < sizeof widest / sizeof *widest; f++) { float x = snd_noise(&seed); *field[f] = widest[f] * (f == 3 ? x : snd_abs(x)); }
        if (round & 2u) { p.vowel = 1.0f; p.motion = 1.0f; p.speed = 8.0f; p.motion_mouth = 1.0f; for (uint32_t m = 0; m < 2; m++) { p.mouth[m] = 76.0f + 56.0f * snd_noise(&seed); p.mouth_to[m] = 76.0f + 56.0f * snd_noise(&seed); } }
        p.mono = (uint8_t)(round & 1u);
        start(&p);
        for (uint32_t nth = 0; nth < 5; nth++) { snd_noise(&seed); snd_part_on_later(&part, 24 + (seed >> 20) % 72u, 1 + (seed >> 8) % 127u, SND_LIVE, nth); run(nth * 1600, 1600); }
        snd_part_all_off(&part);
        run(8000, 8000);
        double peak = peak_of(heard_left, 16000);
        CHECK(peak < 4.0, "mixture %u reaches %g", round, peak);
        most = peak > most ? peak : most;
    }
    printf("400 mixtures of all fields: peak %.2f\n", most);
}

static snd_part_t before_it;
static float stays[32768];

static void a_held_note_keeps_its_sound(void)
{
    double worst = -200, away = 0;
    for (uint32_t kind = 0; kind < SND_KINDS; kind++) for (uint32_t a = 0; a < SND_STYLES; a++) for (uint32_t b = 0; b <= SND_STYLES; b++) {
        const snd_patch_t *old = &snd_sound(kind, a)->patch;
        for (uint32_t twin = 0; twin < 2; twin++) {
            start(old);
            part.past = &before_it;
            snd_part_on(&part, 50, 100);
            if (!old->mono) snd_part_on(&part, 57, 80);
            run(0, 8192);
            if (twin && b < SND_STYLES) snd_part_sound(&part, &snd_sound(kind, b)->patch);
            run(8192, 4096);
            if (twin && b < SND_STYLES) snd_part_sound(&part, &snd_sound(kind, (b + 1u) % SND_STYLES)->patch);
            snd_part_off(&part, 50);
            run(12288, 20480);
            if (!twin) for (uint32_t i = 0; i < 32768; i++) stays[i] = heard_left[i];
        }
        double other = 0, all = 1e-18;
        for (uint32_t i = 8192; i < 32768; i++) { double d = (double)heard_left[i] - (double)stays[i]; other += d * d; all += (double)stays[i] * (double)stays[i]; }
        double apart = 10.0 * log10(other / all + 1e-20);
        CHECK(b < SND_STYLES ? apart < -30.0 : apart < -150.0, "%s changes to %u and its held note differs by %.1f dB", snd_sound(kind, a)->name, b, apart);
        if (b < SND_STYLES && apart > worst) worst = apart;
        if (b == SND_STYLES || a == b) continue;
        const snd_patch_t *next = &snd_sound(kind, (b + 1u) % SND_STYLES)->patch;
        snd_part_all_off(&part);
        snd_part_on(&part, 62, 100);
        const snd_voice_t *v = 0;
        for (uint32_t i = 0; i < VOICES; i++) if (voices[i].gate) v = &voices[i];
        CHECK(v && !v->old && snd_voice_of(&part, v) == &part && part.patch.cutoff == next->cutoff, "a new note does not get the new sound");
        away += v != 0;
    }
    printf("held notes through two changes of sound: at most %.1f dB from a twin without a change, %.0f new notes in the new sound\n", worst, away);
}

int main(void)
{
    a_held_note_keeps_its_sound();
    strength_is_a_colour();
    fm_dies_away();
    noise_is_a_breath();
    pitch_bends();
    resonance_moves();
    band_thins();
    band_and_dirt_glide();
    notes_differ();
    wanders_without_a_loop();
    motion_grows();
    chord_is_played();
    a_waiting_note_is_free();
    a_vowel_turns();
    any_mixture_stays_in_bounds();
    return finish("patch");
}
