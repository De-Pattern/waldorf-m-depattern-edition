"""Multi with two parts on two outputs, both with an effect: what comes out where."""
import sys;IMG=sys.argv[1] if len(sys.argv)>1 else 'dsp_new.bin';sys.argv=['x']
from synth import *
s=Synth(IMG)
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()};s.send(*F['start']);s.send(*[bytes([f[0],1,f[2],f[3]]) for f in F['start'] if f[0] in(10,11,23,37,13,14) and f[1]==0])
I=lambda p,i,v:bytes([10,p,i,v]);E=lambda p,k,v:bytes([37,p,k,v&255])
VS=s.sym['voice_state']
def aux():return [s.u.mem_read(VS+36*v+AUX,1)[0] for v in range(8)]
AUX=0
s.send(bytes([38,0,1,0]),*[bytes([18,v,0 if v in(0,6,7) else 1,0]) for v in range(8)],bytes([22,0,0,0]),bytes([22,1,1,0]))
print('aux output of each voice',aux())
def level(mix,part=1,n=12):
    for p in(0,1):s.send(*[E(p,k,v) for k,v in((1,80),(2,60),(3,mix),(4,64),(5,64),(6,64),(0,1))])
    v=0 if part==0 else 1
    s.send(*on(v,60))
    a=np.zeros(8);
    for b in range(n):
        d,l,r,_=s.block()
        if b>5:a+=(d-d.mean(0)).std(0)*np.maximum(l,r)
    s.send(*off(v,60))
    for _ in range(4):s.block()
    return a/(n-6)
V=[]
for mix in(0,64,96,127):
    a=level(mix);V.append((a[1],a[6]+a[7]));print('MIX',mix,'part 2 on its own output %.1f, effect on the output of part 1 %.1f'%(a[1]/1e3,(a[6]+a[7])/1e3))
own=level(127,0);print('part 1 through its effect %.1f'%((own[6]+own[7])/1e3))
print('a part on another output stays whole there:',min(v[0] for v in V)>.9*V[0][0] and max(v[1] for v in V)<.02*V[0][0],'the part of the effect plays through it:',own[6]+own[7]>.2*V[0][0])
