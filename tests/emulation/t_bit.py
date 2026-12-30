import sys,time
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
def play(img,elf,extra=[]):
    t=time.time();s=Synth(img,elf);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);s.send(*[bytes(x) for x in extra])
    o=[];c=[]
    ev={2:on(0,57),4:on(1,64)+on(2,69),20:off(0,57),24:on(3,45)+on(4,52)+on(5,60)+on(6,67)+on(7,72)}
    for i in range(60):
        if i in ev:s.send(*ev[i])
        n,r=s.counted(s.block) if i%10==9 else (0,s.block())
        o.append(r)
        if n:c.append(n)
    print(img,'instructions in 8 blocks',c,'s',round(time.time()-t));return o
if __name__=='__main__':
    a=play('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf');b=play('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf')
    print('peak',[max(abs(x[0][:,v]).max() for x in a) for v in range(8)],'gain',a[5][1].round(3))
    print('samples equal',all((x[0]==y[0]).all() for x,y in zip(a,b)),'gains equal',all((x[k]==y[k]).all() for x,y in zip(a,b) for k in(1,2,3)),'first',next(((i,abs(x[0]-y[0]).max()) for i,(x,y) in enumerate(zip(a,b)) if (x[0]!=y[0]).any()),None))
