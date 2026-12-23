#!/usr/bin/env bash
set -euo pipefail
name=${1:?usage: away.sh NAME COMMIT WORK COMMAND}
commit=${2:?usage: away.sh NAME COMMIT WORK COMMAND}
folder=${3:?usage: away.sh NAME COMMIT WORK COMMAND}/$name
command=${4:?usage: away.sh NAME COMMIT WORK COMMAND}
owner=$(kaggle config view 2>/dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
{
    printf 'COMMIT, COMMAND = "%s", "%s"\n' "$commit" "$command"
    cat <<'END'
import pathlib
import subprocess

place = pathlib.Path('/tmp/audit')
place.mkdir()
for step in ('git init -q', 'git remote add origin https://github.com/AnEntrypoint/SMK-420', f'git fetch -q --depth 1 origin {COMMIT}', 'git checkout -q FETCH_HEAD', 'nproc; gcc --version | head -1'):
    subprocess.run(step, shell=True, cwd=place, check=True)
done = subprocess.run(COMMAND, shell=True, cwd=place, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
pathlib.Path('/kaggle/working/said.txt').write_text(f'{COMMIT}\n{COMMAND}\n{done.stdout}\nexit {done.returncode}\n')
print(done.stdout[-3000:], '\nexit', done.returncode)
END
} > "$folder/run.py"
printf '{"id": "%s/smk420-%s", "title": "smk420-%s", "code_file": "run.py", "language": "python", "kernel_type": "script", "is_private": true, "enable_gpu": false, "enable_internet": true, "dataset_sources": [], "competition_sources": [], "kernel_sources": []}\n' "$owner" "$name" "$name" > "$folder/kernel-metadata.json"
kaggle kernels push -p "$folder" | sed "s/$owner/OWNER/g"
