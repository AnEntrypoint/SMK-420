import pathlib, re, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parents[3]
controls = root / 'instrument/controls'
red = False
for name, pays in (('without the turn of the link', 'pays(); '), ('with the turn of the link', 'link_pays_owed(&instrument.link); pays(); ')):
    text = (root / 'instrument/audit/static/stall.c').read_text()
    text = text.replace('PAYS\n', re.search(r'^static void link_pays\(void\)\n.*?^}\n', (root / 'firmware/src/instrument.c').read_text(), re.M | re.S)[0])
    assert text.count('pays(); reads(&ports[0], 16); if') == 1
    text = text.replace('pays(); reads(&ports[0], 16); if', pays + 'reads(&ports[0], 16); if')
    text = re.sub(r'^        pays\(\);$', '        ' + pays, text, flags=re.M)
    with tempfile.TemporaryDirectory() as folder:
        source = pathlib.Path(folder) / 'stall.c'
        source.write_text(text)
        subprocess.run(['gcc', '-std=gnu11', '-O1', '-w', f'-I{controls}', '-o', f'{folder}/stall', str(source), '-lm'], check=True)
        done = subprocess.run([f'{folder}/stall'], capture_output=True, text=True)
    print(f'== {name}: exit {done.returncode}\n{done.stdout}')
    red |= name.startswith('with ') and 'hang for good' in done.stdout and any(l.startswith('RED') for l in done.stdout.splitlines() if 'hang for good' in l)
sys.exit(red)
