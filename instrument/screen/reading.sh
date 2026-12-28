#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$1
seconds=$2
seeds=$3
breaks=$4
flags=(-std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-function -Wno-sign-compare)
place=$(mktemp -d)
failed=0
mkdir -p "$out"
gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -o "$place/checked" "$here/read_test.c" -lm || exit 1
gcc -std=gnu11 -O2 -w -o "$place/quick" "$here/read_test.c" -lm || exit 1
for test in view values draw level screen words stage player far; do
    gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -pthread -o "$place/$test" "$here/${test}_test.c" -lm || { failed=1; echo "${test}_test does not build"; continue; }
    mkdir -p "$place/pictures-$test"
    case $test in words) given=("$here/../cases/map.tsv" "$place/pictures-words");; far) given=("$here/messages.txt" "$place/pictures-far");; *) given=("$place/pictures-$test");; esac
    "$place/$test" "${given[@]}" > "$out/$test.txt" 2>&1 || { failed=1; echo "${test}_test is wrong"; }
    grep -v ^size "$out/$test.txt" | tail -14
done
time "$place/checked" "$out" > "$out/checked.txt" 2>&1 || { failed=1; echo 'the checked run is wrong'; }
tail -30 "$out/checked.txt"
run_one() { mkdir -p "$place/$1"; "$place/quick" "$place/$1" "$1" "$seconds" > "$out/seed-$1.txt" 2>&1 || echo "seed $1 is wrong"; }
export -f run_one
export place out seconds
time seq 2 "$((seeds + 1))" | xargs -P "$(nproc)" -I{} bash -c 'run_one {}' | tee "$out/wrong.txt"
[ -s "$out/wrong.txt" ] && failed=1
if gcc -m32 "${flags[@]}" -o "$out/glass_read" "$here/glass_read.c" -lm; then "$out/glass_read" --sizes; gcc -m32 -malign-double "${flags[@]}" -o "$place/wide" "$here/glass_read.c" -lm && "$place/wide" --sizes; else echo 'glass_read does not build'; failed=1; fi
if [ -n "$breaks" ]; then python3 "$here/../controls/breaks.py" "$here" 0/1 2>&1 | tee "$out/breaks.txt"; [ "${PIPESTATUS[0]}" = 0 ] || failed=1; fi
exit $failed

