#include <math.h>
#include <stdio.h>
#include <string.h>
#include "punch.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static snd_pulse_t pulse;
static float left[4096], right[4096];

static void ones(void)
{
    for (uint32_t i = 0; i < 4096; i++) left[i] = right[i] = 1.0f;
}

static void one_dial_two_sides(void)
{
    snd_pulse_start(&pulse);
    snd_pulse_set(&pulse, SND_MIDDLE);
    CHECK(pulse.gate == 0.0f && pulse.pump == 0.0f, "the middle does something");
    snd_pulse_set(&pulse, 0);
    CHECK(fabsf(pulse.gate - 1.0f) < 1e-5f && pulse.pump == 0.0f, "back is not all gate: %g %g", (double)pulse.gate, (double)pulse.pump);
    snd_pulse_set(&pulse, SND_TOP);
    CHECK(fabsf(pulse.pump - 1.0f) < 1e-5f && pulse.gate == 0.0f, "forward is not all pump: %g %g", (double)pulse.gate, (double)pulse.pump);
}

static void the_gate_keeps_its_note_values(void)
{
    static const float beats[SND_PULSES] = {4.0f, 2.0f, 4.0f / 3.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};
    for (uint32_t p = 0; p < SND_PULSES; p++) for (uint32_t turn = 0; turn < 8; turn++) {
        snd_pulse_start(&pulse);
        snd_pulse_set(&pulse, 0);
        pulse.pulse = (uint8_t)p;
        ones();
        snd_pulse_gate(&pulse, beats[p] * ((float)turn + 0.25f), left, right, 1024);
        CHECK(left[1023] == 1.0f && right[1023] == 1.0f, "pulse %u closes in the first half of turn %u", p, turn);
        snd_pulse_gate(&pulse, beats[p] * ((float)turn + 0.75f), left, right, 1024);
        CHECK(left[1023] < 0.01f && right[1023] < 0.01f, "pulse %u stays open in the second half of turn %u", p, turn);
    }
    for (uint32_t m = 0; m < SND_MODS; m++) CHECK(SND_MOD_BEATS[m] == 32.0f / (float)(1u << m), "sweep length %u is %g beats", m, (double)SND_MOD_BEATS[m]);
}

static void opening_again_never_overshoots(void)
{
    snd_pulse_start(&pulse);
    snd_pulse_set(&pulse, 0);
    ones();
    snd_pulse_gate(&pulse, 0.75f, left, right, 1024);
    ones();
    snd_pulse_gate(&pulse, 0.25f, left, right, 4096);
    float most = 0.0f;
    for (uint32_t i = 0; i < 4096; i++) most = left[i] > most ? left[i] : most;
    CHECK(most <= 1.0f && left[4095] > 0.99f, "gate reopens to %g", (double)most);
}

static void the_octave_is_one_up_and_steady(void)
{
    static snd_octave_t octave;
    static float in[32768], up[32768];
    memset(&octave, 0, sizeof octave);
    for (uint32_t i = 0; i < 32768; i++) in[i] = 0.8f * sinf(6.2831853f * 5.0f / 1024.0f * (float)i);
    for (uint32_t at = 0; at < 32768; at += 32) snd_octave_block(&octave, in + at, in + at, up + at, 32);
    float least = 100.0f, most = 0.0f;
    uint32_t crossings = 0;
    for (uint32_t at = 8192; at + 128 <= 32768; at += 128) {
        float peak = 0.0f;
        for (uint32_t i = at; i < at + 128; i++) peak = fabsf(up[i]) > peak ? fabsf(up[i]) : peak;
        least = peak < least ? peak : least;
        most = peak > most ? peak : most;
    }
    for (uint32_t i = 8192; i < 8192 + 20480; i++) if (up[i] < 0.0f && up[i + 1] >= 0.0f) crossings++;
    CHECK(most > 0.3f && most < 0.9f, "octave level %g", (double)most);
    CHECK(least > 0.9f * most, "octave level wavers from %g to %g", (double)least, (double)most);
    CHECK(crossings >= 198 && crossings <= 202, "octave has %u cycles where 200 belong", crossings);
}

int main(void)
{
    one_dial_two_sides();
    the_gate_keeps_its_note_values();
    opening_again_never_overshoots();
    the_octave_is_one_up_and_steady();
    return failed != 0;
}
