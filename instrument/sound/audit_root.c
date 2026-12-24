#include <math.h>
#include <stdio.h>
#include <string.h>
#include "root.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    for (float x = 1e-9f; x < 1e6f; x *= 1.093f) CHECK(fabs((double)snd_root(x) / sqrt((double)x) - 1.0) < 1e-3, "root of %g is %g", (double)x, (double)snd_root(x));
    CHECK(snd_root(0.0f) == 0.0f && snd_root(-4.0f) == 0.0f, "root of nothing or less");
    return failed != 0;
}
