"""With PUNCH or a curve of the VCA set, amp_level.cpp also treats the two effect voices. Does it change the effect's samples when the master volume moves?"""
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
e=lambda k,v:bytes([37,0,k,v&255])
def run(curve):
    s=Synth('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf');TG[0]=0;s.send(*F['start']);s.send(*F['pluck'])
    if curve:s.send(e(21,60),e(22,40),e(23,-40))
    s.send(e(1,70),e(2,90),e(3,64),e(4,64),e(5,64),e(6,60),e(0,3),bytes([38,0,1,0]))
    W=[]
    def at(u,a,n,x):
        sp=u.reg_read(UC_ARM_REG_SP);W.append(np.frombuffer(bytes(u.mem_read(sp+680+32*6,64)),'<u2').astype(int).reshape(2,16)-32767)
    s.u.hook_add(UC_HOOK_CODE,at,begin=0x800fd70,end=0x800fd70);s.u.ctl_flush_tb()
    worst=0;n=0;ratio=1
    M=[30000]*6+[29000,28000,26000,20000,12000,6000,3000,6000,12000,30000,30000,65535,65535,30000,100,30000,30000]
    for i,m in enumerate(M):
        if i==1:
            for v in range(3):s.send(*on(v,45+7*v))
        s.master=float(m);W.clear();d,l,r,c=s.block();w=np.concatenate(W,1);x=d[:,6:8].T
        df=abs(x-w).max();big=abs(w)>2000
        if df>1:
            n+=1;worst=max(worst,df)
            if big.any():ratio=min(ratio,float((x[big]/w[big]).min()))
    return n,worst,ratio
for c in(0,1):print('curves',c,'| frames in which the effect samples were changed after the effect: %d, by up to %d, down to %.2f of their level'%run(c),flush=True)
