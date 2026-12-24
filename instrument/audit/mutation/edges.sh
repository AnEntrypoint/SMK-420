#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
package=$1
emulator=$2
cases=$3
work=$4
share=$5
mkdir -p "$work" && cp -r "$cases" "$work/cases" && cp "$here/edges.case" "$work/cases/99-edges.case" || exit 2
names=$(cat "$here/edges.txt"; sed -n 's/^case //p' "$here/edges.case")
play() {
    rm -rf "$work/copy" && mkdir -p "$work/copy" && git -C "$emulator" archive HEAD | tar -x -C "$work/copy" || exit 2
    [ -z "$1" ] || python3 "$here/edges.py" apply "$work/copy/crates/smk37-live" "$1" || exit 2
    CARGO_TARGET_DIR=$work/target cargo build --release --locked -j "$JOBS" -q -p smk37-live --manifest-path "$work/copy/Cargo.toml" || exit 2
    "$work/target/release/smk37" "$package" run $names --players "$JOBS" --cases "$work/cases" --out "$work/seen" > "$2" 2>&1
    grep ' played right, ' "$2" || { tail -5 "$2"; exit 2; }
    grep -E '^(ok|FAIL|left|\?\?\?\?)' "$2" | sed 's/ [0-9.]* s$//' | sort > "$2.told"
}
echo "PLAYED unchanged"
play '' "$work/unchanged"
grep -A6 '^FAIL' "$work/unchanged" | grep -vE '/seen/|again:'
number=0
while read -r name; do
    number=$((number + 1))
    [ $((number % 5)) = "$share" ] || continue
    echo "PLAYED $name"
    play "$name" "$work/changed" < /dev/null
    told=$(diff "$work/unchanged.told" "$work/changed.told" | grep '^>')
    echo "${told:-NO CASE TELLS THE DIFFERENCE}"
done < <(python3 "$here/edges.py" names .)
