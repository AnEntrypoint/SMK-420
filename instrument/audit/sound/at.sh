#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
commit=${1:?usage: at.sh COMMIT WORK [test ...]}
work=${2:?usage: at.sh COMMIT WORK [test ...]}
shift 2
git -C "$root" cat-file -e "$commit^{commit}" 2>/dev/null || git -C "$root" fetch -q --depth 1 origin "$commit"
rm -rf "$work/source"
mkdir -p "$work/source/instrument/audit"
git -C "$root" archive "$commit" instrument/sound instrument/controls instrument/screen firmware/src | tar -x -C "$work/source"
cp -r "$here" "$work/source/instrument/audit/sound"
echo "sources of $commit"
bash "$work/source/instrument/audit/sound/run.sh" "$work/build" "$@"
