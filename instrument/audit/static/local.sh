#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
place=/data/workspace/tmp/audit-static
kept=/data/workspace/smk37-audit-scratch/machine
run=51343717054
mkdir -p "$place"
export TMPDIR=$place CARGO_TARGET_DIR=$place/target
light() { nice -n 19 ionice -c 3 "$@"; }
case ${1:?usage: local.sh image, fetch, measure, lint or breaks} in
    image) mkdir -p "$place/build" && cp "$kept"/* "$place/build/" && light python3 "$here/image.py" "$place/build" ;;
    measure)
        [ -s "$place/build/stacks.txt" ] || { echo "image comes first"; exit 1; }
        [ -s "$place/package/package.fwsc" ] || { echo "fetch comes first"; exit 1; }
        light cargo build -j "${JOBS:-1}" --release --manifest-path "$here/measure/Cargo.toml" && light "$place/target/release/measure" "$place/package/package.fwsc" "$place/package" "$place/build/stacks.txt" ;;
    fetch)
        [ -s "$place/package/package.fwsc" ] || gh run download "$run" -R AnEntrypoint/SMK-420 -n firmware -D "$place/fetched" || exit 1
        mkdir -p "$place/package"
        [ -s "$place/package/package.fwsc" ] || find "$place/fetched" -name package.fwsc -exec cp {} "$place/package/" \;
        cp "$kept/symbols.txt" "$place/package/" ;;
    lint) light bash "$here/lint.sh" "$(cd "$here/../../.." && pwd)" "$place/lint" ;;
    breaks) light python3 "$here/breaks.py" lint "$place/breaks" copy ;;
esac
