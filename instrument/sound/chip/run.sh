#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -e
work=${1:?usage: run.sh WORK table|random-FIRST [SETS]}
part=${2:?usage: run.sh WORK table|random-FIRST [SETS]}
source=$(cd "$(dirname "$0")" && pwd)
tools=$HOME/.jieli/toolchain
[ -d "$tools/pi32v2" ] || sh "$source/../../../tools/get_toolchain.sh" "$HOME/.jieli"
PATH=$HOME/.cargo/bin:$PATH
command -v cargo > /dev/null || curl -fsSL https://sh.rustup.rs | sh -s -- -q -y --profile minimal > /dev/null
mkdir -p "$work" && cd "$work"
"$tools/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -ffp-contract=off -O2 -fno-builtin -Wno-unused-function -c "$source/bench.c" -o bench.o
"$tools/pi32v2/bin/ld" -T "$source/link.ld" bench.o -o bench.elf
"$tools/common/bin/objcopy" -O binary -j .text bench.elf bench.bin
"$tools/common/bin/objdump" -t bench.elf > bench.sym
"$tools/common/bin/objdump" -d -mcpu=r3 -mattr=+fprev1 bench.elf > bench.dis
cargo build --release -q --manifest-path "$source/Cargo.toml"
chip=$source/target/release/chip
[ "$part" != table ] || exec "$chip" bench.bin bench.sym bench.dis profile.txt
"$chip" bench.bin bench.sym bench.dis profile.txt random $((1000 * ${part#random-})) "${3:-120}"
exec python3 "$source/net.py" profile.txt
