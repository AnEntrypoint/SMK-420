#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
place=/data/workspace/tmp/audit-emulator
run=$1
firmware=$2
shift 2
mkdir -p "$place/$run"
given=/data/workspace/tmp/audit-package/$run
[ ! -d "$given" ] || cp "$given/package.fwsc" "$given/symbols.txt" "$place/$run/"
[ -s "$place/$run/symbols.txt" ] || {
    rm -rf "$place/fetched-$run"
    gh run download "$run" -R AnEntrypoint/smk37-instrument -n firmware -D "$place/fetched-$run"
    found=$(dirname "$(find "$place/fetched-$run" -name symbols.txt)")
    cp "$found/package.fwsc" "$found/symbols.txt" "$place/$run/"
}
export CARGO_TARGET_DIR=$place/target
gate=(/data/workspace/tmp/audit-gate.sh emulator)
"${gate[@]}" cargo build -j 6 --release --manifest-path "$here/Cargo.toml"
for name in "$@"; do BINS=$place/target/release "${gate[@]}" bash "$here/run.sh" "$place/$run" "$firmware" "$name" || true; done
