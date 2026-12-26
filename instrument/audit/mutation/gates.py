import pathlib, shutil, subprocess, sys, tempfile

import numpy as np

root = pathlib.Path(__file__).resolve().parents[2]
wrong = 0


def expect(what, red, code):
    global wrong
    good = (code != 0) == red
    wrong += not good
    print(f'{"ok  " if good else "FAIL"} {what}: exit {code}')


def cases_with(change):
    with tempfile.TemporaryDirectory() as place:
        folder = pathlib.Path(place) / 'cases'
        shutil.copytree(root / 'cases', folder)
        for beside in ('sound', 'controls'):
            (folder.parent / beside).symlink_to(root / beside)
        change(folder)
        return subprocess.run([sys.executable, '-I', folder / 'check.py', folder], capture_output=True).returncode


def replace(name, old, new):
    def change(folder):
        file = folder / name
        text = file.read_text()
        assert old in text, old
        file.write_text(text.replace(old, new, 1))
    return change


expect('cases/check.py, untouched', False, cases_with(lambda f: None))
expect('cases/check.py, an unknown line', True, cases_with(replace('1-power-on.case', 'note sound', 'note sounds nice')))
expect('cases/check.py, a sound nobody recorded', True, cases_with(replace('1-power-on.case', 'cut quieter than open', 'cut quieter than nothing')))
expect('cases/check.py, a judged name nobody recorded', True, cases_with(replace('1-power-on.case', 'before silent', 'elsewhere silent')))
expect('cases/check.py, a row without a case', True, cases_with(lambda f: (f / 'rows.txt').write_text((f / 'rows.txt').read_text() + '\nk9')))
expect('cases/check.py, a case that covers a row and checks nothing', True, cases_with(lambda f: (f / 'zz.case').write_text('case checks-nothing\ncovers k5\nin S\nwait 100\n')))
expect('cases/check.py, ready.txt names a case that is not there', True, cases_with(lambda f: (f / 'ready.txt').write_text('no-such-case\n')))

with tempfile.TemporaryDirectory() as place:
    a, b = pathlib.Path(place) / 'a', pathlib.Path(place) / 'b'
    a.mkdir(), b.mkdir()
    tone = np.repeat(np.sin(np.arange(44100) * 0.05).astype(np.float32) * 0.3, 2)
    tone.tofile(a / 'x.f32')
    (tone * 0).tofile(b / 'x.f32')
    expect('sound/null.py, the new sound is silence', True, subprocess.run([sys.executable, root / 'sound/null.py', a, b], capture_output=True).returncode)
    np.full(88200, np.nan, np.float32).tofile(b / 'x.f32')
    expect('sound/null.py, the new sound is not a number', True, subprocess.run([sys.executable, root / 'sound/null.py', a, b], capture_output=True).returncode)

firmware = (root.parent / '.github/workflows/firmware.yml').read_text()
for part in ('sound', 'screen', 'controls'):
    expect(f'firmware.yml builds again when instrument/{part} changes', False, 0 if f"instrument/{part}/*" in firmware or "'instrument/**'" in firmware else 1)
print(f'{wrong} gates do not hold')
sys.exit(wrong > 0)
