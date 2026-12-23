#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
place=/data/workspace/tmp/audit-emulator
run=$1
firmware=$2
shift 2
mkdir -p "$place/$run"
[ -s "$place/$run/symbols.txt" ] || {
    rm -rf "$place/fetched-$run"
    gh run download "$run" -R AnEntrypoint/smk37-instrument -n firmware -D "$place/fetched-$run"
    found=$(dirname "$(find "$place/fetched-$run" -name symbols.txt)")
    cp "$found/package.fwsc" "$found/symbols.txt" "$place/$run/"
}
export CARGO_TARGET_DIR=$place/target
nice -n 19 ionice -c 3 cargo build -j 2 --release --manifest-path "$here/Cargo.toml"
for name in "$@"; do BINS=$place/target/release nice -n 19 ionice -c 3 bash "$here/run.sh" "$place/$run" "$firmware" "$name" || true; done
