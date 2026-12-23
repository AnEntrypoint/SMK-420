#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?usage: run.sh <build output directory>}
cargo build --release -q --manifest-path "$here/Cargo.toml"
mkdir -p "$out/pictures" "$out/played"
stock=$out/../stock-016.fwsc
curl -fsSL --retry 3 -o "$stock" https://raw.githubusercontent.com/djStrombo/SMK-dee/5f80fcefe4c58ade53e73285eda30f4cacdf9af1/web/firmware/SMK-37_Elite_016.fwsc
dee=https://raw.githubusercontent.com/djStrombo/SMK-dee/5f80fcefe4c58ade53e73285eda30f4cacdf9af1/web/firmware
curl -fsSL --retry 3 -o "$out/../smk-dee.fwsc" "$dee/smk-dee-elite.fwsc"
curl -fsSL --retry 3 -o "$out/../melodee.fwsc" "$dee/melodee-smk37-elite-v1.3.2.fwsc"
sha256sum "$out/../smk-dee.fwsc" "$out/../melodee.fwsc"
echo "b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6  $stock" | sha256sum -c -
running=()
for source in "$here"/src/bin/*.rs; do
    name=$(basename "$source" .rs)
    { code=0; timeout 1500 "$here/target/release/$name" "$out/package.fwsc" "$out/pictures" "$out" > "$out/played/$name.txt" 2>&1 || code=$?; echo "$code" > "$out/played/$name.status"; } &
    running+=($!)
done
wait "${running[@]}"
status=0
for file in "$out"/played/*.status; do
    name=$(basename "$file" .status)
    echo "== $name: exit $(cat "$file")"
    cat "$out/played/$name.txt"
    [ "$(cat "$file")" = 0 ] || status=1
done
python3 - "$out/pictures" <<'PY'
import pathlib, sys
from PIL import Image
for path in sorted(pathlib.Path(sys.argv[1]).glob('*.ppm')):
    Image.open(path).resize((480, 680), Image.NEAREST).save(path.with_suffix('.png'))
PY
exit $status
