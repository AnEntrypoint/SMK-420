#!/usr/bin/env bash
set -uo pipefail
out=$1
planted=$2
shift 2
bins=${BINS:-$(cd "$(dirname "$0")" && pwd)/target/release}
mkdir -p "$out/audit"
for name in "$@"; do
    { code=0
      if [ "$name" = watched ]; then timeout 3000 "$bins/watched" "$out/package.fwsc" "$out" "${MS:-8000}" $planted > "$out/audit/$name.txt" 2>&1 || code=$?
      else timeout 18600 "$bins/faults" "$out/package.fwsc" "$out" "$name" > "$out/audit/$name.txt" 2>&1 || code=$?; fi
      echo "$code" > "$out/audit/$name.status"; } &
done
wait
status=0
for name in "$@"; do
    echo "== $name: exit $(cat "$out/audit/$name.status")"
    cut -c1-6000 "$out/audit/$name.txt"
    [ "$(cat "$out/audit/$name.status")" = 0 ] || status=1
done
if [ "$planted" = planted ]; then
    grep -q "FAIL memory filled" "$out/audit/memory.txt" || { echo "the planted leftover was not seen"; exit 1; }
    [ "$(cat "$out/audit/watched.status")" = 0 ] || exit 1
    exit 0
fi
if [ "$planted" != ours ] && [ "$planted" != newest ]; then
    for name in "$@"; do
        case $name in
            store) seen='FAIL the sound interrupt stops during STORE: STORE was over before the sound came back';;
            given_up) seen='FAIL the block of a lost core';;
            flicker) seen='FAIL switched off and on'; ! grep -q 'FAIL .*the screen says' "$out/audit/$name.txt" || { echo "the words on the screen are wrong"; exit 1; };;
            hangs) seen='FAIL .*the watchdog restarts the keyboard';;
            unpaid) seen='FAIL cable out';;
            *) seen=FAIL;;
        esac
        grep -q "$seen" "$out/audit/$name.txt" || { echo "$name does not see the old fault"; exit 1; }
    done
    exit 0
fi
exit $status
