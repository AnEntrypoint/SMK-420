/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define _GNU_SOURCE
#include <fenv.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xmmintrin.h>

#define CTL 32u
#define FS 44100u
#define MQ 64u
#define MIQ 128u
#define RTQ 16u
#define VALUE_ALL 16383
#define RING_PUBLISH() ((void)0)
enum { SMK_PK_NONE_COUNT = 16 };
static const int8_t SMK_PK_NONE[SMK_PK_NONE_COUNT];
static const int8_t *smk_pad_key;
static uint32_t midi_in_q[MIQ], mi_r, mi_w, midi_in_overflow, midi_rt_q[RTQ], rt_r, rt_w, fm1_ms;
static int32_t smk_turned[8];
static struct { uint8_t asks; } question;
#define BLE_LINKS 1
#define SMO_RING 256u
#define MBQ 64u
struct mb_link { volatile uint32_t tw, tr; volatile uint8_t ready; };
static struct { struct mb_link ln[BLE_LINKS]; uint8_t on; } mb;
static struct { uint32_t w, r; uint8_t dead; } smo;
static uint8_t trs_out, midi_usb_lost, midi_ble_lost, midi_in_source[MIQ];
static uint32_t midi_out_q[MQ], mo_w, mo_r;
static int mel_ble_emit_to(uint32_t packet, uint32_t links) { (void)packet; (void)links; return 1; }
static struct { uint64_t keys; uint32_t buttons, adc_ok; uint8_t key_vel[37]; uint16_t fad_raw[4], wheel[2], pedal; uint8_t fader[4]; } fm1_in;
static uint32_t fm1_ticks(void) { return 0; }
static uint32_t fm1_icfg(void) { return 0; }
static void fm1_irq_off(void) {}
static void fm1_icfg_set(uint32_t was) { (void)was; }
static void smo_put(uint32_t packet) { (void)packet; }
static void mel_ble_sync(uint32_t packet, uint32_t pulse) { (void)packet; (void)pulse; }
static int usb_midi_out_ready(void) { return 0; }
static volatile uint8_t midi_usb_deaf;
static int midi_track_emit(uint32_t packet) { (void)packet; return 1; }
static int32_t smk_pad_take(void) { return -1; }
static int audio_worker_submit(void (*run)(void *), void *with) { run(with); return 1; }
static int audio_worker_join(void) { return 1; }
static struct { uint32_t count; } fm1_core1_fault;
#define FM1_TICKS_PER_US 1u
static void fm1_aw_fence(void) {}
static void fm1_aw_relax(void) {}
static _Thread_local uint32_t yields;
static int two_cores;
static void waits(void) { if (two_cores && ++yields % 16u == 0) sched_yield(); }
static void arrives(void) { if (two_cores && (yields = yields * 1664525u + 1013904223u) >> 29 == 0) sched_yield(); }
#define SND_PAUSE() waits()
#define SND_ARRIVE() arrives()
#include "../../instrument/sound/jobs.h"
#undef SND_FENCE
#undef SND_LOAD
#undef SND_STORE
#undef SND_ARRIVE
#undef SND_PAUSE
#undef SND_STUCK
#undef SND_JOB_RUN
#include "instrument.c"

enum { MOST = 44100 * 24, FRAMES = 32768 };
static const double REAL_RATE = 24000000.0 / 544.0;
static float left[MOST], right[MOST];
static uint32_t failures, at_frame;

#define SAY(good, ...) do { int good_ = (good); failures += !good_; printf(good_ ? "  ok   " : "  FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)

static double decibels(double x) { return 20.0 * log10(x + 1e-12); }
static double peak(const float *x, uint32_t n) { double most = 0; for (uint32_t i = 0; i < n; i++) if (!(fabs((double)x[i]) <= most)) most = fabs((double)x[i]); return most; }
static double mean(const float *x, uint32_t n) { double sum = 0; for (uint32_t i = 0; i < n; i++) sum += (double)x[i]; return sum / n; }
static double jolt(const float *x, uint32_t from, uint32_t to)
{
    double most = 0;
    for (uint32_t i = from + 4; i < to; i++) most = fmax(most, fabs((double)x[i] - 4.0 * (double)x[i - 1] + 6.0 * (double)x[i - 2] - 4.0 * (double)x[i - 3] + (double)x[i - 4]));
    return most;
}
static void begin(void) { memset(rig_room, 0, sizeof rig_room); snd_rig_start(&rig, rig_tape, TAPE_BYTES, rig_room); at_frame = 0; }
static void as_played(float *l, float *r) { snd_jobs_start(&jobs); snd_jobs_run(&rig, &jobs, 0); snd_rig_mix_apart(&rig, l, r, SND_BLOCK); }
static void run(uint32_t blocks) { while (blocks-- && at_frame + SND_BLOCK <= MOST) { as_played(left + at_frame, right + at_frame); at_frame += SND_BLOCK; } }
static uint32_t dice(uint32_t *seed) { *seed ^= *seed << 13; *seed ^= *seed >> 17; *seed ^= *seed << 5; return *seed; }

static void anything(uint32_t *seed)
{
    uint32_t what = dice(seed) % 10u, track = dice(seed) % SND_TRACKS, value = dice(seed) % 3u ? dice(seed) & 16383u : dice(seed) & 1u ? 16383u : 0u;
    if (what < 3u) snd_rig_set(&rig, track, dice(seed) % SND_TRACK_CONTROLS, (int32_t)value);
    else if (what == 3u) snd_rig_shared(&rig, dice(seed) % SND_SHARED_CONTROLS, (int32_t)value);
    else if (what < 6u) snd_part_on_from(&rig.part[track % SND_KINDS], dice(seed) & 127u, 1u + dice(seed) % 127u, dice(seed) & 1u);
    else if (what == 6u) { if (dice(seed) & 1u) snd_part_all_off(&rig.part[track % SND_KINDS]); else snd_part_off(&rig.part[track % SND_KINDS], dice(seed) & 127u); }
    else if (what == 7u) snd_rig_hit(&rig, dice(seed) % SND_DRUMS, 1u + dice(seed) % 127u);
    else if (what == 8u) { snd_part_moves(&rig.part[track % SND_KINDS], dice(seed) % SND_MOVED); snd_part_wave(&rig.part[track % SND_KINDS], dice(seed)); }
    else switch (dice(seed) % 5u) {
    case 0: snd_rig_sound(&rig, track, dice(seed) % SND_STYLES); break;
    case 1: snd_rig_kit(&rig, dice(seed)); break;
    case 2: snd_rig_tempo(&rig, 0.25f + (float)(dice(seed) % 1000u) * 0.00125f); break;
    case 3: snd_rig_throw(&rig, dice(seed) % SND_THROWS, track, dice(seed) & 1u); break;
    default: snd_drum_set(&rig.drums, dice(seed) % SND_DRUMS, dice(seed) % SND_DRUM_CONTROLS, (int32_t)value); break;
    }
}

static void numbers(void)
{
    uint32_t bad = 0;
    double most = 0;
    for (uint32_t round = 1; round <= 24; round++) {
        uint32_t seed = round * 7919u;
        begin();
        for (uint32_t block = 0; block < 24000; block++) {
            float l[SND_BLOCK], r[SND_BLOCK];
            for (uint32_t k = dice(&seed) % 4u; k; k--) anything(&seed);
            feclearexcept(FE_ALL_EXCEPT);
            as_played(l, r);
            int raised = fetestexcept(FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW);
            most = fmax(most, fmax(peak(l, SND_BLOCK), peak(r, SND_BLOCK)));
            if (raised && bad++ < 3) printf("    round %u block %u raises%s%s%s\n", round, block, raised & FE_INVALID ? " invalid" : "", raised & FE_DIVBYZERO ? " division by zero" : "", raised & FE_OVERFLOW ? " overflow" : "");
        }
    }
    SAY(!bad && most <= 0.881, "576000 blocks of anything: %u with a bad number, peak %.3f", bad, most);
}

enum { LOST = 77 };
typedef struct { const char *name; uint32_t from, to; } spot_t;
static void each_drum(double *loud)
{
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        at_frame = 0;
        snd_rig_hit(&rig, d, 100);
        run(60);
        loud[d] = peak(left, at_frame);
    }
}

static int address(uint32_t word)
{
    uint32_t at[SND_KINDS + SND_DRUMS + 3], n = 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) at[n++] = offsetof(snd_rig_t, part) + k * sizeof(snd_part_t) + offsetof(snd_part_t, voices);
    for (uint32_t d = 0; d < SND_DRUMS; d++) at[n++] = offsetof(snd_rig_t, drums) + offsetof(snd_drums_t, voice) + d * sizeof(snd_drum_voice_t) + offsetof(snd_drum_voice_t, plan) + offsetof(snd_drum_plan_t, kit);
    at[n++] = offsetof(snd_rig_t, drums) + offsetof(snd_drums_t, kit);
    at[n++] = offsetof(snd_rig_t, delay) + offsetof(snd_delay_t, tape);
    at[n++] = offsetof(snd_rig_t, reverb) + offsetof(snd_reverb_t, memory);
    while (n--) if (4u * word >= at[n] && 4u * word < at[n] + sizeof(void *)) return 1;
    return 0;
}

static void healing(void)
{
    static const uint32_t bits[2] = {0x7FC00000u, 0x7F000000u};
    static snd_rig_t before;
    spot_t places[] = {
        {"parts", offsetof(snd_rig_t, part), offsetof(snd_rig_t, part) + sizeof rig.part}, {"voices", offsetof(snd_rig_t, voices), offsetof(snd_rig_t, voices) + sizeof rig.voices},
        {"drums", offsetof(snd_rig_t, drums), offsetof(snd_rig_t, drums) + offsetof(snd_drums_t, loops)}, {"drive", offsetof(snd_rig_t, drive), offsetof(snd_rig_t, drive) + sizeof rig.drive},
        {"filters", offsetof(snd_rig_t, filter), offsetof(snd_rig_t, filter) + sizeof rig.filter}, {"sends", offsetof(snd_rig_t, to_reverb), offsetof(snd_rig_t, to_reverb) + sizeof rig.to_reverb},
        {"colour", offsetof(snd_rig_t, colour), offsetof(snd_rig_t, colour) + sizeof rig.colour}, {"delay", offsetof(snd_rig_t, delay), offsetof(snd_rig_t, delay) + sizeof rig.delay},
        {"reverb", offsetof(snd_rig_t, reverb), offsetof(snd_rig_t, reverb) + sizeof rig.reverb}, {"limiter", offsetof(snd_rig_t, limiter), offsetof(snd_rig_t, limiter) + sizeof rig.limiter},
        {"buses", offsetof(snd_rig_t, page), offsetof(snd_rig_t, front)}, {"shared", offsetof(snd_rig_t, position), offsetof(snd_rig_t, seed)},
        {"hiss", offsetof(snd_rig_t, drums) + offsetof(snd_drums_t, voice) + SND_RIDE * sizeof(snd_drum_voice_t) + offsetof(snd_drum_voice_t, hiss), offsetof(snd_rig_t, drums) + offsetof(snd_drums_t, voice) + SND_RIDE * sizeof(snd_drum_voice_t) + offsetof(snd_drum_voice_t, hiss) + sizeof(snd_hiss_t)},
        {"width", offsetof(snd_rig_t, part) + offsetof(snd_part_t, heard) + 4u * SND_WIDTH, offsetof(snd_rig_t, part) + offsetof(snd_part_t, heard) + 4u * SND_WIDTH + 4u}};
    uint32_t dead = 0, tried = 0, fell = 0, addresses = 0, idle = 0;
    begin();
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 9000); snd_rig_set(&rig, t, SND_TRACK_DELAY, 9000); snd_rig_set(&rig, t, SND_TRACK_DRIVE, 5000); snd_rig_set(&rig, t, SND_FILTER, 11000); snd_rig_set(&rig, t, SND_TRACK_COLOUR, 4000); }
    snd_part_on(&rig.part[SND_PAD], 60, 100);
    run(800);
    snd_rig_hit(&rig, SND_KICK, 100);
    snd_rig_hit(&rig, SND_RIDE, 100);
    run(60);
    before = rig;
    double usual[SND_DRUMS], now[SND_DRUMS];
    each_drum(usual);
    rig = before;
    uint32_t seed = 5;
    for (uint32_t p = 0; p < sizeof places / sizeof *places; p++) {
        uint32_t lost = 0, count = 0, wild = 0;
        for (uint32_t i = 0; i < 60; i++) {
            uint32_t word = places[p].from / 4u + dice(&seed) % ((places[p].to - places[p].from) / 4u);
            uint32_t was;
            memcpy(&was, (uint8_t *)&before + 4u * word, 4);
            float value;
            memcpy(&value, &was, 4);
            if (address(word)) { addresses++; continue; }
            if (!(fabsf(value) > 1e-20f && fabsf(value) < 1e6f)) { idle++; continue; }
            count++;
            fflush(stdout);
            pid_t one = fork();
            if (!one) {
                rig = before;
                memcpy((uint8_t *)&rig + 4u * word, &bits[i & 1u], 4);
                at_frame = 0;
                for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_all_off(&rig.part[k]);
                run(4000);
                for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_on(&rig.part[k], 60, 100);
                snd_rig_hit(&rig, SND_KICK, 100);
                at_frame = 0;
                run(300);
                double heard = peak(left, at_frame);
                int bad = !isfinite(heard) || heard < 0.01;
                if (bad) printf("    byte %u after %s, %g made %s: notes and kick at %.4f\n", 4u * word - places[p].from, places[p].name, (double)value, i & 1u ? "2e38" : "not a number", heard);
                int good = 0;
                for (uint32_t round = 1; round <= 8; round++) {
                    each_drum(now);
                    good++;
                    for (uint32_t d = 0; d < SND_DRUMS; d++) if (!(now[d] > 0.25 * usual[d] && now[d] < 4.0 * usual[d])) {
                        printf("    byte %u after %s, %g made %s: drum %u at %.4f in round %u of the hits, usually %.4f\n", 4u * word - places[p].from, places[p].name, (double)value, i & 1u ? "2e38" : "not a number", d, now[d], round, usual[d]);
                        good = 0;
                    }
                    run(2000);
                }
                bad |= good < 4;
                fflush(stdout);
                _exit(bad ? LOST : 0);
            }
            int how = 0;
            waitpid(one, &how, 0);
            if (WIFEXITED(how) && WEXITSTATUS(how) == LOST) lost++;
            else if (how) wild++;
        }
        printf("    %-8s one bad word of %u: silent or broken for good %u, reads or writes far outside its memory %u\n", places[p].name, count, lost, wild);
        dead += lost;
        fell += wild;
        tried += count;
    }
    SAY(tried >= 240, "%u words damaged of %u drawn, left out: %u addresses, %u that hold nothing or no number", tried, tried + addresses + idle, addresses, idle);
    SAY(!dead, "after one bad number notes and kick come back within 3 s and every drum within four rounds of hits: not in %u of %u", dead, tried);
    SAY(!fell, "one bad number never leads outside the memory: %u of %u do", fell, tried);
}

static void tiny(void)
{
    uint32_t slow = 0, late = 0;
    begin();
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 9000); snd_rig_set(&rig, t, SND_TRACK_DELAY, 9000); snd_rig_set(&rig, t, SND_TRACK_DRIVE, 8000); snd_rig_set(&rig, t, SND_FILTER, 11000); snd_rig_set(&rig, t, SND_TRACK_COLOUR, 4000); }
    snd_rig_shared(&rig, SND_SHARED_SHIMMER, 9000);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_on(&rig.part[k], 60, 100);
    for (uint32_t d = 0; d < SND_DRUMS; d++) snd_rig_hit(&rig, d, 100);
    run(300);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_all_off(&rig.part[k]);
    for (uint32_t block = 0; block < 120000; block++) {
        float l[SND_BLOCK], r[SND_BLOCK];
        _mm_setcsr(_mm_getcsr() & ~0x3Fu);
        as_played(l, r);
        if (_mm_getcsr() & 0x12u) { slow++; if (block >= 60000) late++; }
    }
    SAY(!late, "87 s after the last note: blocks that work on denormal numbers %u, of them in the last half %u", slow, late);
}

static void offset(void)
{
    double worst = 0, driven = 0;
    char where[64] = "", hot[64] = "";
    for (uint32_t pass = 0; pass < 2; pass++) for (uint32_t s = 0; s < SND_STYLES; s++) for (uint32_t k = 0; k <= SND_KINDS; k++) {
        begin();
        for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_DRIVE, pass ? SND_TOP : 0); if (t < SND_KINDS) snd_rig_sound(&rig, t, s); }
        snd_rig_kit(&rig, s);
        if (k < SND_KINDS) snd_part_on(&rig.part[k], k == SND_BASS ? 33 : 57, 127);
        for (uint32_t beat = 0; beat < 8; beat++) { if (k == SND_KINDS) snd_rig_hit(&rig, SND_KICK, 127); run(690); }
        double away = fmax(fabs(mean(left + 44100, 132300)), fabs(mean(right + 44100, 132300)));
        double *most = pass ? &driven : &worst;
        if (away > *most) { *most = away; snprintf(pass ? hot : where, 64, "%s, style %u", k < SND_KINDS ? snd_sound(k, s)->name : "kick", s); }
    }
    SAY(worst < 0.01, "steady offset without drive %.5f (%.1f dB), %s", worst, decibels(worst), where);
    SAY(driven < 0.01, "steady offset at full drive %.5f (%.1f dB), %s", driven, decibels(driven), hot);
}

static double part_re[FRAMES], part_im[FRAMES];
static void transform(void)
{
    for (uint32_t i = 1, j = 0; i < FRAMES; i++) {
        uint32_t bit = FRAMES >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { double a = part_re[i]; part_re[i] = part_re[j]; part_re[j] = a; a = part_im[i]; part_im[i] = part_im[j]; part_im[j] = a; }
    }
    for (uint32_t size = 2; size <= FRAMES; size *= 2) for (uint32_t k = 0; k < size / 2; k++) {
        double c = cos(2 * M_PI * k / size), s = -sin(2 * M_PI * k / size);
        for (uint32_t i = k; i < FRAMES; i += size) {
            uint32_t j = i + size / 2;
            double a = part_re[j] * c - part_im[j] * s, b = part_re[j] * s + part_im[j] * c;
            part_re[j] = part_re[i] - a; part_im[j] = part_im[i] - b; part_re[i] += a; part_im[i] += b;
        }
    }
}

static void folded(void)
{
    static const char *const names[3] = {"saw", "pulse", "hard sync"};
    static const uint32_t turns[5] = {195, 389, 777, 1555, 3109};
    static const double most[3] = {-36.0, -34.0, -26.0};
    for (uint32_t wave = 0; wave < 3; wave++) for (uint32_t t = 0; t < 5; t++) {
        uint32_t step = turns[t] * 131072u, phase = 12345u;
        for (uint32_t at = 0; at < FRAMES; at += SND_BLOCK, phase += step * SND_BLOCK) {
            snd_stack_t k;
            float to[SND_BLOCK];
            static __typeof__(*k.jump) jumps[2];
            memset(jumps, 0, sizeof jumps);
            memset(&k, 0, sizeof k);
            k.jump = jumps;
            if (wave == 2) snd_saw_synced(&k, SND_BLOCK, phase, step, 1.5f, 1.0f, 0.0f);
            else snd_saw(&k, SND_BLOCK, phase, step, 1.0f, 0.0f);
            if (wave == 1) snd_saw(&k, SND_BLOCK, phase + 0x60000000u, step, -1.0f, 0.0f);
            snd_stack_heard(&k, 0, to, SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) { part_re[at + i] = (double)to[i]; part_im[at + i] = 0; }
        }
        transform();
        double own = 0, other = 0, loudest = 0;
        for (uint32_t b = 1; b < FRAMES * 10000 / 44100; b++) {
            double p = part_re[b] * part_re[b] + part_im[b] * part_im[b];
            if (b % turns[t]) { other += p; loudest = fmax(loudest, p); } else own += p;
        }
        double heard = 10 * log10(other / own);
        SAY(heard < most[wave], "%-9s at %5.0f Hz: tones that do not belong, under 10 kHz, %.1f dB, the loudest %.1f dB", names[wave], turns[t] * 44100.0 / FRAMES, heard, 10 * log10(loudest / own));
    }
}

static void tuned(void)
{
    double most = 0;
    uint32_t at = 0;
    for (uint32_t note = 0; note <= 127; note++) {
        double cents = 1200.0 * log2((double)snd_step(snd_note_turns((float)note)) / 4294967296.0 * 44100.0 / (440.0 * pow(2.0, (note - 69.0) / 12.0)));
        if (fabs(cents) > fabs(most)) { most = cents; at = note; }
    }
    SAY(fabs(most) < 0.5, "notes 0 to 127 against 44,100 Hz: at most %.3f cent, note %u", most, at);
    double real = 1200.0 * log2(REAL_RATE / 44100.0);
    SAY(fabs(real + most) < 2.0, "at the chip's %.2f Hz everything is %.2f cent high", REAL_RATE, real);
}

static snd_patch_t plain(void)
{
    snd_patch_t p = snd_sound(SND_PAD, SND_TECHNO)->patch;
    p.tone = (snd_tone_t){.sine = 1.0f, .duty = 0.5f};
    p.cutoff = 130.0f;
    p.resonance = p.contour = p.track = p.motion = 0.0f;
    p.attack = 0.002f; p.decay = 1.0f; p.sustain = 0.8f; p.release = 0.02f;
    p.width = 1; p.detune = p.spread = 0.0f;
    return p;
}

static void clicks(void)
{
    static const char *const names[] = {"nothing", "a sixth note takes a voice", "the same note again", "a note of one block", "quietest to loudest", "another sound", "another tempo with echo", "freeze and let go", "all off", "a second source takes the note", "another kit under a tom", "crush on a held note let go", "the filter opens out of the dark", "the filter closes to the dark and opens", "the kick is tuned while it rings", "the kick is made longer while it rings", "the kick is thrown into the echo", "a low drum alone", "another kit under a tom with its hiss worked out", "the same low drum joins a ringing kick"};
    double still = 0, alone = 0;
    for (uint32_t event = 0; event < sizeof names / sizeof *names; event++) {
        double most = 0;
        for (uint32_t shift = 0; shift < 24; shift++) {
            snd_patch_t p = plain();
            snd_part_t *part = &rig.part[SND_PAD];
            p.restart = shift & 1u;
            if (event == 12) p.cutoff = 100.0f;
            begin();
            snd_part_sound(part, &p);
            for (uint32_t c = 0; c < SND_CONTROLS; c++) part->heard[c] = part->target[c];
            if (event == 6) snd_rig_set(&rig, SND_PAD, SND_TRACK_DELAY, 12000);
            if (event == 7) snd_rig_set(&rig, SND_PAD, SND_TRACK_REVERB, 12000);
            if (event == 18) run(1600);
            if (event == 10 || event == 18) snd_rig_hit(&rig, SND_TOM, 120);
            else if (event >= 14 && event != 17) snd_rig_hit(&rig, SND_KICK, 120);
            else if (event < 14) for (uint32_t i = 0; i < (event == 1 ? 5u : 1u); i++) snd_part_on(part, 48 + 5 * i, event == 4 ? 1 : 100);
            run((event == 10 || event >= 14 ? 100 : 1500) + shift);
            uint32_t from = at_frame;
            if (event == 1) snd_part_on(part, 79, 110);
            if (event == 2) snd_part_on(part, 48, 110);
            if (event == 3) { snd_part_on(part, 60, 110); run(1); snd_part_off(part, 60); }
            if (event == 4) snd_part_on(part, 48, 127);
            if (event == 5) { p.level *= 0.5f; p.cutoff = 100.0f; snd_part_sound(part, &p); }
            if (event == 6) snd_rig_tempo(&rig, 0.42f);
            if (event == 7) { snd_reverb_freeze(&rig.reverb, 1); run(300); snd_reverb_freeze(&rig.reverb, 0); }
            if (event == 8) snd_part_all_off(part);
            if (event == 9) snd_part_on_from(part, 48, 40, SND_LOOPS);
            if (event == 10 || event == 18) snd_rig_kit(&rig, SND_KITS > 1u ? SND_TECHNO + 1u + shift % (SND_KITS - 1u) : 0u);
            if (event == 11) snd_part_off(part, 48);
            if (event == 14) snd_drum_set(&rig.drums, SND_KICK, SND_DRUM_TUNE, 10000);
            if (event == 15) snd_drum_set(&rig.drums, SND_KICK, SND_DRUM_DECAY, 12000);
            if (event == 16) snd_rig_throw(&rig, SND_THROW_DELAY, SND_TRACK_DRUMS, 1);
            if (event == 17 || event == 19) snd_rig_hit(&rig, SND_LOW_PERC, 1);
            if (event == 12) { p.cutoff = 130.0f; snd_part_sound(part, &p); }
            if (event == 13) { snd_rig_set(&rig, SND_PAD, SND_FILTER, 3000); run(150); snd_rig_set(&rig, SND_PAD, SND_FILTER, SND_MIDDLE); }
            run(200);
            most = fmax(most, jolt(left, from - 4, at_frame));
        }
        if (!event) still = most;
        if (event == 17) alone = most;
        SAY(event == 17 || most < (event == 19 ? alone + 0.01 : still + 0.03), "%s: jolt %.4f, a step of %.4f", names[event], most, most / 6.0);
    }
}

static void whole(void)
{
    int32_t out[2 * SND_BLOCK];
    int64_t most = 0, first = 0;
    fm1_in.keys = 0;
    rig_ready = 0;
    rig_master = 0;
    instrument_start();
    for (uint32_t block = 0; block < 2756; block++) { instrument_block(out, SND_BLOCK); for (uint32_t i = 0; i < 2 * SND_BLOCK; i++) first = first > llabs(out[i]) ? first : llabs(out[i]); }
    SAY(first == 0, "the first two seconds after power-on without a key: at most %lld of 8388607", (long long)first);
    instrument.now.value[0][J_OUTPUT] = VALUE_ALL;
    instrument_refresh(&instrument);
    uint32_t seed = 3;
    for (uint32_t block = 0; block < 40000; block++) {
        if (!(block % 40)) {
            for (uint32_t c = 0; c < 5; c++) { uint32_t note = c == 4 ? 36 + dice(&seed) % 12u : 36 + dice(&seed) % 48u; midi_in_q[mi_w++ % MIQ] = 9u | (0x90u | c) << 8 | note << 16 | 127u << 24; }
            midi_in_q[mi_w++ % MIQ] = 0xBu | (0xB0u | dice(&seed) % 5u) << 8 | (dice(&seed) & 1u ? 71u : 75u) << 16 | 127u << 24;
        }
        instrument_block(out, SND_BLOCK);
        for (uint32_t i = 0; i < 2 * SND_BLOCK; i++) most = most > llabs(out[i]) ? most : llabs(out[i]);
    }
    SAY(most <= 4700000 && most > 1000000, "everything at once at full output: %.2f dB against full scale before the output's halving", decibels((double)most / 8388607.0));
}

static void paces(void)
{
    int32_t out[2 * SND_BLOCK];
    rig_ready = 0;
    instrument_start();
    double beat = 32.0 / REAL_RATE * instrument.beat.bpm / 60000.0, own = 0, least = 1e9, most = -1e9;
    for (uint32_t block = 0; own < 1100.0; block++) {
        instrument_block(out, SND_BLOCK);
        own += beat;
        double apart = fmod((double)rig.position - own + 1280.0 + 128.0, 256.0) - 128.0;
        least = fmin(least, apart);
        most = fmax(most, apart);
    }
    SAY(most - least < 0.01 && fabs(most) < 0.01, "gate, pump and sweep against the tempo over 1100 beats: %.4f to %.4f beats away", least, most);
    beat_t b;
    beat_start(&b);
    beat_tempo(&b, 124000);
    uint64_t start = b.at;
    uint32_t hour = (uint32_t)(3600.0 * REAL_RATE / 32.0);
    double late = 0;
    uint32_t sixteenth = beat_now(&b) / 240u;
    double first = -1;
    uint32_t count = 0;
    for (uint32_t block = 0; block < hour; block++) {
        uint32_t now = beat_run(&b, 32) / 240u;
        if (now != sixteenth) {
            sixteenth = now;
            double at = (block + 1) * 32.0 / REAL_RATE, due = (double)count++ * 60.0 / 124.0 / 4.0;
            if (first < 0) first = at - due;
            late = fmax(late, fabs(at - due - first));
        }
    }
    double beats = (double)(b.at - start) / 4294967296.0 / BEAT_TICKS;
    double away = (beats / (124.0 * 60.0) - 1.0) * 3600.0;
    SAY(late < 0.00075, "sixteenths fall on blocks: at most %.3f ms from their place", 1000 * late);
    SAY(fabs(away) < 0.1, "after an hour at the chip's real rate the beat is %.2f s ahead, 124 plays as %.3f", away, beats / 60.0);
}

typedef struct { double most, left, whole; } unlike_t;
static void unlike(unlike_t *u, float now[2][SND_BLOCK], float usual[2][SND_BLOCK])
{
    for (uint32_t side = 0; side < 2; side++) for (uint32_t i = 0; i < SND_BLOCK; i++) {
        double off = (double)now[side][i] - (double)usual[side][i];
        u->most = fmax(u->most, fabs(off));
        u->left += off * off;
        u->whole += (double)usual[side][i] * (double)usual[side][i];
    }
}
static double unlike_level(const unlike_t *u) { return 10 * log10((u->left + 1e-20) / (u->whole + 1e-20)); }

enum { BARKS = 24, MASK_BLOCKS = 10 };
typedef struct { double state[2][2][BARKS][2][2], energy[2][2][BARKS], least, at_hz; uint32_t blocks, judged; } masked_t;
static double bark_edge(uint32_t band)
{
    static const double EDGE[BARKS + 1] = {20, 100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500};
    return EDGE[band];
}

static void masked(masked_t *m, float now[2][SND_BLOCK], float usual[2][SND_BLOCK])
{
    static const double ROUNDED = 1.0 / 12.0 / 32768.0 / 32768.0;
    static double b0[BARKS], a1[BARKS], a2[BARKS];
    if (!m->blocks) m->least = 1e9;
    if (b0[0] == 0) for (uint32_t b = 0; b < BARKS; b++) {
        double middle = sqrt(bark_edge(b) * bark_edge(b + 1)), w = 2 * M_PI * middle / REAL_RATE, alpha = sin(w) * (bark_edge(b + 1) - bark_edge(b)) / middle / 2;
        a1[b] = -2 * cos(w) / (1 + alpha);
        a2[b] = (1 - alpha) / (1 + alpha);
        b0[b] = alpha / (1 + alpha);
    }
    for (uint32_t side = 0; side < 2; side++) for (uint32_t what = 0; what < 2; what++) for (uint32_t b = 0; b < BARKS; b++) for (uint32_t i = 0; i < SND_BLOCK; i++) {
        double x = what ? (double)now[side][i] - (double)usual[side][i] : (double)usual[side][i];
        for (uint32_t stage = 0; stage < 2; stage++) {
            double *z = m->state[side][what][b][stage], y = b0[b] * x + z[0];
            z[0] = z[1] - a1[b] * y;
            z[1] = -b0[b] * x - a2[b] * y;
            x = y;
        }
        m->energy[side][what][b] += x * x;
    }
    if (++m->blocks % MASK_BLOCKS) return;
    for (uint32_t side = 0; side < 2; side++) for (uint32_t b = 0; b < BARKS; b++) {
        double music = m->energy[side][0][b], left = m->energy[side][1][b], quiet = ROUNDED * MASK_BLOCKS * SND_BLOCK * (bark_edge(b + 1) - bark_edge(b)) / (REAL_RATE / 2);
        m->energy[side][0][b] = m->energy[side][1][b] = 0;
        if (left <= quiet) continue;
        double under = 10 * log10((music + 1e-30) / left) - (14.5 + b + 1);
        m->judged++;
        if (under < m->least) { m->least = under; m->at_hz = sqrt(bark_edge(b) * bark_edge(b + 1)); }
    }
}

static void planted_like(masked_t *m, masked_t *planted, float before[2][SND_BLOCK], float now[2][SND_BLOCK], float usual[2][SND_BLOCK])
{
    float more[2][SND_BLOCK];
    for (uint32_t side = 0; side < 2; side++) for (uint32_t i = 0; i < SND_BLOCK; i++) more[side][i] = now[side][i] + 0.01f * before[side][i];
    masked(m, now, usual);
    masked(planted, more, usual);
    memcpy(before, usual, sizeof more);
}

static void masked_says(const masked_t *m, const masked_t *planted, const char *what)
{
    SAY(!m->judged || m->least > 0, "%s: what is left is masked, in every Bark band of every %.1f ms: %.1f dB under the least that is heard beside a tone (14.5 dB and one more each Bark, Johnston 1988), nearest at %.0f Hz; %u places are over the rounding of 16 bits", what, 1000.0 * MASK_BLOCKS * SND_BLOCK / REAL_RATE, m->judged ? m->least : 99.0, m->at_hz, m->judged);
    SAY(planted->least < 0, "%s: and the same with a hundredth of the block before added would be heard: %.1f dB", what, planted->least);
}

static void in_any_order(uint32_t *order, uint32_t cores)
{
    for (uint32_t done = 0; done != SND_JOB_ALL;) {
        uint32_t ready[SND_JOBS], n = 0;
        for (uint32_t job = 0; job < SND_JOBS; job++) if (!(done >> job & 1u) && snd_jobs_pick(SND_JOB_ALL & ~(1u << job), done) == job) ready[n++] = job;
        uint32_t job = ready[dice(order) % n];
        snd_job_run(&rig, job, dice(order) % cores);
        done |= 1u << job;
    }
}

static void apart(void)
{
    enum { BLOCKS = 20000, HEARD = 1500 * SND_BLOCK, PLACES = SND_TRACKS + 1 };
    static const char *const places[PLACES] = {[SND_BASS] = "bass", [SND_LEAD] = "lead", [SND_STAB] = "stab", [SND_PAD] = "pad", [SND_TRACK_DRUMS] = "drums", [SND_TRACKS] = "mix"};
    static float usual[BLOCKS][PLACES][2][SND_BLOCK];
    double most = 0;
    for (uint32_t o = 0; o < 5; o++) {
        uint32_t seed = 4711, order = 977u * o + 1u, first[PLACES];
        unlike_t off[PLACES] = {{0, 0, 0}};
        static masked_t heard_of, planted_of;
        static float before[2][SND_BLOCK];
        memset(&heard_of, 0, sizeof heard_of);
        memset(&planted_of, 0, sizeof planted_of);
        memset(before, 0, sizeof before);
        for (uint32_t t = 0; t < PLACES; t++) first[t] = BLOCKS;
        begin();
        for (uint32_t block = 0; block < BLOCKS; block++) {
            float heard[PLACES][2][SND_BLOCK];
            for (uint32_t k = dice(&seed) % 3u; k; k--) anything(&seed);
            if (o) in_any_order(&order, o < 3 ? 1u : 2u);
            else { snd_jobs_start(&jobs); snd_jobs_run(&rig, &jobs, 0); }
            for (uint32_t t = 0; t < SND_TRACKS; t++) snd_rig_heard(&rig, t, heard[t][0], heard[t][1]);
            snd_rig_mix_apart(&rig, heard[SND_TRACKS][0], heard[SND_TRACKS][1], SND_BLOCK);
            most = fmax(most, fmax(peak(heard[SND_TRACKS][0], SND_BLOCK), peak(heard[SND_TRACKS][1], SND_BLOCK)));
            if (!o) { memcpy(usual[block], heard, sizeof heard); continue; }
            planted_like(&heard_of, &planted_of, before, heard[SND_TRACKS], usual[block][SND_TRACKS]);
            for (uint32_t t = 0; t < PLACES; t++) {
                unlike(&off[t], heard[t], usual[block][t]);
                if (off[t].most > 0.00001 && first[t] == BLOCKS) first[t] = block;
            }
        }
        if (!o) continue;
        for (uint32_t t = 0; t < PLACES; t++) printf("    order %u on %s, %-5s: %6.1f dB is left, at most %.6f, over 0.00001 from block %u of %u\n", o, o < 3 ? "one desk " : "two desks", places[t], unlike_level(&off[t]), off[t].most, first[t], BLOCKS);
        SAY(unlike_level(&off[SND_TRACKS]) < -60 && off[SND_TRACKS].most < 0.002, "the pieces of a block in any allowed order, on %s: %.1f dB is left between them, at most %.6f", o < 3 ? "one desk" : "either core's desk", unlike_level(&off[SND_TRACKS]), off[SND_TRACKS].most);
        masked_says(&heard_of, &planted_of, o < 3 ? "any order on one desk" : "any order on either desk");
    }
    SAY(most <= 0.881, "and at most %.3f", most);
    static float kept[3][HEARD];
    for (uint32_t way = 0; way < 3; way++) {
        begin();
        for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, way ? 9000 : 0); snd_rig_set(&rig, t, SND_TRACK_DELAY, way ? 9000 : 0); }
        snd_part_on(&rig.part[SND_PAD], 60, 70);
        if (way == 1) snd_rig_effects(&rig, SND_BLOCK);
        for (uint32_t at = 0; at < HEARD; at += SND_BLOCK) {
            float r[SND_BLOCK];
            if (way == 1) snd_rig_block(&rig, kept[way] + at, r, SND_BLOCK);
            else as_played(kept[way] + at, r);
        }
    }
    double wet = 0, late = 0, level = 0;
    for (uint32_t i = HEARD / 3; i < HEARD; i++) {
        double now = (double)kept[2][i] - (double)kept[0][i], before = (double)kept[1][i - SND_BLOCK] - (double)kept[0][i - SND_BLOCK], same = (double)kept[1][i] - (double)kept[0][i];
        wet += before * before;
        late += (now - before) * (now - before);
        level += (now - same) * (now - same);
    }
    double shifted = 10 * log10((late + 1e-20) / (wet + 1e-20)), plain = 10 * log10((level + 1e-20) / (wet + 1e-20));
    SAY(wet > 1e-3 && shifted < -60 && plain > shifted + 20, "echo and reverb as a job of their own come one block, %.2f ms, later and are otherwise the same: %.1f dB, without the shift %.1f dB", 1000.0 * SND_BLOCK / REAL_RATE, shifted, plain);
}

static void one_hit(uint32_t kit, uint32_t drum, int32_t decay, uint32_t wait, uint32_t blocks)
{
    begin();
    snd_rig_kit(&rig, kit);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_REVERB, 0);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_DELAY, 0);
    if (decay >= 0) snd_drum_set(&rig.drums, drum, SND_DRUM_DECAY, decay);
    run(wait);
    at_frame = 0;
    snd_rig_hit(&rig, drum, 100);
    run(blocks);
}

static double power(const float *x, uint32_t n) { double sum = 1e-20; for (uint32_t i = 0; i < n; i++) sum += (double)x[i] * (double)x[i]; return sum; }

static void hiss(void)
{
    static const char *const names[SND_DRUMS] = {[SND_RIM] = "rim", [SND_SNARE] = "snare", [SND_SECOND] = "second", [SND_CLOSED_HAT] = "closed hat", [SND_SHAKER] = "shaker", [SND_TOM] = "tom", [SND_OPEN_HAT] = "open hat", [SND_RIDE] = "ride"};
    double seam = 0, apart_most = 0, tone_most = 0;
    uint32_t tone_kit = 0, tone_drum = 0, seam_kit = 0, seam_drum = 0, apart_kit = 0, apart_drum = 0, heard = 0, closed = 0, tried = 0;
    for (uint32_t kit = 0; kit < SND_KITS; kit++) for (uint32_t d = 0; d < SND_DRUMS; d++) {
        if (!(SND_KIT[kit][d].noise > 0.0f)) continue;
        const uint32_t length = SND_HISS_LENGTH[d];
        double levels[2] = {0, 0}, bright[2] = {0, 0};
        for (uint32_t round = 0; round < 16; round++) for (uint32_t way = 0; way < 2; way++) {
            one_hit(kit, d, -1, way ? 1600 + 7 * round : round, 60);
            if (rig.drums.voice[d].looped != way) { SAY(0, "%s of kit %u is %sworked out ahead", names[d], kit, way ? "not " : ""); return; }
            levels[way] += power(left + 256, 1600);
            for (uint32_t i = 256; i < 1856; i++) bright[way] += ((double)left[i] - (double)left[i - 1]) * ((double)left[i] - (double)left[i - 1]);
        }
        double apart = 10 * log10(levels[1] / levels[0]);
        if (fabs(apart) > fabs(apart_most)) { apart_most = apart; apart_kit = kit; apart_drum = d; }
        double tone = 10 * log10(bright[1] / levels[1] / (bright[0] / levels[0]));
        if (fabs(tone) > fabs(tone_most)) { tone_most = tone; tone_kit = kit; tone_drum = d; }
        const int8_t *loop = rig.drums.loops + SND_HISS_AT[d];
        double most = 0, all = 0;
        for (uint32_t i = 0; i + 4 < length; i++) {
            double jump = (double)loop[i] - 4 * (double)loop[i + 1] + 6 * (double)loop[i + 2] - 4 * (double)loop[i + 3] + (double)loop[i + 4];
            most = fmax(most, fabs(jump));
            all += jump * jump;
        }
        double stands = most / sqrt(all / (length - 4));
        if (stands > seam) { seam = stands; seam_kit = kit; seam_drum = d; }
        for (uint32_t longer = 0; longer < 2; longer++) {
            enum { PIECE = 2048, NEAR = 882, FAR = 17640, HITS = 8 };
            static double like[FAR];
            double same[2] = {0, 0};
            uint32_t lag[2] = {0, 0};
            for (uint32_t way = 0; way < 2; way++) {
                memset(like, 0, sizeof like);
                for (uint32_t hit = 0; hit < HITS; hit++) {
                    begin();
                    snd_rig_kit(&rig, kit);
                    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_REVERB, 0);
                    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_DELAY, 0);
                    rig.drums.seed += 2654435769u * hit;
                    if (longer) snd_drum_set(&rig.drums, d, SND_DRUM_DECAY, SND_TOP);
                    run(way ? 1600 : 0);
                    at_frame = 0;
                    snd_rig_hit(&rig, d, 100);
                    run(1000);
                    const float *x = left + 1024;
                    double one = power(x, PIECE), next = power(x + NEAR, PIECE);
                    for (uint32_t l = NEAR; l < FAR && 10 * log10(next / one) > -30; l++) {
                        double both = 0;
                        for (uint32_t i = 0; i < PIECE; i++) both += (double)x[i] * (double)x[i + l];
                        like[l] += both / sqrt(one * next) / HITS;
                        next += (double)x[l + PIECE] * (double)x[l + PIECE] - (double)x[l] * (double)x[l];
                    }
                }
                for (uint32_t l = NEAR; l < FAR; l++) if (like[l] > same[way]) { same[way] = like[l]; lag[way] = l; }
            }
            tried += d != SND_CLOSED_HAT;
            int again = same[1] > 0.6 && same[1] > same[0] + 0.3;
            heard += again && d != SND_CLOSED_HAT;
            closed += again && d == SND_CLOSED_HAT;
            if (!kit || again) printf("    kit %u %-10s %s: eight hits together are likest themselves after %3.0f ms, %.2f (without the loop %.2f)\n", kit, names[d], longer ? "longest" : "as it is", 1000.0 * lag[1] / REAL_RATE, same[1], same[0]);
        }
    }
    SAY(seam < 6.0, "no sample of a loop stands out: the largest bend is %.1f times the usual one, %s of kit %u", seam, names[seam_drum], seam_kit);
    SAY(fabs(apart_most) < 1.5, "worked out ahead or at the hit, the drum is as loud: at most %.2f dB apart, %s of kit %u", apart_most, names[apart_drum], apart_kit);
    SAY(fabs(tone_most) < 1.5, "and as bright: at most %.2f dB apart, %s of kit %u", tone_most, names[tone_drum], tone_kit);
    SAY(!heard, "no hiss comes back after the same time in every hit, 20 to 400 ms later and less than 30 dB softer: %u of %u do", heard, tried);
    SAY(!closed, "nor does the closed hat: %u of %u do", closed, 2 * SND_KITS);
}

static uint32_t races;
__attribute__((no_sanitize_thread, used)) void __tsan_on_report(void *report) { (void)report; races++; }
static void *second_core(void *unused) { (void)unused; snd_jobs_run(&rig, &jobs, 1); return 0; }
static void cores(void)
{
    enum { BLOCKS = 2600 };
    static float alone[BLOCKS][2][SND_BLOCK];
    unlike_t off = {0, 0, 0};
    static masked_t heard_of, planted_of;
    static float before[2][SND_BLOCK];
    uint32_t twice = 0, never = 0, shared = 0;
    int watched = 0;
#ifdef __SANITIZE_THREAD__
    watched = 1;
#endif
    for (uint32_t way = 0; way < 2; way++) {
        uint32_t seed = 31;
        begin();
        two_cores = (int)way;
        for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_set(&rig, t, SND_TRACK_REVERB, 9000); snd_rig_set(&rig, t, SND_TRACK_DELAY, 9000); }
        for (uint32_t block = 0; block < BLOCKS; block++) {
            float heard[2][SND_BLOCK];
            pthread_t far;
            for (uint32_t k = dice(&seed) % 4u; k; k--) anything(&seed);
            snd_jobs_start(&jobs);
            if (way && pthread_create(&far, 0, second_core, 0)) { watched = 0; break; }
            snd_jobs_run(&rig, &jobs, 0);
            if (way) {
                pthread_join(far, 0);
                uint32_t both = jobs.hand[0].done.word & jobs.hand[1].done.word, any = jobs.hand[0].done.word | jobs.hand[1].done.word;
                twice += both != 0;
                never += any != SND_JOB_ALL;
                shared += jobs.hand[0].done.word && jobs.hand[1].done.word;
            }
            snd_rig_mix_apart(&rig, heard[0], heard[1], SND_BLOCK);
            if (way) { unlike(&off, heard, alone[block]); planted_like(&heard_of, &planted_of, before, heard, alone[block]); }
            else memcpy(alone[block], heard, sizeof heard);
        }
    }
    two_cores = 0;
    SAY(watched && !races, "two cores over one list, %u blocks: %u places used by both at once%s", BLOCKS, races, watched ? "" : ", nobody watched");
    SAY(shared > BLOCKS / 2, "both cores had pieces in %u of them", shared);
    SAY(!twice && !never, "blocks with a piece done twice %u, never %u", twice, never);
    SAY(unlike_level(&off) < -55 && off.most < 0.005, "two cores against one: %.1f dB is left between them, at most %.6f", unlike_level(&off), off.most);
    masked_says(&heard_of, &planted_of, "two cores against one");
}

static const struct { const char *name; void (*test)(void); } TESTS[] = {{"hiss", hiss}, {"apart", apart}, {"cores", cores}, {"numbers", numbers}, {"healing", healing}, {"tiny", tiny}, {"offset", offset}, {"folded", folded}, {"tuned", tuned}, {"clicks", clicks}, {"whole", whole}, {"paces", paces}};

int main(int count, char **given)
{
    for (uint32_t i = 0; i < sizeof TESTS / sizeof *TESTS; i++) {
        if (count > 1 && strcmp(given[1], TESTS[i].name)) continue;
        printf("%s\n", TESTS[i].name);
        TESTS[i].test();
        fflush(stdout);
    }
    return failures != 0;
}
