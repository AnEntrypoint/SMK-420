import html
import importlib
import json
import pathlib
import sys

import gate
import loud
from bench import DRUM, KNOB, PART, RATE, TOP, Groove, render
from gate import FAMILIES, KINDS
from kits import struck

TITLES = {'psy': 'PSY', 'psydub': 'PSYDUB', 'roots': 'ROOTS', 'deep': 'DEEP'}
KIND_TITLES = {'bass': 'Basses', 'lead': 'Leads', 'stab': 'Stabs', 'pad': 'Pads'}
FIGURE = {
    'bass': ((0, 1.5, 0), (2, .25, 0), (2.5, .25, 0), (3, .5, 7), (4, .25, 0), (4.5, .25, 3), (5, .25, 0), (5.5, .5, -2), (6, 1.8, 0)),
    'lead': ((0, 1.5, 0), (2, .25, 3), (2.5, .25, 7), (3, .75, 5), (4, .25, 0), (4.5, .5, 10), (5.5, .25, 7), (6, 1.8, 12)),
    'stab': ((0, .25, 0), (0, .25, 7), (1.5, .25, 0), (1.5, .25, 7), (3, 1, -2), (3, 1, 5), (4.5, .25, 0), (4.5, .25, 10), (6, 1.8, 3), (6, 1.8, 10)),
    'pad': ((0, 3.8, 0), (0, 3.8, 7), (4, 3.8, -2), (4, 3.8, 5), (4, 3.8, 12))}
STRENGTH = {'soft': 45, 'hard': 118, 'dials': 96}


def figure(name, sound, way):
    track, middle = PART[sound['kind']], sound.get('note', sum(sound['range']) // 2)
    bpm = sound.get('bpm', 120)
    g, ready = Groove('page-' + name.replace(' ', '-'), bpm), bpm / 60
    g.voice(track, sound['patch'])
    if 'moves' in sound:
        g.moves(track, sound['moves'])
    notes = sound.get('figure', FIGURE[sound['kind']])
    turns = 2 if way == 'dials' else 1
    for turn in range(turns):
        g.notes(track, [(ready + turn * 8 + beat, length, middle + up, STRENGTH[way]) for beat, length, up in notes])
    if way == 'dials':
        for dial, points in sound['wild'].items():
            g.line(track, dial, [(ready + beat, round(TOP * value)) for beat, value in points])
    return render(g, ready + 8 * turns, sound['kind'], tail=2)[RATE:]


def hits(name, kit, drum):
    return struck(name, kit, drum, (105, 105, 30, 55, 80, 105, 127), 1)


def keep(path, sound):
    path.parent.mkdir(parents=True, exist_ok=True)
    found = loud.measure(sound, RATE)
    loud.save_mp3(path, sound, RATE, min(-18.0 - found['integrated'], -1.5 - found['peak']))


def plain(name):
    return '-'.join(''.join(c if c.isalnum() else ' ' for c in name.lower()).split())


def button(path, label, title):
    return f'<button type="button" class="play" data-src="{html.escape(path)}" aria-label="{html.escape(title)}: {html.escape(label)}">{html.escape(label)}</button>'


def marks(key):
    return '<span class="marks" role="group" aria-label="Your answer">' + ''.join(f'<button type="button" class="mark" data-key="{html.escape(key)}" data-mark="{m}" aria-pressed="false">{t}</button>' for m, t in (('yes', 'Yes'), ('no', 'No'), ('more', 'More like this'))) + '</span>'


def card(key, name, job, buttons):
    return f'<article><h4>{html.escape(name)}</h4><p>{html.escape(job)}</p><div class="plays">{buttons}</div>{marks(key)}</article>'


def passed():
    file = gate.FOLDER.parent / 'list.json'
    if not file.exists():
        file = pathlib.Path(__file__).parent / 'list.json'
    listed = json.loads(file.read_text())
    sounds = {f: {e['name'] for e in listed['sounds'] if e['family'].lower() == f and e['state'] == 'passed'} for f in FAMILIES}
    kits = {f: {e['name'] for e in listed['kits'] if e['family'].lower() == f and e['state'] == 'passed'} for f in FAMILIES}
    return sounds, kits


def main():
    out, asked = pathlib.Path(sys.argv[1]), sys.argv[2:] or FAMILIES
    out.mkdir(parents=True, exist_ok=True)
    blocks, links = [], []
    passed_sounds, passed_kits = passed()
    for family in FAMILIES:
        if family not in asked or not (gate.FOLDER / f'{family}.py').exists():
            continue
        module, title = importlib.import_module(family), TITLES[family]
        links.append(f'<a href="#{family}">{title}</a>')
        parts = [f'<section id="{family}"><h2>{title}</h2>']
        for kind in KINDS:
            cards = []
            for name, sound in module.SOUNDS.items():
                if sound['kind'] != kind or name not in passed_sounds[family]:
                    continue
                buttons = ''
                for way, label in (('soft', 'Soft'), ('hard', 'Hard'), ('dials', 'Dials')):
                    path = f"{family}/{name.replace(' ', '-').lower()}-{way}.mp3"
                    keep(out / path, figure(name, sound, way))
                    buttons += button(path, label, name)
                cards.append(card(f'{title} {name}', name, sound['job'], buttons))
            if cards:
                parts.append(f'<h3>{KIND_TITLES[kind]}</h3><div class="wall">{"".join(cards)}</div>')
        cards = []
        for name, kit in getattr(module, 'KITS', {}).items():
            if name not in passed_kits[family]:
                continue
            buttons = ''
            for drum in (d for d in kit['drums'] if 'SND_' + d in DRUM):
                label = kit.get('names', {}).get(drum, drum.replace('_', ' ').capitalize())
                path = f"{family}/kit-{plain(name)}-{plain(label)}.mp3"
                keep(out / path, hits(name, kit, drum))
                buttons += button(path, label, name)
            cards.append(card(f'{title} kit {name}', name, kit['job'], buttons))
        if cards:
            parts.append(f'<h3>Kits</h3><div class="wall wide">{"".join(cards)}</div>')
        blocks.append(''.join(parts) + '</section>')
    (out / 'index.html').write_text((pathlib.Path(__file__).parent / 'page.html').read_text().replace('{{LINKS}}', ' '.join(links)).replace('{{WALL}}', ''.join(blocks)))
    print(json.dumps({'files': len(list(out.rglob('*.mp3'))), 'families': links}))


if __name__ == '__main__':
    main()
