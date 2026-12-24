#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sine.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    snd_sines_start();
    for (uint32_t i = 0; i < 100000u; i++) {
        uint32_t phase = i * 42949u + 77u;
        double want = 32767.0 * sin(6.283185307179586 * (double)phase / 4294967296.0);
        CHECK(fabs((double)snd_sine_near(phase) - want) < 27.0, "nearest sine at %u is %d", phase, (int)snd_sine_near(phase));
        CHECK(fabs((double)snd_sine_of(phase) - want) < 3.0, "interpolated sine at %u is %d", phase, (int)snd_sine_of(phase));
    }
    for (float note = 0.0f; note < 136.0f; note += 0.37f) {
        double want = 440.0 * pow(2.0, ((double)note - 69.0) / 12.0) / 44100.0;
        CHECK(fabs((double)snd_turns_at(note) / want - 1.0) < 2e-4, "turns at note %g", (double)note);
    }
    return failed != 0;
}
