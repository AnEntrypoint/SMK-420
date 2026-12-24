#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
work=${1:?usage: turns.sh WORK COMMIT...}
shift
for given in "$@"; do
    commit=${given%!}
    git -C "$root" cat-file -e "$commit^{commit}" 2>/dev/null || git -C "$root" fetch -q --depth 1 origin "$commit"
    tree=$work/$given
    rm -rf "$tree"
    mkdir -p "$tree"
    git -C "$root" archive "$commit" instrument/sound | tar -x -C "$tree"
    voice=$tree/instrument/sound/voice.h
    sed -i 's/uint8_t halved = n == SND_BLOCK/uint8_t halved = audit_rate >= 0 ? (uint8_t)audit_rate : n == SND_BLOCK/; 0,/^#include/s//static int audit_rate = -1;\n&/' "$voice"
    grep -q 'audit_rate >= 0' "$voice"
    if [ "$given" != "$commit" ]; then
        grep -q 'float further = p->halved ? -1.0f : 0.5f;' "$voice"
        sed -i 's/float further = p->halved ? -1.0f : 0.5f;/float further = 0.0f;/' "$voice"
    fi
    for way in ${WAYS:-part rig ${CLICK:+click}}; do
        gcc -std=gnu11 -O2 -w $([ $way != rig ] || echo -DRIG) $([ $way != crowd ] || echo -DRIG -DCROWD) $([ $way != click ] || echo -DCLICK=$CLICK) -I "$tree/instrument/sound" -o "$tree/turns" "$here/turns.c" -lm
        echo "== $given $way"
        "$tree/turns" ${BLOCKS:-8000} > "$tree/$way.txt"
        echo "bend over the most anywhere near, bend over the sound's level"
        sort -rg "$tree/$way.txt" | sed -n "1,${MOST:-10}p"
        awk '{s = $3 " " $4; n[s]++; if (!(s in most) || $1 > most[s]) most[s] = $1} END {for (s in n) printf "%s %d turns at most %s; ", s, n[s], most[s]; print ""}' "$tree/$way.txt"
    done
done
