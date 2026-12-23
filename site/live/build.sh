#!/bin/sh
set -eu
here=$(dirname "$0")
to=${1:?folder for live.wasm}
clang=${CLANG:-clang}
mkdir -p "$to"
"$clang" --target=wasm32 -std=gnu11 -O3 -mbulk-memory -mnontrapping-fptoint -nostdlib -Wall -Wextra -Werror -Wno-unused-function -Wno-unknown-warning-option \
    -isystem "$here/include" -Wl,--no-entry -Wl,--strip-all -Wl,-z,stack-size=131072 -o "$to/live.wasm" "$here/play.c" "$here/library.c"
wc -c "$to/live.wasm"
