#!/usr/bin/env bash
set -euo pipefail
name=${1:?usage: away.sh NAME INSTRUMENT_COMMIT EMULATOR_COMMIT WORK JOB...}
instrument=$2
emulator=$3
folder=$4/$name
shift 4
here=$(cd "$(dirname "$0")" && pwd)
owner=$(kaggle config view 2>/dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
{
    printf 'INSTRUMENT, EMULATOR = "%s", "%s"\nJOBS = %s\n' "$instrument" "$emulator" "$(python3 -c 'import json, sys; print(json.dumps(sys.argv[1:]))' "$@")"
    cat "$here/away.py"
} > "$folder/run.py"
python3 - "$owner" "$name" > "$folder/kernel-metadata.json" <<'END'
import json, sys
owner, name = sys.argv[1:]
print(json.dumps(dict(id=f'{owner}/{name}', title=name, code_file='run.py', language='python', kernel_type='script', is_private=True, enable_gpu=False, enable_internet=True, dataset_sources=[], competition_sources=[], kernel_sources=[])))
END
kaggle kernels push -p "$folder" | sed "s/$owner/OWNER/g"
