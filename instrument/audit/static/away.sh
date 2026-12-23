#!/usr/bin/env bash
set -euo pipefail
name=${1:?usage: away.sh NAME COMMIT WORK [JUDGE] [JOBS]}
commit=$2
folder=$3/$name
judge=${4:-$2}
jobs=${5:-lint breaks bounds}
for one in "$commit" "$judge"; do [[ $one =~ ^[0-9a-f]{40}$ ]] || { echo 'whole commits, please'; exit 2; }; done
here=$(cd "$(dirname "$0")" && pwd)
owner=$(kaggle config view 2> /dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
{
    printf 'COMMIT = "%s"\nJUDGE = "%s"\nWANTED = "%s".split()\n' "$commit" "$judge" "$jobs"
    cat "$here/away.py"
} > "$folder/run.py"
python3 -I - "$owner" "$name" > "$folder/kernel-metadata.json" <<'END'
import json, sys
owner, name = sys.argv[1:]
print(json.dumps(dict(id=f'{owner}/{name}', title=name, code_file='run.py', language='python', kernel_type='script', is_private=True, enable_gpu=False, enable_internet=True, dataset_sources=[], competition_sources=[], kernel_sources=[])))
END
kaggle kernels push -p "$folder" 2>&1 | sed "s/$owner/OWNER/g"
