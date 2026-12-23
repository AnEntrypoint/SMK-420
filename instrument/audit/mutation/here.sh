#!/usr/bin/env bash
set -uo pipefail
source=${1:?usage: here.sh CHECKOUT EMULATOR WORK sound|controls|screen|judges [SHARES] [blind]}
emulator=$2
work=$3
group=$4
shares=${5:-1}
blind=${6:-}
gate=${GATE:-/data/workspace/tmp/audit-gate.sh}
export TMPDIR=$work/tmp JOBS=${JOBS:-1} EMULATOR=$work/emulator PYTHONDONTWRITEBYTECODE=1 MINUTES=240
tree=$work/tree-$group
rm -rf "$tree" && mkdir -p "$tree" "$TMPDIR" "$EMULATOR"
git -C "$source" archive HEAD instrument | tar -x -C "$tree"
git -C "$emulator" archive HEAD crates/smk37-live/src | tar -x -C "$EMULATOR"
git -C "$source" log -1 --format='%h' | tee "$tree/commit"
out=$work/found${blind:+-blind}/$group
rm -rf "$out"
for ((n = 0; n < shares; n++)); do
    "$gate" mutation python3 "$tree/instrument/audit/mutation/mutate.py" "$group" "$n/$shares" "$out" $blind || exit 2
done
python3 "$tree/instrument/audit/mutation/tell.py" "$out"
