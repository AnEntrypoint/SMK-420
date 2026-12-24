#!/usr/bin/env bash
set -euo pipefail
tree=$1
out=$2
here=$(cd "$(dirname "$0")" && pwd)
cp "$here/places.c" "$tree/firmware/src/audit_places.c"
"$JIELI_TOOLCHAIN/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -Os -fno-builtin -Wno-unused-function -I"$tree/firmware/hal" -I"$tree/firmware/src" -I"$tree/build/gen" -S -emit-llvm "$tree/firmware/src/audit_places.c" -o "$out/places.ll"
names=(loops state soundings sounding sounding_size kick sounds loud velocity level duck healed)
values=($(grep '^@places' "$out/places.ll" | sed 's/.*x i32\] \[//; s/\].*//; s/i32//g; s/,/ /g'))
[ "${#values[@]}" = "${#names[@]}" ] || { grep '^@places' "$out/places.ll"; exit 1; }
for i in "${!names[@]}"; do echo "${names[$i]} ${values[$i]}"; done | tee "$out/places.txt"
