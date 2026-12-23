#!/usr/bin/env bash
set -uo pipefail
root=$(cd "$(dirname "$0")/../../.." && pwd)
out=${1:?usage: run.sh <build folder> [test ...]}
shift
mkdir -p "$out"
cd "$root"
gcc -std=gnu11 -O2 -w -ffp-contract=off -I firmware/src -I instrument/controls -o "$out/quality" instrument/audit/sound/quality.c -lm || exit 2
sed -n '/^#define PADLED_N/,/^#endif/p' firmware/src/lcd.c | sed '$d' > "$out/pads_of_lcd.h"
gcc -std=gnu11 -O1 -w -fsanitize=address,undefined -I "$out" -o "$out/pads" instrument/audit/sound/pads.c || exit 2
status=0
for name in ${@:-healing whole paces offset clicks numbers tiny folded tuned}; do "$out/quality" "$name" || status=1; done
"$out/pads" || status=1
TMPDIR=$out python3 instrument/audit/sound/breaks.py || status=1
exit $status
