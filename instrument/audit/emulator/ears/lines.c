#include <stddef.h>
#include "../../instrument/controls/lights.h"
const unsigned places[] = {
    offsetof(instrument_t, lines) + offsetof(lines_t, line),
    sizeof(line_t),
    offsetof(line_t, state),
    offsetof(line_t, kept),
    LINE_ON,
    offsetof(instrument_t, now) + offsetof(set_t, value),
    J_IN_SET * 2,
    J_FILTER,
    J_REVERB,
    J_DELAY,
    J_DRIVE,
    J_PHASER,
    J_CRUSH,
    J_CLOUD,
    J_NOISE,
    J_SCATTER,
    J_SHIMMER,
};
_Static_assert(LINE_COUNT == 96, "as many moves as the check counts");
