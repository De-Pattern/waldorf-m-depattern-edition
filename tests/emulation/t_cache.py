"""What instruction counts do not show: lines that miss the instruction cache (16 KB, two ways, 32 bytes) and words read from flash, in a block of 128 frames."""
import sys;A=sys.argv[1:];sys.argv=['x']
exec(open('t_heavy.py').read().split("def run(")[0])
from unicorn import *
def measure(s,f):
    """I-cache 16 KB in two ways; D-cache 16 KB in four, for flash and for the RAM from 0x20020000 on. The RAM below is as fast as the caches."""
    I=[[None,None] for _ in range(256)];Dc=[[None]*4 for _ in range(128)];c=dict(i=0,df=0,dr=0)
    def blk(u,a,sz,x):
        if a<0x08000000:return
        for l in range(a>>5,(a+sz-1>>5)+1):
            w=I[l&255]
            if w[0]==l:continue
            if w[1]==l:w[0],w[1]=l,w[0];continue
            c['i']+=1;w[1]=w[0];w[0]=l
    def rd(u,acc,a,sz,v,x):
        l=a>>5;w=Dc[l&127]
        if l in w:w.remove(l);w.insert(0,l)
        else:c['df' if a<0x20000000 else 'dr']+=1;w.pop();w.insert(0,l)
    RW=UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE
    h=[s.u.hook_add(UC_HOOK_BLOCK,blk),s.u.hook_add(UC_HOOK_MEM_READ,rd,begin=0x08000000,end=0x080fffff),s.u.hook_add(RW,rd,begin=0x20020000,end=0x2007ffff)];s.u.ctl_flush_tb();f();f();c.update(i=0,df=0,dr=0);f()
    for q in h:s.u.hook_del(q)
    s.u.ctl_flush_tb();return c['i'],c['df'],c['dr']
def run(img,eng,filt,warp,fx,sym=0,curves=1):
    s=Synth(*I[img]);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);e=lambda k,v:bytes([37,0,k,v&255])
    s.send(bytes([14,0,eng,0]),bytes([14,0,eng,0]),bytes([10,0,0,eng]),bytes([10,0,28,3]),bytes([10,0,34,5]),bytes([11,0,27,100]),bytes([11,0,28,100]))
    if filt is not None:s.send(bytes([10,0,6,1]),bytes([10,0,8,filt]),bytes([11,0,5,90]),bytes([11,0,6,60]))
    if warp:s.send(bytes([10,0,110,warp]),bytes([10,0,111,warp]),bytes([11,0,1,90]),bytes([11,0,3,90]))
    if curves and img!='1.3.0':s.send(*[e(k,v) for k,v in {21:30,22:-20,23:40,24:20,25:30,26:20,27:-20,28:7,29:20,30:7,31:-20}.items()])
    if sym:s.send(e(32,3),e(33,40),e(34,4),e(35,40))
    if fx:s.send(e(1,70),e(2,60),e(3,90),e(4,64),e(5,64),e(6,60),e(0,fx),bytes([38,0,1,0]))
    for i in range(6):
        if i==1:
            for v in range(6 if fx else 8):s.send(*on(v,45+5*v))
        s.block()
    q=measure(s,s.block);n=s.counted(s.block)[0];return n,*q
W=[(im,e,f,w,(4 if im=='1.3.0' else 6),im=='new') for e,f,w in((0,0,15),(1,0,15),(2,0,0)) for im in('1.3.0','new')]+[('new',1,0,20,6,1),('new',1,0,18,7,1),('new',1,0,20,0,1)]
if __name__=='__main__':
    R=[]
    for w in W:
        n,i,a,r=run(*w);R.append((n*.75+(i+a)*20+r*10)/6912);print(w,'instructions %dk  lines missed: code %d, flash data %d, RAM %d  estimate %d %%'%(n/1e3,i,a,r,R[-1]),flush=True)
    print('no dearer than 1.3.0 with its effect, and none near the end:',all(R[k+1]<R[k]+7 for k in(0,2,4)) and max(R)<97)
