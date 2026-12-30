from emu import *
# The live loop of 1.11 for one voice, from its first envelope to behind our hook.
V=3
AMP,FIL,WAV,FRE=0x20030a20+56*V,0x2001dce4+64*V,0x2001e164+104*V,0x2001dee4+80*V
SP=0x2000c000
def setup(p):
    d=new();u=d.u
    for i,x in p.items(): d.call(d.sym['effect_param_set(unsigned int, unsigned int, signed char)'],0,i,x)
    d.wi(AMP,0x080aef04);d.wi(FIL,0x080aeed8);d.wi(FRE,0x080aef40);d.wi(WAV,0x080aef30)
    # LFO object: a table whose method 9 does nothing
    u.mem_write(0x20013000,struct.pack('<16I',*[0x20013101]*16));u.mem_write(0x20013100,b'\x70\x47');d.wi(0x2002ee74+144*V,0x20013000)
    d.w8(0x20018008+36*V+0x20,0)
    return d
def tick(d):
    u=d.u
    for off,v in((0x20,AMP),(0x24,V),(0x14,4*V),(0x1c,WAV),(0x10,0x20018008+36*V),(0xc,0x2002ee74+144*V),(0x18,FRE),(0x28,0x2002ec80+4*V),(0x2c,0)):d.wi(SP+off,v)
    u.reg_write(UC_ARM_REG_SP,SP)
    # floating-point registers of the caller must live
    u.reg_write(UC_ARM_REG_S16,0x3c000000);u.reg_write(UC_ARM_REG_S20,0x38ffffd5)
    u.emu_start(0x0800f17d,0x0800f264)
    assert u.reg_read(UC_ARM_REG_S16)==0x3c000000 and u.reg_read(UC_ARM_REG_SP)==SP and u.reg_read(UC_ARM_REG_R3)==0,(hex(u.reg_read(UC_ARM_REG_R3)))
    return [d.rf(a+4*V) for a in(0x2002ed60,0x2002ed80,0x2002ed40,0x2002ed20)]
def m(d,vt,i):return struct.unpack_from('<I',d.im,vt-0x08000000+4*i)[0]
def play(p,on=500,off=300):
    d=setup(p)
    d.call(m(d,0x080aef04,7),AMP,2,f=(0,.45,.4,.35));d.call(m(d,0x080aef04,2),AMP)
    # HADSR set: r1 range, s0 delay, attack, decay, sustain, release
    d.call(m(d,0x080aeed8,7),FIL,2,f=(.12,.2,.45,.4,.35));d.call(m(d,0x080aeed8,2),FIL)
    # Free: four segments; Wave: levels straight in
    lev=[1,.3,.8,0];spd=[.01,.004,.02,.005]
    d.wi(FRE+8,3)
    for i in range(4):d.wf(FRE+12+4*i,spd[i]);d.wf(FRE+28+4*i,lev[i])
    d.wf(FRE+4,0);d.wi(FRE+0x2c,0);d.wf(FRE+0x30,.01);d.wf(FRE+0x34,1)
    wl=[1,.2,.9,.5,.7,.1,.4,0];ws=[.02,.01,.01,.01,.01,.01,.01,.01]
    d.u.mem_write(WAV+8,struct.pack('<H',8))
    for i in range(8):d.wf(WAV+12+4*i,ws[i]);d.wf(WAV+0x2c+4*i,wl[i])
    d.u.mem_write(WAV+0x4c,struct.pack('<H',0));d.wf(WAV+0x50,.02);d.wf(WAV+0x54,1)
    r=[]
    for i in range(on+off):
        if i==on:d.call(m(d,0x080aef04,6),AMP);d.call(m(d,0x080aeed8,6),FIL)
        r.append(tick(d))
    return np.array(r)
a=play({})
print('stock shapes: ranges',a.min(0),a.max(0))
import numpy as np
np.save('stock.npy',a)
for name,p in(('all +40',{21:40,22:40,23:40,24:40,25:40,26:40,27:40}),('all -40',{21:0,22:-40,23:-40,24:-40,25:-40,26:-40,27:-40})):
    b=play(p);j=np.abs(np.diff(b,axis=0)).max(0);js=np.abs(np.diff(a,axis=0)).max(0)
    print(name,'range',b.min(0).round(3),b.max(0).round(3),'biggest step',j.round(3),'stock',js.round(3),'finite',np.isfinite(b).all())
    np.save(name.replace(' ','_')+'.npy',b)
    print('  end values equal stock at held',np.abs(a[499]-b[499]).round(3))
c=play({28:5,29:20});print('neutral with only detune set: identical',(c==a).all())
