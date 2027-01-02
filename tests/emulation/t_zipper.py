"""Two noises of the amplifiers. Zipper: the samples of a voice in a long bent decay times the amplifier, which follows its code a little late; what is
not the note. Volume: the code of the amplifiers of the effect with the master volume at 0 and just above."""
from synth import *
import sys
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
e=lambda k,v:bytes([37,0,k,v&255])
I={'old':('dsp_0.11.2.bin','/home/claude/m/te/build/dsp/patch.elf'),'1.3.0':('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf')}.get(sys.argv[1] if len(sys.argv)>1 else '',('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf'))
def voice(bend,late,punch=0):
    s=Synth(*I);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);s.send(bytes([10,0,28,0]),bytes([11,0,27,90]),bytes([11,0,28,0]),*[bytes([11,0,i,x]) for i,x in((54,0),(55,60),(56,20),(57,60))],e(23,bend),e(21,punch));s.send(*on(0,57))
    g=[];d=[]
    for _ in range(190):x,l,r,_s=s.block();d.append(x[:,0]);g.append(l[0])
    d=np.concatenate(d).astype(float);code=np.repeat(np.array(g),128);n=int(late*40);a=np.concatenate([np.full(n,code[0]),code[:len(code)-n]]);k=np.exp(-1/(40*.05));y=np.empty_like(a);z=a[0]      # the amplifier: late, then 50 us
    for i,v in enumerate(a):z=v+(z-v)*k;y[i]=z
    x=(d*y)[128*6:128*120];w=np.blackman(len(x));S=abs(np.fft.rfft((x-x.mean())*w))**2;f=np.arange(len(S))*40000/len(x);f0=f[S[:int(300*len(x)/40000)].argmax()]
    side=sum(S[abs(f-abs(f0*h+k*312.5))<9].sum() for h in(1,) for k in(-2,-1,1,2,3));return 10*np.log10(side/S[abs(f-f0)<9].sum())      # an amplifier that steps every 3.2 ms
if __name__=='__main__':
    for late in(.1,.5,1.5):print('late by',late,'ms, noise beside the note: no curve %.0f dB, bent %.0f and %.0f dB, punch %.0f dB'%(voice(0,late),voice(40,late),voice(-40,late),voice(0,late,50)),flush=True)
    worst=voice(40,1.5)
    s=Synth(*I);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);s.send(e(1,70),e(2,60),e(3,64),e(4,64),e(5,64),e(6,60),e(0,1),bytes([38,0,1,0]));s.send(*on(0,57));C=[]
    for a in(0x8002804,0x800286c):s.u.hook_add(UC_HOOK_CODE,lambda u,a,n,x:C.append(u.reg_read(UC_ARM_REG_R1)),begin=a,end=a)
    s.u.ctl_flush_tb();r={}
    for m in(30000.,)*6+(0.,)*12+(4.,)*3+(3000.,)*3:s.master=m;C.clear();s.block();r[m]=sum(v>=60000 for v in C)
    print('steps of a late amplifier %.0f dB, amplifiers of the effect open at volume 30000, 0, 4, 3000: %s'%(worst,[r[m] for m in(30000.,0.,4.,3000.)]))

    # the samples rest at the middle with the volume at 0, as at any other: the lowest sample would step by full scale, with an effect and without
    def rest(fx):
        s=Synth(*I);TG[0]=0;s.send(*F['start'],*F['pluck'])
        if fx:s.send(e(1,70),e(2,60),e(3,64),e(4,64),e(5,64),e(6,60),e(0,1),bytes([38,0,1,0]))
        r=[]
        for m in(30000.,)*6+(0.,)*12+(4.,)*3+(3000.,)*3:s.master=m;r.append(abs(s.block()[0]).max())
        return max(r)
    q=[int(rest(x)) for x in(0,1)];print('samples without a note, farthest from silence at any volume: %s'%q,'no click from 0:',max(q)<300)
