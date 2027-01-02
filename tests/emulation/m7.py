"""The time of a block on a Cortex-M7, estimated: every instruction that ran, in order, two in a cycle where the processor can, results after their latency,
branches by a two-bit predictor, both caches. Not exact: the penalties are set from load readings of a real M (docs: 0.12.1, Jan 2027)."""
import collections,struct
from capstone import Cs,CS_ARCH_ARM,CS_MODE_THUMB,CS_MODE_MCLASS
from unicorn import *
from unicorn.arm_const import *
md=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_MCLASS);md.detail=True
IMISS,DMISS_F,DMISS_R,BRANCH=[22,24,14,9]
DEC={}
def kind(i):
    m=i.mnemonic.split('.')[0]
    if m.startswith(('vdiv','vsqrt')):return 'F',16,14
    if m.startswith(('vmla','vmls','vfma','vfms','vnml','vfnm')):return 'F',5,1
    if m.startswith(('vmul','vadd','vsub','vcvt','vnmul','vmaxnm','vminnm','vcmp','vrint','vsel')):return 'F',3,1
    if m.startswith(('vneg','vabs')):return 'F',2,1
    if m.startswith('vmov') or m in('vmrs','vmsr'):return 'V',2 if m!='vmrs' else 1,1
    if m.startswith(('vldm','vstm','vpush','vpop','ldm','stm','push','pop')):return 'M',2,0
    if m.startswith(('vldr','ldr')):return 'L',2,1
    if m.startswith(('vstr','str')):return 'S',1,1
    if m.startswith(('sdiv','udiv')):return 'I',10,8
    if m.startswith(('mul','mla','mls','sm','um')):return 'X',2,1
    if m.startswith(('b','cb','tb')) and not m.startswith(('bic','bfi','bfc')):return 'B',1,1
    return 'I',1,1
def decode(u,a,sz):
    k=(a,sz)
    if k not in DEC:
        r=[]
        for i in md.disasm(bytes(u.mem_read(a,sz)),a):
            try:R,W=i.regs_access()
            except Exception:R,W=(),()
            c,l,o=kind(i)
            if c=='M':o=max(1,(len(i.operands)+1)//2)
            acc=None
            if i.mnemonic.startswith(('vmla','vfma','vmls','vfms')):acc=i.operands[0].reg
            r.append((i.address,[x for x in R if x!=acc],W,c,l,o,acc,i.size))
        DEC[k]=r
    return DEC[k]
class Timer:
    """Attach to a Synth, call f twice to warm up, then read .cycles, .by (cycles by address of block)."""
    def __init__(s,sy):
        s.sy=sy;s.I=[[None,None] for _ in range(256)];s.D=[[None]*4 for _ in range(128)];s.reset();s.pred={}
    def reset(s):s.t=0;s.slot=0;s.cl=set();s.ready={};s.by=collections.Counter();s.c=collections.Counter();s.last=None;s.pend=0;s.extra=0
    def blk(s,u,a,sz,x):
        t0=s.t
        if s.last is not None:      # the branch of the block before
            la,ln=s.last
            p=s.pred.get(la)
            if p!=a:
                if p is not None:s.t+=BRANCH;s.slot=0;s.c['branch']+=1
                # two-bit: only a second miss changes the guess
                w=s.pred.get((la,1),0)
                if w or p is None:s.pred[la]=a;s.pred[(la,1)]=0
                else:s.pred[(la,1)]=1
            else:s.pred[(la,1)]=0
        s.last=(a,sz)
        s.t+=s.extra;s.extra=0
        if a>=0x00010000:
            for l in range(a>>5,(a+sz-1>>5)+1):
                w=s.I[l&255]
                if w[0]==l:continue
                if w[1]==l:w[0],w[1]=l,w[0];continue
                w[1]=w[0];w[0]=l;s.t+=IMISS;s.slot=0;s.c['imiss']+=1
        rd=s.ready;t=s.t;slot=s.slot;cl=s.cl
        for (_,R,W,c,l,o,acc,_z) in decode(u,a,sz):
            need=t
            for r in R:
                v=rd.get(r,0)
                if v>need:need=v
            if acc is not None:
                v=rd.get(acc,0)-2
                if v>need:need=v
            if need>t:t=need;slot=0;cl=set()
            if slot>=2 or (slot and ((c in 'FXSBM' and c in cl) or c=='M' or 'M' in cl or 'B' in cl or ('S' in cl and c=='L'))):t+=1;slot=0;cl=set()
            slot+=1;cl.add(c)
            for r in W:rd[r]=t+l
            if o>1:t+=o-1;slot=2
            s.c['n']+=1
        s.by[a]+=t-t0;s.t,s.slot,s.cl=t,slot,cl
    def mem(s,u,acc,a,sz,v,x):
        l=a>>5;w=s.D[l&127]
        if l in w:w.remove(l);w.insert(0,l);return
        w.pop();w.insert(0,l)
        if acc==UC_MEM_READ or acc==16:s.extra+=DMISS_F if a<0x20000000 else DMISS_R
        else:s.extra+=3
        s.c['dflash' if a<0x20000000 else 'dram']+=1
    def measure(s,f):
        u=s.sy.u;h=[u.hook_add(UC_HOOK_BLOCK,s.blk),u.hook_add(UC_HOOK_MEM_READ,s.mem,begin=0x08000000,end=0x080fffff),u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,s.mem,begin=0x20020000,end=0x2007ffff)]
        u.ctl_flush_tb();f();s.reset();f()
        for q in h:u.hook_del(q)
        u.ctl_flush_tb();return s.t
