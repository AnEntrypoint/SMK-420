/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#ifndef HOST
#define SND_FENCE() __asm__ volatile("csync" ::: "memory")
#define SND_LOAD(at) (*(at))
#define SND_STORE(at, value) (*(at) = (value))
#endif
#include "jobs.h"

#ifndef PRESS
#define PRESS 275
#endif
#ifndef HURRY
#define HURRIED 0u
#else
#define HURRIED ((uint32_t)(rig.drums.hurried != 0) << 12)
#endif
enum { HANDS_REST = 80, HANDS_MOVE = 126, HANDS_PRESS = PRESS, HANDS_ONCE = 2, HANDS_RISE = 3, HANDS_CLIMB = 4, HANDS_LOW = 60, HANDS_HIGH = 195, RISEN = 40 };
enum { TAPE = 66400, GENES = 384, BLOCKS = 160, DIALLED = 8, MOVED = 4, STRUCK = 5, DRUM_KNOBS = 12, WAYS = SND_KINDS };
static snd_rig_t rig;
static snd_jobs_t jobs;
static snd_own_t own[2];
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];
static float left[SND_BLOCK], right[SND_BLOCK];
static uint16_t gene[GENES];
static uint32_t at;
static struct { uint32_t period, offset, count, loop, live, low, step, sound_at, sound; } way[WAYS];
static struct { uint32_t track, control, from, by; } moved[MOVED];
static struct { uint32_t loops, from, by, every; } dial[SND_OWN_COUNT], shape[SND_SHAPES];
static uint32_t drums_loop, drum_period, drum_offset, drum_mask, drum_hard, kit_at, kit, throw_at, throws, in_hand, strike_at = ~0u;

#ifdef HOST
#include <stdio.h>
#define SAY(...) printf(__VA_ARGS__)
#else
#define SAY(...) ((void)0)
void *memset(void *to, int value, unsigned long bytes) { uint8_t *a = to; while (bytes--) *a++ = (uint8_t)value; return to; }
void *memcpy(void *to, const void *from, unsigned long bytes)
{
    uint8_t *a = to;
    const uint8_t *take = from;
    if (!(((uintptr_t)to | (uintptr_t)from) & 3u)) {
        uint32_t *word = to;
        const uint32_t *other = from;
        for (; bytes >= 4u; bytes -= 4u, a += 4, take += 4) *word++ = *other++;
    }
    while (bytes--) *a++ = *take++;
    return to;
}
#endif

static const uint8_t PART_KNOBS[] = {SND_RESONANCE, SND_PITCH, SND_SHAPE, SND_LENGTH, SND_WIDTH, SND_MOTION, SND_RATE_OF_MOTION, SND_ENVELOPE, SND_BITE, SND_SUB_NOISE, SND_INTERVAL, SND_GLIDE, SND_ATTACK, SND_DECAY, SND_SUSTAIN, SND_RELEASE, SND_WHEEL, SND_BEND};
static const uint8_t TRACK_KNOBS[] = {SND_FILTER, SND_TRACK_REVERB, SND_TRACK_DELAY, SND_TRACK_DRIVE, SND_TRACK_COLOUR, SND_TRACK_CRUSH, SND_TRACK_LEVEL};
static const uint8_t SHARED_KNOBS[] = {SND_SHARED_TAIL, SND_SHARED_TONE, SND_SHARED_FEEDBACK, SND_SHARED_WARBLE, SND_SHARED_SPREAD, SND_SHARED_DUCK, SND_SHARED_DUCK_LENGTH, SND_SHARED_FILTER, SND_SHARED_RUMBLE, SND_SHARED_CLOUD, SND_SHARED_SHIMMER, SND_SHARED_NOISE, SND_SHARED_GATE_PUMP};
static const uint8_t SHARED_CHOICES[] = {SND_SHARED_FREEZE, SND_SHARED_FEEDBACK_HELD, SND_SHARED_LOW_CUT, SND_SHARED_SWEEP, SND_SHARED_CHOP, SND_SHARED_TAPE_STOP};
static const uint8_t SHARED_PLACES[] = {SND_SHARED_TIME, SND_SHARED_MOD_RATE, SND_SHARED_PULSE, SND_SHARED_ECHO_FIXED};
#ifdef HOST
static const char *const TRACK[SND_TRACKS] = {"bass", "lead", "stab", "pad", "drums"};
static const char *const PART_NAME[] = {"RESONANCE", "PITCH", "SHAPE", "LENGTH", "WIDTH", "MOTION", "RATE", "ENVELOPE", "BITE", "SUB/NOISE", "INTERVAL", "GLIDE", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "WHEEL", "BEND"};
static const char *const TRACK_NAME[] = {"FILTER", "REVERB", "DELAY", "DRIVE", "COLOUR", "CRUSH", "LEVEL"};
static const char *const SHARED_NAME[] = {"TAIL", "TONE", "FEEDBACK", "WARBLE", "SPREAD", "DUCK", "DUCK LENGTH", "FILTER", "RUMBLE", "CLOUD", "SHIMMER", "NOISE", "GATE/PUMP"};
static const char *const CHOICE_NAME[] = {"FREEZE", "FEEDBACK HELD", "LOW CUT", "SWEEP", "CHOP", "TAPE STOP"};
static const char *const PLACE_NAME[] = {"TIME", "MOD RATE", "PULSE", "FIXED ECHO ms"};
static const char *const OWN_NAME[] = {"own FILTER", "own DELAY", "own REVERB", "own DECAY", "own DRIVE"};
static const char *const SHAPE_NAME[] = {"PUMP", "GATE", "OFFBEAT", "GALLOP", "TREMOLO", "SHORTEN", "SWELL", "DROPS"};
#endif
#define COUNT(x) (sizeof(x) / sizeof *(x))

static uint32_t choices(uint32_t kind) { uint32_t n = 0; for (uint32_t i = 0; i < SND_SOUNDS; i++) n += SND_SOUND[i].patch.kind == kind; return n; }
static const snd_sound_t *choice(uint32_t kind, uint32_t which)
{
    which %= choices(kind);
    for (uint32_t i = 0; i < SND_SOUNDS; i++) if (SND_SOUND[i].patch.kind == kind && !which--) return &SND_SOUND[i];
    return SND_SOUND;
}
static void choose(uint32_t kind, uint32_t which) { snd_part_sound(&rig.part[kind], &choice(kind, which)->patch); snd_part_tempo(&rig.part[kind], rig.beat); }

static uint32_t next(void) { return at < GENES - 2u ? gene[at++] : (at++, 0u); }
static int32_t knob(uint32_t g) { return (int32_t)(g >> 2); }

#ifdef EARLY
static uint32_t press_at(void)
{
    uint32_t g = gene[GENES - 2], struck = (g >> 1) % (WAYS + 1u);
    return !(g & 1u) ? (g >> 1) % BLOCKS : struck < WAYS ? way[struck].offset : drum_offset;
}
uint32_t worst_controls(uint32_t block)
{
    uint32_t hands = gene[GENES - 1] & 7u;
    if (hands >= HANDS_RISE) return block < RISEN ? HANDS_LOW : hands == HANDS_RISE ? HANDS_HIGH : HANDS_MOVE;
    return hands == HANDS_ONCE && block == press_at() ? HANDS_PRESS : hands == 1u ? HANDS_MOVE : HANDS_REST;
}
void worst_early(void) { snd_jobs_early(&jobs); own[0] = own[1] = (snd_own_t){0}; snd_rig_early(&rig, 1); }
void worst_go(uint32_t microseconds) { snd_rig_beside(&rig, microseconds); snd_rig_crowd(&rig); snd_jobs_go(&jobs); }
#endif

void worst_gene(uint32_t i, uint32_t value) { if (i < GENES) gene[i] = (uint16_t)value; }

uint32_t worst_setup(void)
{
    at = 0;
    snd_rig_start(&rig, tape, TAPE, room);
    uint32_t tempo = next();
    snd_rig_tempo(&rig, 60.0f / (60.0f + (float)(tempo % 121u)));
    SAY("tempo %u;", 60u + tempo % 121u);
    kit = next() % (SND_KITS ? SND_KITS : 1u);
    snd_rig_kit(&rig, kit);
    SAY(" kit %s;", SND_KIT_NAME[kit]);
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        uint32_t style = next();
        choose(k, style);
        SAY("\n    %s %s:", TRACK[k], choice(k, style)->name);
        for (uint32_t i = 0; i < COUNT(PART_KNOBS); i++) {
            uint32_t g = next();
            if ((g & 3u) < 2u) continue;
            snd_rig_set(&rig, k, PART_KNOBS[i], knob(g));
            SAY(" %s %d", PART_NAME[i], (int)knob(g));
        }
    }
    for (uint32_t t = 0; t < SND_TRACKS; t++) {
        SAY("\n    %s track:", TRACK[t]);
        for (uint32_t i = 0; i < COUNT(TRACK_KNOBS); i++) {
            uint32_t g = next();
            if (!(g & 3u)) continue;
            snd_rig_set(&rig, t, TRACK_KNOBS[i], knob(g));
            SAY(" %s %d", TRACK_NAME[i], (int)knob(g));
        }
    }
    SAY("\n    all:");
    for (uint32_t i = 0; i < COUNT(SHARED_KNOBS); i++) {
        uint32_t g = next();
        if ((g & 3u) < 2u) continue;
        snd_rig_shared(&rig, SHARED_KNOBS[i], knob(g));
        SAY(" %s %d", SHARED_NAME[i], (int)knob(g));
    }
    for (uint32_t i = 0; i < COUNT(SHARED_CHOICES); i++) {
        if (next() & 3u) continue;
        snd_rig_shared(&rig, SHARED_CHOICES[i], 1);
        SAY(" %s", CHOICE_NAME[i]);
    }
    for (uint32_t i = 0; i < COUNT(SHARED_PLACES); i++) {
        uint32_t g = next();
        if (g & 1u) continue;
        int32_t value = (int32_t)(i == 3u ? (g >> 1) % 1500u : (g >> 1) % 16u);
        snd_rig_shared(&rig, SHARED_PLACES[i], value);
        SAY(" %s %d", PLACE_NAME[i], (int)value);
    }
    SAY("\n    drums:");
    for (uint32_t i = 0; i < DRUM_KNOBS; i++) {
        uint32_t which = next(), g = next(), d = which % SND_DRUMS, c = (which >> 8) % SND_DRUM_CONTROLS;
        if (g & 1u) continue;
        snd_drum_set(&rig.drums, d, c, knob(g));
        SAY(" drum %u knob %u %d,", d, c, (int)knob(g));
    }
    SAY("\n    dials of loops:");
    for (uint32_t l = 0; l < DIALLED; l++) for (uint32_t w = 0; w < SND_OWN_COUNT; w++) {
        uint32_t g = next();
        if (g & 3u) continue;
        snd_rig_own(&rig, l, w, knob(g));
        SAY(" loop %u dial %u %d,", l, w, (int)knob(g));
    }
    for (uint32_t k = 0; k < WAYS; k++) {
        uint32_t g = next(), p = next();
        way[k].period = (p & 3u) == 0u ? 1000u : 1u + (p >> 2) % 64u;
        way[k].offset = g % 32u;
        way[k].count = 1u + (g >> 5) % STRUCK;
        way[k].live = g >> 15;
        way[k].loop = (g >> 8) % 16u;
        g = next();
        way[k].low = 24u + g % 61u;
        way[k].step = 1u + (g >> 8) % 7u;
        g = next();
        way[k].sound_at = g & 1u ? (g >> 1) % BLOCKS : ~0u;
        way[k].sound = next();
        SAY("\n    %s: %u notes from %u by %u from %s %u, from block %u on, ", TRACK[k], way[k].count, way[k].low, way[k].step, way[k].live ? "the keys, not loop" : "loop", way[k].loop, way[k].offset);
        if (way[k].period == 1000u) SAY("held"); else SAY("struck every %u blocks", way[k].period);
        if (way[k].sound_at != ~0u) SAY(", sound %s at block %u", choice(k, way[k].sound)->name, way[k].sound_at);
    }
    uint32_t g = next();
    drum_mask = next() & 4095u;
    drum_period = (g & 3u) == 0u ? 1000u : 1u + (g >> 2) % 64u;
    g = next();
    drum_offset = g % 100u;
    drum_hard = 1u + (g >> 8) % 127u;
    g = next();
    kit_at = g & 1u ? (g >> 1) % BLOCKS : ~0u;
    kit = next() % (SND_KITS ? SND_KITS : 1u);
    g = next();
    throw_at = g & 1u ? (g >> 1) % BLOCKS : ~0u;
    throws = next() % 8u;
    in_hand = next() % SND_TRACKS;
    SAY("\n    drums %03x every %u blocks from %u at %u", drum_mask, drum_period, drum_offset, drum_hard);
    if (kit_at != ~0u) SAY(", kit %s at block %u", SND_KIT_NAME[kit], kit_at);
    if (throw_at != ~0u) SAY(", throws %u on track %u at block %u", throws, in_hand, throw_at);
    SAY("\n    turned:");
    for (uint32_t i = 0; i < MOVED; i++) {
        uint32_t what = next(), many = COUNT(PART_KNOBS) + COUNT(TRACK_KNOBS), which = (what >> 4) % many;
        moved[i].track = what % SND_TRACKS;
        moved[i].control = which < COUNT(PART_KNOBS) ? PART_KNOBS[which] : TRACK_KNOBS[which - COUNT(PART_KNOBS)];
        moved[i].from = next() & 16383u;
        moved[i].by = next() % 2048u;
        if (what >> 15) moved[i].track = SND_TRACKS;
        else SAY(" %s %s from %u by %u a block,", TRACK[moved[i].track], which < COUNT(PART_KNOBS) ? PART_NAME[which] : TRACK_NAME[which - COUNT(PART_KNOBS)], moved[i].from, moved[i].by);
    }
    drums_loop = next();
    SAY("\n    drums from %s;", drums_loop & 3u ? "loops" : "the pads");
    for (uint32_t w = 0; w < SND_OWN_COUNT + SND_SHAPES; w++) {
        uint32_t loops = next(), from = next() & 16383u, by = next() % 512u, every = next();
        int moves = every & 1u, shaped = w >= SND_OWN_COUNT;
        if (every & 2u) loops = shaped ? 0u : loops;
        if (every & 4u) loops = 0xFFFFu * (loops & 1u);
        if (shaped) { shape[w - SND_OWN_COUNT].loops = loops; shape[w - SND_OWN_COUNT].from = from; shape[w - SND_OWN_COUNT].by = moves ? by : 0u; }
        else { dial[w].loops = every & 8u ? 0u : loops; dial[w].from = from; dial[w].by = moves ? by : 0u; loops = dial[w].loops; }
        if (loops) SAY(" %s on loops %04x from %u by %u a block,", shaped ? SHAPE_NAME[w - SND_OWN_COUNT] : OWN_NAME[w], loops, from, moves ? by : 0u);
    }
#ifdef NET
    uint32_t spring = next(), struck = next();
    if (spring & 1u) { snd_rig_shared(&rig, SND_SHARED_SPRING, 1); SAY(" spring"); }
    strike_at = struck & 1u ? (struck >> 1) % BLOCKS : ~0u;
    if (strike_at != ~0u) SAY(", struck at block %u", strike_at);
#endif
#ifdef EARLY
    uint32_t hands = gene[GENES - 1] & 7u;
    SAY(", %u us of controls", worst_controls(BLOCKS));
    if (hands >= HANDS_RISE) SAY(" from block %u on, %u before", RISEN, HANDS_LOW);
    if (hands == HANDS_ONCE) SAY(", one press of %u us at block %u", HANDS_PRESS, press_at());
#endif
#ifdef USUAL
    rig.usual = (float)worst_controls(BLOCKS + 1u);
    if ((gene[GENES - 1] & 7u) >= HANDS_RISE) rig.usual = (float)HANDS_LOW;
#endif
    SAY("\n");
    return at;
}

static int32_t moved_to(uint32_t from, uint32_t by, uint32_t block)
{
    uint32_t place = (from + block * by) & 32767u;
    return (int32_t)(place < 16384u ? place : 32767u - place);
}

static void loops_move(uint32_t block)
{
    for (uint32_t l = 0; l < SND_SHAPED_LOOPS; l++) {
        for (uint32_t w = 0; w < SND_OWN_COUNT; w++) if ((dial[w].loops >> l & 1u) && (!block || (dial[w].by && ((block + w + l) & 3u) == 0u))) snd_rig_own(&rig, l, w, moved_to(dial[w].from, dial[w].by, block));
        for (uint32_t k = 0; k < SND_SHAPES; k++) if ((shape[k].loops >> l & 1u) && (!block || (shape[k].by && ((block + k + l) & 3u) == 0u))) snd_rig_shape(&rig, l, k, moved_to(shape[k].from, shape[k].by, block));
        snd_rig_shape_step(&rig, l, (float)(block * 1393u / 1000u % 3840u), 3840.0f, 1.393f);
    }
}

void dials_setup(uint32_t style, uint32_t which, uint32_t how)
{
    static const uint16_t FROM[] = {3000, 12000, 16383, 0, 8192};
    snd_rig_start(&rig, tape, TAPE, room);
    for (uint32_t k = 0; k < SND_KINDS; k++) snd_rig_sound(&rig, k, style);
    snd_rig_kit(&rig, style);
    for (uint32_t w = 0; w < SND_OWN_COUNT + SND_SHAPES; w++) {
        uint32_t s = w - SND_OWN_COUNT;
        int on = w == which || (which == 13u && w < SND_OWN_COUNT) || (which == 14u && (w == SND_OWN_FILTER || w == SND_OWN_DECAY || w == SND_OWN_DRIVE || (w >= SND_OWN_COUNT && (s == SND_SHAPE_PUMP || s == SND_SHAPE_TREMOLO || s == SND_SHAPE_SWELL))));
#ifdef DEAF
        on = 0;
#endif
        uint32_t loops = on ? 0xFFFFu : 0u, by = how == 3u ? 12u : how == 4u ? 6u : 0u;
        if (w < SND_OWN_COUNT) { dial[w].loops = loops; dial[w].from = FROM[how]; dial[w].by = by; }
        else { shape[s].loops = loops; shape[s].from = FROM[how]; shape[s].by = by; }
    }
}

void dials_events(uint32_t block)
{
    static const uint8_t NOTE[SND_KINDS][4] = {{36, 43}, {72, 79}, {60, 63, 67, 70}, {48, 55, 60, 64}};
    static const uint16_t EVERY[SND_KINDS] = {345, 345, 690, 2760}, HOLD[SND_KINDS] = {170, 170, 170, 2700};
    loops_move(block);
    for (uint32_t k = 0, loop = 4; k < SND_KINDS; k++) for (uint32_t i = 0; i < 4u; i++) {
        if (!NOTE[k][i]) continue;
        uint32_t source = SND_LOOPS + loop++;
        if (block % EVERY[k] == 0u) snd_part_on_from(&rig.part[k], NOTE[k][i], 110, source);
        if (block % EVERY[k] == HOLD[k]) snd_part_off_from(&rig.part[k], NOTE[k][i], source);
    }
    for (uint32_t d = 0; d < SND_DRUMS; d++) if ((block + 172u * d) % (d % 4u ? 1035u : 690u) == 0u) snd_rig_hit_from(&rig, d, 100, SND_LOOPS + d % 4u);
}

uint32_t dials_sound(void)
{
    uint32_t drums = 0, voices = 0, pads = 0;
    for (uint32_t d = 0; d < SND_DRUMS; d++) drums += rig.drums.voice[d].sounds != 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) for (uint32_t i = 0; i < rig.part[k].count; i++) if (rig.part[k].voices[i].part_of_loud) { voices += k != SND_PAD; pads += k == SND_PAD; }
    return drums | voices << 8 | pads << 16;
}

void worst_events(uint32_t block)
{
    loops_move(block);
    for (uint32_t i = 0; i < MOVED; i++) if (moved[i].track < SND_TRACKS) {
        uint32_t place = (moved[i].from + block * moved[i].by) & 32767u;
        snd_rig_set(&rig, moved[i].track, moved[i].control, (int32_t)(place < 16384u ? place : 32767u - place));
    }
#ifdef NET
    if (block == strike_at) snd_rig_shared(&rig, SND_SHARED_SPRING_STRIKE, SND_TOP);
#endif
    if (block == kit_at) snd_rig_kit(&rig, kit);
    if (block == throw_at) for (uint32_t w = 0; w < SND_THROWS; w++) if (throws >> w & 1u) snd_rig_throw(&rig, w, in_hand, 1);
    for (uint32_t k = 0; k < WAYS; k++) {
        if (block == way[k].sound_at) choose(k, way[k].sound);
        if (block < way[k].offset || (block - way[k].offset) % way[k].period) continue;
        uint32_t source = way[k].live ? SND_LIVE : SND_LOOPS + way[k].loop;
        for (uint32_t i = 0; i < way[k].count; i++) {
            uint32_t note = way[k].low + i * way[k].step;
            if (block > way[k].offset) snd_part_off_from(&rig.part[k], note, source);
            snd_part_on_from(&rig.part[k], note, 110, source);
        }
    }
    if (block >= drum_offset && !((block - drum_offset) % drum_period)) for (uint32_t d = 0; d < SND_DRUMS; d++) if (drum_mask >> d & 1u) snd_rig_hit_from(&rig, d, drum_hard, drums_loop & 3u ? SND_LOOPS + d % (1u + (drums_loop >> 2) % 16u) : SND_LIVE);
}

#ifdef NET
uint32_t worst_seen(void) { return rig.seen; }
uint32_t worst_state(void) { uint32_t s = (uint32_t)rig.shed << 16 | HURRIED; for (uint32_t k = 0; k < SND_KINDS; k++) s |= (uint32_t)(rig.part[k].halved != 0) << k | (uint32_t)(rig.part[k].forced != 0) << (4u + k) | (uint32_t)(rig.part[k].slim != 0) << (8u + k); return s; }
#else
uint32_t worst_seen(void) { return 0; }
uint32_t worst_state(void) { return 0; }
#endif
#ifdef DULLS
uint32_t worst_lost(void) { return rig.lost; }
uint32_t worst_dull(void) { return rig.drums.dull != 0; }
#ifdef USUAL
uint32_t worst_spared(void)
{
    if (!rig.drums.dull) return 0;
    uint32_t less, beside = rig.beside < 500u ? rig.beside : 500u, effects = SND_CROWD_EFFECTS + (rig.shines ? 16u : 0u), saved = 0;
    uint32_t most = 2u * (SND_CROWD_LONGEST - 22u - beside) + (effects < beside ? effects : beside);
    snd_rig_drums_cost(&rig, &less);
    if (rig.claimed + less <= most) return 0;
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        snd_part_t *p = &rig.part[k];
        uint8_t slim = p->slim, stacked = p->stacked;
        uint32_t half, thin;
        if (!p->forced || stacked <= 3u) continue;
        p->slim = 1;
        snd_rig_part_costs(&rig, k, &half);
        p->stacked = 3;
        snd_rig_part_costs(&rig, k, &thin);
        p->slim = slim;
        p->stacked = stacked;
        saved += half - thin;
    }
    return rig.claimed + less <= most + saved ? 2u : 1u;
}
#endif
#else
uint32_t worst_lost(void) { return 0; }
uint32_t worst_dull(void) { return 0; }
#endif
uint32_t worst_blocks(void) { return BLOCKS; }
uint32_t worst_jobs(void) { return SND_JOBS; }
uint32_t worst_risen(void) { return RISEN; }
void worst_begin(void) { snd_rig_crowd(&rig); snd_jobs_start(&jobs); own[0] = own[1] = (snd_own_t){0}; }
uint32_t worst_take(uint32_t core) { return snd_jobs_take(&jobs, &own[core], core); }
void worst_job(uint32_t job, uint32_t core) { snd_job_run(&rig, job, core); }
void worst_did(uint32_t core, uint32_t job) { snd_jobs_did(&jobs, &own[core], core, job); }
void worst_mix(void) { snd_rig_mix_apart(&rig, left, right, SND_BLOCK); }

#ifdef HOST
#include <stdlib.h>
#include <string.h>
int main(int count, char **given)
{
    if (count < 2 || strlen(given[1]) < 4u * GENES) return 2;
    for (uint32_t i = 0; i < GENES; i++) { char four[5] = {0}; memcpy(four, given[1] + 4u * i, 4); gene[i] = (uint16_t)strtoul(four, 0, 16); }
    uint32_t used = worst_setup();
    double most = 0;
    for (uint32_t b = 0; b < BLOCKS; b++) {
#ifdef EARLY
        worst_early();
        worst_job(worst_take(1), 1);
        worst_did(1, SND_JOB_EFFECTS);
        worst_events(b);
        worst_go(worst_controls(b));
#else
        worst_events(b);
        worst_begin();
#endif
        snd_jobs_run(&rig, &jobs, 0);
        worst_mix();
        for (uint32_t i = 0; i < SND_BLOCK; i++) { double x = left[i] < 0 ? -(double)left[i] : (double)left[i]; if (!(x <= most)) most = x; }
    }
    SAY("    loudest %.2f, %u of %u genes used\n", most, used, (unsigned)GENES - 2u);
    return used > GENES - 2u;
}
#endif
