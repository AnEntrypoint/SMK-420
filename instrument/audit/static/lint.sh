#!/usr/bin/env bash
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/../../.."
root=${1:-$PWD}
out=${2:-$(mktemp -d)}
mkdir -p "$out"
has() { command -v "$1" > /dev/null || { echo "== $1 is not here: its checks did not run"; return 1; }; }
cd "$root"
strict="-Wall -Wextra -Wshadow -Wvla -Wformat=2 -Wdouble-promotion -Wcast-align -Wnull-dereference -Wimplicit-fallthrough -Wstrict-prototypes -Wpointer-arith -Wwrite-strings -Wundef -Wfloat-conversion -Wno-unused-function -Wno-unused-parameter"
ours='^(\./)?(instrument/|firmware/src/(smk|instrument)\.c)'
units=$(ls instrument/sound/target.c instrument/screen/target.c instrument/*/*_test.c instrument/controls/test.c | sort -u)
chip="-m32 -DBOARD_SMK37=1 -DHALF_FRAMES=32u -DMELODEE_CORE1_FALLBACK=1 -Ifirmware/hal -Ifirmware/src -Ibuild/gen -ffreestanding"
faults=0
known=$out/known
cut -d'|' -f1 "$here/known.txt" > "$known"
judge() {
    local name=$1 file=$2
    grep -aE '^[^ ]+:[0-9]+:[0-9]+: (fatal error|error|warning)|^[^ ]+:[0-9]+:[0-9]*:? ?(error|warning|portability)' "$file" | grep -aE "$ours|fatal error" | sort -u | grep -vFf "$known" > "$file.ours" || true
    local n; n=$(wc -l < "$file.ours")
    echo "== $name: $n in our files, $(grep -acE ': (warning|error)' "$file") in all"
    head -${LINES_EACH:-60} "$file.ours"
    [ "$n" = 0 ] || faults=1
}
for unit in $units; do gcc -std=gnu11 -O2 -c -o /dev/null $strict -Warray-bounds=2 -Wstringop-overflow=4 -Wduplicated-cond -Wlogical-op $unit; done > "$out/gcc.txt" 2>&1
judge gcc "$out/gcc.txt"
for unit in $units; do gcc -std=gnu11 -O2 -c -o /dev/null -fanalyzer -Wno-analyzer-use-of-uninitialized-value $unit; done > "$out/gcc-analyzer.txt" 2>&1
judge gcc-analyzer "$out/gcc-analyzer.txt"
if has clang; then
for unit in $units; do clang -std=gnu11 -O2 -c -o /dev/null $strict -Wconditional-uninitialized -Wshorten-64-to-32 -Wunreachable-code $unit; done > "$out/clang.txt" 2>&1
judge clang "$out/clang.txt"
clang -std=gnu11 $chip -fsyntax-only $strict -Wno-cast-align -Wconditional-uninitialized -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast firmware/src/smk.c > "$out/clang-firmware.txt" 2>&1
judge clang-firmware "$out/clang-firmware.txt"
fi
if has clang-tidy; then
checks='-*,clang-analyzer-*,bugprone-*,-bugprone-easily-swappable-parameters,-bugprone-implicit-widening-of-multiplication-result,-bugprone-reserved-identifier,-bugprone-suspicious-include,-bugprone-macro-parentheses,-bugprone-assignment-in-if-condition,-clang-analyzer-security.insecureAPI.*,-clang-analyzer-core.FixedAddressDereference,-bugprone-narrowing-conversions,-bugprone-branch-clone,-clang-analyzer-security.FloatLoopCounter,-bugprone-suspicious-string-compare,-bugprone-suspicious-memory-comparison,-bugprone-switch-missing-default-case'
for unit in $units; do clang-tidy --quiet --checks="$checks" --header-filter='instrument/.*' $unit -- -std=gnu11 -O2; done > "$out/tidy.raw" 2>/dev/null
sed "s#$PWD/##" "$out/tidy.raw" > "$out/tidy.txt"
judge clang-tidy "$out/tidy.txt"
clang-tidy --quiet --checks="$checks" --header-filter='(instrument/|firmware/).*' firmware/src/smk.c -- -std=gnu11 $chip > "$out/tidy-firmware.raw" 2>&1
sed "s#$PWD/##" "$out/tidy-firmware.raw" > "$out/tidy-firmware.txt"
judge clang-tidy-firmware "$out/tidy-firmware.txt"
fi
if has cppcheck; then
cppcheck --quiet --force --std=c11 --platform=unix32 --enable=warning,portability --suppress=invalidPrintfArgType_uint --suppress=invalidPrintfArgType_sint --check-level=exhaustive --suppress=missingInclude --suppress=missingIncludeSystem --template='{file}:{line}:{column}: {severity}: {message} [{id}]' $units > "$out/cppcheck.txt" 2>&1
judge cppcheck "$out/cppcheck.txt"
fi
exit $faults
