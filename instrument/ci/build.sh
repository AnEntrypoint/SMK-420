#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?usage: build.sh <output directory>}
mkdir -p "$out"
cd "$root"
BOARD=smk37 MODEL=elite ./build.sh --release ${VERSION:-2.0.0} > "$out/build.log" 2>&1 || { tail -80 "$out/build.log"; exit 1; }
grep -aE '^  ok|^stub|^app|^loader|^package|module' "$out/build.log" || true
find build -maxdepth 2 -name '*.fwsc' -exec cp {} "$out/package.fwsc" \;
find build -maxdepth 2 -name '*mods.bin' -exec cp {} "$out/modules.bin" \;
find build -maxdepth 1 -name '*.elf' -exec "$JIELI_TOOLCHAIN/common/bin/objdump" -t {} \; | sort > "$out/symbols.txt" || true
sha256sum "$out"/*.fwsc "$out"/*.bin
