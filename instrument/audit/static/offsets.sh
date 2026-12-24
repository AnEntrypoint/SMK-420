#!/bin/sh
set -eu
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
cat > "$work/told.c" <<'END'
#include "instrument/controls/lights.h"
#define offsetof(t, m) __builtin_offsetof(t, m)
char told_lines[1 + offsetof(instrument_t, lines.line)];
char told_line[1 + sizeof(line_t)];
char told_state[1 + offsetof(line_t, state)];
char told_kept[1 + offsetof(line_t, kept)];
char told_loops[1 + offsetof(instrument_t, loops.loop)];
char told_loop[1 + sizeof(loop_t)];
char told_playing[1 + offsetof(loop_t, state)];
char told_key[1 + offsetof(line_t, key)];
char told_slide[1 + offsetof(line_t, slide)];
char told_own_from[1 + KEY_LOOPS];
char told_own_room[1 + OWN_ROOM];
char told_stopped[1 + offsetof(instrument_t, loops.stopped)];
END
"$JIELI_TOOLCHAIN/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -Os -fno-builtin -fno-common -w -DINSTRUMENT_ON_KEYBOARD -I"$1" -I"$1/firmware/hal" -I"$1/firmware/src" -c "$work/told.c" -o "$work/told.o"
"$JIELI_TOOLCHAIN/common/bin/objdump" -t "$work/told.o" | awk '$NF ~ /^told_[a-z_]+$/ { print $(NF-1), substr($NF, 6) }' | while read -r size name; do echo "$name $((0x$size - 1))"; done
