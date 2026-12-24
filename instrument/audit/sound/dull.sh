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
turned(place / 'whole', 'rig.h', '    if (r->drums.dull) work -= less;\n', '    if (r->drums.dull) work -= less;\n    probe_work = work;\n')
LEAVING = '''    uint32_t leaves = 0;
    for (uint32_t k = SND_LEAD; k < SND_KINDS; k++) for (uint32_t i = 0; i < r->part[k].count; i++) leaves += r->part[k].voices[i].part_of_loud && r->part[k].voices[i].leaves;
    for (uint32_t d = 0; d < SND_DRUMS; d++) leaves += r->drums.voice[d].sounds && r->drums.voice[d].leaves;
    much = much > 20u * leaves ? much - 20u * leaves : 0u;
    while (much) {
'''
for folder, name, old, new in (
    ('step', 'drums.h', 'float was = v->last, more = up + up;', 'float was = 0.0f, more = up + up;'),
    ('twice', 'rig.h', 'if (r->drums.dull) work -= less;', 'if (r->drums.dull) work -= 2u * less;'),
    ('mended-count', 'rig.h', 'if (!p->halved && !p->forced) work -= whole[k] - half[k];', 'if (!p->halved && !p->forced && !(p->crowded && !snd_part_holds(p))) work -= whole[k] - half[k];'),
    ('mended-tails', 'rig.h', '    while (much) {\n', LEAVING),
):
    shutil.copytree(place / 'whole', place / folder)
    turned(place / folder, name, old, new)
END
for tree in whole step twice mended-count mended-tails; do gcc -std=gnu11 -O2 -w -o "$work/dull/$tree/dull" "$work/dull/$tree/dull.c" -lm; done
echo "sound code of $commit"
bad=0
for what in joins count tails; do "$work/dull/whole/dull" $what || bad=1; done
if "$work/dull/step/dull" joins > "$work/dull/step.txt"; then echo "NOT CAUGHT: drums at half the rate that begin each block at nothing"; bad=1; else echo "caught: drums at half the rate that begin each block at nothing, $(grep FAULT "$work/dull/step.txt")"; fi
"$work/dull/whole/dull" count > "$work/dull/count.txt" || true
"$work/dull/twice/dull" count > "$work/dull/twice.txt" || true
other() { grep 'count: too low for another reason' "$1" | tail -1; }
if [ "$(other "$work/dull/count.txt")" = "$(other "$work/dull/twice.txt")" ]; then echo "NOT CAUGHT: what dull drums save taken off twice"; bad=1; else echo "caught: what dull drums save taken off twice, $(other "$work/dull/twice.txt")"; fi
"$work/dull/mended-count/dull" count > "$work/dull/mended.txt" || true
echo "with the repair of the count: $(grep 'count: too low' "$work/dull/mended.txt" | tr '\n' ';')"
grep -q '^ok    count: too low taken off twice' "$work/dull/mended.txt" || { echo "NOT MENDED: the count"; bad=1; }
echo "with the repair of the tails:"
"$work/dull/mended-tails/dull" tails || bad=1
exit $bad
