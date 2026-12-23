# SPDX-License-Identifier: GPL-3.0-only
import pathlib
import subprocess
import sys

import numpy as np
from scipy.signal import butter, sosfilt
R=44117.65
from nearer import DRUMS, STYLES, build

PROGRAMS = {q: build(pathlib.Path(sys.argv[1]), c) for q, c in zip(('pb', 'pa'), sys.argv[2:4])}
def get(q,kit,d,decay,vel=127):
    r=subprocess.run([PROGRAMS[q],'ring',str(kit),str(d),'6',str(vel),str(decay),'900'],capture_output=True)
    return np.frombuffer(r.stdout,np.float32).reshape(-1,2).astype(float).sum(1).reshape(6,-1), np.array(r.stderr.split(),int)
print('joins whose loudest ms stands out of the 20 ms around it more than anything does elsewhere in the same hits of either version, and lies above -60 dB of the hit')
seen=0; found=[]
for low in (1500,5000):
  sos=butter(4,low,'high',fs=R,output='sos')
  for name in ('rim','snare','clap','shaker','tom','open hat','ride'):
    for decay in (-1,12288,16383):
      for kit in range(6):
        d=DRUMS.index(name); at=[]; rest=[]
        for q in ('pb','pa'):
            x,j=get(q,kit,d,decay)
            peak=np.abs(x).max()
            for h in range(6):
                y=sosfilt(sos,x[h]); e=np.sqrt((y[:len(y)//44*44].reshape(-1,44)**2).mean(1))
                js={b*32//44+k for b in j[(j>=h*900)&(j<h*900+900)]-h*900 for k in (-1,0,1,2)}
                for i in range(20,len(e)-12):
                    ref=np.median(e[i-10:i+11])
                    if ref<1e-7 or e[i]<peak*1e-3: continue
                    v=(20*np.log10(e[i]/ref),20*np.log10(e[i]/peak),i,h)
                    (at if i in js else rest).append(v)
        seen+=len(at); top=max((v[0] for v in rest),default=0)
        found+=[(v[0]-top,*v,name,kit,decay,low) for v in at if v[0]>top]
for f in sorted(found,reverse=True)[:25]: print('  %.1f dB more than elsewhere: %.1f dB over its surroundings, %.0f dB under the peak, %d ms after hit %d: %s %s decay %s above %d Hz'%(f[0],f[1],-f[2],f[3],f[4],f[5],STYLES[f[6]],f[7],f[8]))
print(f'  {len(found)} of {seen} pieces of 1 ms beside a join')
print('closed hat, level of the 93..186 ms part against the peak, likeness there with 0..93 ms')
for kit in range(6):
  for decay in (-1,4000,8000,16383):
    r=[]
    for q in ('pb','pa'):
        x,_=get(q,kit,DRUMS.index('closed hat'),decay)
        h=x[0]; a,b=h[1024:4096],h[1024+4096:8192]
        r.append('%.1f dB like %.2f'%(20*np.log10(np.sqrt((b**2).mean())/np.sqrt((h[:1024]**2).mean())+1e-9),(a*b).sum()/np.sqrt((a**2).sum()*(b**2).sum()+1e-20)))
    print(STYLES[kit],decay,'after',r[0],'| before',r[1])
