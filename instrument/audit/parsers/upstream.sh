#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "$0")/../../.."
package=${1:?usage: upstream.sh <our package> <another smk package>}
other=${2:?}
out=$(mktemp -d)
failed=0
cc="clang -O1 -g -ffp-contract=off -w -fsanitize=address,undefined -fno-sanitize-recover=all -fno-sanitize=pointer-overflow"
export ASAN_OPTIONS=detect_leaks=0
generated="-Ibuild/gen -Ifirmware/src"
one() {
    local name=$1 source=$2 log="$out/$1.log"
    shift 2
    local flags=() args=()
    while [ $# -gt 0 ] && [ "$1" != -- ]; do flags+=("$1"); shift; done
    [ $# -gt 0 ] && shift
    args=("$@")
    if ! $cc "${flags[@]}" -o "$out/$name" "tests/$source.c" -lm > "$log" 2>&1; then echo "NO BUILD $name: $(grep -m1 error: "$log")"; failed=1; return; fi
    if timeout 300 "$out/$name" "${args[@]}" > "$log" 2>&1; then echo "green    $name"; else echo "RED      $name"; grep -E 'FAIL|rror|SUMMARY|  #[0-4] ' "$log" | head -14; grep -v '^ ' "$log" | tail -4; failed=1; fi
}
one smk_flash smk_flash_test -DBOARD_SMK37=1 -Ifirmware/hal
one smk_keys smk_keys_test
one smk_jack smk_midi_out_test
one flash_id flash_id_test $generated
one libc libc_word_test -O2 -fno-builtin
one worker audio_worker_test
one core_fallback core1_fallback_test
one core_stop core1_stop_test
one power power_test
one boot_stub boot_stub_test -O2 -DBOARD_SMK37=1
one usb_audio usb_audio_test
one usb_driver usb_audio_driver_test
one midi_timing midi_timing_test $generated
one update ota_test -DBOARD_SMK37=1 -DT_MODEL=1 -- "$package"
{ cat "$other"; head -c 1048576 /dev/zero | tr '\0' '\377'; } > "$out/other.fwsc"
one loader ldr_test -DBOARD_SMK37=1 -- "$out/other.fwsc" "$package"
CC=gcc BLE_TREES=classic python3 tests/ble_tests.py > "$out/ble" 2>&1 || failed=1
grep -E 'passed|FAILED|rror' "$out/ble" | head -60
exit $failed
