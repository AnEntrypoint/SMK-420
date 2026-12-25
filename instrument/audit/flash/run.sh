#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
out=$1
kind=$2
linked=$out/linked
mkdir -p "$linked" "$out/loader" "$out/pictures"
cp "$root"/build/melodee.dis "$root"/build/loader/loader.dis "$root"/build/stub/stub.dis "$linked/"
for name in text data dsptables smkx; do cp "$root/build/$name.bin" "$linked/" 2>/dev/null || true; done
for part in melodee loader/loader stub/stub; do
    "$JIELI_TOOLCHAIN/common/bin/objdump" -t "$root/build/$part.elf" > "$linked/$(basename $part).sym"
done
cp "$linked/loader.sym" "$out/loader/symbols.txt"
cp "$root/build/loader/loader.bin" "$out/loader.bin"
reach=0
python3 "$here/reach.py" "$linked" > "$out/reach.txt" || reach=1
cat "$out/reach.txt"
[ -s "$out/stock-016.fwsc" ] || curl -fsSL --retry 3 -o "$out/stock-016.fwsc" https://raw.githubusercontent.com/djStrombo/SMK-dee/5f80fcefe4c58ade53e73285eda30f4cacdf9af1/web/firmware/SMK-37_Elite_016.fwsc
echo "b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6  $out/stock-016.fwsc" | sha256sum -c -
if [ "$kind" != before ]; then
    gcc -m32 -std=gnu11 -w -I"$root/instrument/controls" -o "$out/sizes" "$here/sizes.c" -lm
    "$out/sizes" > "$out/sizes.txt"
    gcc -m32 -std=gnu11 -w -I"$root/instrument/controls" -o "$out/spots" "$here/spots.c" -lm
    "$out/spots" > "$out/spots.txt"
fi
if [ "$kind" = times ]; then
    STORE_OUT="$out" python3 "$here/store.py" alone S37 | tee "$out/largest.txt"
fi
cargo build --release -q --manifest-path "$here/play/Cargo.toml"
case $kind in
    now) groups="alone,alone-download,pressed,gesture failed-starts,restarts,slow-erase,dead-chip,refused,wear,ours-leaves,signs,mapping noise,driver-application,driver-loader staging-cut install-cut data-of-others there-and-back,way-back restore stages store-left,store-cut store-cut-full,store-refused,store-old buttons" ;;
    torn) groups="install-cut store-cut" ;;
    times) groups="store-times-0 store-times-1 store-times-2" ;;
    before) groups="alone,alone-download,way-back failed-starts,slow-erase,refused" ;;
    edges) groups="driver-application" ;;
    broken) groups="driver-application,driver-loader ours-leaves" ;;
esac
[ "$kind" != torn ] || export JOBS=3
running=()
for group in $groups; do
    timeout 3300 "$here/play/target/release/audit-flash" "$out" "$out/stock-016.fwsc" "$group" > "$out/play-${group%%,*}.txt" 2>&1 &
    running+=($!)
done
ended=0
for pid in "${running[@]}"; do wait "$pid" || ended=1; done
cat "$out"/play-*.txt
case $kind in
    now) python3 "$here/judge.py" "$out" now && [ $reach = 0 ] && [ $ended = 0 ] ;;
    torn) python3 "$here/judge.py" "$out" torn ;;
    times) [ $ended = 0 ] && ! grep -E '^ +FAIL|^FAIL' "$out"/play-store-times-*.txt "$out/largest.txt" ;;
    before) python3 "$here/judge.py" "$out" before ;;
    edges) python3 "$here/judge.py" "$out" edges ;;
    broken) python3 "$here/judge.py" "$out" broken && [ $reach = 1 ] && grep '^NEW.*fm1_main' "$out/reach.txt" ;;
esac
