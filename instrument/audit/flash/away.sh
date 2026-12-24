#!/usr/bin/env bash
set -euo pipefail
name=${1:?usage: away.sh NAME CANDIDATE JUDGE WORK}
candidate=$2
judge=$3
folder=$4/$name
for commit in "$candidate" "$judge"; do [[ $commit =~ ^[0-9a-f]{40}$ ]] || { echo 'whole commits, please'; exit 2; }; done
here=$(cd "$(dirname "$0")" && pwd)
owner=$(kaggle config view 2> /dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
{
    printf 'CANDIDATE = "%s"\nJUDGE = "%s"\nHOW = "%s".split()\n' "$candidate" "$judge" "${5:-}"
    cat "$here/away.py"
} > "$folder/run.py"
python3 -I - "$owner" "$name" > "$folder/kernel-metadata.json" <<'END'
import json, sys
owner, name = sys.argv[1:]
print(json.dumps(dict(id=f'{owner}/{name}', title=name, code_file='run.py', language='python', kernel_type='script', is_private=True, enable_gpu=False, enable_internet=True, dataset_sources=[], competition_sources=[], kernel_sources=[])))
END
kaggle kernels push -p "$folder" 2>&1 | sed "s/$owner/OWNER/g"
