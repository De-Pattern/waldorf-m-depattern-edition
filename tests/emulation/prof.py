"""Where the time of VocKeys goes: instructions by symbol/line in one block."""
from t_cost import *
from collections import Counter
import subprocess
d=new();u=d.u;ps=d.sym['effect_param_set(unsigned int, unsigned int, signed char)'];BL=0x2000a000
T=int(os.environ.get('T','6'))
d.call(ps,0,0,T);d.call(d.sym['effect_voices_set(unsigned int, bool)'],0,1);d.wf(0x20039680,65535.0)
for i,x in enumerate([90,60,64,80,int(os.environ.get('C','90')),60]):d.call(ps,0,i+1,x)
for v in range(8):d.wi(0x20030a20+56*v+12,8 if v<6 else 0);d.wf(0x2002f3fc+4*v,1.0);d.wf(0x2002fc60+440*v+140,220.0*2**(v*.4))
C=Counter()
def hk(uc,a,sz,x):C[a]+=weight(uc,a,sz)
for b in range(301):
    for v in range(6):
        for q in(0x2001dcc4,0x2001dc84,0x2001dc64):d.wf(q+4*v,.5)
        d.wf(0x2001dca4+4*v,0)
    u.mem_write(BL,(np.random.default_rng(b).random((8,16))*65535).astype('<u2').tobytes())
    if b==300:h=u.hook_add(UC_HOOK_CODE,hk);u.ctl_flush_tb()
    d.call(d.sym['effects_run'],BL)
syms=sorted((a,n) for n,a in d.sym.items());import bisect
S=Counter()
for a,c in C.items():
    i=bisect.bisect([s[0] for s in syms],a|1)-1;S[syms[i][1][:60]]+=c
for n,c in S.most_common(12):print(c,n)
# runs of equal count
L=sorted(C.items());out=[];
P=subprocess.run
prev=None
for a,c in L:
    if prev and a-prev[1]<=4 and c==prev[2]:prev[1]=a;prev[3]+=1
    else:
        if prev:out.append(prev)
        prev=[a,a,c,1]
out.append(prev)
for p in sorted(out,key=lambda p:-p[2]*p[3])[:70]:print(hex(p[0]),hex(p[1]),'x',p[2],'n',p[3],'=',p[2]*p[3])
