#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -u
work=${1:?usage: test.sh WORK}
cd "$(dirname "$0")" && mkdir -p "$work/waves"
one() {
    name=${1%_test.c}
    gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=all -o "$work/$name" "$1" -lm -pthread &&
        mkdir -p "$work/waves/$name" && timeout 1500 "$work/$name" "$work/waves/$name" > "$work/$name.txt" 2>&1
    echo $? > "$work/$name.status"
}
export -f one; export work
printf '%s\n' *_test.c | xargs -P "$(nproc)" -I{} bash -c 'one {}'
status=0
for test in *_test.c; do
    name=${test%_test.c}
    grep -E 'FAIL|crowded|spring|runtime error|ERROR' "$work/$name.txt" | head -20
    tail -1 "$work/$name.txt"
    [ "$(cat "$work/$name.status")" = 0 ] || { echo "$name: exit $(cat "$work/$name.status")"; status=1; }
done
exit $status
