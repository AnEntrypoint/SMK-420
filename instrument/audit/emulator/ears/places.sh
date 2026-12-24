#!/usr/bin/env bash
set -euo pipefail
tree=$1
out=$2
what=${3:-places}
case $what in
    places) names=(loops state soundings sounding sounding_size kick sounds loud velocity level duck healed);;
    quiet) names=(keys loops output drums filter_value value_size fader loop loop_size loop_state loop_level loop_muted part part_size level level_heard part_filter count voices voice_size key gate sounds source loud held_for track filter filter_size stopping stop thrown healed whole duck);;
    rig) names=(part past voices drums drive filter all to_reverb to_delay level level_heard beat duck delay reverb limiter shapes own dialled colour bench steps pulse octave cut position cloud cloud_heard shimmer shimmer_heard noise noise_heard sweep stop loud behind behind_up seed healed crowded place kick_ducks mod low_cut sweeping stopping thrown page returned wet wet_side echo kick shine ducked duck_beats duck_up low_was full_was soft_was front size_rig size_part size_voice in_level in_level_heard in_count in_voices);;
    lines) names=(first size state kept on value row filter reverb delay drive phaser crush cloud noise scatter shimmer);;
esac
here=$(cd "$(dirname "$0")" && pwd)
cp "$here/$what.c" "$tree/firmware/src/audit_$what.c"
"$JIELI_TOOLCHAIN/pi32v2/bin/clang" -target pi32v2 -mcpu=r3 -mfprev1 -Os -fno-builtin -DINSTRUMENT_ON_KEYBOARD -Wno-unused-function -I"$tree/firmware/hal" -I"$tree/firmware/src" -I"$tree/build/gen" -S -emit-llvm "$tree/firmware/src/audit_$what.c" -o "$out/$what.ll"
values=($(grep '^@places' "$out/$what.ll" | sed 's/.*x i32\] \[//; s/\].*//; s/i32//g; s/,/ /g'))
[ "${#values[@]}" = "${#names[@]}" ] || { grep '^@places' "$out/$what.ll"; exit 1; }
for i in "${!names[@]}"; do echo "${names[$i]} ${values[$i]}"; done | tee "$out/$what.txt"
