#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
before=${1:?usage: null.sh BEFORE AFTER WORK}
after=${2:?usage: null.sh BEFORE AFTER WORK}
work=${3:?usage: null.sh BEFORE AFTER WORK}
export PYTHONPATH=$here
mkdir -p "$work"
for commit in "$before" "$after"; do
    given=${commit%=}
    git -C "$root" cat-file -e "$given^{commit}" 2>/dev/null || git -C "$root" fetch -q --depth 1 origin "$given"
    mkdir -p "$work/$commit"
    git -C "$root" archive "$given" instrument/sound | tar -x -C "$work/$commit"
    if [ "$given" != "$commit" ]; then python3 -c 'import pathlib, sys; from nearer import FULL, UNSEEN, put; put(pathlib.Path(sys.argv[1]), FULL); print(UNSEEN)' "$work/$commit/instrument/sound"; fi
done
own=$work/$after/instrument/sound
ways=null
if grep -q 'if (t != SND_BASS) snd_rig_set' "$own/null.c"; then ways="null bass"; else echo "null.c filters the bass itself"; fi
sed 's/if (t != SND_BASS) snd_rig_set/snd_rig_set/' "$own/null.c" > "$work/bass.c"
for way in $ways; do
    text=$own/null.c
    [ $way = null ] || text=$work/bass.c
    for commit in "$before" "$after"; do
        gcc -std=gnu11 -O2 -w -ffp-contract=off -I "$work/$commit/instrument/sound" -o "$work/play" -x c - -lm < "$text"
        rm -rf "$work/$way-$commit"
        mkdir -p "$work/$way-$commit"
        "$work/play" "$work/$way-$commit"
        [ $way = null ] || find "$work/$way-$commit" -name '*.f32' ! -name 'all-1-*' -delete
    done
    echo "== $way"
    python3 "$own/null.py" "$work/$way-$before" "$work/$way-$after" > "$work/$way.txt" || true
    grep 'OVER\|failures\|FAIL' "$work/$way.txt" || true
    grep 'all-1' "$work/$way.txt" || true
    rm -rf "$work/$way-$before" "$work/$way-$after"
done
echo "== every band within 50 dB by 1 dB, level by 0.3 dB, as null.py judged first"
python3 - "$work/null.txt" <<'END'
import re
import sys

for line in open(sys.argv[1]):
    found = re.match(r'null (\S+)\s+left\s+(\S+) dB, late \d+, level (\S+), bands (.*), first', line)
    if found and (abs(float(found[3])) > 0.3 or max(abs(float(x)) for x in found[4].split()) > 1):
        print(' ', found[1], 'left', found[2], 'level', found[3], 'bands', found[4])
END
