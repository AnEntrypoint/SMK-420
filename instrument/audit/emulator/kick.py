import sys,wave,array,math
w=wave.open(sys.argv[1]);r=w.getframerate();c=w.getnchannels();n=w.getnframes()
a=array.array('h',w.readframes(n));x=[sum(a[i*c:i*c+c])/c for i in range(n)]
print(r,c,n/r,'s')
y=[];p=q=0.0;k=1-math.exp(-2*math.pi*90/r)
for v in x:
    p+=k*(v-p);q+=k*(p-q);y.append(q)
s=int(r*0.02)
e=[max(abs(v) for v in y[i:i+s]) for i in range(0,len(y)-s,s)]
for i in range(0,len(e),25): print(f"{i*20:6d} ms",' '.join(f"{v:5.0f}" for v in e[i:i+25]))
