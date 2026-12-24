#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source=$1
emulator=$2
work=$3
mkdir -p "$work/copy" "$work/known"
git -C "$emulator" archive HEAD | tar -x -C "$work/copy" && python3 "$here/mute.py" player "$work/copy" || exit 2
CARGO_TARGET_DIR=$work/target cargo build --release --locked -j "$JOBS" -q -p smk37-live --manifest-path "$work/copy/Cargo.toml" || exit 2
names=$(python3 "$here/mute.py" names "$here/../../cases")
for mute in right kick bass; do
    rm -rf "$work/tree" && mkdir -p "$work/tree" && git -C "$source" archive HEAD | tar -x -C "$work/tree" && python3 "$here/mute.py" apply "$work/tree" "$mute" || exit 2
    bash "$work/tree/instrument/ci/build.sh" "$work/$mute" > "$work/$mute.built" 2>&1 || { tail -30 "$work/$mute.built"; exit 2; }
    sha256sum "$work/$mute/package.fwsc" | cut -c1-16
    KNOWN=$work/known "$work/target/release/smk37" "$work/$mute/package.fwsc" run $names --players "$JOBS" --cases "$here/../../cases" --out "$work/seen" > "$work/$mute.said" 2>&1
    grep ' played right, ' "$work/$mute.said" || { tail -5 "$work/$mute.said"; exit 2; }
    ls -l "$work/known" | tail -n +2 | awk '{print "learnt", $5, $NF}'
done
python3 "$here/mute.py" compare "$work" "$here/../../cases"
