from t_fx import *
import random
def fx(seed,blocks=2500):
    rnd=random.Random(seed);d=new();u=d.u;ps=d.sym['effect_param_set(unsigned int, unsigned int, signed char)']
    d.call(d.sym['effect_voices_set(unsigned int, bool)'],0,1);d.wf(0x20039680,65535.0);BL=0x2000a000
    ring=[(0x200353fc,16384),(0x20030e2c+2048,14336),(0x20039726+2,16384),(0x20012000,16384)]
    ok=ring+[(0x20016000,0x2000),(BL,256),(0x2000e000,0x1000),(0x2001dc64,128)]
    bad=[]
    def w(uc,acc,a,n,v,x):
        if not any(s<=a and a+n<=s+l for s,l in ok):bad.append((hex(a),hex(uc.reg_read(UC_ARM_REG_PC))))
    def rdh(uc,acc,a,n,v,x):
        if not(a<0x10000 or 0x08000000<=a<0x080c0000 or 0x20000000<=a<0x20040000):bad.append(('read',hex(a)))
    typ=0;mx=0
    for v in range(8):
        d.wi(0x20030a20+56*v+12,8 if v<6 else 0);d.wf(0x2002f3fc+4*v,1.0)
    hs=[u.hook_add(UC_HOOK_MEM_WRITE,w),u.hook_add(UC_HOOK_MEM_READ,rdh)]
    for b in range(blocks):
        if b%600==0:typ=rnd.randrange(1,8);d.call(ps,0,0,typ)
        if b%5==0:d.call(ps,0,rnd.randrange(1,7),rnd.choice([0,127,rnd.randrange(128),64]))
        if b%40==0:d.call(ps,0,rnd.choice([7,9,11,13,15,17,19]),rnd.randrange(39));d.call(ps,0,rnd.choice([8,10,12,14,16,18,20]),rnd.randrange(-64,64))
        for v in range(6):
            d.wf(0x2001dcc4+4*v,rnd.random());d.wf(0x2001dca4+4*v,rnd.random());d.wf(0x2001dc84+4*v,rnd.random());d.wf(0x2001dc64+4*v,rnd.random())
        x=(np.random.default_rng(seed*9999+b).random((6,16))*65535).astype('<u2');u.mem_write(BL,x.tobytes()+bytes([255,127])*32)
        d.call(d.sym['effects_run'],BL)
        st=np.frombuffer(bytes(u.mem_read(d.sym['(anonymous namespace)::ram'] if False else 0x20016000,0x300)),'<f4')
        o=np.array(d.rf(0x2001dc84+24,2)+d.rf(0x2001dc64+24,2));mx=max(mx,np.abs(o[np.isfinite(o)]).max())
        assert not bad,(typ,b,bad[:4])
        if not np.isfinite(o).all():raise SystemExit(('nan',typ,b))
    # still alive: a quiet input dies away and a note comes through
    return mx
for s in range(12):fx(s)
print('effects: 12 random runs of 1 s each, no stray write, no bad value')
# time swept all the while, Carter must keep sounding
t=np.arange(FS*2)/FS;sig=np.sign(np.sin(2*np.pi*220*t))*.3
o,_=run(1,(100,90,127,0,20,60),sig,seq=lambda b:[(1,int(90+30*np.sin(b/60)))]);q,_=run(1,(100,90,127,0,20,60),sig)
print('Carter with Time moving: rms',np.sqrt((o[:,FS:]**2).mean()).round(3),'still',np.sqrt((q[:,FS:]**2).mean()).round(3))
# vocoder: harmonics on the carrier, formant moves the balance
hold=(2*((t*110)%1)-1)*.4
for f in(30,64,98):
    o,_=run(4,(57,40,127,f,0,0),hold);x=np.abs(np.fft.rfft(o[0,FS:]*np.hanning(FS)));fr=np.arange(len(x));pk=[int(i) for i in np.argsort(x)[::-1][:1]];print('vocoder note 57 (220 Hz), formant',f-64,'strongest at',pk,'centroid',int((x*fr).sum()/x.sum()))
