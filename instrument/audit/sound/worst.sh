#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
usage='usage: worst.sh WORK TOOLCHAIN COMMIT search SEED ROUNDS SECONDS | worst.sh WORK TOOLCHAIN COMMIT replay FILE LIMIT | worst.sh WORK TOOLCHAIN COMMIT dials STYLE | worst.sh WORK TOOLCHAIN COMMIT rise FILE SEED SETTINGS'
work=${1:?$usage} tools=${2:?$usage} commit=$(git -C "$root" rev-parse "${3:?$usage}") what=${4:?$usage}
shift 4
tree=$work/worst-${commit:0:12}
rm -rf "$tree"
mkdir -p "$tree/source"
git -C "$root" cat-file -e "$commit^{commit}" 2>/dev/null || git -C "$root" fetch -q --depth 1 origin "$commit"
git -C "$root" archive "$commit" instrument/sound | tar -x --strip-components=2 -C "$tree/source"
cp "$here/worst.c" "$tree/source/worst.c"
net=()
if grep -q "seen, \(claimed, \)\?beside" "$tree/source/rig.h"; then net=(-DNET); fi
ordered=
if grep -q "snd_jobs_early" "$tree/source/jobs.h"; then net+=(-DEARLY "-DPRESS=${PRESS:-275}"); ordered=yes; fi
if grep -q "hurried" "$tree/source/drums.h"; then net+=(-DHURRY); fi
if grep -q "shed, lost" "$tree/source/rig.h"; then net+=(-DDULLS); fi
usual=
if grep -q "float usual" "$tree/source/rig.h"; then net+=(-DUSUAL); usual=yes; fi
[ -z "${DEAF:-}" ] || net+=(-DDEAF)
gcc -std=gnu11 -O2 -w -DHOST "${net[@]}" -o "$tree/tell" "$tree/source/worst.c" -lm
"$tools/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -ffp-contract=off -O2 -fno-builtin -w "${net[@]}" -c "$tree/source/worst.c" -o "$tree/worst.o"
sed 's/ENTRY(scene_start)/ENTRY(worst_setup)/' "$here/link.ld" > "$tree/link.ld"
"$tools/pi32v2/bin/ld" -T "$tree/link.ld" "$tree/worst.o" -o "$tree/worst.elf"
"$tools/common/bin/objcopy" -O binary -j .text "$tree/worst.elf" "$tree/worst.bin"
"$tools/common/bin/objdump" -t "$tree/worst.elf" > "$tree/worst.sym"
export CARGO_TARGET_DIR=${CARGO_TARGET_DIR:-$work/target}
cargo build -j "${JOBS:-1}" --release -q --bin worst --manifest-path "$here/chip/Cargo.toml"
run() { "$CARGO_TARGET_DIR/release/worst" "$tree/worst.bin" "$tree/worst.sym" "$@"; }
echo "sound code of $commit, looked for: ${GOAL:-longest block}"
if [ "$what" != search ]; then run "$what" "$@"; exit; fi
run search "$@" | tee "$tree/said.txt" | cut -c1-400 | grep -v '^GENES' || true
sed -n '/^WORST/{n;s/^GENES //p}' "$tree/said.txt" > "$work/worst.txt"
n=0
grep '^WORST' "$tree/said.txt" | while read -r line; do
    n=$((n + 1))
    echo "$n. ${line#WORST }"
    "$tree/tell" "$(sed -n "${n}p" "$work/worst.txt")"
done
cat "$work/worst.txt"
longest=$(sed -n 's/^WORST \([0-9.]*\) us.*/\1/p' "$tree/said.txt" | head -1)
echo "again, with a limit just over the longest and one just under it"
run replay "$work/worst.txt" "$(awk "BEGIN {print $longest + 0.2}")" > "$tree/above.txt" && echo "ok   the settings played again stay under $longest + 0.2; job, when it begins and how long it takes in the block meant:" && cat "$tree/above.txt" || { cat "$tree/above.txt"; exit 1; }
if run replay "$work/worst.txt" "$(awk "BEGIN {print $longest - 0.2}")" > "$tree/below.txt"; then echo "NOT CAUGHT: the longest is over the limit"; exit 1; else echo "caught: $(grep -c FAIL "$tree/below.txt") over a limit of $longest - 0.2"; fi
if [ -n "$ordered" ]; then
    if EFFECTS=late run replay "$work/worst.txt" "$(awk "BEGIN {print $longest + 0.2}")" > "$tree/order.txt"; then echo "NOT CAUGHT: effects that wait for the word like the rest"; exit 1; else echo "caught: effects that wait for the word like the rest, $(grep -c FAIL "$tree/order.txt") over $longest + 0.2, $(head -1 "$tree/order.txt" | cut -c1-90)"; fi
fi
if [ -n "$usual" ] && [ -z "${GOAL:-}" ]; then run rise "$work/worst.txt" 7 160; fi
grep '^late:' "$tree/said.txt"
grep -q '^late: 0 of [1-9][0-9]* settings with a block over 725 us, 0 with' "$tree/said.txt" || { echo "FAIL a block comes late"; exit 1; }
echo "ok   no late block"
