import base64
import io
import json
import os
import pathlib
import re
import secrets
import subprocess
import sys
import tarfile
import time

REPO, FLOW = 'AnEntrypoint/SMK-420', 'patch-bench.yml'
KEPT = pathlib.Path('/data/workspace/tmp/hyperagent/away')
KEY = pathlib.Path.home() / '.config/smk420-bench.key'
MOST = 64000


def gh(*words, given=None):
    for turn in range(6):
        done = subprocess.run(['gh', *words], cwd='/tmp', input=given, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if not done.returncode:
            return done.stdout
        if not re.search(r'timeout|timed out|connection|EOF|HTTP 5\d\d|rate limit', done.stderr, re.I):
            break
        time.sleep(10 * (turn + 1))
    sys.exit(done.stderr[-600:])


def sealed(data, *way):
    return subprocess.run(['openssl', 'enc', '-aes-256-cbc', '-pbkdf2', '-iter', '200000', '-md', 'sha256', *way, '-pass', f'file:{KEY}'], input=data, check=True, stdout=subprocess.PIPE).stdout


def pack(folder, taken, commands):
    data = io.BytesIO()
    skip = lambda entry: None if re.search(r'__pycache__|\.(mp3|wav|npy|opus|raw)$', entry.name) else entry
    with tarfile.open(fileobj=data, mode='w:xz') as tar:
        for name in taken:
            tar.add(folder / name, name, filter=skip)
        said = json.dumps(commands).encode()
        entry = tarfile.TarInfo('commands.json')
        entry.size = len(said)
        tar.addfile(entry, io.BytesIO(said))
    return base64.b64encode(sealed(data.getvalue())).decode()


def run_of(name):
    return (KEPT / name / 'run').read_text().strip()


def send(name, folder, taken, commands, engine, sets):
    text = pack(folder, taken, commands)
    if len(text) > MOST:
        sys.exit(f'{len(text)} letters, a job takes {MOST}: send fewer files')
    tag = secrets.token_hex(4)
    given = {'ref': 'main', 'inputs': {'pack': text, 'tag': tag, 'engine': engine, 'set': run_of(sets[0]) if sets else ''}}
    gh('api', '-X', 'POST', f'repos/{REPO}/actions/workflows/{FLOW}/dispatches', '--input', '-', given=json.dumps(given))
    for turn in range(6):
        time.sleep(10 * (turn + 1))
        for run in json.loads(gh('run', 'list', '-R', REPO, '-w', FLOW, '-L', '20', '--json', 'databaseId,displayTitle')):
            if tag in run['displayTitle']:
                (KEPT / name).mkdir(parents=True, exist_ok=True)
                (KEPT / name / 'run').write_text(str(run['databaseId']))
                return run['databaseId']
    sys.exit('the job was sent and does not show in the list')


def get(name, out, minutes=0, part='out'):
    run, until = run_of(name), time.time() + 60 * minutes
    while True:
        state = json.loads(gh('run', 'view', run, '-R', REPO, '--json', 'status,conclusion'))
        if state['status'] == 'completed' or time.time() > until:
            break
        time.sleep(max(1, min(600, until - time.time())))
    print(name, run, state['status'], state['conclusion'])
    if state['conclusion'] != 'success':
        return 1
    place = KEPT / name / run
    if not (place / f'{part}.sealed').exists():
        gh('run', 'download', run, '-R', REPO, '-n', part, '-D', str(place))
    out.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(sealed((place / f'{part}.sealed').read_bytes(), '-d'))) as tar:
        tar.extractall(out, filter='data')
    for said in sorted((out / 'out').glob('said-*.txt')) if part == 'out' else ():
        print(said.name, said.read_text()[-2500:])
    return 0


def main():
    verb, name, place, *rest = sys.argv[1:]
    if verb == 'send':
        marked = lambda sign: [w[1:] for w in rest if w.startswith(sign)]
        print(name, send(name, pathlib.Path(place).resolve(), marked('+'), [w for w in rest if w[0] not in '+@%'], (marked('@') or ['main'])[0], marked('%')))
    elif verb == 'get':
        return get(name, pathlib.Path(place).resolve(), float(rest[0]) if rest else 0)
    elif verb == 'clips':
        return get(name, pathlib.Path(place).resolve(), 0, 'clips')
    else:
        sys.exit('away.py send NAME FOLDER +PATH... [@COMMIT] [%JOB WHOSE SET TO READ] COMMAND... | get NAME OUT [MINUTES] | clips NAME OUT')


if __name__ == '__main__':
    sys.exit(main())
