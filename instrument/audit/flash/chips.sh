#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
out=$1
cd "$root"
cargo build --release -q --manifest-path instrument/emu/Cargo.toml --bin chip --bin door
played() {
    bash instrument/ci/build.sh "$out/$1" > "$out/build-$1.txt" 2>&1 || { tail -30 "$out/build-$1.txt"; return 2; }
    mkdir -p "$out/$1/pictures"
    instrument/emu/target/release/chip "$out/$1/package.fwsc" "$out/$1/pictures" "$out/$1" > "$out/play-chip-$1.txt" 2>&1 || true
    echo "== $1"
    cat "$out/play-chip-$1.txt"
}
broken() {
    cp "$2" "$out/kept"
    python3 -I - "$2" "$3" "$4" <<'PY'
import pathlib, sys
path, old, new = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
text = path.read_text()
assert text.count(old) == 1, (old, text.count(old))
path.write_text(text.replace(old, new))
PY
    code=0
    played "$1" || code=$?
    cp "$out/kept" "$2"
    return $code
}
mkdir -p "$out"
played whole
broken always firmware/src/smk.c 'flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)());' 'flash_ok = (uint8_t)(FL_FAR(fl_jedec_ram)() | 1u);'
broken cleanup firmware/src/smk.c 'if (flash_ok) ota_boot_cleanup();' 'ota_boot_cleanup();'
broken other firmware/hal/fm1_flash_map.h '((id) == 0xEB6014u ||' '((id) == 0x856015u || (id) == 0xEB6014u ||'
doors() { instrument/emu/target/release/door "$out/$1/package.fwsc" "$out/$1/pictures" "$out/$1" > "$out/play-door-$1.txt" 2>&1 || true; echo "== door, $1"; cat "$out/play-door-$1.txt"; }
doors whole
broken shut firmware/hal/smk_door.h '    return !misses;' '    return 0;'
doors shut
python3 -I - "$out" <<'PY'
import pathlib, sys
out, wrong = pathlib.Path(sys.argv[1]), 0
UNKNOWN = {"000000", "ffffff", "856015", "c84014"}
WANTED = {"whole": set(), "always": UNKNOWN, "cleanup": UNKNOWN, "other": {"856015"}}
for name, wanted in WANTED.items():
    lines = [l.strip() for l in (out / f"play-chip-{name}.txt").read_text().splitlines()]
    checks = [l for l in lines if l.startswith(("ok", "FAIL"))]
    red = {l.split("chip ")[1][:6] for l in checks if l.startswith("FAIL")}
    good = red == wanted and len(checks) == 14
    wrong += not good
    print("ok  " if good else "FAIL", name, "red for", sorted(red), "wanted", sorted(wanted), len(checks), "checks")
for name, red in {"whole": False, "shut": True}.items():
    lines = [l.strip() for l in (out / f"play-door-{name}.txt").read_text().splitlines()]
    failed = [l for l in lines if l.startswith("FAIL")]
    good = (any("both held: download mode after" in l for l in failed) if red else not failed) and len([l for l in lines if l.startswith("ok")]) > 3
    wrong += not good
    print("ok  " if good else "FAIL", "door", name, len(failed), "red")
sys.exit(bool(wrong))
PY
