#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
sh firmware/modules/sdk/../../../tools/get_toolchain.sh "$HOME/.jieli"
clone=$(mktemp -d)
for attempt in 1 2 3 4; do
    timeout 600 git clone -q --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git "$clone/sdk" && break
    rm -rf "$clone/sdk"
    sleep $((attempt * 15))
done
for name in uboot.boot cfg_tool.bin cfg/eq_cfg_hw.bin; do
    install -D "$clone/sdk/cpu/wl82/tools/$name" "$HOME/ac79-sdk/cpu/wl82/tools/$name"
done
rm -rf "$clone"
