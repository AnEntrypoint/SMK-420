set -uo pipefail
root=$PWD
fit=$root/instrument/emu/target/release/fit
while IFS='|' read -r name mode sets patch; do
  [ "$name" = "$LAB_ONLY" ] || continue
  out=$RUNNER_TEMP/lab/$name
  mkdir -p "$out/pictures"
  [ -z "$patch" ] || git apply "$patch" || { echo "LAB $name patch refused"; continue; }
  IFS=";" read -ra each <<< "$sets"
  env "${each[@]}" bash instrument/ci/build.sh "$out" > "$out/told.txt" 2>&1 && ok=yes || ok=no
  [ -z "$patch" ] || git apply -R "$patch"
  echo "LAB $name built $ok: $(grep -aE 'fast memory:' "$out/build.log" | tail -1)"
  grep -a '^hot:' "$out/build.log" | sed "s/^/LAB $name /"
  awk '$1 ~ /^01c/ && $NF !~ /^_/ {print "SYM", $1, $(NF-2), $(NF-1), $NF}' "$out/symbols.txt"
  case $mode in *safe*) cp "$out/symbols.txt" build/; python3 instrument/audit/static/rising.py build 2>&1 | tail -60 | sed "s/^/LAB $name rising: /"; python3 instrument/audit/static/image.py build 2>&1 | grep -aE "FAULT|shared|==|red" | sed "s/^/LAB $name image: /" ;; esac
  [ $ok = yes ] || { tail -4 "$out/told.txt" | sed "s/^/LAB $name /"; continue; }
  grep -aE ' snd_part_plays| snd_drum_block| job_timed| instrument_block|snd_rig_chain|snd_voice_waves|snd_rig_drums_close' "$out/symbols.txt" | awk -v n="$name" '{print "LAB", n, $NF, $(NF-1)}'
  case $mode in *fit*) echo "$name" >> "$RUNNER_TEMP/fits" ;; esac
  case $mode in *look*) echo "$name" >> "$RUNNER_TEMP/looks" ;; esac
done < instrument/ci/lab.txt
for name in $(cat "$RUNNER_TEMP/fits" 2>/dev/null); do
  out=$RUNNER_TEMP/lab/$name
  FIT_QUICK=1 timeout 900 "$fit" "$out/package.fwsc" "$out/pictures" "$out" > "$out/fit.txt" 2>&1
  echo "LAB $name fit: $(grep -aoE '(first|second) core: [0-9.]+' "$out/fit.txt" | sed -E 's/ core: /=/; s/first/1/; s/second/2/' | paste -sd' ')"
  grep -aE 'starved|panic|halted' "$out/fit.txt" | sed "s/^/LAB $name /"
done
for name in $(cat "$RUNNER_TEMP/looks" 2>/dev/null); do
  out=$RUNNER_TEMP/lab/$name
  FIT_LOOK=1 timeout 1200 "$fit" "$out/package.fwsc" "$out/pictures" "$out" | sed "s/^/LAB $name /"
  "$JIELI_TOOLCHAIN/common/bin/objdump" -d -mcpu=r3 -mattr=+fprev1 "$out/melodee.elf" > "$out/all.dis"
  python3 -I instrument/ci/look.py "$out/all.dis" "$out/look-strike.txt" "$out/symbols.txt" | gzip -9c | base64 -w 180 | sed "s/^/B64 $name /"
done
