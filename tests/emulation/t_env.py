from emu import *
import sys
AMP,VT=0x20030a20,0x080aef04
OUT=0x2002ed60
def adsr(d,o,A,D,S,R,rng):
    d.wi(o,VT+0x0);  # object's table: first method
    vt=0x080aef04
    d.wi(o,vt)
    # vtable[7]=set(range r1, s0..s3), [2]=attack, [6]=release, [8]=tick
    t=[struct.unpack_from('<I',d.im,vt-0x08000000+4*i)[0] for i in range(9)]
    d.call(t[7],o,rng,f=(A/128,D/128,S/128,R/128));return t
def run(p,A,D,S,R,rng=2,on=400,off=300,legato=False):
    d=new()
    for v in range(8):
        for o,n in((AMP+56*v,56),(0x2001dce4+64*v,64)): d.wi(o,VT)
    for i,x in p.items(): d.call(d.sym['effect_param_set(unsigned int, unsigned int, signed char)'],0,i,x)
    t=adsr(d,AMP,A,D,S,R,rng);d.call(t[2],AMP)
    raw=[];out=[]
    for i in range(on+off):
        if i==on:d.call(t[6],AMP)
        d.call(t[8],AMP,OUT);raw.append(d.rf(OUT));d.call(d.sym['shape_envelopes'],0);out.append(d.rf(OUT))
    return np.array(raw),np.array(out),d
if __name__=='__main__':
    r,o,_=run({},0,40,60,40);print('neutral identical',(r==o).all());print('stock first ticks',r[:8].round(4))
    base=r
    r,o,_=run({21:32},0,40,60,40);print('punch 32',o[:12].round(4),'ticks at 1:',(o>=1).sum(),'ms',(o>=1).sum()*.4)
    r,o,_=run({21:127},0,40,60,40);print('punch127 ms',(o>=1).sum()*.4)
    for c in(-64,-30,30,63):
        r,o,_=run({22:c},60,40,60,40,on=3000);n=np.argmax(r>=.99);print('attack curve',c,'at 25/50/75% of',n,'ticks:',o[[n//4,n//2,3*n//4,n]].round(3),'monotone',(np.diff(o[:n])>=-1e-6).all(),'stock',r[[n//4,n//2,3*n//4]].round(3))
    for c in(-64,-30,30,63):
        r,o,_=run({23:c},0,55,60,50,on=2500,off=2500);k=2500;print('decay curve',c,o[[3,50,150,400,2499]].round(3),'stock',r[[3,50,150,400,2499]].round(3),'release',o[[k,k+50,k+200,k+800]].round(3),'biggest jump up',np.diff(o[5:]).max().round(5),'range',o.min().round(4),o.max())
