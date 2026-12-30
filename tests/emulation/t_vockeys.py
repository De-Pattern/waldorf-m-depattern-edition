"""A chord, then another, through the whole DSP with VocKeys: what the voices of the effect play."""
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
def run(typ,par,chords,N=110):
    s=Synth();TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);e=lambda k,v:bytes([37,0,k,v&255])
    s.send(e(1,par.get(1,64)),e(2,40),e(3,127),e(4,64),e(5,par.get(5,64)),e(6,60),e(0,typ),bytes([38,0,1,0]));o=[]
    for i in range(N):
        if i==2:
            for v,n in enumerate(chords[0]):s.send(*on(v,n))
        if i==N//2:
            for v,n in enumerate(chords[0]):s.send(*off(v,n))
            for v,n in enumerate(chords[1]):s.send(*on(v+3,n))
        d,l,r,_=s.block();o.append(d[:,6]*l[6]+d[:,7]*r[7])
    return np.concatenate(o)
def notes(y):
    n=len(y);sp=abs(np.fft.rfft((y-y.mean())*np.hanning(n),65536));f=np.arange(len(sp))*39660/65536
    return {m:round(20*np.log10(sp[(f>440*2**((m-69.4)/12))&(f<440*2**((m-68.6)/12))].max()/sp.max()),0) for m in range(48,78)}
for name,typ,par in(('Vocoder at note 50',4,{1:50}),('VocKeys',6,{}),('VocKeys +12',6,{1:76}),('VocKeys own',6,{5:0})):
    y=run(typ,par,((50,57,62),(53,60,65)));a,b=notes(y[14*128:54*128]),notes(y[75*128:110*128])
    print(name,'rms',round(y[3000:].std()),'peak',abs(y).max().round(),'| first chord loudest',sorted(sorted(a,key=a.get)[-4:]),'| second',sorted(sorted(b,key=b.get)[-4:]),flush=True)
