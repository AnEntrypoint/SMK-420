/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "../controls/map.h"

enum {
    SCR_NOTHING, SCR_PERCENT, SCR_FEEDBACK, SCR_TWO_WAY, SCR_GIVEN, SCR_FILTER, SCR_LOW_CUT, SCR_HIGH_CUT, SCR_SEMITONES, SCR_LEVEL, SCR_TIMES,
    SCR_TEMPO, SCR_SECONDS, SCR_ATTACK, SCR_DECAY, SCR_BARS, SCR_SPEED, SCR_SWING, SCR_COUNT, SCR_ON, SCR_MILLISECONDS, SCR_GATE_PUMP, SCR_PHASER,
    SCR_SUB_NOISE, SCR_GLIDE
};
enum { SCR_CUTOFF = J_COUNT, SCR_FILTER_TYPE, SCR_JOBS };

typedef struct { const char *brief; uint8_t shows; } scr_job_t;

static const scr_job_t SCR_JOB[SCR_JOBS] = {
    [J_REVERB] = {"REV", SCR_PERCENT}, [J_DELAY] = {"DLY", SCR_PERCENT}, [J_TIME] = {"TIME", SCR_GIVEN}, [J_FILTER] = {"FILT", SCR_FILTER},
    [J_RESONANCE] = {"RES", SCR_PERCENT}, [J_DRIVE] = {"DRV", SCR_PERCENT}, [J_PITCH] = {"PIT", SCR_SEMITONES}, [J_SHAPE] = {"SHP", SCR_TWO_WAY},
    [J_KEYS] = {"KEYS", SCR_LEVEL}, [J_LOOPS] = {"LOOPS", SCR_LEVEL}, [J_DRUMS] = {"DRUMS", SCR_LEVEL}, [J_LENGTH] = {"LEN", SCR_TIMES},
    [J_FAR_TIME] = {"TIME", SCR_GIVEN}, [J_FAR_HIGHPASS] = {"HIGH", SCR_LOW_CUT}, [J_FAR_LOWPASS] = {"LOW", SCR_HIGH_CUT},
    [J_FAR_PITCH] = {"PIT", SCR_SEMITONES}, [J_FAR_FORMANT] = {"FRM", SCR_TWO_WAY},
    [J_CLOUD] = {"CLD", SCR_PERCENT}, [J_ROLL] = {"ROLL", SCR_GIVEN}, [J_RATE] = {"RATE", SCR_GIVEN}, [J_ALL_FILTER] = {"FILT", SCR_FILTER},
    [J_NOISE] = {"NOIS", SCR_PERCENT}, [J_SCATTER] = {"SCAT", SCR_PERCENT}, [J_SHIMMER] = {"SHIM", SCR_PERCENT}, [J_GATE_PUMP] = {"PMP", SCR_GATE_PUMP},
    [J_LEVEL_1] = {"1", SCR_LEVEL}, [J_LEVEL_2] = {"2", SCR_LEVEL}, [J_LEVEL_3] = {"3", SCR_LEVEL}, [J_LEVEL_4] = {"4", SCR_LEVEL},
    [J_FAMILY] = {"FAM", SCR_GIVEN}, [J_SOUND] = {"SND", SCR_GIVEN}, [J_KIT] = {"KIT", SCR_GIVEN},
    [J_WIDTH] = {"WID", SCR_PERCENT}, [J_MOTION] = {"MOV", SCR_PERCENT}, [J_SPEED] = {"SPD", SCR_GIVEN}, [J_ENVELOPE] = {"ENV", SCR_TWO_WAY},
    [J_BITE] = {"BITE", SCR_PERCENT}, [J_SUB_NOISE] = {"SUB", SCR_SUB_NOISE}, [J_INTERVAL] = {"INT", SCR_SEMITONES}, [J_GLIDE] = {"GLD", SCR_GLIDE},
    [J_ATTACK] = {"ATT", SCR_ATTACK}, [J_DECAY] = {"DEC", SCR_DECAY}, [J_SUSTAIN] = {"SUS", SCR_PERCENT}, [J_RELEASE] = {"REL", SCR_DECAY},
    [J_TAIL] = {"TAIL", SCR_SECONDS}, [J_FEEDBACK] = {"FEED", SCR_FEEDBACK}, [J_MOD_RATE] = {"RATE", SCR_GIVEN}, [J_TONE] = {"TONE", SCR_TWO_WAY},
    [J_PHASER] = {"PHS", SCR_PHASER}, [J_CRUSH] = {"CRSH", SCR_PERCENT}, [J_FAR_DRIVE] = {"DRV", SCR_PERCENT}, [J_WARBLE] = {"WRBL", SCR_PERCENT},
    [J_SPREAD] = {"SPR", SCR_PERCENT},
    [J_COPY] = {"LEN", SCR_BARS}, [J_ROOM] = {"ROOM", SCR_COUNT}, [J_LOOP_SPEED] = {"SPD", SCR_SPEED}, [J_NOTE_LENGTH] = {"NOTE", SCR_TIMES},
    [J_QUANTISE] = {"QNT", SCR_PERCENT}, [J_SWING] = {"SWG", SCR_SWING}, [J_TRANSPOSE] = {"PIT", SCR_SEMITONES}, [J_MOVES] = {"MOV", SCR_GIVEN},
    [J_ARP_LATCH] = {"LTC", SCR_ON}, [J_ARP_OCTAVES] = {"OCT", SCR_BARS}, [J_ARP_RATE] = {"RATE", SCR_GIVEN}, [J_ARP_GATE] = {"GATE", SCR_GIVEN},
    [J_ARP_ACCENT] = {"ACC", SCR_PERCENT}, [J_ARP_SWING] = {"SWG", SCR_SWING}, [J_ARP_TRANSPOSE] = {"PIT", SCR_SEMITONES}, [J_ARP_DIRECTION] = {"DIR", SCR_GIVEN},
    [J_REPEAT_LATCH] = {"LTC", SCR_ON}, [J_REPEAT_RATE] = {"RATE", SCR_GIVEN}, [J_REPEAT_GATE] = {"GATE", SCR_PERCENT}, [J_REPEAT_ACCENT] = {"ACC", SCR_PERCENT},
    [J_REPEAT_SWING] = {"SWG", SCR_SWING}, [J_SCALE_KIND] = {"SCL", SCR_GIVEN}, [J_STRUM] = {"STRM", SCR_MILLISECONDS}, [J_INVERSION] = {"INV", SCR_COUNT},
    [J_CHORD_SPREAD] = {"SPR", SCR_COUNT}, [J_TEMPO] = {"BPM", SCR_TEMPO}, [J_LIGHT] = {"LGHT", SCR_PERCENT}, [J_GROOVE] = {"GRV", SCR_SWING},
    [J_SET] = {"SET", SCR_GIVEN}, [J_OUTPUT] = {"OUT", SCR_LEVEL}, [SCR_CUTOFF] = {"CUT", SCR_HIGH_CUT}, [SCR_FILTER_TYPE] = {"TYPE", SCR_GIVEN},
};

static const uint8_t SCR_STATION[CONTROL_KNOBS] = {J_REVERB, J_DELAY, J_TIME, SCR_CUTOFF, J_RESONANCE, J_DRIVE, J_PITCH, J_SHAPE};

typedef struct { const char *title, *low[12]; } scr_page_t;
static const scr_page_t SCR_PAGE[PAGE_COUNT] = {
    [PAGE_FIXED] = {"", {0}},
    [PAGE_BIG] = {"MIX", {0}},
    [PAGE_LOOPS] = {"LEVELS", {"KIK", "RIM", "SNR", "CLP", "KK2", "LOW", "HAT", "HI", "SHK", "TOM", "OPN", "RID"}},
    [PAGE_PATCH] = {"SOUND", {"A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8", "A9", "A10", "DRM", "SMP"}},
    [PAGE_PARA] = {"INSIDE", {"FLT", "SIN", "SHP", "SAW", "PIT", "LVL", "UP", "PAN", "SQR", "BIT", "RND", "WID"}},
    [PAGE_FX] = {"FX", {"REV", "1/1", "DLY", "1/2", "FRZ", "LOW", "1/4", "SWP", "1/8", "GTE", "/16", "STP"}},
    [PAGE_SEQ] = {"SMK LOOP", {0}},
    [PAGE_ARP] = {"ARP", {0}},
    [PAGE_REPEAT] = {"REPEAT", {0}},
    [PAGE_SCALE] = {"SCALE", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}},
    [PAGE_CHORD] = {"CHORD", {"MIN", "MAJ", "m7", "M7", "m9", "S2", "S4", "DIM", "5", "8", "4", "DUB"}},
    [PAGE_GLOBE] = {"TEMPO", {"TOP", "QNT", "CUT", "GTE", "x/2", "x2", "RSP", "LIV", "IN1", "LOD", "IN2", "CLR"}},
};
