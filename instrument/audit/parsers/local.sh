#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "$0")/../../.."
work=/data/workspace/tmp/audit-parsers
mkdir -p "$work/tmp" "$work/corpus"
export TMPDIR="$work/tmp" AUDIT_CORPUS="$work/corpus" AUDIT_JOBS=1
quiet() { nice -n 19 ionice -c 3 "$@"; }
runner=instrument/audit/parsers/run.py
case ${1:?usage: local.sh faults, model, checks, breaks or loader} in
faults) quiet gcc -std=gnu11 -g -O1 -w -fsanitize=address,undefined -fno-sanitize-recover=all -Ifirmware/hal -Ifirmware/src -o "$work/faults" instrument/audit/parsers/faults.c -lm -lpthread && quiet "$work/faults" ;;
model) quiet python3 $runner checks 60 loops_model,loops_shift ;;
somebreaks) quiet python3 $runner breaks "${3:-30}" "${2:?somebreaks needs names}" ;;
some) quiet python3 $runner checks "${3:-30}" "${2:?some needs names}" ;;
checks) quiet python3 $runner checks 60 ring_overflow,two_cores,fuzz_usb,fuzz_ota,fuzz_ble ;;
breaks) quiet python3 $runner breaks 60 loops_model,loops_shift,fuzz_usb,fuzz_ota,fuzz_ble,two_cores,ring_overflow ;;
loader)
    { cat "${3:?loader needs our package and another}"; head -c 1048576 /dev/zero | tr '\0' '\377'; } > "$work/other.fwsc"
    quiet gcc -std=gnu11 -O1 -g -ffp-contract=off -w -fsanitize=address,undefined -fno-sanitize-recover=all -DBOARD_SMK37=1 -o "$work/loader" tests/ldr_test.c -lm && ASAN_OPTIONS=detect_leaks=0 quiet "$work/loader" "$work/other.fwsc" "$2" ;;
esac
