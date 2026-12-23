#!/usr/bin/env bash
set -uo pipefail
root=$(cd "$(dirname "$0")/../../.." && pwd)
out=${1:?usage: run.sh <build folder> [test ...]}
shift
mkdir -p "$out"
cd "$root"
build() { gcc -std=gnu11 -O2 -w -ffp-contract=off -I firmware/src -I instrument/controls "${@:2}" -o "$out/$1" instrument/audit/sound/quality.c -lm -pthread || exit 2; }
build quality
build quality-guarded -g -fsanitize=address,bounds -fno-sanitize-recover=all
build quality-threads -g -fsanitize=thread -no-pie
play() {
    case $2 in
    healing) ASAN_OPTIONS=abort_on_error=1 UBSAN_OPTIONS=abort_on_error=1 "$1/quality-guarded" healing 2> "$1/healing.err" ;;
    cores) for try in {1..20}; do $STILL "$1/quality-threads" cores 2> "$1/cores.err"; grep -q "FATAL: ThreadSanitizer" "$1/cores.err" || break; done ;;
    *) "$1/quality" "$2" ;;
    esac > "$1/$2.txt"
    grep -q '^  ok ' "$1/$2.txt" && ! grep -q '^  FAIL' "$1/$2.txt"
}
export -f play
STILL="setarch $(uname -m) -R"
$STILL true 2>/dev/null || STILL=
export STILL
names=(${@:-healing cores apart hiss whole paces offset clicks numbers tiny folded tuned})
status=0
printf '%s\n' "${names[@]}" | xargs -P "${JOBS:-1}" -I{} bash -c 'play "$1" "$2"' play "$out" {} || status=1
for name in "${names[@]}"; do cat "$out/$name.txt"; done
for name in healing cores; do if [ -e "$out/$name.txt" ] && { grep -q '^  FAIL' "$out/$name.txt" || ! grep -q '^  ok ' "$out/$name.txt"; }; then grep -E 'ERROR|FATAL|runtime error|WARNING|SUMMARY' "$out/$name.err" | sort | uniq -c | sort -rn | head -20; fi; done
sed -n '/^#define PADLED_N/,/^#endif/p' firmware/src/lcd.c | sed '$d' > "$out/pads_of_lcd.h"
gcc -std=gnu11 -O1 -w -fsanitize=address,undefined -I "$out" -o "$out/pads" instrument/audit/sound/pads.c || exit 2
"$out/pads" || status=1
mkdir -p "$out/loose"
sed 's/48u/255u/g' "$out/pads_of_lcd.h" > "$out/loose/pads_of_lcd.h"
gcc -std=gnu11 -O1 -w -I "$out/loose" -o "$out/pads-loose" instrument/audit/sound/pads.c || exit 2
if "$out/pads-loose" > "$out/pads-loose.txt"; then echo "NOT CAUGHT: pads without a limit"; status=1; else echo "caught: pads without a limit"; fi
TMPDIR=$out python3 instrument/audit/sound/breaks.py || status=1
exit $status
