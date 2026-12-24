#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source=$1
emulator=$2
work=$3
result=0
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
mkdir "$work/edges" && cp "$here/../../cases/"* "$work/edges/" && cp "$here/edges.case" "$work/edges/99-edges.case" || exit 2
KNOWN=$work/known "$work/target/release/smk37" "$work/right/package.fwsc" run $(sed -n 's/^case //p' "$here/edges.case") --players "$JOBS" --cases "$work/edges" --out "$work/seen" > "$work/edges.said" 2>&1
grep -E '^(ok|FAIL|left|\?\?\?\?)|^ +[0-9]+ ms|no named place' "$work/edges.said" | sed 's/^/EDGES: /'
for name in edge-places-let-extra-pass edge-counted-tells-extra edge-key-never-heard; do grep -q "^FAIL $name " "$work/edges.said" || { echo "EDGES: $name must be wrong and is not"; result=1; }; done
grep -q 'has drum L1 at 0 1000: .*in no named place' "$work/edges.said" || { echo 'EDGES: extra strikes of a drum are not told'; result=1; }
python3 "$here/mute.py" compare "$work" "$here/../../cases" || result=1
exit $result
