/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include "screen.h"

typedef struct { uint8_t job; char word[13]; } stage_renamed_t;
static const char *stage_job_word(uint32_t job)
{
    static const stage_renamed_t RENAMED[] = {
        {J_REVERB, "REVERB"}, {J_RESONANCE, "RESONANCE"}, {J_FEEDBACK, "FEEDBACK"}, {J_QUANTISE, "ON BEAT"}, {J_SCATTER, "SCATTER"}, {J_SHIMMER, "SHIMMER"}, {J_ARP_DIRECTION, "DIRECTION"},
        {J_CHORD_SPREAD, "SPREAD"}, {J_INVERSION, "CHORD SHAPE"}, {J_NOTE_LENGTH, "NOTE TIME"}, {J_GATE_PUMP, "CHOP/PUMP"}, {J_GATE, "CHOPPER"}, {J_ARP_GATE, "NOTE TIME"}, {J_REPEAT_GATE, "NOTE TIME"}, {J_ARP_ACCENT, "LOUD BEATS"}, {J_REPEAT_ACCENT, "LOUD BEATS"}, {J_TREMOLO, "TREMBLE"}, {J_PHASER, "PHASER"}, {J_SUB_NOISE, "BASS/NOISE"}, {J_GLIDE, "GLIDE"},
        {J_INTERVAL, "2ND PITCH"}, {J_COPY, "BARS"}, {J_ROOM, "REST BARS"}, {J_SET, "PICK SET"}, {J_OPEN_ATTACK, "OPENS IN"}, {J_OPEN_DECAY, "CLOSES IN"}, {J_OPEN_SUSTAIN, "STAYS OPEN"}, {J_SQUELCH_TIME, "QUACK END"}, {J_SQUELCH, "QUACK"},
        {J_MOUTH_TO_LOW, "VOWEL 1 END"}, {J_MOUTH_TO_HIGH, "VOWEL 2 END"}, {J_MOUTH_LOW, "VOWEL 1"}, {J_MOUTH_HIGH, "VOWEL 2"}, {J_MOUTH_TIME, "TALK TIME"}, {J_MOTION_MOUTH, "TALKING"},
        {J_PRESS, "TOUCH"}, {J_STRIKE, "PUNCH"}, {J_PUFF, "BREATH"}, {J_BAND, "NOSE"}, {J_TRACK, "KEY TONE"}, {J_VARY, "RANDOM"}, {J_WANDER, "DRIFT"}, {J_WANDER_SPEED, "DRIFT RATE"},
        {J_GROW, "FADE IN"}, {J_UNEVEN, "SOFTEN"}, {J_ENVELOPE, "OPEN SIZE"}, {J_BITE, "HARSH"}, {J_BEND_TIME, "BEND TIME"}, {J_MOTION, "WOBBLE"}, {J_SPEED, "SPEED"},
        {J_BEATS, "IN BEATS"}, {J_ARP_LATCH, "STAY ON"}, {J_REPEAT_LATCH, "STAY ON"}, {J_RESTART, "SAME START"}, {J_SUB_DOWN, "DEEP SUB"},
        {J_FAR_HIGHPASS, "LOW CUT"}, {J_FAR_LOWPASS, "HIGH CUT"}, {J_FAR_FORMANT, "VOWEL"}, {J_STEPS, "ENERGY STEP"},
    };
    for (uint32_t n = 0; n < sizeof RENAMED / sizeof *RENAMED; n++) if (RENAMED[n].job == job) return RENAMED[n].word;
    switch (job) {
    case SCR_CUTOFF: return "CUTOFF";
    case SCR_FILTER_TYPE: return "FILTER TYPE";
    case SCR_RUMBLE: return "RUMBLE";
    case SCR_TUNE: return "PITCH";
    default: return job < J_COUNT ? SCR_JOB[job].brief : "";
    }
}

enum { WAY_AMOUNT, WAY_TONE, WAY_TIME, WAY_PITCH, WAY_LEVEL, WAY_GATE_PUMP, WAY_PHASER, WAY_SUB_NOISE, WAY_GLIDE, WAY_SPEED, WAY_LIST, WAY_SWITCH, WAY_START, WAY_BRIGHT, WAY_THIN, WAY_HEAT, STAGE_WAYS };
static const char STAGE_WAY[STAGE_WAYS][2][12] = {
    {"LESS", "MORE"}, {"DARKER", "THINNER"}, {"SHORTER", "LONGER"}, {"LOWER", "HIGHER"}, {"QUIETER", "LOUDER"}, {"CHOP", "PUMP"}, {"PHASER", "FLANGER"}, {"SUB BASS", "NOISE"}, {"CHORDS", "SLIDE"},
    {"SLOWER", "FASTER"}, {"PREVIOUS", "NEXT"}, {"OFF", "ON"}, {"EARLIER", "LATER"}, {"DARKER", "BRIGHTER"}, {"FULLER", "THINNER"}, {"CALMER", "WILDER"},
};

static uint32_t stage_way(uint32_t job)
{
    switch (job) {
    case J_FILTER: case J_ALL_FILTER: case J_TONE: case J_LOOP_FILTER: return WAY_TONE;
    case J_TIME: case J_FAR_TIME: case J_TAIL: case J_LENGTH: case J_NOTE_LENGTH: case J_DECAY: case J_LOOP_DECAY: case J_RELEASE: case J_ATTACK: case J_COPY: case J_ROOM: case J_STRUM: case J_ARP_GATE: case J_REPEAT_GATE: return WAY_TIME;
    case J_PITCH: case J_FAR_PITCH: case J_TRANSPOSE: case J_ARP_TRANSPOSE: case J_INTERVAL: case SCR_TUNE: return WAY_PITCH;
    case J_KEYS: case J_LOOPS: case J_DRUMS: case J_LOOP_LEVEL: case J_LEVEL_1: case J_LEVEL_2: case J_LEVEL_3: case J_LEVEL_4: case J_OUTPUT: case J_FAR_INPUT: return WAY_LEVEL;
    case J_GATE_PUMP: return WAY_GATE_PUMP;
    case J_PHASER: return WAY_PHASER;
    case J_SUB_NOISE: return WAY_SUB_NOISE;
    case J_GLIDE: return WAY_GLIDE;
    case J_ENERGY: case J_STEPS: return WAY_HEAT;
    case J_ROLL: case J_RATE: case J_MOD_RATE: case J_SPEED: case J_LOOP_SPEED: case J_ARP_RATE: case J_REPEAT_RATE: case J_TEMPO: case J_WANDER_SPEED: return WAY_SPEED;
    case J_FAMILY: case J_SOUND: case J_KIT: case J_SET: case J_ARP_DIRECTION: case J_SCALE_KIND: case SCR_FILTER_TYPE: case J_INVERSION: return WAY_LIST;
    case J_ARP_LATCH: case J_REPEAT_LATCH: case J_RESTART: case J_SUB_DOWN: return WAY_SWITCH;
    case J_START: return WAY_START;
    case J_FAR_LOWPASS: case SCR_CUTOFF: return WAY_BRIGHT;
    case J_FAR_HIGHPASS: return WAY_THIN;
    default: return WAY_AMOUNT;
    }
}

typedef struct { char title[12], tap[23]; } stage_door_t;
static const stage_door_t STAGE_DOOR[PAGE_COUNT] = {
    [PAGE_BIG] = {"KNOB BANK", "TAP: KNOB BANK FX OFF"},
    [PAGE_LOOPS] = {"FADER BANK", "TAP: VOLUME FX ON/OFF"},
    [PAGE_PATCH] = {"PATCH", "TAP: NEXT SOUND"},
    [PAGE_PARA] = {"PARA", ""},
    [PAGE_FX] = {"FX", "TAP: ALL EFFECTS OFF"},
    [PAGE_SEQ] = {"SEQ", "TAP: STOP/PLAY LOOPS"},
    [PAGE_ARP] = {"ARP", "DOUBLE TAP: STAYS ON"},
    [PAGE_REPEAT] = {"NOTE REPEAT", "DOUBLE TAP: STAYS ON"},
    [PAGE_SCALE] = {"SCALE", "DOUBLE TAP: NEXT SCALE"},
    [PAGE_CHORD] = {"CHORD", ""},
    [PAGE_GLOBE] = {"GLOBE", ""},
};

static const char STAGE_KEY_WORD[PAGE_COUNT][12][13] = {
    [PAGE_PARA] = {"C FILTER", "C# SINE", "D SHAPE", "D# REVERSE", "E PITCH", "F LEVEL", "F# SAW UP", "G LEFT/RIGHT", "G# SQUARE", "A HARSH", "A# RANDOM", "B WIDTH"},
    [PAGE_CHORD] = {"C MINOR", "C# MAJOR", "D MINOR 7", "D# MAJOR 7", "E MINOR 9", "F SUS 2", "F# SUS 4", "G DIMINISH", "G# FIFTH", "A OCTAVES", "A# FOURTHS", "B DUB MINOR"},
    [PAGE_GLOBE] = {"C REWIND", "C# ANY BAR", "D SILENCE", "D# NO DRUM", "E SLOWER", "F FASTER", "F# RESAMPLE", "G LIVE", "G# INPUT 1", "A LOAD SET", "A# INPUT 2", ""},
};
typedef struct { char text[19]; uint8_t row, side; uint16_t keys; } stage_fx_t;
enum { STAGE_FX_WORDS = 8, STAGE_ACROSS = 2 };
static const stage_fx_t STAGE_FX[STAGE_FX_WORDS] = {
    {"C ADDS REVERB", 0, STAGE_ACROSS, 0x001}, {"D ADDS DELAY", 1, STAGE_ACROSS, 0x004}, {"E FREEZE", 2, 0, 0x010}, {"F LOW CUT", 2, 1, 0x020},
    {"G SWEEP UP", 3, 0, 0x080}, {"A STUTTER", 3, 1, 0x200}, {"B TAPE STOP", 4, STAGE_ACROSS, 0x800}, {"BLACK KEYS: REPEAT", 5, STAGE_ACROSS, 0x54A},
};
