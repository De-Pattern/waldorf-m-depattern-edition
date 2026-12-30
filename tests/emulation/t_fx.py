from emu import *
from scipy.signal import welch
import sys
FS=40000
def run(typ,knobs,sig,n=None,count=False,seq=None):
    d=new();u=d.u;ps=d.sym['effect_param_set(unsigned int, unsigned int, signed char)']
    for i,x in enumerate(knobs):d.call(ps,0,i+1,x)
    d.call(ps,0,0,typ);d.call(d.sym['effect_voices_set(unsigned int, bool)'],0,1)
    d.wf(0x20039680,65535.0)             # master gain: full
    st=0x20020000-0  # blocks in scratch
    BL=0x2000a000
    for v in range(8):
        d.wi(0x20030a20+56*v+12,8 if v==0 else 0);d.w8(0x20018008+36*v+0x20,0)
        d.wf(0x2001dcc4+4*v,1.0);d.wf(0x2001dca4+4*v,0);d.wf(0x2002f3fc+4*v,1.0);d.wf(0x2001dc84+4*v,.35);d.wf(0x2001dc64+4*v,.35)
    out=[];cnt=[]
    N=len(sig)//16
    for b in range(N):
        if seq:
            for i,x in seq(b):d.call(ps,0,i,x)
        d.wf(0x2001dcc4,1.0);d.wf(0x2001dca4,0);d.wf(0x2001dc84,.35);d.wf(0x2001dc64,.35)
        x=np.clip(32767+sig[16*b:16*b+16]*24575,0,65535).astype('<u2')
        u.mem_write(BL,x.tobytes()+np.full(16*7,32767,'<u2').tobytes())
        d.call(d.sym['effects_run'],BL,count=count and b%50==49)
        if count and b%50==49:cnt.append(d.count)
        o=np.frombuffer(bytes(u.mem_read(BL+32*6,64)),'<u2').astype(float).reshape(2,16);out.append((o-32767)/24575)
    return np.concatenate(out,1),cnt
if __name__=='__main__':
    t=np.arange(int(FS*2.5))/FS
    saw=lambda f:2*((t*f)%1)-1
    note=(saw(110)+saw(165)*.7)*.4*np.exp(-t*9)
    burst=np.where(t<.02,np.sin(2*np.pi*880*t),0)*.8
    hold=(saw(110)+saw(110.7))*.35
    names={1:'Carter',2:'Grains',3:'Hall',4:'Vocoder'}
    from scipy.io import wavfile
    def show(nm,o,c=None):
        r=np.sqrt((o**2).mean());ra=[np.sqrt((o[:,i:i+FS//2]**2).mean()) for i in range(0,o.shape[1]-FS//2+1,FS//2)]
        print(f'{nm:34s} peak {np.abs(o).max():.2f} rms {r:.3f} by half second',np.round(ra,3),'L/R corr',round(float(np.corrcoef(o)[0,1]),2) if r>1e-4 else '-', 'instr/block',(int(np.mean(c)),max(c)) if c else '')
        wavfile.write(f'/home/claude/m/re/{nm.replace(" ","_")}.wav',FS,(np.clip(o.T,-1.3,1.3)/1.3*32000).astype('int16'))
    for typ,k in((3,(80,90,127,0,64,0)),):
        o,c=run(typ,k,note,count=True);show('Hall ref',o,c)
    for nm,k in(('Carter all',(110,90,127,0,30,100)),('Carter walk',(110,90,127,70,30,127)),('Carter fb max',(100,127,127,0,0,100))):
        o,c=run(1,k,note,count=True);show(nm,o,c)
    for nm,k in(('Grains even',(100,90,127,64,0,64)),('Grains scatter',(110,100,127,76,127,40)),('Grains +24 max',(127,127,127,127,127,127))):
        o,c=run(2,k,note,count=True);show(nm,o,c)
    for nm,k in(('Vocoder hold',(45,40,127,64,20,80)),('Vocoder low noise',(33,90,127,40,127,0))):
        o,c=run(4,k,hold,count=True);show(nm,o,c)
    o,c=run(4,(45,20,127,64,20,60),note,count=True);show('Vocoder note',o,c)
