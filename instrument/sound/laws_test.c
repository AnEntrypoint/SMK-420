/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "check.h"
#include "rig.h"

enum { SECOND = 44096, BLOCKS = SECOND / SND_BLOCK };
static snd_filter_t filter, whole_filter;
static snd_drive_t drive, whole_drive;
static snd_colour_t colour, whole_colour;
static snd_reverb_t reverb, whole_reverb;
static snd_limiter_t limiter;
static snd_octave_t octave;
static snd_pulse_t pulse;
static int16_t room[2][SND_REVERB_WORDS];
static float other_left[SECOND], other_right[SECOND];

static void tone(float *x, uint32_t n, float hertz, float level) { for (uint32_t i = 0; i < n; i++) x[i] = level * sinf(6.2831853f * hertz / SND_RATE * (float)(i % 44100)); }

static double strength(const float *x, uint32_t n, double hertz)
{
    double a = 0, b = 0;
    for (uint32_t i = 0; i < n; i++) { double turn = 2.0 * M_PI * hertz * i / 44100.0, w = 1.0 - cos(2.0 * M_PI * i / n); a += w * (double)x[i] * cos(turn); b += w * (double)x[i] * sin(turn); }
    return 2.0 * sqrt(a * a + b * b) / n;
}

static void limiter_law(void)
{
    for (uint32_t loud = 1; loud <= 60; loud++) {
        float l = 0.05f * (float)loud, r = -0.6f * l, left[SND_BLOCK], right[SND_BLOCK];
        snd_limiter_start(&limiter);
        for (uint32_t block = 0; block < 20; block++) {
            for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = l; right[i] = r; }
            snd_limiter_block(&limiter, left, right, SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) CHECK(left[i] < 0.881f && right[i] > -0.881f && left[i] > 0.0f && right[i] < 0.0f, "%.2f leaves the limiter as %.3f and %.3f", (double)l, (double)left[i], (double)right[i]);
        }
        if (l <= 0.6f) CHECK(left[31] == l && right[31] == r, "the limiter touches %.2f", (double)l);
        else {
            double over = fmin((double)l, 0.7), want = over <= 0.6 ? over : 0.6 + 0.28 * tanh((over - 0.6) / 0.28), beside = 0.6 * over;
            CHECK(fabs((double)left[31] - want) < 0.006, "%.2f settles at %.4f, not %.4f", (double)l, (double)left[31], want);
            CHECK(fabs((double)right[31] + beside) < 0.002, "beside %.2f the other side is %.4f, not %.4f", (double)l, (double)right[31], -beside);
        }
    }
    snd_limiter_start(&limiter);
    float was = 0.0f;
    for (uint32_t block = 0; block < 4 * BLOCKS; block++) {
        float left[SND_BLOCK], right[SND_BLOCK], x = block < 100 ? 2.8f : 0.4f;
        for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = x; right[i] = x; }
        snd_limiter_block(&limiter, left, right, SND_BLOCK);
        for (uint32_t i = 0; i < SND_BLOCK; i++) {
            if (block > 101) CHECK(left[i] >= was - 1e-6f && left[i] - was < 0.002f, "the limiter lets go by a step from %.4f to %.4f", (double)was, (double)left[i]);
            was = left[i];
        }
        if (block == 101) CHECK(left[31] > 0.09f && left[31] < 0.12f, "just after 2.8 the limiter lets 0.4 through as %.3f", (double)left[31]);
        if (block == 4 * BLOCKS - 1) CHECK(left[0] == 0.4f && left[31] == 0.4f, "the limiter still holds %.4f after four seconds", (double)left[31]);
    }
}

static void healed_is_like_new(void)
{
    static const int32_t AT[] = {2500, 14000};
    for (uint32_t which = 0; which < 2; which++) for (uint32_t broken = 0; broken < 4; broken++) {
        float bad = broken == 0 ? NAN : broken == 1 ? INFINITY : broken == 2 ? -INFINITY : 3e30f;
        snd_filter_start(&filter, 60.0f, 6000.0f);
        whole_filter = filter;
        snd_filter_resonance(&filter, 9000);
        snd_filter_resonance(&whole_filter, 9000);
        whole_filter.resonance = whole_filter.target_resonance;
        snd_drive_start(&drive, 120.0f, (int)which);
        whole_drive = drive;
        snd_colour_start(&colour);
        whole_colour = colour;
        for (uint32_t block = 0; block < 300; block++) {
            float left[SND_BLOCK], right[SND_BLOCK];
            if (!block) { snd_filter_set(&filter, AT[which]); snd_drive_set(&drive, 9000); snd_colour_set(&colour, AT[which]); snd_colour_crush(&colour, 9000); }
            tone(left, SND_BLOCK, 700.0f, 0.4f);
            tone(right, SND_BLOCK, 900.0f, 0.3f);
            snd_filter_block(&filter, left, right, SND_BLOCK);
            snd_drive_block(&drive, left, right, SND_BLOCK);
            snd_colour_block(&colour, left, right, 0.25f, SND_BLOCK);
            snd_crush_block(&colour, left, right, SND_BLOCK);
        }
        filter.position = filter.heard = filter.state[0][1] = filter.state[1][2] = filter.trim = bad;
        if (broken < 3) { drive.target = colour.target = colour.crush = bad; }
        drive.heard = drive.power_in = drive.lean[0] = drive.tone[1] = drive.low[0][0] = drive.ramp[2] = bad;
        colour.heard = colour.stage[1][2] = colour.back[1] = colour.hold[0] = bad;
        if (broken == 3) { filter.position = 0.0f; drive.target = 0.0f; colour.target = colour.crush = 0.0f; }
        snd_filter_heal(&filter);
        snd_drive_heal(&drive);
        snd_colour_heal(&colour);
        colour.phase = whole_colour.phase;
        colour.at = whole_colour.at;
        for (uint32_t block = 0; block < 600; block++) {
            float x[2][3][2][SND_BLOCK];
            if (block == 40) for (uint32_t twin = 0; twin < 2; twin++) {
                snd_filter_set(twin ? &whole_filter : &filter, AT[which]);
                snd_drive_set(twin ? &whole_drive : &drive, 9000);
                snd_colour_set(twin ? &whole_colour : &colour, AT[which]);
                snd_colour_crush(twin ? &whole_colour : &colour, 9000);
            }
            for (uint32_t twin = 0; twin < 2; twin++) for (uint32_t s = 0; s < 3; s++) for (uint32_t i = 0; i < SND_BLOCK; i++) {
                x[twin][s][0][i] = 0.4f * snd_sine((block * SND_BLOCK + i) * 68174084u);
                x[twin][s][1][i] = 0.3f * snd_sine((block * SND_BLOCK + i) * 87652394u);
            }
            for (uint32_t twin = 0; twin < 2; twin++) {
                snd_filter_block(twin ? &whole_filter : &filter, x[twin][0][0], x[twin][0][1], SND_BLOCK);
                snd_drive_block(twin ? &whole_drive : &drive, x[twin][1][0], x[twin][1][1], SND_BLOCK);
                snd_crush_block(twin ? &whole_colour : &colour, x[twin][2][0], x[twin][2][1], SND_BLOCK);
                snd_colour_block(twin ? &whole_colour : &colour, x[twin][2][0], x[twin][2][1], 0.25f, SND_BLOCK);
            }
            for (uint32_t s = 0; s < 3; s++) CHECK(!memcmp(x[0][s], x[1][s], sizeof x[0][s]), "the %s healed from %g is not like a new one in block %u, way %u", s == 0 ? "filter" : s == 1 ? "drive" : "colour", (double)bad, block, which);
        }
    }
}

static void driven_on_after_healing(void)
{
    for (uint32_t folds = 0; folds < 2; folds++) {
        snd_drive_start(&drive, 120.0f, (int)folds);
        whole_drive = drive;
        snd_drive_set(&drive, 12000);
        snd_drive_set(&whole_drive, 12000);
        whole_drive.heard = whole_drive.target;
        for (uint32_t block = 0; block < 400; block++) {
            float x[2][2][SND_BLOCK];
            for (uint32_t twin = 0; twin < 2; twin++) { tone(x[twin][0], SND_BLOCK, 700.0f, 0.4f); tone(x[twin][1], SND_BLOCK, 900.0f, 0.3f); }
            if (block == 200) { drive.held = drive.power_in = drive.tone[0] = drive.low[1][0] = drive.lean[1] = NAN; snd_drive_heal(&drive); }
            snd_drive_block(&drive, x[0][0], x[0][1], SND_BLOCK);
            if (block < 200) continue;
            snd_drive_block(&whole_drive, x[1][0], x[1][1], SND_BLOCK);
            CHECK(!memcmp(x[0], x[1], sizeof x[0]), "a drive healed while it is open is not like a new one in block %u", block - 200u);
        }
    }
}

static void sends_open_evenly(void)
{
    static snd_send_t to_room, to_tape;
    for (uint32_t open = 1; open < 4; open++) for (uint32_t same = 0; same < 2; same++) {
        snd_send_start(&to_room, 0.0f);
        snd_send_start(&to_tape, 0.0f);
        snd_send_set(&to_room, open & 1u ? SND_TOP : 0);
        snd_send_set(&to_tape, open & 2u ? SND_TOP : 0);
        float was[3] = {0}, most[3] = {0};
        for (uint32_t block = 0; block < 200; block++) {
            float left[SND_BLOCK], right[SND_BLOCK], out[3][SND_BLOCK] = {{0}};
            for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = 0.5f; right[i] = same ? 0.5f : -0.1f; }
            snd_send_block(&to_room, &to_tape, 0.0f, 0.0f, left, same ? left : right, out[0], out[1], out[2], SND_BLOCK);
            for (uint32_t k = 0; k < 3; k++) for (uint32_t i = 0; i < SND_BLOCK; i++) { most[k] = fmaxf(most[k], fabsf(out[k][i] - was[k])); was[k] = out[k][i]; }
        }
        const float want[3] = {open & 1u ? (same ? 1.0f : 0.4f) : 0.0f, open & 1u && !same ? 0.6f : 0.0f, open & 2u ? (same ? 1.0f : 0.4f) : 0.0f};
        for (uint32_t k = 0; k < 3; k++) CHECK(most[k] <= 0.0046f * want[k] + 1e-6f && fabsf(was[k] - want[k]) < 1e-3f, "send %u%u line %u opens in steps of %.4f to %.3f, not %.3f", open, same, k, (double)most[k], (double)was[k], (double)want[k]);
    }
}

static void octave_law(void)
{
    static float up[2][SECOND];
    double step = 2.0 * (double)SND_RATE / SND_OCTAVE, note = step * round(500.0 / step);
    for (uint32_t s = 0; s < 2; s++) {
        memset(&octave, 0, sizeof octave);
        memset(s ? heard_left : heard_right, 0, SECOND * 4);
        tone(s ? heard_right : heard_left, SECOND, (float)note, 0.4f);
        for (uint32_t at = 0; at < SECOND; at += SND_BLOCK) snd_octave_block(&octave, heard_left + at, heard_right + at, up[s] + at, SND_BLOCK);
        double octave_up = strength(up[s] + 8192, 32768, 2.0 * note), same = strength(up[s] + 8192, 32768, note), third = strength(up[s] + 8192, 32768, 3.0 * note);
        CHECK(octave_up > 0.06 && octave_up < 0.26, "an octave above side %u is %.4f", s, octave_up);
        CHECK(same < 0.12 * octave_up && third < 0.12 * octave_up, "beside the octave stand %.4f at the note and %.4f above", same, third);
        double least = 9, most = 0;
        for (uint32_t at = 8192; at < 40000; at += 441) { double part = rms_of(up[s] + at, 882); least = fmin(least, part); most = fmax(most, part); }
        CHECK(least > 0.96 * most, "the octave beats from %.4f to %.4f", least, most);
        CHECK(jolt_of(up[s] + 4096, 36000) < 0.02, "the octave clicks: %.4f", jolt_of(up[s] + 4096, 36000));
    }
    CHECK(!memcmp(up[0], up[1], sizeof up[0]), "the octave hears one side louder");
}

static void pulses_law(void)
{
    static const double GATE[] = {4, 2, 4.0 / 3, 1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125}, MOD[] = {32, 16, 8, 4, 2, 1, 0.5, 0.25, 0.125};
    CHECK(SND_PULSES == sizeof GATE / sizeof *GATE && SND_MODS == sizeof MOD / sizeof *MOD, "the lists of lengths have changed");
    for (uint32_t i = 0; i < SND_MODS; i++) CHECK(fabs((double)SND_MOD_BEATS[i] - MOD[i]) < 1e-6, "sway %u lasts %g beats", i, (double)SND_MOD_BEATS[i]);
    for (uint32_t which = 0; which < SND_PULSES; which++) for (uint32_t pumps = 0; pumps < 2; pumps++) {
        snd_pulse_start(&pulse);
        pulse.pulse = (uint8_t)which;
        snd_pulse_set(&pulse, pumps ? SND_TOP : 0);
        uint32_t falls = 0, shut = 0, all = 0;
        float was = 1.0f, lowest = 1.0f, highest = 0.0f;
        int open = 1;
        for (uint32_t block = 0; block * SND_BLOCK < 8u * SECOND; block++) {
            float left[SND_BLOCK], right[SND_BLOCK], position = (float)block * SND_BLOCK / SECOND;
            for (uint32_t i = 0; i < SND_BLOCK; i++) { left[i] = 1.0f; right[i] = -0.5f; }
            if (pumps) snd_pulse_pump(&pulse, position, left, right, SND_BLOCK);
            else snd_pulse_gate(&pulse, position, left, right, SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) {
                CHECK(right[i] == -0.5f * left[i], "the pulse is %.3f left and %.3f right", (double)left[i], -2.0 * (double)right[i]);
                CHECK(fabsf(left[i] - was) < 0.013f, "the pulse jumps from %.3f to %.3f", (double)was, (double)left[i]);
                if (open && left[i] < 0.4f) { falls++; open = 0; }
                if (!open && left[i] > 0.6f) open = 1;
                was = left[i];
                shut += left[i] < 0.5f;
                all++;
                lowest = fminf(lowest, left[i]);
                if (block > 100) highest = fmaxf(highest, left[i]);
            }
        }
        double want = 8.0 / GATE[which];
        CHECK(fabs(falls - want) <= 1.0, "%s %u falls %u times in eight beats, not %.0f", pumps ? "pump" : "gate", which, falls, want);
        if (!pumps) CHECK(lowest < 0.01f && highest > 0.98f && fabs((double)shut / all - 0.5) < 0.05, "gate %u goes from %.2f to %.2f, shut %.2f of the time", which, (double)lowest, (double)highest, (double)shut / all);
        else CHECK(lowest < 0.25f && highest > 0.75f, "pump %u goes from %.2f to %.2f", which, (double)lowest, (double)highest);
        snd_pulse_set(&pulse, SND_MIDDLE);
        float left[SND_BLOCK] = {0}, right[SND_BLOCK] = {0};
        for (uint32_t block = 0; block < 400; block++) {
            for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = right[i] = 0.3f;
            if (pumps) snd_pulse_pump(&pulse, 0.7f, left, right, SND_BLOCK);
            else snd_pulse_gate(&pulse, 0.7f, left, right, SND_BLOCK);
        }
        CHECK(left[0] == 0.3f && right[31] == 0.3f, "%s %u does not come to rest: %g", pumps ? "pump" : "gate", which, (double)left[0]);
    }
}

static void sends_law(void)
{
    static snd_send_t to_room, to_tape;
    for (uint32_t cut = 0; cut < 2; cut++) for (uint32_t open = 1; open < 4; open++) for (uint32_t same = 0; same < 2; same++) {
        snd_send_start(&to_room, cut ? 180.0f : 0.0f);
        snd_send_start(&to_tape, cut ? 150.0f : 0.0f);
        snd_send_set(&to_room, open & 1u ? 8192 : 0);
        snd_send_set(&to_tape, open & 2u ? SND_TOP : 0);
        double jump[3] = {0}, power[4] = {0};
        float was[3] = {0};
        for (uint32_t block = 0; block < BLOCKS; block++) {
            float left[SND_BLOCK], right[SND_BLOCK], out[3][SND_BLOCK];
            for (uint32_t i = 0; i < SND_BLOCK; i++) {
                float x = snd_sine((block * SND_BLOCK + i) * 194783097u);
                left[i] = 0.5f * x;
                right[i] = same ? left[i] : 0.2f * x;
                out[0][i] = out[1][i] = out[2][i] = 0.0f;
            }
            snd_send_block(&to_room, &to_tape, 0.0f, 0.0f, left, same ? left : right, out[0], out[1], out[2], SND_BLOCK);
            for (uint32_t i = 0; i < SND_BLOCK; i++) for (uint32_t k = 0; k < 3; k++) {
                if (block > BLOCKS / 2) power[k] += 2.0 * (double)out[k][i] * (double)out[k][i] / (SND_BLOCK * (BLOCKS - BLOCKS / 2 - 1));
                jump[k] = fmax(jump[k], fabs((double)(out[k][i] - was[k])));
                was[k] = out[k][i];
            }
        }
        double both = same ? 1.0 : 0.7, apart = same ? 0.0 : 0.3, wet = open & 1u ? 0.25 : 0.0, echo = open & 2u ? 1.0 : 0.0;
        double kept[2] = {1.0, 1.0};
        for (uint32_t way = 0; way < 2 && cut; way++) {
            double stays = exp(-2.0 * M_PI * (way ? 150.0 : 180.0) / 44100.0), turn = 2.0 * M_PI * 2000.0 / 44100.0;
            kept[way] = pow(stays, 2.0) * (2.0 - 2.0 * cos(turn)) / (1.0 - 2.0 * stays * cos(turn) + stays * stays);
        }
        double want[3] = {wet * both * kept[0], wet * apart * kept[0], echo * both * kept[1]};
        for (uint32_t k = 0; k < 3; k++) {
            CHECK(fabs(sqrt(power[k]) - want[k]) < 0.005 * want[k] + 1e-5, "send way %u%u%u line %u carries %.4f, not %.4f", cut, open, same, k, sqrt(power[k]), want[k]);
            CHECK(jump[k] <= 1.2 * want[k] * 2.0 * sin(M_PI * 2000.0 / 44100.0) + 1e-5, "send way %u%u%u line %u opens by a jump of %.4f", cut, open, same, k, jump[k]);
        }
    }
    for (uint32_t k = 0; k < 2; k++) {
        snd_send_start(&to_room, 180.0f);
        snd_send_start(&to_tape, 150.0f);
        snd_send_set(&to_room, SND_TOP);
        snd_send_set(&to_tape, SND_TOP);
        double low[2] = {0};
        for (uint32_t block = 0; block < BLOCKS; block++) {
            float left[SND_BLOCK], out[3][SND_BLOCK] = {{0}};
            for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = 0.5f * snd_sine((block * SND_BLOCK + i) * 4869577u);
            snd_send_block(&to_room, &to_tape, 0.0f, 0.0f, left, left, out[0], out[1], out[2], SND_BLOCK);
            if (block > BLOCKS / 2) for (uint32_t i = 0; i < SND_BLOCK; i++) { low[0] = fmax(low[0], fabs((double)out[0][i])); low[1] = fmax(low[1], fabs((double)out[2][i])); }
        }
        CHECK(low[0] < 0.15 && low[1] < 0.2, "50 Hz of the bass goes to the room at %.3f and to the tape at %.3f", low[0], low[1]);
    }
}

static void reverb_heals(void)
{
    for (uint32_t twin = 0; twin < 2; twin++) snd_reverb_start(twin ? &whole_reverb : &reverb, room[twin]);
    reverb.asked.tail = reverb.asked.tone = NAN;
    reverb.low[2] = reverb.feed[1] = reverb.tone_target = reverb.tail = reverb.input_heard = reverb.sway = reverb.across = reverb.open = reverb.spread = reverb.size = NAN;
    snd_reverb_heal(&reverb);
    uint32_t seed = 5;
    double most = 0, loud = 0;
    uint32_t odd = 0;
    for (uint32_t at = 0; at + 16 <= SECOND; at += 16) {
        float sum[16], difference[16];
        for (uint32_t i = 0; i < 16; i++) { sum[i] = 0.3f * snd_noise(&seed); difference[i] = 0.1f * snd_noise(&seed); }
        snd_reverb_low(&reverb, sum, difference, heard_left + at, heard_right + at, 16);
        snd_reverb_low(&whole_reverb, sum, difference, other_left + at, other_right + at, 16);
        for (uint32_t i = at; i < at + 16; i++) { odd += !isfinite(heard_left[i]) || !isfinite(heard_right[i]); most = fmax(most, fabs((double)(heard_left[i] - other_left[i]))); loud = fmax(loud, fabs((double)other_left[i])); }
    }
    CHECK(loud > 0.05 && most < 0.25 * loud && !odd, "a healed reverb is %.4f away from a new one of %.4f, %u samples are no number", most, loud, odd);
}

int main(int count, char **given)
{
    if (count > 1 && !strcmp(given[1], "cost")) return 0;
    snd_sines_start();
    limiter_law();
    healed_is_like_new();
    driven_on_after_healing();
    sends_open_evenly();
    octave_law();
    pulses_law();
    sends_law();
    reverb_heals();
    return finish("laws");
}
