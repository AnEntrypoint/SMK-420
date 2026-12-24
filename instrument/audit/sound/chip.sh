#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
out=${1:?usage: chip.sh <build folder> <toolchain> [commit] [blocks]}
tools=${2:?usage: chip.sh <build folder> <toolchain> [commit] [blocks]}
commit=$(git -C "$root" rev-parse "${3:-HEAD}")
blocks=${4:-3000}
work=$out/chip-${commit:0:12}
rm -rf "$work"
mkdir -p "$work/source"
git -C "$root" archive "$commit" instrument/sound | tar -x --strip-components=2 -C "$work/source"
broken() {
    cp -r "$work/source" "$work/$1"
    sed -i "$3" "$work/$1/$2"
    if cmp -s "$work/source/$2" "$work/$1/$2"; then echo "the deliberate break finds no place in $2"; exit 2; fi
}
broken ladder "$([ -f "$work/source/ladder.h" ] && echo ladder.h || echo voice.h)" 's/0\.0457764f/0.0500000f/'
broken echoes rig.h 's/0\.12f \* (x + y)/0.15f * (x + y)/;s/0\.24f \* x;/0.30f * x;/'
pages=
grep -q snd_rig_heard "$work/source/rig.h" || pages=-DFULL_RATE
grep -q "page\[2\]" "$work/source/rig.h" || pages=-DONE_PAGE

export CARGO_TARGET_DIR=${CARGO_TARGET_DIR:-$out/target}
cargo build -j "${JOBS:-1}" --release -q --manifest-path "$here/chip/Cargo.toml"
gcc -std=gnu11 -O2 -w -ffp-contract=off -DHOST $pages -I "$work/source" -o "$work/scene" "$here/scene.c"
build() {
    "$tools/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -ffp-contract=off "$2" $pages -fno-builtin -w -I "$work/$3" -c "$here/scene.c" -o "$work/$1.o"
    "$tools/pi32v2/bin/ld" -T "$here/link.ld" "$work/$1.o" -o "$work/$1.elf"
    "$tools/common/bin/objcopy" -O binary -j .text "$work/$1.elf" "$work/$1.bin"
    "$tools/common/bin/objdump" -t "$work/$1.elf" > "$work/$1.sym"
}
build O2 -O2 source
build Os -Os source
build ladder-O2 -O2 ladder
build echoes-O2 -O2 echoes

export here work blocks
compare() {
    set -e
    "$work/scene" "$2" "$blocks" "$work/$1-$2.host"
    "$CARGO_TARGET_DIR/release/chip" "$work/$1.bin" "$work/$1.sym" "$2" "$blocks" "$work/$1-$2.chip"
    python3 "$here/same.py" "$work/$1-$2.host" "$work/$1-$2.chip" > "$work/$1-$2.txt" || [ $? = 1 ]
    rm -f "$work/$1-$2.host" "$work/$1-$2.chip"
}
export -f compare
sound=("O2 0" "O2 1" "O2 2" "O2 3" "O2 4" "O2 5" "Os 0" "O2 8" "O2 9" "O2 10" "O2 11" "O2 12" "O2 13" "Os 8")
altered=("ladder-O2 0" "echoes-O2 8")
printf '%s\n' "${sound[@]}" "${altered[@]}" | xargs -P "${JOBS:-1}" -L1 bash -c 'compare "$1" "$2"' compare

echo "sound code of $commit"
status=0
for pair in "${sound[@]}"; do
    read -r level given <<< "$pair"
    if [ "$given" -ge 8 ]; then way="effects as a job of their own"; else way="effects with the mix"; fi
    echo "$level, style $((given % 8)), $way"
    cat "$work/$level-$given.txt"
    if [ "$(grep -c '^  ok ' "$work/$level-$given.txt")" != 6 ]; then status=1; fi
done
for pair in "${altered[@]}"; do
    read -r level given <<< "$pair"
    cat "$work/$level-$given.txt"
    if grep -q '^  FAIL mix' "$work/$level-$given.txt"; then echo "caught: ${level%-O2} altered on the chip"; else echo "NOT CAUGHT: ${level%-O2} altered on the chip"; status=1; fi
done
exit "$status"
