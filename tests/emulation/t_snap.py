from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
import matplotlib;matplotlib.use('Agg');import matplotlib.pyplot as plt
P={'plain':{},'PUNCH 40':{21:40},'VCA.DEC +40':{23:40},'PUNCH 20, DEC +50':{21:20,23:50}}
def level(img,elf,par,N=60):
    s=Synth(img,elf);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);s.send(*[bytes([37,0,k,v&255]) for k,v in par.items()])
    out=[];raw=[];c=0
    for i in range(N):
        if i==4:s.send(*on(0,60))
        if i==45:s.send(*off(0,60))
        n,(d,l,r,_)=s.counted(s.block) if i==10 else (0,s.block())
        c=max(c,n);out.append(d[:,0]*max(l[0],r[0]));raw.append(d[:,0])
    return np.concatenate(out),np.concatenate(raw),c
f,ax=plt.subplots(2,4,figsize=(20,8));ref=None
for j,(n,p) in enumerate(P.items()):
    for k,(img,elf) in enumerate((('dsp050.bin','/home/claude/m/pub/build/dsp/patch.elf'),('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf'))):
        y,raw,c=level(img,elf,p)
        if ref is None:ref=raw
        g=np.where(abs(ref)>2000,y/np.where(ref==0,1,ref),np.nan);t=np.arange(len(g))/40-4*3.2
        for r,(a,b) in enumerate(((-2,14),(-5,175))):ax[r][j].plot(t,g,'.',ms=2,label=('0.5.0','new')[k]);ax[r][j].set_xlim(a,b);ax[r][j].set_title(n);ax[r][j].legend()
        m=np.nanmax(g);w=np.where(np.nan_to_num(g)>.9*m)[0][0];print(n,('0.5.0','new')[k],'instr',c,'to 90%% at %.2f ms'%t[w],'max %.2f'%m)
plt.savefig('/tmp/snap.png',dpi=60)
