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
mkdir -p "$work/source" "$work/altered"
git -C "$root" archive "$commit" instrument/sound | tar -x --strip-components=2 -C "$work/source"
cp -r "$work/source/." "$work/altered"
sed -i 's/0\.0457764f/0.0500000f/' "$work/altered/voice.h"
if cmp -s "$work/source/voice.h" "$work/altered/voice.h"; then echo "the deliberate break finds no place in voice.h"; exit 2; fi

export CARGO_TARGET_DIR=$out/target
cargo build -j 6 --release -q --manifest-path "$here/chip/Cargo.toml"
gcc -std=gnu11 -O2 -w -ffp-contract=off -DHOST -I "$work/source" -o "$work/scene" "$here/scene.c"
build() {
    "$tools/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -ffp-contract=off "$2" -fno-builtin -w -I "$3" -c "$here/scene.c" -o "$work/$1.o"
    "$tools/pi32v2/bin/ld" -T "$here/link.ld" "$work/$1.o" -o "$work/$1.elf"
    "$tools/common/bin/objcopy" -O binary -j .text "$work/$1.elf" "$work/$1.bin"
    "$tools/common/bin/objdump" -t "$work/$1.elf" > "$work/$1.sym"
}
build O2 -O2 "$work/source"
build Os -Os "$work/source"
build altered -O2 "$work/altered"

play() {
    "$work/scene" "$2" "$blocks" "$work/$1-$2.host"
    "$CARGO_TARGET_DIR/release/chip" "$work/$1.bin" "$work/$1.sym" "$2" "$blocks" "$work/$1-$2.chip"
}
judge() { python3 "$here/same.py" "$work/$1-$2.host" "$work/$1-$2.chip"; }

echo "sound code of $commit"
status=0
for pair in "O2 0" "Os 0" "O2 1" "O2 2" "O2 3" "O2 4" "O2 5"; do
    read -r level style <<< "$pair"
    echo "$level, style $style"
    play "$level" "$style"
    judge "$level" "$style" || status=1
done
play altered 0
said=0
judge altered 0 > "$work/altered.txt" || said=$?
cat "$work/altered.txt"
if [ "$said" = 1 ] && grep -q '^  FAIL' "$work/altered.txt"; then echo "caught: another ladder on the chip"; else echo "NOT CAUGHT: another ladder on the chip"; status=1; fi
exit "$status"
