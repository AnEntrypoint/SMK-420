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
for low in (1500,5000):
  sos=butter(4,low,'high',fs=R,output='sos')
  print('above',low,'Hz: loudest 1 ms at joins against the hit peak, and against the median of the 1 ms pieces within 20 ms (dB); last: same excess at random places, before worst')
  for name in ('tom','rim','clap'):
    for decay in (-1,0,8000,16383):
      for kit in (0,3):
        d=DRUMS.index(name)
        out=[]
        for q in ('pb','pa'):
            x,j=get(q,kit,d,decay)
            exc=[];lev=[];oth=[]
            peak=np.abs(x).max()
            for h in range(6):
                y=sosfilt(sos,x[h]); e=np.sqrt((y[:len(y)//44*44].reshape(-1,44)**2).mean(1))
                js=set()
                for b in j[(j>=h*900)&(j<h*900+900)]-h*900:
                    js.update((b*32//44,b*32//44+1))
                for i in range(60,len(e)-12):
                    ref=np.median(e[i-10:i+11])
                    if ref<1e-7: continue
                    v=(20*np.log10(e[i]/ref),20*np.log10(e[i]/peak+1e-12),i)
                    (exc if i in js else oth).append(v)
            out.append((max(exc) if exc else None,max(oth) if oth else None, max((v[1] for v in exc+oth),default=None)))
        f=lambda v:'-' if v is None else '%.1f dB over, at %.0f dB, %d ms'%v
        print(name,STYLES[kit],'decay',decay,'joins',f(out[0][0]),'| other',f(out[0][1]),'| before',f(out[1][1]))
print('closed hat, level of the 93..186 ms part against the peak, likeness there with 0..93 ms')
for kit in range(6):
  for decay in (-1,4000,8000,16383):
    r=[]
    for q in ('pb','pa'):
        x,_=get(q,kit,DRUMS.index('closed hat'),decay)
        h=x[0]; a,b=h[1024:4096],h[1024+4096:8192]
        r.append('%.1f dB like %.2f'%(20*np.log10(np.sqrt((b**2).mean())/np.sqrt((h[:1024]**2).mean())+1e-9),(a*b).sum()/np.sqrt((a**2).sum()*(b**2).sum()+1e-20)))
    print(STYLES[kit],decay,'after',r[0],'| before',r[1])
