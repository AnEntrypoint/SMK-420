import base64, sys, zlib
import numpy as np
rows, low = [], []
for line in open(sys.argv[1]):
    head, jobs, *tracks = line.split('|')
    h = [float(x) for x in head.split()]
    rows.append([round(h[1]), round(h[3]), round(h[4]), round(h[5]), round(h[6]), round(h[7])] + [round(float(x)) for x in jobs.split()] + [int(x) for t in tracks for x in t.split()])
    low.append(h[5] - h[4])
rows, low = np.array(rows, np.int32), np.array(low)
order = np.argsort(-low)
pick = np.unique(np.concatenate([order[:6000], np.random.default_rng(1).choice(len(rows), 14000, replace=False)]))
said = base64.b64encode(zlib.compress(rows[pick].T.astype('<i4').tobytes(), 9)).decode()
print('DATA', len(pick), rows.shape[1])
for at in range(0, len(said), 4000):
    print('B64', said[at:at + 4000])
