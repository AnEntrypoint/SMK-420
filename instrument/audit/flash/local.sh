#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
place=/data/workspace/tmp/audit-flash
out=$1
shift
export CARGO_TARGET_DIR=$place/target TMPDIR=$place/tmp
mkdir -p "$TMPDIR" "$out/pictures"
if [ "$1" = prove ]; then exec nice -n 19 ionice -c 3 python3 "$here/prove.py"; fi
[ -s "$out/stock-016.fwsc" ] || cp /data/workspace/tmp/smk37-against/stock-016.fwsc "$out/"
echo "b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6  $out/stock-016.fwsc" | sha256sum -c -
nice -n 19 ionice -c 3 cargo build -j 2 --release --manifest-path "$here/play/Cargo.toml"
for part in "$@"; do
    nice -n 19 ionice -c 3 timeout 2400 "$CARGO_TARGET_DIR/release/audit-flash" "$out" "$out/stock-016.fwsc" "$part" 2>&1 | tee "$out/play-$part.txt"
done
