#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "$0")/../../.."
package=${1:?usage: upstream.sh <our package> <another smk package>}
other=${2:?}
out=$(mktemp -d)
failed=0
cc="clang -O1 -g -ffp-contract=off -w -fsanitize=address,undefined -fno-sanitize-recover=all -fno-sanitize=pointer-overflow"
export ASAN_OPTIONS=detect_leaks=0
wanted() { [ -z "${ONLY:-}" ] || [ "$ONLY" = "$1" ]; }
like_ours() {
    [ "$1" = loader ] && grep -q 'LOADER TEST FAILED' "$2" && ! grep -qE 'Sanitizer|runtime error' "$2" || return 1
    [ "$(grep -E ' FAIL$' "$2" | sed 's/ *FAIL$//' | sort)" = "$(sort instrument/audit/parsers/not_carried.txt)" ]
}
one() {
    local name=$1 source=tests/$2.c log="$out/$1.log"
    [ -f "$source" ] || source=$2
    shift 2
    wanted "$name" || return 0
    local flags=() args=()
    while [ $# -gt 0 ] && [ "$1" != -- ]; do flags+=("$1"); shift; done
    [ $# -gt 0 ] && shift
    args=("$@")
    if ! $cc "${flags[@]}" -o "$out/$name" "$source" -lm > "$log" 2>&1; then echo "NO BUILD $name: $(grep -m1 error: "$log")"; failed=1; return; fi
    local code=0
    timeout 300 "$out/$name" "${args[@]}" > "$log" 2>&1 || code=$?
    if [ ! -s "$log" ]; then echo "SAID NOTHING $name"; failed=1; elif [ $code = 0 ] || like_ours "$name" "$log"; then echo "green    $name: $(tail -1 "$log")"; else echo "RED      $name"; grep -E 'FAIL|rror|SUMMARY|  #[0-4] ' "$log" | head -14; grep -v '^ ' "$log" | tail -4; failed=1; fi
}
one flash_map instrument/audit/parsers/flash_map.c -DBOARD_SMK37=1 -Ifirmware/hal
one smk_keys smk_keys_test
one smk_jack smk_midi_out_test
one libc libc_word_test -O2 -fno-builtin
one worker audio_worker_test
one core_stop core1_stop_test
one power power_test
read -r elite _ < firmware/stub/stub_smk37-elite.lock
[ "$(grep -c 'CHECK(STUB_VERSION == [0-9]*, "' tests/boot_stub_test.c)" = 1 ] || { echo 'the stub test no longer asks for its version in one place'; failed=1; }
sed "s/CHECK(STUB_VERSION == [0-9]*, \"/CHECK(STUB_VERSION == $elite, \"the Elite's lock says $elite; /" tests/boot_stub_test.c > tests/gen_boot_stub_test.c
one boot_stub gen_boot_stub_test -O2 -DBOARD_SMK37=1 '-DSMK_MODEL="SMK-37 Elite"'
one usb_audio usb_audio_test
one usb_driver usb_audio_driver_test
one usb_midi usb_midi_in_test
if [ "$package" = - ]; then echo "NOT RUN  update, loader: no package here"; else
one update ota_test -DBOARD_SMK37=1 -DT_MODEL=1 -- "$package"
{ cat "$other"; head -c 1048576 /dev/zero | tr '\0' '\377'; } > "$out/other.fwsc"
one loader ldr_test -DBOARD_SMK37=1 -- "$out/other.fwsc" "$package"
fi
wanted ble || exit $failed
CC=gcc BLE_TREES=classic python3 instrument/audit/parsers/ble_timed.py > "$out/ble" 2>&1 || failed=1
grep -E 'passed|FAILED|rror|iterative replay|^OK|^Ran ' "$out/ble" | head -80
many=$(python3 -c 'import sys; sys.path.insert(0, "tests"); import ble_tests; print(len(ble_tests.cases(["classic"])))')
ran=$(grep -c ': passed (' "$out/ble")
echo "bluetooth: $ran of $many cases passed"
[ "$many" -gt 0 ] && [ "$ran" = "$many" ] || failed=1
grep -q 'iterative replay matches' "$out/ble" && grep -q '^OK' "$out/ble" || { echo 'the radio replay or the calibration tests did not run'; failed=1; }
exit $failed
