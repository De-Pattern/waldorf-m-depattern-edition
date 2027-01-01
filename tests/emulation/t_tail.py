"""The step in the output of the effect when (a) the sound changes to one with another effect, (b) the effect voices are given back (tail cut)."""
from t_fx import *
import numpy as np,sys
def run(typ,knobs,event,secs=2.0,at=1.0):
    d=new();u=d.u;ps=d.sym['effect_param_set(unsigned int, unsigned int, signed char)'];vs=d.sym['effect_voices_set(unsigned int, bool)']
    for i,x in enumerate(knobs):d.call(ps,0,i+1,x)
    d.call(ps,0,0,typ);d.call(vs,0,1);d.wf(0x20039680,65535.0);BL=0x2000a000
    for v in range(8):
        d.wi(0x20030a20+56*v+12,8 if v==0 else 0);d.w8(0x20018008+36*v+0x20,0)
        d.wf(0x2001dcc4+4*v,1.0);d.wf(0x2001dca4+4*v,0);d.wf(0x2002f3fc+4*v,1.0);d.wf(0x2001dc84+4*v,.35);d.wf(0x2001dc64+4*v,.35)
    t=np.arange(int(FS*.8))/FS;sig=(2*((t*110)%1)-1+(2*((t*165)%1)-1)*.7)*.4
    N=int(FS*secs)//16;out=[];ev=int(at*FS)//16
    for b in range(N):
        if b==ev:
            if event=='type':d.call(ps,0,0,1 if typ!=1 else 3)
            if event=='off':d.call(vs,0,0)
        d.wf(0x2001dcc4,1.0);d.wf(0x2001dca4,0);d.wf(0x2001dc84,.35);d.wf(0x2001dc64,.35)
        if 16*b+16<=len(sig):x=np.clip(32767+sig[16*b:16*b+16]*24575,0,65535).astype('<u2')
        else:x=np.full(16,32767,'<u2');d.wi(0x20030a20+12,0)
        blk=x.tobytes()+np.full(16*7,32767,'<u2').tobytes();u.mem_write(BL,blk);d.call(d.sym['effects_run'],BL)
        out.append((np.frombuffer(bytes(u.mem_read(BL+32*6,64)),'<u2').astype(float).reshape(2,16)-32767)/24575)
    o=np.concatenate(out,1);k=ev*16;j=abs(np.diff(o,axis=1))
    before=j[:,k-4000:k-64].max();atev=j[:,k-32:k+16*40].max();lvl=abs(o[:,k-400:k]).max()
    return lvl,before,atev
for nm,typ,k in(('Hall',3,(80,90,64,0,64,0)),('Hall endless',3,(64,127,127,0,64,0)),('Trap',1,(110,110,127,0,30,100)),('Grains',2,(100,110,127,64,0,64))):
    for ev in('type','off'):
        a=run(typ,k,ev);print('%-13s %-5s level of the tail %.3f, largest step between two samples before %.3f, at the event %.3f = %.1f times'%(nm,ev,*a,a[2]/max(a[1],1e-9)),flush=True)
