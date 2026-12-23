#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
given=$1
work=$2
out=$(dirname "$(find "$given" -name package.fwsc | head -1)")
mkdir -p "$work"
grep -c ' shown$' "$out/symbols.txt" || true
python3 "$here/dead.py"
cargo build --release -q --manifest-path "$here/../../emu/Cargo.toml" --bin cases || exit 2
runner=$here/../../emu/target/release/cases
if [ "$DEAD" = alive ] && [ "${SHARE%%/*}" = 0 ]; then
    mkdir -p "$work/empty" && : > "$work/empty/symbols.txt"
    env -u CASES -u SHARE "$runner" "$out/package.fwsc" "$work" "$work/empty"; echo "GATE without the contract: exit $?"
    env -u CASES -u SHARE "$runner" "$out/package.fwsc" "$work" "$out" | tail -2; echo "GATE with no ready.txt: exit ${PIPESTATUS[0]}"
fi
CASES=all "$runner" "$out/package.fwsc" "$work" "$out" > "$work/said.txt" 2>&1
echo "GATE all cases, $DEAD: exit $?"
tail -2 "$work/said.txt"
grep '^  ok  ' "$work/said.txt" | sed "s/^  ok  /PASSES ON $DEAD KEYBOARD:/"
grep -A3 '^  FAIL' "$work/said.txt" | head -60
if [ "$DEAD" != alive ] && grep -q '^  ok  ' "$work/said.txt"; then exit 1; fi
grep -q ' played right; ' "$work/said.txt"
