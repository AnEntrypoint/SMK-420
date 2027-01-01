/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "rig.h"

enum { TAPE = 28672 };
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];

static void begin(void) { snd_rig_start(&rig, tape, TAPE, room); }

static void run(uint32_t from, uint32_t frames)
{
    for (uint32_t at = from; at < from + frames; at += SND_BLOCK) snd_rig_block(&rig, heard_left + at, heard_right + at, SND_BLOCK);
}

typedef struct { const char *name, *kick, *snare, *closed, *open, *perc, *shaker, *bass; uint8_t style, root, wide; float beat; int32_t duck, rumble; uint8_t up[16]; } demo_t;
static const demo_t DEMO[SND_STYLES] = {
    {"techno", "x...x...x...x...", "", "", "..x...x...x...x.", "...x..x....x....", "xxxxxxxxxxxxxxxx", "..x...x...x..xx.", SND_TECHNO, 33, 0, 0.4615f, 12000, 8000, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0}},
    {"psytrance", "x...x...x...x...", "", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "", "", ".xxx.xxx.xxx.xxx", SND_PSYTRANCE, 33, 0, 0.4138f, 0, 0, {0}},
    {"dub", "........x.......", "", "x..x..x.x..x..x.", "", "......x....x....", "..x...x...x...x.", "x..x..x...x.x...", SND_DUB, 33, 0, 0.8f, 8000, 5000, {0, 0, 0, 3, 0, 0, 7, 0, 0, 0, 5, 0, 3, 0, 0, 0}},
    {"broken", "x.....x...x.....", "....x.......x..x", "x.xxx.x.xxx.x.xx", "..............x.", "...x.....x......", "", "x..x..x...x...x.", SND_BROKEN, 31, 0, 0.4511f, 9000, 0, {0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 10, 0}},
    {"percussive", "x...x...x...x...", "", "..x...x...x...x.", "", "x..x..x.x..x.xx.", "x.xxx.xxx.xxx.xx", "..x..x....x..x..", SND_PERCUSSIVE, 36, 0, 0.4839f, 10000, 0, {0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"psydub", "x.......x.......", "", "..x...x...x...x.", "..........x.....", "...x..x.......x.", "", "x.xx..x.x.xx..x.", SND_PSYDUB, 33, 0, 0.6f, 9000, 4000, {0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 3, 5, 0, 0, 7, 0}},
};

static int on(const char *steps, uint32_t step) { return steps[0] && steps[step & 15u] == 'x'; }

static void demo(const demo_t *d, const char *folder)
{
    static const uint8_t lead[16] = {12, 0, 15, 0, 0, 19, 0, 12, 0, 22, 0, 0, 24, 0, 19, 0}, chord[3] = {12, 15, 19};
    begin();
    snd_rig_tempo(&rig, d->beat);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, d->style);
    snd_rig_kit(&rig, d->style);
    snd_rig_shared(&rig, SND_SHARED_DUCK, d->duck);
    snd_rig_shared(&rig, SND_SHARED_RUMBLE, d->rumble);
    snd_rig_set(&rig, SND_STAB, SND_TRACK_DELAY, 9500);
    snd_rig_set(&rig, SND_STAB, SND_TRACK_REVERB, 7000);
    snd_rig_set(&rig, SND_LEAD, SND_TRACK_DELAY, 8000);
    snd_rig_set(&rig, SND_LEAD, SND_TRACK_LEVEL, 9500);
    snd_rig_set(&rig, SND_PAD, SND_TRACK_LEVEL, 9000);
    snd_rig_set(&rig, SND_PAD, SND_TRACK_REVERB, 8000);
    uint32_t step_frames = (uint32_t)(d->beat * 44100.0f / 4.0f) / SND_BLOCK * SND_BLOCK, at = 0, last = 0;
    for (uint32_t step = 0; at + step_frames < LONGEST; step++, at += step_frames) {
        uint32_t bar = step / 16u, velocity = step & 1u ? 85 : 112;
        if (on(d->kick, step)) snd_rig_hit(&rig, SND_KICK, 120);
        if (on(d->snare, step)) snd_rig_hit(&rig, SND_SNARE, 112);
        if (on(d->closed, step)) snd_rig_hit(&rig, SND_CLOSED_HAT, velocity);
        if (on(d->open, step)) snd_rig_hit(&rig, SND_OPEN_HAT, 100);
        if (on(d->perc, step)) snd_rig_hit(&rig, step & 2u ? SND_HIGH_PERC : SND_LOW_PERC, velocity);
        if (on(d->shaker, step)) snd_rig_hit(&rig, SND_SHAKER, velocity);
        if (last) { snd_part_off(&rig.part[SND_BASS], last); last = 0; }
        if (on(d->bass, step)) { last = d->root + d->up[step & 15u]; snd_part_on(&rig.part[SND_BASS], last, 108); }
        if ((step & 15u) == 6 || (step & 31u) == 27) for (uint32_t k = 0; k < 3; k++) snd_part_on(&rig.part[SND_STAB], d->root + 12 + chord[k], 105);
        if ((step & 15u) == 8 || (step & 31u) == 29) snd_part_all_off(&rig.part[SND_STAB]);
        if (bar >= 2) { snd_part_all_off(&rig.part[SND_LEAD]); if (lead[step & 15u]) snd_part_on(&rig.part[SND_LEAD], d->root + 12 + lead[step & 15u], 95); }
        if (step == 16) for (uint32_t k = 0; k < 3; k++) snd_part_on(&rig.part[SND_PAD], d->root + 24 + chord[k] % 12, 80);
        if (bar == 3) snd_rig_set(&rig, SND_BASS, SND_FILTER, 8192 - 350 * (int32_t)(step & 15u));
        if (bar == 4) snd_rig_set(&rig, SND_BASS, SND_FILTER, SND_MIDDLE);
        run(at, step_frames);
    }
    double loud = momentary(heard_left, heard_right, at), peak = fmax(peak_of(heard_left, at), peak_of(heard_right, at));
    printf("rig demo %-11s %.1f LUFS, peak %.2f\n", d->name, loud, peak);
    CHECK(loud > -14.5 && loud < -5.0 && peak <= 0.881, "%s is at %.1f LUFS, peak %.2f", d->name, loud, peak);
    if (folder) save_wave(folder, d->name, heard_left, heard_right, at);
}

static void silence(void)
{
    begin();
    run(0, 44096);
    CHECK(peak_of(heard_left, 44096) == 0.0 && peak_of(heard_right, 44096) == 0.0, "the rig sounds at rest");
    uint32_t seed = 5;
    for (uint32_t c = 0; c < SND_TRACK_CONTROLS; c++) for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_noise(&seed); snd_rig_set(&rig, t, c, (int32_t)(seed >> 18)); }
    run(0, 44096);
    CHECK(peak_of(heard_left, 44096) == 0.0, "turned knobs make a sound at rest");
}

static void extremes(void)
{
    uint32_t seed = 1234;
    for (uint32_t round = 0; round < 60; round++) {
        begin();
        for (uint32_t step = 0; step < 300; step++) {
            for (uint32_t change = 0; change < 3; change++) {
                snd_noise(&seed);
                int32_t value = (int32_t)(seed >> 18);
                if (value < 4096) value = 0;
                if (value > 12288) value = SND_TOP;
                snd_rig_set(&rig, (seed >> 6 & 7u) % SND_TRACKS, (seed >> 9 & 31u) % SND_TRACK_CONTROLS, value);
            }
            snd_noise(&seed);
            if (!(step & 1u)) snd_rig_shared(&rig, (seed >> 9 & 31u) % SND_SHARED_CONTROLS, seed >> 31 ? (int32_t)(seed >> 18 & 15u) : (int32_t)(seed >> 18));
            if (seed >> 27 == 6 || seed >> 27 == 7) snd_rig_throw(&rig, seed >> 9 & 3u, seed >> 12 & 3u, seed >> 27 == 6);
            if (seed >> 27 == 8) { snd_part_moves(&rig.part[seed >> 9 & 3u], (seed >> 12 & 7u) % SND_MOVED); snd_part_wave(&rig.part[seed >> 9 & 3u], seed >> 15 & 7u); }
            if (seed >> 27 == 9 || seed >> 27 == 10) snd_rig_own(&rig, seed >> 9 & 15u, (seed >> 13 & 7u) % SND_OWN_COUNT, (int32_t)(seed >> 11 & 16383u));
            if (seed >> 27 == 3) snd_rig_tempo(&rig, 0.2f + (float)(seed >> 10 & 255u) * 0.005f);
            if (seed >> 27 == 4) snd_rig_sound(&rig, seed >> 9 & 3u, (seed >> 12 & 7u) % SND_STYLES);
            if (seed >> 27 == 5) snd_rig_kit(&rig, (seed >> 12 & 7u) % SND_KITS);
            snd_part_t *part = &rig.part[seed >> 8 & 3u];
            if (seed & 0x40000000u) snd_part_on(part, 24 + (seed >> 14 & 63u), 127); else snd_part_off(part, 24 + (seed >> 14 & 63u));
            snd_rig_hit(&rig, (seed >> 20 & 15u) % SND_DRUMS, 127);
            run(0, (1u + (seed >> 12 & 15u)) * SND_BLOCK);
            double peak = fmax(peak_of(heard_left, 512), peak_of(heard_right, 512));
            CHECK(peak <= 0.881, "round %u step %u reaches %g", round, step, peak);
            if (!(peak <= 0.881)) break;
        }
    }
}

static void sound_change(void)
{
    begin();
    double settled = 0, moving = 0;
    snd_part_on(&rig.part[SND_PAD], 45, 100);
    run(0, 88192);
    settled = jolt_of(heard_left + 44096, 44096);
    for (uint32_t s = 0; s < 24; s++) { snd_rig_sound(&rig, SND_PAD, s); run(s * 8192, 8192); }
    moving = jolt_of(heard_left, 24 * 8192);
    printf("rig sound change: jolt %.4f, settled %.4f\n", moving, settled);
}

static double level_of(uint32_t from, uint32_t frames) { return rms_of(heard_left + from, frames) + rms_of(heard_right + from, frames); }

static void chord(void)
{
    begin();
    snd_rig_sound(&rig, SND_PAD, SND_TECHNO);
    rig.part[SND_PAD].patch.attack = 0.001f;
    for (uint32_t k = 0; k < 3; k++) snd_part_on(&rig.part[SND_PAD], 45 + 5 * k, 110);
}

static void punches(void)
{
    chord();
    run(0, 176384);
    double plain = level_of(132288, 44096), settled = jolt_of(heard_left + 44096, 44096);
    static const struct { const char *name; uint32_t control; int32_t value; double low, high; } CASE[] = {
        {"cloud", SND_SHARED_CLOUD, SND_TOP, 1.05, 4.0}, {"shimmer without a send", SND_SHARED_SHIMMER, SND_TOP, 0.98, 1.02},
        {"noise", SND_SHARED_NOISE, SND_TOP, 1.05, 4.0}, {"gate", SND_SHARED_GATE_PUMP, 0, 0.5, 0.85}, {"pump", SND_SHARED_GATE_PUMP, SND_TOP, 0.3, 0.8},
        {"low cut", SND_SHARED_LOW_CUT, 1, 0.1, 0.95}, {"sweep up", SND_SHARED_SWEEP, 1, 0.0, 0.5}, {"gate in sixteenths", SND_SHARED_CHOP, 1, 0.5, 0.85},
        {"tape stop", SND_SHARED_TAPE_STOP, 1, 0.0, 0.0001}};
    for (uint32_t i = 0; i < sizeof CASE / sizeof *CASE; i++) {
        chord();
        run(0, 44096);
        snd_rig_shared(&rig, CASE[i].control, CASE[i].value);
        run(44096, 132288);
        double share = level_of(132288, 44096) / plain, moving = jolt_of(heard_left + 22048, 150000);
        printf("rig %s: level %.3f of the plain chord, jolt %.4f of %.4f\n", CASE[i].name, share, moving, settled);
        CHECK(share >= CASE[i].low && share <= CASE[i].high, "%s is at %.3f", CASE[i].name, share);
        if (CASE[i].control != SND_SHARED_NOISE) CHECK(moving < 5.0 * settled + 0.02, "%s clicks: %.4f", CASE[i].name, moving);
        snd_rig_shared(&rig, CASE[i].control, CASE[i].control == SND_SHARED_GATE_PUMP ? SND_MIDDLE : 0);
        run(0, 88192);
        CHECK(level_of(44096, 44096) > 0.6 * plain, "%s does not come back: %.3f", CASE[i].name, level_of(44096, 44096) / plain);
    }
}

static void throws(void)
{
    static const char *const name[SND_THROWS] = {"throw to reverb", "throw to delay", "freeze"};
    for (uint32_t what = 0; what < SND_THROWS; what++) for (uint32_t hand = 0; hand < SND_KINDS; hand++) {
        begin();
        snd_rig_throw(&rig, what, hand, 1);
        run(0, 4096);
        snd_part_on(&rig.part[hand], hand == SND_BASS ? 45 : 57, 120);
        run(4096, 11008);
        snd_part_all_off(&rig.part[hand]);
        rig.part[hand].patch.release = 0.05f;
        rig.part[hand].patch.sustain = 0.0f;
        rig.part[hand].patch.decay = 0.05f;
        run(15104, 4096);
        if (what != SND_THROW_FREEZE) snd_rig_throw(&rig, what, hand, 0);
        run(19200, 88192);
        double early = level_of(28000, 22048), late = level_of(85000, 22048);
        printf("rig %s, kind %u: %.4f then %.4f\n", name[what], hand, early, late);
        if (hand == SND_BASS && what != SND_THROW_FREEZE) CHECK(early < 1e-3, "%s takes the bass: %.4f", name[what], early);
        else CHECK(early > 2e-3, "%s, kind %u, leaves nothing: %.5f", name[what], hand, early);
        if (what == SND_THROW_FREEZE) CHECK(late > 0.7 * early && late < 1.5 * early, "freeze, kind %u, moves from %.4f to %.4f", hand, early, late);
    }
}

static void taken_in(void)
{
    static int32_t came[2u * SND_BLOCK];
    for (uint32_t i = 0; i < SND_BLOCK; i++) came[2u * i] = came[2u * i + 1u] = (int32_t)(0.3f * 8388352.0f * 0.35f * sinf(6.2831853f * (float)i / (float)SND_BLOCK));
    float unity = 1.0f / (8388352.0f * 0.35f);
    begin();
    snd_rig_take(&rig, came, unity, 0.0f);
    run(0, 44096);
    double plain = level_of(22048, 22048);
    CHECK(peak_of(heard_left, 44096) > 0.29 && peak_of(heard_left, 44096) < 0.31, "an input through the rig peaks at %.3f", peak_of(heard_left, 44096));
    CHECK(peak_of(heard_right, 44096) == 0.0, "the plain side is taken too");
    snd_rig_shared(&rig, SND_SHARED_CHOP, 1);
    run(0, 88192);
    CHECK(level_of(44096, 44096) < 0.85 * plain, "the gate leaves the input at %.3f", level_of(44096, 44096) / plain);
    snd_rig_shared(&rig, SND_SHARED_CHOP, 0);
    snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 1);
    run(0, 88192);
    CHECK(level_of(66144, 22048) < 0.001 * plain, "tape stop leaves the input at %.3f", level_of(66144, 22048) / plain);
    begin();
    snd_rig_take(&rig, came, 0.0f, 0.0f);
    run(0, 4096);
    CHECK(peak_of(heard_left, 4096) == 0.0, "an input that is not taken is heard");
}

static void shimmer(void)
{
    chord();
    snd_rig_set(&rig, SND_PAD, SND_TRACK_REVERB, SND_TOP);
    snd_rig_shared(&rig, SND_SHARED_SHIMMER, SND_TOP);
    snd_rig_shared(&rig, SND_SHARED_CLOUD, SND_TOP);
    snd_rig_shared(&rig, SND_SHARED_TAIL, SND_TOP);
    run(0, 528000);
    double loud = level_of(400000, 88000);
    snd_part_all_off(&rig.part[SND_PAD]);
    run(0, 528000);
    double after = level_of(480000, 44000);
    printf("rig shimmer at full with the longest tail: %.3f, 12 s after the notes %.4f\n", loud, after);
    CHECK(after < 0.6 * loud, "shimmer keeps itself up: %.4f of %.4f", after, loud);
}

static void numbers(void)
{
    for (uint32_t i = 0; i < SND_SOUNDS; i++) {
        const snd_sound_t *s = &SND_SOUND[i];
        CHECK(s->number && snd_sound_numbered(s->number) == s, "sound %s has number %u, which is missing or taken", s->name, s->number);
        CHECK(s->patch.kind < SND_KINDS && (i >= SND_KINDS * SND_STYLES || s->patch.kind == i / SND_STYLES), "sound %s stands among the wrong kind", s->name);
        snd_home_t home = snd_sound_home(s->number);
        CHECK(home.there && home.kind == s->patch.kind && (home.homed ? snd_sound_at(home.kind, home.family, home.place) == snd_sound_numbered(snd_base_of(s->number)) : !s->home), "sound %s is not found where it lives", s->name);
        CHECK(s->name[0] && !s->name[sizeof s->name - 1u], "sound %u has no name or too long a one", i);
    }
    for (uint32_t i = 0; i < SND_SOUNDS; i++) {
        const snd_sound_t *s = &SND_SOUND[i];
        if (!s->home || snd_version_of(s->number)) continue;
        for (uint32_t v = 1; v < SND_VERSIONS; v++) {
            const snd_sound_t *other = snd_sound_numbered(s->number + v * SND_A_VERSION);
            CHECK(other && snd_version_of(other->number) == v && other->patch.kind == s->patch.kind && other->home == s->home && strcmp(other->name, s->name), "the pad of %s has no sound %u of its own", s->name, v + 1u);
        }
    }
    for (uint32_t k = 0; k < SND_KITS; k++) CHECK(SND_KIT_NUMBER[k] && snd_kit_numbered(SND_KIT_NUMBER[k]) == k, "kit %u has number %u, which is missing or taken", k, SND_KIT_NUMBER[k]);
    for (uint32_t k = 0; k < SND_KITS; k++) {
        snd_home_t home = snd_kit_home(SND_KIT_NUMBER[k]);
        CHECK(home.there && (home.homed ? snd_kit_at(home.family, home.place) == snd_kit_numbered(snd_base_of(SND_KIT_NUMBER[k])) : !SND_KIT_HOME[k]), "kit %u is not found where it lives", k);
    }
    for (uint32_t home = 0; home <= SND_FAMILIES * SND_FAMILY_PLACES + 1u; home++) {
        snd_home_t h = snd_home_of(2, home);
        CHECK(h.there && h.homed == (home && home <= SND_FAMILIES * SND_FAMILY_PLACES) && (!h.homed || SND_HOME(h.family, h.place) == home), "home %u reads as family %u, place %u", home, h.family, h.place);
    }
    CHECK(!snd_sound_home(0).there && !snd_sound_home(65535).there && !snd_kit_home(65535).there && !snd_sound_at(0, SND_FAMILIES, 0) && snd_kit_at(0, SND_FAMILY_PLACES) == SND_KITS, "a sound or kit that is gone is found");
    CHECK(!snd_sound_numbered(0) && snd_kit_numbered(0) == SND_KITS, "number 0 is a sound or a kit");
}

static void sources(void)
{
    begin();
    snd_part_t *p = &rig.part[SND_PAD];
    snd_part_on_from(p, 57, 100, SND_LIVE);
    snd_part_on_from(p, 57, 100, SND_LOOPS);
    snd_part_off_from(p, 57, SND_LIVE);
    uint32_t held = 0;
    for (uint32_t i = 0; i < p->count; i++) held += p->voices[i].gate;
    CHECK(held == 1, "a live note off ends the loop's note: %u held", held);
    snd_part_t *b = &rig.part[SND_BASS];
    b->patch.mono = 1;
    for (uint32_t same = 0; same < 2; same++) {
        uint32_t strikes = same ? 40u : 47u;
        snd_part_on_from(b, 40, 100, SND_LIVE);
        snd_part_on_from(b, strikes, 100, SND_LOOPS + 3u);
        snd_part_off_from(b, strikes, SND_LOOPS + 3u);
        CHECK(b->voices[0].gate && b->voices[0].key == 40 && b->voices[0].source == SND_LIVE && b->voices[0].shaped == b->live, "a loop's note over a held key leaves the key to the loop");
        b->patch.mono = 0;
        snd_part_off_from(b, 40, SND_LIVE);
        for (uint32_t i = 0; i < b->count; i++) CHECK(!b->voices[i].gate, "a key sounds on after a loop struck over it and the sound turned polyphonic");
        b->patch.mono = 1;
    }
    snd_part_level(p, SND_LOOPS, 0.0f);
    run(0, 220512);
    CHECK(level_of(200000, 20000) < 1e-3, "the loops' level does not silence the loops: %.4f", level_of(200000, 20000));
}

static void nothing_broken_goes_out(void)
{
    float left[SND_BLOCK], right[SND_BLOCK], said[2];
    int32_t out[2 * SND_BLOCK];
    static const float BROKEN[] = {NAN, -NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 1.5f};
    for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = 0.5f; right[i] = -0.88f; }
    CHECK(!snd_rig_put(left, right, out, said, 1000.0f, 0.0f, SND_BLOCK) && out[0] == 500 && out[63] == -880 && said[0] == 500.0f, "a sound block does not go out as it is");
    for (uint32_t b = 0; b < sizeof BROKEN / sizeof *BROKEN; b++) {
        right[SND_BLOCK - 1u] = BROKEN[b];
        CHECK(snd_rig_put(left, right, out, said, 8388352.0f, 0.0f, SND_BLOCK) == 1u && out[63] == 0 && said[1] == 0.0f && out[62] == 4194176, "broken value %u goes out as %d", b, out[63]);
    }
}

static void nothing_hangs(void)
{
    static const uint32_t KEY[3] = {40, 47, 52}, FROM[2] = {SND_LIVE, SND_LOOPS + 3u};
    begin();
    snd_part_t *p = &rig.part[SND_STAB];
    uint32_t tried = 0, left = 0;
    for (uint32_t length = 2, all = 49; length <= 6; length++, all *= 7) for (uint32_t code = 0; code < all; code++) for (uint32_t first = 0; first < 2; first++) {
        memset(p->voices, 0, sizeof *p->voices * p->count);
        p->held = 0;
        p->patch.mono = (uint8_t)first;
        uint32_t down = 0;
        for (uint32_t i = 0, c = code; i < length; i++, c /= 7) {
            uint32_t act = c % 7;
            if (act == 6) { p->patch.mono ^= 1u; continue; }
            if (down >> act & 1u) snd_part_off_from(p, KEY[act % 3], FROM[act / 3]);
            else snd_part_on_from(p, KEY[act % 3], 100, FROM[act / 3]);
            down ^= 1u << act;
        }
        if (down) continue;
        tried++;
        uint32_t open = 0;
        for (uint32_t i = 0; i < p->count; i++) open |= p->voices[i].gate;
        left += open;
    }
    CHECK(tried > 1000 && !left, "%u of %u orders of keys, loops and the switch to one voice leave a voice open", left, tried);
}

static void shaped(uint32_t from, uint32_t slot, uint32_t frames)
{
    const float ticks = 1.3932f;
    for (uint32_t at = 0; at < frames; at += SND_BLOCK) {
        if (slot < SND_SHAPED) snd_rig_shape_step(&rig, slot, fmodf((float)(at / SND_BLOCK + 1u) * ticks, 15360.0f), 15360.0f, ticks);
        if (!at) {
            snd_part_on_from(&rig.part[SND_STAB], 60, 100, from);
            snd_part_on_from(&rig.part[SND_BASS], 33, 100, from);
        }
        if (!(at % 5504u)) for (uint32_t d = 0; d < SND_DRUMS; d++) snd_rig_hit_from(&rig, d, 100, from);
        snd_rig_block(&rig, heard_left + at, heard_right + at, SND_BLOCK);
    }
}

static void shapes(void)
{
    enum { FRAMES = 88192 };
    static float plain[2][FRAMES];
    begin();
    shaped(SND_LIVE, SND_SHAPED, FRAMES);
    memcpy(plain[0], heard_left, sizeof plain[0]);
    begin();
    snd_rig_shape(&rig, 5, SND_SHAPE_OFFBEAT, SND_TOP);
    shaped(SND_LIVE, 5, FRAMES);
    CHECK(!memcmp(plain[0], heard_left, sizeof plain[0]), "a loop's volume effect changes what is played live");
    begin();
    for (uint32_t s = SND_SHAPED_LOOPS; s < SND_SHAPED; s++) snd_rig_shape(&rig, s, SND_SHAPE_OFFBEAT, SND_TOP);
    shaped(SND_LOOPS + 5u, SND_SHAPED_LOOPS + SND_STAB, FRAMES);
    CHECK(!memcmp(plain[0], heard_left, sizeof plain[0]), "a live volume effect changes a loop");
    begin();
    for (uint32_t d = 0; d < SND_DRUMS; d++) { snd_drum_set(&rig.drums, d, SND_DRUM_REVERB, 0); snd_drum_set(&rig.drums, d, SND_DRUM_DELAY, 0); }
    snd_rig_shape(&rig, 5, SND_SHAPE_OFFBEAT, SND_TOP);
    for (uint32_t b = 0; b < 200; b++) snd_rig_shape_step(&rig, 5, 100.0f, 15360.0f, 1.3932f);
    shaped(SND_LOOPS + 5u, 5, FRAMES);
    for (uint32_t beat = 1; beat < 4; beat++) {
        double closed = level_of(beat * 22050u + 6000u, 4000u), open = level_of(beat * 22050u + 13000u, 6000u);
        CHECK(open > 0.01 && closed < 0.02 * open, "OFFBEAT at full leaves %.5f on beat %u, %.5f between", closed, beat, open);
    }
    CHECK(rig.healed == 0, "the volume effects break a sound");
}

static void motions(void)
{
    static const char *const names[SND_MOVED] = {"filter", "shape", "pitch", "level", "pan", "bite", "width"};
    for (uint32_t what = 0; what < SND_MOVED; what++) for (uint32_t wave = 0; wave < SND_WAVES; wave++) {
        chord();
        run(0, 8192);
        snd_part_moves(&rig.part[SND_PAD], what);
        snd_part_wave(&rig.part[SND_PAD], wave);
        snd_part_speed(&rig.part[SND_PAD], 4.0f);
        snd_part_set(&rig.part[SND_PAD], SND_MOTION, SND_TOP);
        run(8192, 88192);
        double peak = peak_of(heard_left, 96384), jolt = jolt_of(heard_left + 8192, 88192);
        CHECK(peak < 0.9 && level_of(50000, 40000) > 0.01, "motion of %s, wave %u: peak %.3f, level %.4f", names[what], wave, peak, level_of(50000, 40000));
        CHECK(jolt < 0.06, "motion of %s, wave %u, clicks: %.4f", names[what], wave, jolt);
    }
}

static void bass_thin(void)
{
    static const float hertz[3] = {80.0f, 160.0f, 320.0f};
    double heard[3];
    for (uint32_t k = 0; k < 3; k++) {
        begin();
        snd_rig_set(&rig, SND_BASS, SND_FILTER, SND_TOP);
        for (uint32_t i = 0; i < 88192; i++) heard_left[i] = heard_right[i] = 0.3f * sinf(6.2831853f * hertz[k] / SND_RATE * (float)(i % 44100u));
        double before = rms_of(heard_left + 44096, 44096);
        for (uint32_t at = 0; at < 88192; at += SND_BLOCK) snd_filter_block(&rig.filter[SND_BASS], heard_left + at, heard_right + at, SND_BLOCK);
        heard[k] = 20.0 * log10(rms_of(heard_left + 44096, 44096) / before);
        double design = -10.0 * log10(1.0 + pow(160.0 / (double)hertz[k], 8.0));
        CHECK(fabs(heard[k] - design) < 0.5, "bass high-pass at %g Hz: %.2f dB, the design says %.2f", (double)hertz[k], heard[k], design);
    }
    begin();
    double still = 0, moving = 0;
    for (uint32_t pass = 0; pass < 2; pass++) {
        for (uint32_t i = 0; i < 88192; i++) heard_left[i] = heard_right[i] = 0.3f * sinf(6.2831853f * 55.0f / SND_RATE * (float)(i % 8820u));
        for (uint32_t at = 0; at < 88192; at += SND_BLOCK) {
            if (pass) snd_rig_set(&rig, SND_BASS, SND_FILTER, (at / 11024u) & 1u ? SND_TOP : SND_MIDDLE);
            snd_filter_block(&rig.filter[SND_BASS], heard_left + at, heard_right + at, SND_BLOCK);
        }
        *(pass ? &moving : &still) = jolt_of(heard_left, 88192);
    }
    CHECK(moving < still + 0.01, "bass high-pass clicks while it turns: %.4f against %.4f", moving, still);
    printf("bass high-pass: 80 Hz %.1f dB, 160 Hz %.1f, 320 Hz %.1f; jolt %.4f while it turns\n", heard[0], heard[1], heard[2], moving);
}

static void cost(void)
{
    static const char *const names[SND_TRACKS] = {"track bass, 2 notes", "track lead, 2 notes", "track stab, 4 notes", "track pad, 5 notes", "track drums, 12"};
    begin();
    for (uint32_t t = 0; t < SND_KINDS; t++) {
        rig.part[t].patch.sustain = 1.0f;
        rig.part[t].patch.mono = 0;
        for (uint32_t k = 0; k < SND_NOTES_OF[t]; k++) snd_part_on(&rig.part[t], 36 + 12 * t + 4 * k, 100);
        snd_rig_set(&rig, t, SND_TRACK_DELAY, 9000);
        snd_rig_set(&rig, t, SND_TRACK_REVERB, 9000);
    }
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_DRIVE, 9000); snd_rig_set(&rig, t, SND_FILTER, 12000); }
    run(0, 8192);
    for (uint32_t t = 0; t < SND_TRACKS; t++)
        COST(names[t], if (t == SND_TRACK_DRUMS && !(round_ & 255)) for (uint32_t k = 0; k < SND_DRUMS; k++) snd_rig_hit(&rig, k, 100); snd_rig_track(&rig, t, SND_BLOCK));
    COST("track mix, effects and limiter", snd_rig_mix(&rig, heard_left, heard_right, SND_BLOCK));
    COST("track everything", if (!(round_ & 255)) for (uint32_t k = 0; k < SND_DRUMS; k++) snd_rig_hit(&rig, k, 100); snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK));
    printf("size rig %zu, tape %u, room %zu, sounds %zu, kits %zu bytes\n", sizeof rig, TAPE, sizeof room, sizeof SND_SOUND, sizeof SND_KIT);
}

static double heard_with(uint32_t what, int32_t value, uint32_t from, uint32_t drums, double *bright, double *late, double *back)
{
    begin();
    run(0, 160000);
    if (what < SND_OWN_COUNT) snd_rig_own(&rig, 2, what, value);
    if (drums) { snd_rig_hit_from(&rig, SND_SNARE, 110, from); snd_rig_hit_from(&rig, SND_TOM, 110, from); }
    else { snd_part_on_from(&rig.part[SND_STAB], 50, 100, from); snd_part_on_from(&rig.part[SND_BASS], 38, 100, from); }
    run(0, 8000);
    snd_part_off_from(&rig.part[SND_STAB], 50, from);
    snd_part_off_from(&rig.part[SND_BASS], 38, from);
    run(8000, 80000);
    double steps = 0, all = 1e-12;
    for (uint32_t i = 1; i < 6000; i++) { double d = (double)heard_left[i] - (double)heard_left[i - 1]; steps += d * d; all += (double)heard_left[i] * (double)heard_left[i]; }
    *bright = sqrt(steps / all);
    *late = rms_of(heard_left + 10000, 8000);
    *back = rms_of(heard_left + 40000, 40000);
    return sqrt(all / 6000);
}

static void loops_have_dials_of_their_own(void)
{
    static float plain[88000];
    static const struct { const char *name; uint32_t what; int32_t value; } CASE[] = {{"filter down", SND_OWN_FILTER, 2000}, {"filter up", SND_OWN_FILTER, 13000}, {"delay", SND_OWN_DELAY, SND_TOP}, {"reverb", SND_OWN_REVERB, SND_TOP}, {"longer", SND_OWN_DECAY, 13000}, {"shorter", SND_OWN_DECAY, 3000}, {"drive", SND_OWN_DRIVE, SND_TOP}};
    for (uint32_t drums = 0; drums < 2; drums++) {
        double bright, late, back;
        double loud = heard_with(SND_OWN_COUNT, 0, SND_LOOPS + 2u, drums, &bright, &late, &back);
        for (uint32_t i = 0; i < 88000; i++) plain[i] = heard_left[i];
        for (uint32_t c = 0; c < sizeof CASE / sizeof *CASE; c++) {
            double other_bright, other_late, other_back, other = heard_with(CASE[c].what, CASE[c].value, SND_LOOPS + 2u, drums, &other_bright, &other_late, &other_back);
            double is[] = {bright / other_bright, other_bright / bright, other_back / back, other_back / back, other_late / late, late / other_late, 1.2};
            double least[] = {1.2, 1.1, 2.0, 2.0, 1.15, 1.15, 1.1}, moved = 0;
            for (uint32_t i = 0; i < 88000; i++) moved += fabs((double)heard_left[i] - (double)plain[i]);
            printf("%s of one loop, %s: %.2f, level %+.1f dB\n", CASE[c].name, drums ? "drums" : "stab and bass", is[c], 20.0 * log10(other / loud));
            CHECK(is[c] > least[c] && moved > 1.0, "%s does too little to %s: %.2f", CASE[c].name, drums ? "drums" : "voices", is[c]);
            CHECK(peak_of(heard_left, 88000) < 1.0, "%s breaks up", CASE[c].name);
            (void)heard_with(CASE[c].what, CASE[c].value, SND_LOOPS + 3u, drums, &other_bright, &other_late, &other_back);
            double apart = 0;
            for (uint32_t i = 0; i < 88000; i++) apart = fmax(apart, fabs((double)heard_left[i] - (double)plain[i]));
            CHECK(apart == 0.0, "%s of one loop moves another by %g", CASE[c].name, apart);
        }
    }
    snd_rig_own(&rig, 99, 0, 5);
    snd_rig_own(&rig, 0, 99, 5);
    begin();
    for (uint32_t round = 0; round < 2; round++) for (uint32_t at = 0; at < 2; at++) for (uint32_t l = 0; l < SND_SHAPED_LOOPS; l++) for (uint32_t w = 0; w < SND_OWN_COUNT; w++) {
        snd_rig_own(&rig, l, w, at ? (w == SND_OWN_FILTER || w == SND_OWN_DECAY ? 8192 : 0) : 9000);
        int moved = !at || l + 1 < SND_SHAPED_LOOPS || w + 1 < SND_OWN_COUNT;
        CHECK((rig.part[0].own != 0) == moved, "dial %u of loop %u leaves the count at %u", w, l, rig.dialled);
    }
}

static void rate_never_flutters(void)
{
    for (uint32_t s = 0; s < SND_STYLES; s++) for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) {
        begin();
        for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_set(&rig, t, SND_TRACK_DRIVE, 9000);
        for (uint32_t j = 0; j < SND_KINDS; j++) { snd_rig_sound(&rig, j, s); rig.part[j].patch.sustain = rig.part[j].patch.open_sustain = 1.0f; rig.part[j].patch.motion = 0.0f; rig.part[j].target[SND_MOTION] = 0.0f; for (uint32_t i = 0; i < 4; i++) snd_part_on(&rig.part[j], 60 + 4 * i, 100); }
        run(0, 32000);
        uint32_t turns = 0, was = rig.part[k].halved, asked = 0;
        for (uint32_t step = 0; step < 64; step++) {
            if (step & 1u) for (uint32_t d = 0; d < SND_DRUMS; d++) snd_rig_hit(&rig, d, 110);
            for (uint32_t b = 0; b < 170; b++) { run(0, SND_BLOCK); turns += rig.part[k].halved != was; was = rig.part[k].halved; asked |= rig.part[k].crowded; }
        }
        CHECK(!turns, "%s held through eight bars changes its rate %u times", snd_sound(k, s)->name, turns);
        snd_part_all_off(&rig.part[k]);
        snd_part_on(&rig.part[k], 60, 100);
        rig.part[k].voices[0].loud = 0.0f;
        for (uint32_t i = 0; i < rig.part[k].count; i++) if (!rig.part[k].voices[i].gate) rig.part[k].voices[i].part_of_loud = 0;
        run(0, 3200);
        CHECK(rig.part[k].halved || !asked || rig.part[k].excess > SND_BRIGHTEST, "%s struck anew under load stays at the full rate", snd_sound(k, s)->name);
    }
}

static void broken_states_mend(void)
{
    static float whole[2][44800];
    const float BROKEN[3] = {0.0f / 0.0f, 1.0f / 0.0f, -1e30f};
    for (uint32_t place = 0; place < 6; place++) for (uint32_t kind = 0; kind < 3; kind++) {
        for (uint32_t twin = 0; twin < 2; twin++) {
            begin();
            snd_rig_shared(&rig, SND_SHARED_SHIMMER, 12000);
            snd_rig_set(&rig, SND_STAB, SND_TRACK_DELAY, 11000);
            snd_rig_set(&rig, SND_STAB, SND_TRACK_REVERB, 11000);
            rig.part[SND_STAB].patch.sustain = rig.part[SND_LEAD].patch.sustain = 1.0f;
            snd_part_on(&rig.part[SND_STAB], 60, 100);
            snd_part_on(&rig.part[SND_LEAD], 67, 100);
            if (place > 3) { rig.part[SND_PAD].patch.sustain = 1.0f; snd_part_on(&rig.part[SND_PAD], 60, 100); }
            if (place == 4) snd_rig_set(&rig, SND_PAD, SND_TRACK_COLOUR, 2000);
            run(0, 22400);
            if (twin) {
                float x = BROKEN[kind];
                if (place == 0) for (uint32_t k = SND_LEAD; k < SND_PAD; k++) for (uint32_t i = 0; i < rig.part[k].count; i++) if (rig.part[k].voices[i].part_of_loud) rig.part[k].voices[i].ladder.lag = x;
                if (place == 1) rig.delay.near_in[0] = rig.delay.near_in[1] = x;
                if (place == 2) rig.octave.low = x;
                if (place == 3) rig.octave.deep[0] = rig.octave.deep[1] = x;
                if (place > 3) rig.colour[SND_PAD].back[0] = rig.colour[SND_PAD].stage[0][0] = rig.colour[SND_PAD].stage[1][0] = x;
            }
            if (place == 5) { run(0, 3200); snd_rig_set(&rig, SND_PAD, SND_TRACK_COLOUR, 2000); }
            run(0, 44800);
            run(0, 44800);
            for (uint32_t i = 0; i < 44800; i++) whole[twin][i] = heard_left[i];
        }
        double off = decibels(rms_of(whole[1], 44800) / rms_of(whole[0], 44800)), bad = 0;
        for (uint32_t i = 0; i < 44800; i++) bad += !(fabs((double)whole[1][i]) < 2.0);
        CHECK(bad == 0.0 && fabs(off) < 0.5, "a broken state %u of kind %u stays: %.2f dB from its twin, %.0f broken frames", place, kind, off, bad);
    }
}

static double sharpest(const float *x, uint32_t frames)
{
    double most = 0;
    for (uint32_t i = 3; i < frames; i++) most = fmax(most, fabs((double)x[i] - 3.0 * (double)x[i - 1] + 3.0 * (double)x[i - 2] - (double)x[i - 3]));
    return most;
}

static void what_is_claimed_is_true(void)
{
    static const uint8_t CHORD[SND_KINDS][5] = {{36}, {67}, {60, 63, 67, 70}, {48, 55, 60, 63, 67}};
    uint32_t mixed = 0;
    for (uint32_t s = 0; s < SND_STYLES; s++) {
        begin();
        for (uint32_t k = 0; k < SND_KINDS; k++) { snd_rig_sound(&rig, k, s); rig.part[k].patch.release = 2.0f; }
        uint32_t luck = s * 7919u + 3u;
        for (uint32_t b = 0; b < 3000; b++) {
            luck = luck * 1664525u + 1013904223u;
            if (b % 60 == 0) for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < 5; i++) if (CHORD[k][i]) { if (luck >> (8u + k) & 1u) snd_part_on(&rig.part[k], CHORD[k][i], 100); else snd_part_off(&rig.part[k], CHORD[k][i]); }
            if (b % 90 == 0) for (uint32_t d = 0; d < SND_DRUMS; d++) snd_rig_hit(&rig, d, 100);
            if (b % 200 == 0) for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_set(&rig, t, SND_TRACK_DRIVE, luck >> (12u + t) & 1u ? 9000 : 0);
            snd_rig_beside(&rig, b % 100 < 50 ? 60u : 60u + (luck >> 20) % 400u);
            uint8_t hurried = rig.drums.hurried, slim[SND_KINDS];
            for (uint32_t k = 0; k < SND_KINDS; k++) slim[k] = rig.part[k].slim;
            snd_rig_crowd(&rig);
            uint8_t hurries = rig.drums.hurried;
            rig.drums.hurried = hurried;
            uint32_t less, want = snd_rig_drums_cost(&rig, &less) + snd_rig_shared_cost(&rig), half;
            rig.drums.hurried = hurries;
            if (rig.drums.dull) want -= less;
            for (uint32_t k = 0; k < SND_KINDS; k++) {
                snd_part_t *p = &rig.part[k];
                uint8_t slims = p->slim;
                p->slim = slim[k];
                uint32_t whole = snd_rig_part_costs(&rig, k, &half);
                p->slim = slims;
                int thin = p->halved || p->forced || (p->crowded && !snd_part_holds(p));
                mixed += p->forced && p->crowded && !p->halved;
                want += thin ? half : whole;
            }
            CHECK(rig.claimed == want, "style %u, block %u: the rule counts %u, its own steps leave %u", s, b, rig.claimed, want);
            for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig, t, SND_BLOCK);
            snd_rig_mix(&rig, heard_left, heard_right, SND_BLOCK);
        }
    }
    CHECK(mixed > 0, "no track was asked twice for half the rate");
}

static void freed_only_where_it_fits(void)
{
    static snd_rig_t ready;
    uint32_t freed = 0, kept = 0;
    begin();
    snd_rig_sound(&rig, SND_PAD, SND_TECHNO);
    rig.part[SND_PAD].patch.cutoff = 150.0f;
    rig.part[SND_PAD].forced = 1;
    rig.forced[SND_PAD] = 6000;
    snd_rig_beside(&rig, 0);
    for (uint32_t b = 0; b < 200; b++) {
        if (b == 20) for (uint32_t i = 0; i < 5; i++) snd_part_on(&rig.part[SND_PAD], 48u + 5u * i, 110);
        snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
    }
    CHECK(rig.part[SND_PAD].halved, "a pad forced to half the rate is not at half the rate");
    rig.forced[SND_PAD] = 0;
    for (uint32_t i = 0; i < rig.part[SND_PAD].count; i++) rig.part[SND_PAD].voices[i].part_of_loud = 0;
    for (uint32_t i = 0; i < 5; i++) snd_part_on(&rig.part[SND_PAD], 50u + 5u * i, 110);
    ready = rig;
    for (uint32_t beside = 0; beside < 500; beside += 5) {
        rig = ready;
        snd_rig_beside(&rig, beside);
        snd_rig_crowd(&rig);
        uint32_t half, less, whole = snd_rig_shared_cost(&rig) + snd_rig_drums_cost(&rig, &less), most = 2u * (SND_CROWD_LONGEST - 22u - beside), claimed = rig.claimed;
        for (uint32_t k = 0; k < SND_KINDS; k++) whole += snd_rig_part_costs(&rig, k, &half);
        snd_rig_track(&rig, SND_PAD, SND_BLOCK);
        freed += !rig.part[SND_PAD].forced;
        kept += rig.part[SND_PAD].forced;
        if (rig.part[SND_PAD].halved) continue;
        CHECK(claimed <= most && claimed >= whole, "beside %u us the pad is freed and played whole, all takes %u, %u counted, room for %u", beside, whole, claimed, most);
    }
    CHECK(freed && kept, "the pad is freed %u times, kept %u times", freed, kept);
}

static void thinning_comes_before_dull_drums(void)
{
    static snd_rig_t ready;
    uint32_t spared = 0, dull_ones = 0;
    begin();
    for (uint32_t k = 0; k < SND_KINDS; k++) { snd_rig_sound(&rig, k, SND_TECHNO); rig.part[k].patch.sustain = 1.0f; }
    for (uint32_t k = SND_STAB; k < SND_KINDS; k++) { snd_rig_set(&rig, k, SND_WIDTH, SND_TOP); for (uint32_t i = 0; i < rig.part[k].count; i++) snd_part_on(&rig.part[k], 48u + 5u * i, 110); }
    for (uint32_t d = 0; d < SND_DRUMS; d++) snd_drum_set(&rig.drums, d, SND_DRUM_DRIVE, 6000);
    snd_rig_beside(&rig, 0);
    for (uint32_t b = 0; b < 400; b++) snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
    ready = rig;
    for (uint32_t beside = 0; beside < 500; beside += 5) {
        rig = ready;
        uint32_t needed = 0, dulled = 0, last = 0, narrowed = 0;
        for (uint32_t b = 0; b < 400; b++) {
            if (b % 25 == 0) for (uint32_t d = 0; d < SND_DRUMS; d++) snd_rig_hit(&rig, d, 110);
            snd_rig_beside(&rig, beside);
            int wide = 0;
            for (uint32_t k = 0; k < SND_KINDS; k++) wide |= rig.part[k].stacked > 3u;
            snd_rig_crowd(&rig);
            uint32_t less, most = 2u * (SND_CROWD_LONGEST - 22u - beside);
            snd_rig_drums_cost(&rig, &less);
            needed |= !wide && rig.claimed + (rig.drums.dull ? less : 0u) > most;
            dulled |= rig.drums.dull != 0;
            for (uint32_t k = 0; k < SND_KINDS; k++) narrowed |= rig.part[k].slim;
            last = rig.drums.dull;
            for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_track(&rig, t, SND_BLOCK);
            snd_rig_mix(&rig, heard_left, heard_right, SND_BLOCK);
        }
        if (!narrowed) continue;
        spared += dulled && !needed;
        dull_ones += needed;
        if (!needed) CHECK(!last, "beside %u us thinner stacks were enough, yet the drums stay at half the rate for %u blocks", beside, last);
    }
    printf("thinner stacks were enough in %u of %u cases\n", spared, spared + dull_ones);
    CHECK(spared > 0, "no case where thinner stacks are enough");
}

static void drums_do_not_flutter(void)
{
    uint32_t most_turns = 0;
    for (uint32_t beside = 60; beside < 480; beside += 60) {
        begin();
        for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, SND_TECHNO);
        for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) snd_rig_set(&rig, k, SND_WIDTH, SND_TOP);
        for (uint32_t d = 0; d < SND_DRUMS; d++) snd_drum_set(&rig.drums, d, SND_DRUM_DRIVE, 6000);
        uint32_t turns = 0, was = 0, blocks = 148 * 64;
        for (uint32_t b = 0; b < blocks; b++) {
            for (uint32_t k = SND_STAB; k < SND_KINDS; k++) for (uint32_t i = 0; i < 4; i++) {
                if (b % 148 == 0) snd_part_on(&rig.part[k], 48u + 5u * i + b / 148 % 3u, 110);
                if (b % 148 == 90) snd_part_off(&rig.part[k], 48u + 5u * i + b / 148 % 3u);
            }
            if (b % 148 == 0) for (uint32_t d = 0; d < SND_DRUMS; d++) if (b / 148 % (1u + d % 4u) == 0) snd_rig_hit(&rig, d, 110);
            snd_rig_beside(&rig, beside);
            snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
            turns += (rig.drums.dull != 0) != was;
            was = rig.drums.dull != 0;
        }
        if (turns > most_turns) most_turns = turns;
        CHECK(turns <= 4, "beside %u us the drums change their rate %u times in four bars of chords on sixteenths", beside, turns);
    }
    printf("chords on sixteenths: the drums change their rate at most %u times in four bars\n", most_turns);
}

static void no_more_tails_than_needed(void)
{
    for (uint32_t way = 0; way < 3; way++) {
        int press = way == 1;
        uint32_t most_going = 0, first = 0;
        begin();
        for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) { snd_rig_sound(&rig, k, SND_TECHNO); rig.part[k].patch.release = 4.0f; rig.part[k].patch.sustain = 1.0f; }
        for (uint32_t i = 0; i < 5; i++) for (uint32_t k = SND_STAB; k < SND_KINDS; k++) if (i < rig.part[k].count) snd_part_on(&rig.part[k], 48u + 5u * i, i ? 4 : 127);
        for (uint32_t b = 0; b < 100; b++) {
            snd_rig_beside(&rig, 60);
            snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
        }
        for (uint32_t i = 0; i < 5; i++) for (uint32_t k = SND_STAB; k < SND_KINDS; k++) if (i < rig.part[k].count) snd_part_off(&rig.part[k], 48u + 5u * i);
        for (uint32_t b = 0; b < 400; b++) {
            snd_rig_beside(&rig, 60);
            snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
        }
        if (way == 2) {
            uint32_t sent = 0;
            for (uint32_t i = 1; i < 5; i++) for (uint32_t k = SND_STAB; k < SND_KINDS; k++) if (sent < 5 && i < rig.part[k].count && rig.part[k].voices[i].part_of_loud) { rig.part[k].voices[i].leaves = 1; sent++; }
            for (uint32_t b = 0; b < 20; b++) {
                snd_rig_beside(&rig, 60);
                snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
            }
            CHECK(sent == 5 && !snd_rig_going(&rig), "of %u tails let go %u still count as leaving 20 blocks later", sent, snd_rig_going(&rig));
        }
        uint32_t work = 2u * (rig.seen - 22u), room = 2u * (SND_CROWD_LONGEST - 22u) - work, needed = 30u;
        uint32_t beside = (room - 2u * SND_CROWD_EARLY + needed) / 2u;
        uint32_t before = rig.shed;
        for (uint32_t b = 0; b < 12; b++) {
            if (!press) rig.usual = (float)beside;
            snd_rig_beside(&rig, !press || !b ? beside : 60);
            snd_rig_block(&rig, heard_left, heard_right, SND_BLOCK);
            if (!b) first = rig.shed - before;
            uint32_t going = snd_rig_going(&rig);
            if (going > most_going) most_going = going;
        }
        printf("tails let go for 30 units too many, %s: %u at first, %u in all\n", press ? "one long block" : way ? "for good, after five others" : "for good", first, rig.shed - before);
        if (press) CHECK(rig.shed == before, "one long block of the controls lets %u tails go, which cannot help it", rig.shed - before);
        else CHECK(first > 0 && first < 4 && most_going <= first + 1u, "30 units too many let %u tails go at first and %u at once", first, most_going);
    }
}

static void crowded_blocks_give_way(void)
{
    static const uint8_t CHORD[SND_KINDS][5] = {{36}, {67}, {60, 63, 67, 70}, {48, 55, 60, 63, 67}};
    enum { BLOCKS = 2600 };
    double jolt[2] = {0}, nearest = -200.0, farthest = 0.0;
    uint32_t let_go = 0, loud_ones = 0;
    for (uint32_t s = 0; s < SND_STYLES; s++) for (uint32_t heavy = 0; heavy < 3; heavy++) {
        begin();
        snd_rig_beside(&rig, heavy == 2 ? 0 : heavy ? 250 : 116);
        for (uint32_t k = 0; k < SND_KINDS; k++) {
            snd_rig_sound(&rig, k, s);
            if (heavy) { rig.part[k].patch.cutoff += 36.0f; rig.part[k].patch.sustain = 1.0f; }
            for (uint32_t i = 0; i < 5; i++) if (CHORD[k][i] && (heavy || i < 3)) snd_part_on(&rig.part[k], CHORD[k][i], 105);
        }
        run(0, 32000);
        for (uint32_t t = 0; heavy && t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_DRIVE, 9000); snd_rig_set(&rig, t, SND_FILTER, 12000); snd_rig_set(&rig, t, SND_TRACK_COLOUR, 5000); }
        uint32_t forced = 0, wrong = 0;
        for (uint32_t b = 0; b < BLOCKS; b++) {
            if (b % 170 == 0) for (uint32_t d = 0; d < (heavy ? SND_DRUMS : 4u); d++) snd_rig_hit(&rig, d, 110);
            if (b == 700) for (uint32_t i = 0; i < 5; i++) if (CHORD[SND_PAD][i]) snd_part_off(&rig.part[SND_PAD], CHORD[SND_PAD][i]);
            float power = 0.0f, level[SND_KINDS][8], drum[SND_DRUMS];
            uint8_t left[SND_KINDS][8], gone[SND_DRUMS];
            uint32_t lost = rig.lost;
            for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < rig.part[k].count; i++) { level[k][i] = snd_rig_voice_level(&rig, k, &rig.part[k].voices[i]); left[k][i] = rig.part[k].voices[i].leaves; power += level[k][i] * level[k][i]; }
            for (uint32_t d = 0; d < SND_DRUMS; d++) { drum[d] = rig.drums.voice[d].sounds ? snd_rig_drum_level(&rig, d) : 0.0f; gone[d] = rig.drums.voice[d].leaves; power += drum[d] * drum[d]; }
            snd_rig_block(&rig, heard_left + b * SND_BLOCK, heard_right + b * SND_BLOCK, SND_BLOCK);
            for (uint32_t k = 0; k < SND_KINDS; k++) {
                forced |= rig.part[k].forced;
                for (uint32_t i = 0; i < rig.part[k].count; i++) if (rig.part[k].voices[i].leaves && !left[k][i]) {
                    wrong += rig.part[k].voices[i].gate || k == SND_BASS;
                    let_go++;
                    if (rig.lost != lost) continue;
                    nearest = fmax(nearest, 20.0 * log10((double)level[k][i] / sqrt((double)power) + 1e-9));
                    farthest = fmin(farthest, 20.0 * log10((double)level[k][i] / sqrt((double)power) + 1e-9));
                }
            }
            for (uint32_t d = 0; d < SND_DRUMS; d++) if (rig.drums.voice[d].leaves && !gone[d]) {
                wrong += rig.drums.kicks >> d & 1u;
                let_go++;
                if (rig.lost != lost) continue;
                nearest = fmax(nearest, 20.0 * log10((double)drum[d] / sqrt((double)power) + 1e-9));
                farthest = fmin(farthest, 20.0 * log10((double)drum[d] / sqrt((double)power) + 1e-9));
            }
            for (uint32_t i = 0; i < SND_KINDS; i++) for (uint32_t v = 0; v < rig.part[i].count; v++) wrong += rig.part[i].voices[v].gate && !rig.part[i].voices[v].part_of_loud && rig.part[i].patch.sustain >= 1.0f;
        }
        CHECK(!wrong, "style %u: %u notes let go that are held, bass or kick", s, wrong);
        if (heavy != 1) CHECK(!rig.lost && !rig.drums.dull, "style %u, load %u: %u loud tails let go, drums at half the rate for %u", s, heavy, rig.lost, rig.drums.dull);
        else loud_ones += rig.lost;
        if (!heavy) CHECK(!forced && !rig.shed, "style %u: four drums and one voice each already push the rule (%u us, %u let go)", s, rig.seen, rig.shed);
        if (heavy == 1) CHECK(forced, "style %u: everything at once does not push the rule (%u us)", s, rig.seen);
        if (heavy) jolt[heavy - 1] = fmax(jolt[heavy - 1], sharpest(heard_left, BLOCKS * SND_BLOCK));
        CHECK(peak_of(heard_left, BLOCKS * SND_BLOCK) < 1.0, "style %u breaks up under load", s);
    }
    printf("crowded blocks: %u tails let go (%u of them loud), %.1f to %.1f dB under the sum; sharpest bend %.3f, with room to spare %.3f\n", let_go, loud_ones, farthest, nearest, jolt[0], jolt[1]);
    CHECK(let_go > 0, "no crowded block let a tail go");
    CHECK(nearest < -20.0, "a tail only %.1f dB under the sum is let go", nearest);
    CHECK(jolt[0] < 1.3 * jolt[1], "giving way clicks: %.3f, %.3f without", jolt[0], jolt[1]);
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) { cost(); return 0; }
    silence();
    bass_thin();
    for (uint32_t i = 0; i < SND_STYLES; i++) demo(&DEMO[i], count > 1 ? given[1] : 0);
    sound_change();
    punches();
    throws();
    taken_in();
    shimmer();
    numbers();
    sources();
    nothing_hangs();
    nothing_broken_goes_out();
    loops_have_dials_of_their_own();
    rate_never_flutters();
    what_is_claimed_is_true();
    freed_only_where_it_fits();
    thinning_comes_before_dull_drums();
    drums_do_not_flutter();
    no_more_tails_than_needed();
    crowded_blocks_give_way();
    broken_states_mend();
    shapes();
    motions();
    extremes();
    return finish("rig");
}
