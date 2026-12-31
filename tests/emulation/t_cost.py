"""Cost of a block of each effect, worst case over random settings. Weighted: a divide or root takes 14 cycles on the M7, all else 1."""
from t_fx import *
import random,os
from capstone import *
md=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_MCLASS)
W={}
def weight(u,a,sz):
    w=W.get(a)
    if w is None:
        i=next(md.disasm(bytes(u.mem_read(a,sz)),a),None);w=14 if i and i.mnemonic.startswith(('vdiv','vsqrt','sdiv','udiv')) else 1;W[a]=w
    return w
def cost(typ,seeds=12,blocks=600):
    allc=[]
    for seed in range(seeds):
        r=random.Random(seed*10+typ);d=new();u=d.u;ps=d.sym['effect_param_set(unsigned int, unsigned int, signed char)'];BL=0x2000a000
        d.call(ps,0,0,typ);d.call(d.sym['effect_voices_set(unsigned int, bool)'],0,1);d.wf(0x20039680,65535.0)
        k=[127,127,127,127,127,127] if seed in(0,7) else [0]*6 if seed==1 else [64,36,127,64,(0,127)[seed>8],60] if seed in(2,3,8,9,10) else [r.randrange(128) for _ in range(6)]
        for i,x in enumerate(k):d.call(ps,0,i+1,x)
        for v in range(8):d.wi(0x20030a20+56*v+12,8 if v<6 else 0);d.wf(0x2002f3fc+4*v,1.0)
        for v in range(8):d.wf(0x2002fc60+440*v+140,[220.0,220.0,1760.0,7000.0][seed%4]*2**(v*.4))
        if seed>=6:        # all modulations at work
            for i in range(7,21,2):d.call(ps,0,i,r.randrange(1,39));d.call(ps,0,i+1,r.choice([-64,63,r.randrange(-64,64)]))
        c=[0,0]
        def hk(uc,a,sz,x):c[0]+=1;c[1]+=weight(uc,a,sz)
        for b in range(blocks):
            if seed>1 and b%60==0:d.call(ps,0,r.randrange(1,7),r.randrange(128))
            for v in range(6):
                for q in(0x2001dcc4,0x2001dc84,0x2001dc64):d.wf(q+4*v,.5)
                d.wf(0x2001dca4+4*v,0)
            u.mem_write(BL,(np.random.default_rng(b).random((8,16))*65535).astype('<u2').tobytes())
            m=b>200 and b%6==0
            if m:c[0]=c[1]=0;h=u.hook_add(UC_HOOK_CODE,hk);u.ctl_flush_tb()
            d.call(d.sym['effects_run'],BL)
            if m:u.hook_del(h);u.ctl_flush_tb();allc.append(tuple(c))
    a=np.array(allc);return a
if __name__=='__main__':
    N=['','Spiral','Crystal','Hall','Room'] if os.environ.get('REF') else ['','Carter','Grains','Hall','-','-','VocKeys','Water']
    for t in (map(int,os.environ["T"].split(",")) if "T" in os.environ else range(1,5)):
        a=cost(t);print(f'{N[t]:8s} instructions mean {a[:,0].mean():.0f} worst {a[:,0].max()}   weighted mean {a[:,1].mean():.0f} worst {a[:,1].max()}',flush=True)
