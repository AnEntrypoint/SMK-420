import array
import sys

first, second = (array.array('h', open(path, 'rb').read()) for path in sys.argv[1:3])
if max(map(abs, first)) < 1000:
    sys.exit('the take is silent')


def apart(offset):
    pairs = zip(first[2 * max(0, -offset):], second[2 * max(0, offset):])
    return [abs(x - y) for x, y in pairs]


best = min(range(-96, 97), key=lambda offset: sum(apart(offset)[:40000]))
differences = apart(best)
print(f'frames {len(first) // 2} and {len(second) // 2}, shifted by {best}, compared {len(differences) // 2}: '
      f'samples that differ {sum(d != 0 for d in differences)}, largest difference {max(differences)}')
