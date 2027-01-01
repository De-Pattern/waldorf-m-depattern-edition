"""The warps in the whole DSP: what each costs against 1.3.0, and for Mask and PD the level, what is not a harmonic (aliasing), and the sound at 0."""
import sys
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
REF=('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf');NEW=('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf')
class W:
    def __init__(s,img,engine,smooth=0):
        s.s=Synth(*img);TG[0]=0;s.s.send(*F['start'],*F['pluck'],bytes([14,0,engine,0]),bytes([14,0,engine,0]),bytes([10,0,0,engine]),*[bytes([11,0,i,64]) for i in(10,11,13,14,19,20,25,26,2,4)],bytes([11,0,9,0]),bytes([11,0,W.LEVEL2,0]));s.on=None
        for _ in range(60):s.s.block()
    def set(s,m1,a1,m2=0,a2=0):s.s.send(bytes([10,0,110,m1]),bytes([10,0,111,m2]),bytes([11,0,1,a1]),bytes([11,0,W.A2,a2]))
    def play(s,note):s.s.send(*[bytes([7,0,s.on,0])] if s.on else []);s.s.send(*on(0,note));s.on=note
    def blocks(s,n):return np.concatenate([s.s.block()[0][:,0] for _ in range(n)]).astype(float)
    def cost(s):
        """Weighted instructions of the dearest warp_voice in some blocks, voice 0."""
        a=s.s.sym['warp_voice'];c=[0,0,0];W={}
        from capstone import Cs,CS_ARCH_ARM,CS_MODE_THUMB,CS_MODE_MCLASS
        md=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_MCLASS)
        def hk(u,ad,n,x):
            if ad==a:c[0]=0;c[1]=u.reg_read(UC_ARM_REG_LR)&~1
            if not c[1]:return
            if ad==c[1]:c[2]=max(c[2],c[0]);c[1]=0;return
            w=W.get(ad)
            if w is None:
                i=next(md.disasm(bytes(u.mem_read(ad,n)),ad),None);w=W[ad]=14 if i and i.mnemonic.startswith(('vdiv','vsqrt','sdiv','udiv')) else 1
            c[0]+=w
        h=s.s.u.hook_add(UC_HOOK_CODE,hk);s.s.u.ctl_flush_tb();s.s.block();s.s.block();s.s.u.hook_del(h);s.s.u.ctl_flush_tb();return c[2]
W.LEVEL2=28;W.A2=int(__import__('re').search(r'SF_WAVE2_METAPARAM = (\d+)',open('/home/claude/m/te/include/dsp/part_float_params.h').read())[1])
def split(x,f):
    """Level, and the part of the energy that is not a multiple of f."""
    x=x-x.mean();n=len(x);X=np.abs(np.fft.rfft(x*np.blackman(n)))**2;k=np.arange(len(X))*40000/n;d=abs(k/f-np.round(k/f))*f;use=k>f/2
    return np.sqrt((x**2).mean()),10*np.log10(X[use&(d>4*40000/n)].sum()/X[use].sum()+1e-12)
MASK,PD,CLOUD=18,19,20
DEAREST=7127        # Bend in the Classic engine of 1.3.0, the same way measured (python3 t_warp.py ref)
def fuzz(e,seed,blocks=260):
    """Random warps, amounts, notes, hard sync, FM, sources: no fault, no bad value, never stuck."""
    import random
    r=random.Random(seed);w=W(NEW,e);s=w.s;s.send(bytes([11,0,W.LEVEL2,100]));still=0;n=0
    for b in range(blocks):
        k=r.randrange(8)
        if k<2:s.send(bytes([10,0,110+k,r.choice((MASK,PD,CLOUD,CLOUD,r.randrange(26)))]))
        elif k==2:s.send(bytes([11,0,r.choice((1,W.A2)),r.randrange(128)]))
        elif k==3:s.send(bytes([10,0,r.choice((2,4)),r.randrange(39)]),bytes([11,0,r.choice((2,4)),r.randrange(128)]))
        elif k==4:
            v=r.randrange(6);s.send(bytes([7,v,w.on or 60,0]),*on(v,r.randrange(12,121)))
        elif k==5:s.send(bytes([11,0,r.choice((9,12,105,87,W.LEVEL2)),r.randrange(128)]))
        elif k==6:s.send(bytes([10,0,r.choice((1,108,8)),r.randrange(2)]))
        d,l,g,x=s.block();n+=1
        assert np.isfinite(np.concatenate([l,g,x])).all(),('bad level',e,seed,b)
        assert not s.st['bad'],s.st['bad']
    return n
if __name__=='__main__':
    if 'ref' in sys.argv:
        for e in(0,1):
            w=W(REF,e);c=[]
            for note in(40,76,100):
                w.play(note)
                for m in range(1,18):w.set(m,100,m,100);w.blocks(8);c.append(w.cost())
            print('1.3.0 engine',e,'dearest',max(c))
        sys.exit()
    top=0;alias=[-200,-200];lev=[];same=True;far=[]
    for e in(0,1):
        w=W(NEW,e)
        for note in(40,76,100):
            w.play(note)
            for m,A in((MASK,(3,33,90,96,127)),(PD,(100,127)),(CLOUD,(20,64,127))):
                for a in A:w.set(m,a,m,a);w.blocks(8);top=max(top,w.cost())
        for note in(45,57,81,93):
            w.play(note);w.set(0,0);w.blocks(12);x=w.blocks(100);n=1<<20;X=np.abs(np.fft.rfft((x-x.mean())*np.blackman(len(x)),n));f=X.argmax()*40000/n
            r0,_=split(x[-3072:],f);S=lambda y:np.abs(np.fft.rfft((y-y.mean())*np.blackman(len(y))));base=S(x[-3072:])
            for m,A in((MASK,(0,1,16,40,64,90,127)),(PD,(0,40,127))):
                for a in A:
                    w.set(m,a);w.blocks(12);y=w.blocks(24);r,q=split(y,f)
                    if note>45:alias[e]=max(alias[e],q)
                    d=float(np.linalg.norm(S(y)-base)/np.linalg.norm(base))
                    pass
                    if a==0:same&=d<.05
                    elif a>=16:far.append(d)
                    lev.append((m,20*np.log10(r/r0)))
    print('dearest',top,'of',DEAREST);print('not harmonic: Classic %.0f dB, Modern %.0f dB'%tuple(alias))
    for m,n in((MASK,'Mask'),(PD,'PD')):l=[x for k,x in lev if k==m];print(n,'level %.1f to %.1f dB'%(min(l),max(l)))
    print('at 0 the plain wave:',same,'least change from 16 up: %.2f'%min(far))
    # Cloud on the whole wavetable
    import full
    for e in(1,0):
        w=W(NEW,e);full.fill(w,45,most=400 if e else 5);w.set(0,0);w.blocks(20);r0=w.blocks(80).std();r=[]
        for a in(16,64,127):
            w.set(CLOUD,a);w.blocks(20);x=w.blocks(300);r.append(20*np.log10(x.std()/r0))
            q=np.array([x[i:i+400].std() for i in range(0,len(x)-399,400)]);jump=float(abs(np.diff(x)).max()/x.std())
        print('Cloud',('Classic','Modern')[e],'level %.1f to %.1f dB'%(min(r),max(r)),'silent stretches',int((q<.3*x.std()).sum()),'quietest %.2f'%(q.min()/x.std()))
    print('random blocks without a fault:',sum(fuzz(e,k) for e in(0,1) for k in range(3)))
