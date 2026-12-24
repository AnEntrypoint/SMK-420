#!/usr/bin/env bash
set -euo pipefail
name=${1:?usage: away.sh NAME COMMIT FOLDER SCRIPT ARGUMENTS}
commit=$2
folder=$3/$name
[[ $commit =~ ^[0-9a-f]{40}$ ]] || { echo 'a whole commit, please'; exit 2; }
owner=$(kaggle config view 2> /dev/null | sed -n 's/^- username: //p')
mkdir -p "$folder"
python3 -I - "$owner" "$name" "$commit" "$folder" "${@:4}" <<'END'
import json, pathlib, sys
owner, name, commit, folder, *how = sys.argv[1:]
run = f'''import subprocess, sys
steps = ['mkdir -p /tmp/tree', 'cd /tmp/tree && git init -q && git remote add origin https://github.com/AnEntrypoint/SMK-420 && git fetch -q --depth 1 origin {commit} && git checkout -q FETCH_HEAD', 'dpkg -s gcc-multilib > /dev/null 2>&1 || (apt-get -qq update && apt-get -qq install -y gcc-multilib) > /dev/null 2>&1']
for step in steps:
    subprocess.run(step, shell=True)
done = subprocess.run(['bash', '/tmp/tree/' + {how[0]!r}, '/kaggle/working/out', *{how[1:]!r}], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
open('/kaggle/working/said.txt', 'w').write(done.stdout + f'\\nexit {{done.returncode}}\\n')
'''
folder = pathlib.Path(folder)
(folder / 'run.py').write_text(run)
(folder / 'kernel-metadata.json').write_text(json.dumps(dict(id=f'{owner}/{name}', title=name, code_file='run.py', language='python', kernel_type='script', is_private=True, enable_gpu=False, enable_internet=True, dataset_sources=[], competition_sources=[], kernel_sources=[])))
END
kaggle kernels push -p "$folder" 2>&1 | sed "s/$owner/OWNER/g"
