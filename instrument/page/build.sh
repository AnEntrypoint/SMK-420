#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
given=${1:?usage: build.sh <folder with package.fwsc and modules.bin> <output folder>}
out=${2:?usage: build.sh <folder with package.fwsc and modules.bin> <output folder>}
pinned=e8efd2af90113f96818f20a825807b8f816643ed
source=${EMULATOR:-$HOME/fm1-emu}
mkdir -p "$out/pictures" "$source"
if [ ! -d "$source/.git" ]; then
    git -C "$source" init -q
    git -C "$source" fetch -q --depth 1 https://github.com/joakimeriksson/fm1-emu "$pinned"
    git -C "$source" checkout -q FETCH_HEAD
fi
[ "$(git -C "$source" rev-parse HEAD)" = "$pinned" ]
rustup target add wasm32-unknown-unknown
(
    cd "$source"
    export CARGO_PROFILE_RELEASE_CODEGEN_UNITS=1
    export RUSTFLAGS="-Cllvm-args=-inline-threshold=2000 -Clink-arg=--export-table -Clink-arg=--growable-table"
    cargo build --release -q -p fm1-web --target wasm32-unknown-unknown --target-dir target/wasm
)
cp "$source/target/wasm/wasm32-unknown-unknown/release/fm1_web.wasm" "$out/emulator.wasm"
cargo run --release -q --manifest-path "$here/prepare/Cargo.toml" -- "$given/package.fwsc" "$given/modules.bin" "$out/sectors.bin" "$out/pictures"
cp "$given/package.fwsc" "$out/firmware.fwsc"
