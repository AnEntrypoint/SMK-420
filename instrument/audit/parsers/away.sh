#!/usr/bin/env bash
set -euo pipefail
name=${1:?usage: away.sh NAME COMMIT WORK JOB..., a job is: checks 90, breaks 90, upstream, upstream_breaks}
commit=$2
folder=$3/$name
shift 3
[[ $commit =~ ^[0-9a-f]{40}$ ]] || { echo 'the whole commit, please'; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
owner=$(kaggle config view 2> /dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
{
    printf 'COMMIT = "%s"\nJOBS = %s\n' "$commit" "$(python3 -c 'import json, sys; print(json.dumps(sys.argv[1:]))' "$@")"
    cat "$here/away.py"
} > "$folder/run.py"
python3 - "$owner" "$name" > "$folder/kernel-metadata.json" <<'END'
import json, sys
owner, name = sys.argv[1:]
print(json.dumps(dict(id=f'{owner}/{name}', title=name, code_file='run.py', language='python', kernel_type='script', is_private=True, enable_gpu=False, enable_internet=True, dataset_sources=[], competition_sources=[], kernel_sources=[])))
END
kaggle kernels push -p "$folder" 2>&1 | sed "s/$owner/OWNER/g"
