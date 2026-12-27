#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build.sh <output directory>}
mkdir -p "$out"
cd "$root"
python3 instrument/controls/reach.py
python3 instrument/controls/writers.py
python3 tests/unchecked_data_test.py
BOARD=smk37 MODEL=elite MELODEE_UNIT=smk.c ./build.sh --release ${VERSION:-2.0.0} > "$out/build.log" 2>&1 || { tail -80 "$out/build.log"; exit 1; }
grep -aE '^  ok|^stub|^app|^loader|^package|module' "$out/build.log" || true
find build -maxdepth 2 -name '*.fwsc' -exec cp {} "$out/package.fwsc" \;
find build -maxdepth 1 -name '*.elf' -exec "$JIELI_TOOLCHAIN/common/bin/objdump" -t {} \; | sort > "$out/symbols.txt" || true
sh instrument/ci/told.sh "$root" "$out/symbols.txt" || true
awk '$1 ~ /^01[cf]/ && $(NF-1) ~ /^[0-9a-f]+$/ {print $(NF-1), $(NF-2), $NF}' "$out/symbols.txt" | sort -r | head -45 | while read -r size where name; do echo "$((16#$size)) $where $name"; done | paste -sd';' || true
cp build/melodee.elf build/melodee.bin build/melodee.map "$out/"
sha256sum "$out"/package.fwsc "$out"/melodee.elf "$out"/melodee.bin
