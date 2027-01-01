import json
import pathlib
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np

here = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent)]
sys.dont_write_bytecode = True
import more
from bench import WORK, apart, even, print_of
from gate import loudest

HOLD, ENDS, REST, MOST = {'bass': 300, 'lead': 500, 'stab': 250, 'pad': 2000}, (0, 16383), 8192, 9
LEAST, LOUDER = 1.5, 4.0


def heard(number, sound, energy):
    note = sound.get('note', sum(sound['range']) // 2)
    said = subprocess.run([WORK / 'energy', str(number), str(note), str(HOLD[sound['kind']]), str(energy)], capture_output=True, check=True).stdout
    return np.frombuffer(said, np.float32).reshape(-1, 2)[4096:]


def ends(given):
    name, number, sound = given
    rest, *far = (heard(number, sound, energy) for energy in (REST, *ENDS))
    own, mine = loudest(rest), print_of(even(rest))
    return name, [round(float(loudest(h) - own), 1) for h in far], [float(round(apart(print_of(even(h)), mine), 1)) for h in far]


def main():
    path, writes = here / 'energy.json', '--write' in sys.argv
    trims, numbers, bad = json.loads(path.read_text()) if path.exists() else {}, more.numbers('sounds'), []
    WORK.mkdir(parents=True, exist_ok=True)
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-o', WORK / 'energy', here / 'energy.c', '-lm'], check=True)
    with ThreadPoolExecutor(4) as pool:
        for name, louder, changed in pool.map(ends, [(n, numbers[n], s) for n, s in more.every('sounds').items() if n in numbers]):
            if max(map(abs, louder)) > LOUDER or min(changed) < LEAST:
                bad.append(f'{name}: {louder} dB louder, {changed} away')
            trims[name] = [max(-MOST, min(MOST, round(was - by))) for was, by in zip(trims.get(name, (0, 0)), louder)]
    if writes:
        path.write_text('{\n' + ',\n'.join(f' {json.dumps(n)}: {json.dumps(t)}' for n, t in trims.items()) + '\n}\n')
    print('\n'.join([*bad, f'energy: {len(trims)} sounds, {len(bad)} too loud, too faint or too little changed at an end']))
    return bool(bad) and not writes


if __name__ == '__main__':
    sys.exit(main())
