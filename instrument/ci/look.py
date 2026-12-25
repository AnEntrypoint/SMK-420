import re, sys
cost = {int(a, 16): (float(b), float(c)) for a, b, c in (l.split() for l in open(sys.argv[2]))}
name, held, whole = '', [], 0.0
def out():
    if whole > 3.0:
        print(f'=== {name} {whole:.1f}')
        print('\n'.join(held))
for line in open(sys.argv[1], errors='replace'):
    line = line.rstrip()
    if head := re.match(r'^([A-Za-z_][\w.]*):$', line):
        out()
        name, held, whole = head[1], [], 0.0
        continue
    m = re.match(r'\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)', line)
    if not m:
        if line.strip(): held.append('             ' + line.strip()[:80])
        continue
    t = cost.get(int(m[1], 16), (0, 0))
    whole += max(t)
    held.append(f'{m[1][-5:]} {t[0]:6.2f} {t[1]:6.2f} {m[2][:90]}')
out()
