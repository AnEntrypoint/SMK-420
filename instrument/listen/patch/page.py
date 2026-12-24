import html
import importlib
import json
import pathlib
import sys

import gate
import loud
from bench import RATE, measured, render, save

PAGE = """<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>SMK-420: listen</title>
<style>body{font:17px/1.5 system-ui,sans-serif;max-width:44rem;margin:0 auto;padding:1.2rem;background:#111;color:#eee}audio{width:100%%;margin:.2rem 0 1rem}h2{margin-top:2.4rem}p{margin:.2rem 0}small{color:#aaa}</style>
<h1>SMK-420: listen</h1>%s</html>"""


def player(path, label, note=''):
    return f'<p><b>{html.escape(label)}</b> <small>{html.escape(note)}</small></p><audio controls preload="none" src="{html.escape(path)}"></audio>'


def main():
    out, blocks, report = pathlib.Path(sys.argv[1]), [], {}
    for name in sys.argv[2:]:
        module = importlib.import_module(name)
        groove, beats = module.groove(), module.BARS * 4
        folder = out / name
        folder.mkdir(parents=True, exist_ok=True)
        whole = render(groove, beats)
        found = {'whole': measured(whole)}
        files = [('whole', module.TITLE, module.WHAT, whole)]
        for part, title, what in module.PARTS:
            sound = render(groove, beats, part)
            found[part] = measured(sound)
            files.append((part.lower(), title, what, sound))
        for part, _, _, sound in files:
            save(folder / f'{part}.opus', sound)
            volume = loud.measure(sound, RATE)
            loud.save_mp3(folder / f'{part}.mp3', sound, RATE, loud.gain_for(volume))
        report[name] = found
        blocks.append(f'<h2>{html.escape(module.TITLE)}</h2>' + ''.join(player(f'{name}/{part}.mp3', title, what) for part, title, what, _ in files))
    (out / 'index.html').write_text(PAGE % ''.join(blocks))
    (out / 'measured.json').write_text(json.dumps(report, indent=1))
    print(json.dumps(report, indent=1))


if __name__ == '__main__':
    main()
