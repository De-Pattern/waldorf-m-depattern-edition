"""The symmetry of the LFOs as a modulation destination: what the LFOs of a sounding voice get, knob against modulation, for each shape; and that nothing changes without one."""
import sys;IMG=sys.argv[1] if len(sys.argv)>1 else 'dsp_new.bin';sys.argv=['x']
from synth import *
s=Synth(IMG);I=lambda i,v:bytes([10,0,i,v]);F=lambda i,v:bytes([11,0,i,v]);E=lambda k,v:bytes([37,0,k,v&255])
AT=0x0800f076;got={}
def look(u,a,sz,x):
    sp=u.reg_read(UC_ARM_REG_SP);l,v=struct.unpack('<I',u.mem_read(sp+12,4))[0],struct.unpack('<h',u.mem_read(sp+36,2))[0]
    got[v]=(struct.unpack('<f',u.mem_read(l+36,4))[0],struct.unpack('<f',u.mem_read(l+68,4))[0])
s.u.hook_add(UC_HOOK_CODE,look,begin=AT,end=AT);s.u.ctl_flush_tb()
s.send(I(66,0),F(80,90),I(107,90),*on(0,60));s.block()
def sym(shape,knob,src=(0,0),amt=(0,0)):
    s.send(I(63,shape),I(69,shape),I(64,knob),I(70,knob),E(32,src[0]),E(33,amt[0]),E(34,src[1]),E(35,amt[1]));s.block();return got[0]
MAX=30;ok=True
for shape in range(5):
    low,mid,high=(sym(shape,k) for k in(1,64,127));up=sym(shape,64,(MAX,MAX),(63,63));down=sym(shape,64,(MAX,MAX),(-64,-64));one=sym(shape,64,(MAX,0),(63,63));two=sym(shape,64,(0,MAX),(63,63));half=sym(shape,64,(MAX,MAX),(32,32));over=sym(shape,127,(MAX,MAX),(63,63));none=sym(shape,64,(MAX,MAX),(0,0))
    c=lambda a,b:all(abs(x-y)<1e-5 for x,y in zip(a,b))
    r=[c(up,high),c(down,low),c(over,high),c(none,mid),c(one,(high[0],mid[1])),c(two,(mid[0],high[1])),all(m<h<t for m,h,t in zip(mid,half,high))];ok&=all(r)
    print('shape',shape,'knob 1, 64, 127: %.3f %.3f %.3f'%(low[0],mid[0],high[0]),'half an amount %.3f'%half[0],r)
# an envelope, a wheel, another LFO as the source, all shapes at the ends: the voice goes on and stays finite
V=s.sym['mod_sources'];peak=0
for shape in range(5):
    for src in(3,4,5,8):
        sym(shape,1 if src%2 else 127,(src,src),(63,-64))
        for _ in range(8):
            d,*_=s.block();x=[struct.unpack('<f',s.u.mem_read(struct.unpack('<I',s.u.mem_read(V+8*n+4,4))[0],4))[0] for n in(3,4)];peak=max(peak,*map(abs,x));ok&=all(abs(q)<=1.01 for q in x)
print('highest LFO level under modulation %.3f'%peak)
print('symmetry',ok)
