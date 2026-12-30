from t_loop import *
import random
worst=0
for seed in range(25):
    r=random.Random(seed);p={21:r.choice([0,127,r.randrange(128)])};p.update({i:r.choice([-64,63,0,r.randrange(-64,64)]) for i in range(22,28)})
    d=setup(p);A,F=0x080aef04,0x080aeed8;lo,hi=1,0
    lev=[r.random() for _ in range(4)]
    d.wi(FRE+8,4)
    for i in range(4):d.wf(FRE+12+4*i,r.uniform(.001,.2));d.wf(FRE+28+4*i,lev[i])
    d.wf(FRE+0x30,.01);d.wf(FRE+0x34,lev[0])
    d.u.mem_write(WAV+8,struct.pack('<H',8))
    for i in range(8):d.wf(WAV+12+4*i,r.uniform(.001,.2));d.wf(WAV+0x2c+4*i,r.random())
    d.wf(WAV+0x50,.02);d.wf(WAV+0x54,d.rf(WAV+0x2c))
    for i in range(700):
        if i%r.choice([37,90,140])==0:
            a=[r.random()*.6 for _ in range(4)]
            d.call(m(d,A,7),AMP,r.randrange(3),f=a);d.call(m(d,F,7),FIL,r.randrange(3),f=[r.random()*.3]+a)
            k=r.choice([2,3,6,6]);d.call(m(d,A,k),AMP);d.call(m(d,F,k),FIL)
        v=tick(d);assert np.isfinite(v).all() and min(v)>=-1e-4 and max(v)<=1.0001,(seed,i,v,p)
print('envelopes: 25 random players with random curves, all levels between 0 and 1')
