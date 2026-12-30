"""Records what VocKeys gets and gives in the whole DSP: cap_NAME.npz."""
import sys
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
def cap(name,notes,N=900,mix=64,par={},fr=[],ev={}):
    s=Synth();TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);s.send(*fr);e=lambda k,v:bytes([37,0,k,v&255])
    p={1:64,2:36,3:mix,4:64,5:64,6:60,**par};s.send(*[e(k,v) for k,v in p.items()],e(0,6),bytes([38,0,1,0]))
    I=[];K=[];L=[];G=[]
    a=next(v for k,v in s.sym.items() if k.startswith('vocoder::run'))
    def hk(u,ad,n,x):
        r=[u.reg_read(UC_ARM_REG_R0+i) for i in range(4)];sp=u.reg_read(UC_ARM_REG_SP);k=struct.unpack('<I',u.mem_read(sp,4))[0]
        I.append(bytes(u.mem_read(r[1],64)));K.append(bytes(u.mem_read(k,52)))
    s.u.hook_add(UC_HOOK_CODE,hk,begin=a,end=a);s.u.ctl_flush_tb();o=[]
    for i in range(N):
        if i==2:
            for v,n in enumerate(notes):s.send(*on(v,n))
        if i in ev:s.send(*ev[i])
        d,l,r,_=s.block();o.append(np.stack([d[:,6]*l[6],d[:,7]*r[7]],1));L.append(d[:,:6]*l[:6]);G.append(l[6])
    np.savez(f'cap_{name}.npz',i=np.frombuffer(b''.join(I),'<f4'),k=np.frombuffer(b''.join(K),'<f4').reshape(-1,13),o=np.concatenate(o),dry=np.concatenate(L).sum(1));print(name,len(I),'blocks, output peak',abs(np.concatenate(o)).max(),'limit 1.3*32767*gain?',max(G),flush=True)
sus=[bytes([11,0,i,0]) for i in ()]
if __name__=='__main__':
    # sustained: VCA sustain 127 comes from frames of the host; without them the pluck falls to its sustain
    for a in sys.argv[1:]:
        cap(*{'one':('one',(45,)),'chord':('chord',(45,57,60,64)),'high':('high',(69,)),'loud':('loud',(45,57,60,64,67,72),900,127)}[a])
