#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
package=$1
emulator=$2
work=$3
share=$4
shift 4
cases=$here/../../cases
tool=${TOOL:-$work/target/release/smk37}
if [ -z "${TOOL:-}" ]; then
    rm -rf "$work/copy" && mkdir -p "$work/copy" || exit 2
    git -C "$emulator" archive HEAD | tar -x -C "$work/copy" || exit 2
    python3 "$here/dead.py" "$work/copy" || exit 2
    CARGO_TARGET_DIR=$work/target cargo build --release --locked -j "${JOBS:-1}" -q -p smk37-live --manifest-path "$work/copy/Cargo.toml" || exit 2
fi
result=0
for dead in "$@"; do
    said=$work/$dead.txt
    DEAD=$dead "$tool" "$package" run ${CASES:-all} --players "${JOBS:-1}" --share "$share" --cases "$cases" --out "$work/$dead" > "$said" 2>&1
    echo "GATE run ${CASES:-all}, $dead: exit $?"
    if ! grep ' played right, ' "$said"; then tail -5 "$said"; result=2; continue; fi
    passes=$(sed -n 's/^ok *\([^ ]*\).*/\1/p' "$said" | sort -u)
    [ "$dead" != stale ] || passes=$(for name in $passes; do awk -v name="$name" '$1 == "case" {here = $2 == name} here && /^(screen|knob|dial) / {print name; exit}' "$cases"/*.case; done)
    [ -z "$passes" ] || printf "PASSES ON $dead KEYBOARD: %s\n" $passes
    [ "$dead" != alive ] || CASES=$passes
    [ "$dead" = alive ] || [ -z "$passes" ] || result=1
done
exit $result
