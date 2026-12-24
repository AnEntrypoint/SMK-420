#include <stddef.h>
#include "../../instrument/controls/lights.h"
const unsigned places[] = {
    offsetof(instrument_t, lines) + offsetof(lines_t, line),
    sizeof(line_t),
    offsetof(line_t, state),
    offsetof(line_t, kept),
    LINE_ON,
};
_Static_assert(LINE_COUNT == 96, "as many moves as the check counts");
