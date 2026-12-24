import re

KEYS = {'low octave': range(1, 13), 'low c..a': range(1, 11), 'low white keys': (1, 3, 5, 6, 8, 10, 12), 'low black keys': (2, 4, 7, 9, 11)}

def parts_of(control):
    text = control.lower()
    for words, keys in KEYS.items():
        if text.startswith(words): return [f'L{k}' for k in keys] + [k.upper() for k in re.findall(r'k\d', text[len(words):])]
    if text.startswith('rate keys'): return [f'U{k}' for k in range(13, 21)]
    found = []
    for bank, first, last in re.findall(r'\b([kf])(\d)(?:-[kf](\d))?', text): found += [f'{bank.upper()}{n}' for n in range(int(first), int(last or first) + 1)]
    if text.endswith(', low a'): found.append('L10')
    return found
