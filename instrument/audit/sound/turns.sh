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
    gcc -std=gnu11 -O2 -w -I "$tree/instrument/sound" -o "$tree/turns" "$here/turns.c" -lm
    echo "== $given"
    "$tree/turns" ${BLOCKS:-8000} > "$tree/said.txt"
    echo "over the sound's level: sharp part of the first 3 ms, that over the ms 10 to 32 after, all of the first 2 ms"
    awk '$2 > 6 && $NF > 0' "$tree/said.txt" | sort -rn | head -${MOST:-14}
    echo "where a note begins:"
    awk '$2 > 6 && $NF == 0' "$tree/said.txt" | sort -rn | head -3
    echo "clicks over -60 dB by sound, note beginnings left out:"
    awk '$NF > 0 && $1 > -60 && $2 > 6 {n[$4 " " $5]++; if (!($4 " " $5 in most) || $1 > most[$4 " " $5]) most[$4 " " $5] = $1} END {for (s in n) print "  " s, n[s], most[s] " dB"}' "$tree/said.txt" | sort
done
