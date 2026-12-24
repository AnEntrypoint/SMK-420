import json, pathlib, re, subprocess, sys

here = pathlib.Path(__file__).resolve().parent
PROVEN = here / 'proven.tsv'
REPOSITORY = 'AnEntrypoint/smk37-emulator'
SOURCE = 'crates/smk37-live/src/flash.rs'
COLUMNS = ('check', 'fault', 'repository', 'commit', 'run', 'ways')
TEXT = r'"((?:[^"\\]|\\.)*)"'


def gh(*words):
    return subprocess.run(['gh', *words], capture_output=True, text=True, check=True).stdout


def planted(source):
    named = dict(re.findall(rf'const (\w+): &str = {TEXT};', source))
    listed = re.search(r'const RESTORED_LINES: [^=]*= \[\n(.*?)\n\];', source, re.S)
    lines = re.findall(rf'^    \({TEXT}, ', listed[1], re.M) if listed else []
    listed_faults = re.search(r'const PLANTED: \[PlantedFault; (\d+)\]', source)
    if not listed_faults:
        sys.exit('no fault is planted in the source of this run')
    count = int(listed_faults[1])
    found = []
    for name, by in re.findall(rf'PlantedFault \{{ name: {TEXT}, named_by: ([^,]+),', source):
        place = re.fullmatch(r'RESTORED_LINES\[(\d+)\]\.0', by)
        found.append((lines[int(place[1])] if place else named[by] if by in named else by.strip('"'), name))
    if len(found) != count:
        sys.exit(f'{len(found)} faults read, {count} are planted')
    every = [named[n] for n in re.findall(r'\((\w+), [^)]*\)', re.search(r'let mut told: .*? = \[(.*?)\]\.into_iter', source, re.S)[1]) if n in named] + [named[n] for n in re.findall(r'told\.push\(\((\w+), ', source)] + lines
    return found, every


def main(run):
    told = json.loads(gh('run', 'view', run, '-R', REPOSITORY, '--json', 'status,conclusion,headSha'))
    if (told['status'], told['conclusion']) != ('completed', 'success'):
        sys.exit(f"run {run} proves nothing: {told['status']} {told['conclusion']}")
    source = gh('api', '-H', 'Accept: application/vnd.github.raw', f"repos/{REPOSITORY}/contents/{SOURCE}?ref={told['headSha']}")
    faults, every = planted(source)
    said = [(bool(re.search(r'\sok   ', line)), int(count)) for line, count in re.findall(r'^(.*faults_planted (\d+).*)$', gh('run', 'view', run, '-R', REPOSITORY, '--log'), re.M)]
    if not said or any(not right or count != len(faults) for right, count in said):
        sys.exit(f'run {run} does not name {len(faults)} faults on every way: {said}')
    before = PROVEN.read_text().splitlines()[1:] if PROVEN.exists() else []
    rows = {tuple(line.split('\t')[:2]): line for line in before}
    for by, name in faults:
        rows[f'flash: {by}', name] = '\t'.join((f'flash: {by}', name, REPOSITORY, told['headSha'][:7], run, str(len(said))))
    PROVEN.write_text('\n'.join(['\t'.join(COLUMNS), *(rows[key] for key in sorted(rows))]) + '\n')
    print(f'{len(faults)} faults named on each of {len(said)} ways, {len(rows)} lines now')
    for line in every:
        if f'flash: {line}' not in {check for check, _ in rows}:
            print('no planted fault\tflash:', line)


main(sys.argv[1])
