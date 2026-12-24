#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
work=${1:?usage: dull.sh WORK COMMIT} commit=$(git -C "$root" rev-parse "${2:?usage: dull.sh WORK COMMIT}")
rm -rf "$work/dull"
mkdir -p "$work/dull/whole"
git -C "$root" cat-file -e "$commit^{commit}" 2>/dev/null || git -C "$root" fetch -q --depth 1 origin "$commit"
git -C "$root" archive "$commit" instrument/sound | tar -x --strip-components=2 -C "$work/dull/whole"
cp "$here/dull.c" "$work/dull/whole/dull.c"
python3 - "$work/dull" <<'END'
import pathlib
import shutil
import sys

place = pathlib.Path(sys.argv[1])


def turned(folder, name, old, new):
    path = folder / name
    text = path.read_text()
    if text.count(old) != 1:
        sys.exit(f'{name}: {text.count(old)} places like {old}')
    path.write_text(text.replace(old, new))


turned(place / 'whole', 'rig.h', '    snd_rig_leave(r);\n', '    snd_rig_leave(r);\n    probe_first = work;\n    probe_most = most;\n')
for folder, name, old, new in (
    ('step', 'drums.h', 'float was = v->last, more = up + up;', 'float was = 0.0f, more = up + up;'),
    ('dull-twice', 'rig.h', 'if (r->drums.dull) work -= less;', 'if (r->drums.dull) work -= 2u * less;'),
    ('half-twice', 'rig.h', ' && !(p->crowded && !snd_part_holds(p))) work -=', ') work -='),
    ('greedy', 'rig.h', '    much = much > going ? much - going : 0u;\n', ''),
    ('hasty', 'rig.h', 'rest = (uint32_t)r->usual < beside ? (uint32_t)r->usual : beside', 'rest = beside'),
    ('stingy', 'rig.h', 'much = much > going ? much - going : 0u;', 'much = much > 6u * going ? much - 6u * going : 0u;'),
    ('still', 'drums.h', '        if (!pace) continue;\n', ''),
    ('gone', 'rig.h', 'going += r->part[k].voices[i].leaves != 0;', 'going += r->part[k].voices[i].part_of_loud && r->part[k].voices[i].leaves;'),
):
    shutil.copytree(place / 'whole', place / folder)
    turned(place / folder, name, old, new)
END
for tree in whole step dull-twice half-twice greedy hasty stingy still gone; do gcc -std=gnu11 -O2 -w -o "$work/dull/$tree/dull" "$work/dull/$tree/dull.c" -lm; done
echo "sound code of $commit"
bad=0
for what in joins count tails stops; do "$work/dull/whole/dull" $what > "$work/dull/whole-$what.txt" || bad=1; cat "$work/dull/whole-$what.txt"; done
red() {
    local tree=$1 what=$2 line=$3 name=$4 said before
    "$work/dull/$tree/dull" "$what" > "$work/dull/$tree.txt" || true
    said=$(grep "$line" "$work/dull/$tree.txt" | grep -v '^  ' || true)
    before=$(grep "$line" "$work/dull/whole-$what.txt" | grep -v '^  ' || true)
    if [[ $said == FAULT* && $said != "$before" ]]; then echo "caught: $name: $said"; else echo "NOT CAUGHT: $name: $said"; bad=1; fi
}
red step joins 'joins:' 'drums at half the rate that begin each block at nothing'
red dull-twice count 'for another reason' 'what dull drums save taken off twice'
red half-twice count 'taken off twice' 'a crowded track that is forced taken off twice'
red greedy tails 'more let go' 'tails that fade already are not taken off'
red hasty tails 'more let go' 'tails go for one long block of the controls'
red stingy tails 'too few' 'a fading tail taken for six'
red still stops 'stops:' 'a tone of zero hertz is divided by'
echo "voices that are silent no longer counted as fading:"
"$work/dull/gone/dull" tails || bad=1
exit $bad
