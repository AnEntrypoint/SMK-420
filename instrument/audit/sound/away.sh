#!/usr/bin/env bash
set -euo pipefail
commit=${1:?usage: away.sh COMMIT WORK [test ...]}
folder=${2:?usage: away.sh COMMIT WORK [test ...]}
shift 2
owner=$(kaggle config view 2>/dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
{
    printf 'COMMIT, TESTS = "%s", "%s"\n' "$commit" "$*"
    cat <<'END'
import pathlib
import subprocess
import sys

place = pathlib.Path('/tmp/audit')
place.mkdir()
for step in ('git init -q', 'git remote add origin https://github.com/AnEntrypoint/smk37-instrument', f'git fetch -q --depth 1 origin {COMMIT}', 'git checkout -q FETCH_HEAD', 'git log -1 --format=%H; nproc; gcc --version | head -1'):
    subprocess.run(step, shell=True, cwd=place, check=True)
done = subprocess.run(f'JOBS=4 bash instrument/audit/sound/run.sh /tmp/sound {TESTS}', shell=True, cwd=place, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
pathlib.Path('/kaggle/working/sound.txt').write_text(f'{COMMIT}\n{done.stdout}\nexit {done.returncode}\n')
print(done.stdout, '\nexit', done.returncode)
END
} > "$folder/run.py"
printf '{"id": "%s/smk37-audit-sound", "title": "smk37-audit-sound", "code_file": "run.py", "language": "python", "kernel_type": "script", "is_private": true, "enable_gpu": false, "enable_internet": true, "dataset_sources": [], "competition_sources": [], "kernel_sources": []}\n' "$owner" > "$folder/kernel-metadata.json"
kaggle kernels push -p "$folder" | sed "s/$owner/OWNER/g"
