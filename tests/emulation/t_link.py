"""Frames the way they come: into the buffer of the DMA, then its interrupt. Single ones and a batch of 32, a good and a damaged one.
Both have to end in the same parameters as frames put straight into the queue."""
from synth import *
import random
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
R=[UC_ARM_REG_R0+i for i in range(13)]+[UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_XPSR,UC_ARM_REG_FPSCR]+[UC_ARM_REG_S0+i for i in range(32)]
WORD,BATCHBUF,HEAD=0x2001d358,0x20010000,RING+0x400;PAR=(0x2001d464,0x2001d864)
s=Synth();u=s.u;sent=[]
u.mem_map(0x10000000,0x1000)
def call(a):
    sv=[u.reg_read(r) for r in R];sp=(sv[13]-256)&~7;u.reg_write(UC_ARM_REG_SP,sp);u.reg_write(UC_ARM_REG_LR,0x10000101)
    u.emu_start(a|1,0x10000100,count=2_000_000);assert not s.st['bad'],s.st['bad'];assert u.reg_read(UC_ARM_REG_PC)==0x10000100,'the interrupt does not return: '+s.near(u.reg_read(UC_ARM_REG_PC))
    for r,v in zip(R,sv):u.reg_write(r,v)
u.hook_add(UC_HOOK_MEM_WRITE,lambda uc,acc,a,n,v,x:sent.append(v&255),begin=0x40011028,end=0x4001102b)
def frame(f):u.mem_write(WORD,bytes(f));call(s.sym['host_link_rx_complete'])
def drain():s.ms();s.go(lambda:u.mem_read(HEAD,1)==u.mem_read(HEAD+1,1))
def batch(fs,damage=False):
    frame([45,len(fs)-1,0,0]);t=0;data=b''.join(map(bytes,fs));irq=s.sym['DMA2_Stream6_IRQHandler']
    for k in range(len(fs)//32):
        p=data[128*k:128*k+128];u.mem_write(BATCHBUF+128*(k&1),p)
        for w in struct.unpack('<32I',p):t=((t<<1|t>>31)+w)&0xffffffff
        s.reg[0x40026404]=(1<<21) if k&1 else (1<<20);call(irq)
    s.reg[0x40026404]=0;c=(t^t>>16)&0xffff;sent.clear();s.reg[0x4001101c]=0x80;frame([44,0,(c^damage)&255,c>>8]);return list(sent)
state=lambda:bytes(u.mem_read(PAR[0],PAR[1]-PAR[0]))
s.send(*F['start']);s.send(*F['pluck']);r=random.Random(3)
ids=sorted({f[2] for f in F['start'] if f[0]==11 and f[1]==0});a=[bytes([11,0,i,r.randrange(128)]) for i in ids][:96];b=[bytes([11,0,f[2],r.randrange(128)]) for f in a]
s.send(*a);A=state();s.send(*b);B=state();assert A!=B
for i in range(0,96,16):
    for f in a[i:i+16]:frame(f)
    drain()
print('single frames through the interrupt equal:',state()==A)
ans=batch(b);drain();print('batch answered',[hex(x) for x in ans],'equal:',state()==B)
bad=batch(a,True);drain();print('damaged batch answered',[hex(x) for x in bad],'nothing changed:',state()==B)
ans=batch(a);drain();print('sent again',[hex(x) for x in ans],'equal:',state()==A)
