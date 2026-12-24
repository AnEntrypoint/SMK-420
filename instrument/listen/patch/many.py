import concurrent.futures
import importlib
import json
import os
import pathlib
import sys

import numpy as np

import gate
import kits
import page


def plain(value):
    if isinstance(value, dict):
        return {k: plain(v) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [plain(v) for v in value]
    return value.item() if isinstance(value, np.generic) else value


def sound(job):
    module, name, out, quick = job
    made = importlib.import_module(module).SOUNDS[name]
    try:
        wrong, found = gate.judged(name, made | ({'dials': ()} if quick else {}))
        for way in ('soft', 'hard') if quick else ('soft', 'hard', 'dials'):
            page.keep(out / module / f'{page.plain(name)}-{way}.mp3', page.figure(name, made, way))
    except Exception as trouble:
        return name, {'wrong': [repr(trouble)]}
    return name, {'wrong': wrong} | plain(found)


def kit(job):
    module, name, out = job
    made = importlib.import_module(module).KITS[name]
    try:
        wrong, found, _ = kits.judged(name, made)
        for drum in made['drums']:
            page.keep(out / module / f'kit-{page.plain(name)}-{drum.lower()}.mp3', page.hits(name, made, drum))
    except Exception as trouble:
        return name, {'wrong': [repr(trouble)]}
    return name, {'wrong': wrong} | plain(found)


def main():
    words, quick = [w for w in sys.argv[1:] if w != '--quick'], '--quick' in sys.argv
    module, only, out = words[0], words[1:], pathlib.Path(os.environ.get('OUT', 'out'))
    source = importlib.import_module(module)
    chosen = lambda table: [n for n in table if not only or n in only]
    with concurrent.futures.ProcessPoolExecutor(os.cpu_count()) as pool:
        sounds = dict(pool.map(sound, [(module, n, out, quick) for n in chosen(getattr(source, 'SOUNDS', {}))]))
        drums = dict(pool.map(kit, [(module, n, out) for n in chosen(getattr(source, 'KITS', {}))]))
    out.mkdir(parents=True, exist_ok=True)
    (out / f'{module}.json').write_text(json.dumps({'sounds': sounds, 'kits': drums}, indent=1))
    for name, found in (sounds | drums).items():
        print(f"{name}: {'; '.join(found['wrong']) or 'ok'}")


if __name__ == '__main__':
    main()
