"""The page follows the knob: every dial and pot of the panel from another page; not with MIDI, not when it is off; two knobs at once; the page of the symmetry."""
import sys,subprocess;sys.argv=['x']
from lcd import *
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
S={l.split(None,2)[2]:int(l.split()[0],16) for l in subprocess.check_output(['/home/claude/m/tc/xpacks/.bin/arm-none-eabi-nm','-C','/home/claude/m/te/build/host/patch.elf'],text=True).splitlines() if len(l.split())>2}
ctl=[];binds=[];pages=[];PR=S['part_records']
for h in('pot_param_set','sound_param_step'):b.on(h,lambda s:ctl.append(s.u.reg_read(UC_ARM_REG_R0)))
b.on('page_bind_slot',lambda s:binds.append((s.u.reg_read(UC_ARM_REG_R0),)));b.on('added_page_set_subpage',lambda s:pages.append(s.ms()))
view=[0];b.on('sound_view_event',lambda s:view.__setitem__(0,s.u.reg_read(UC_ARM_REG_R0)))
i=lambda a:struct.unpack('<i',b.u.mem_read(a,4))[0]
def page():p=i(view[0]+320);return i(view[0]+4),i(p+4),[i(p+12+4*k) for k in range(4)]
def setp(k,v):b.u.mem_write(PR+26+2*k,struct.pack('<h',v))
getp=lambda k:struct.unpack('<h',b.u.mem_read(PR+26+2*k,2))[0]
OSC_B,MIX_B,SHIFT=3,5,10;bad=[];seen=[];NONE=(186,187)      # the arpeggiator has no page here
def one(nm,f,shift,home):
    press(b,home,250);b.run(320);ctl.clear()
    if shift:post(b,SHIFT,1,0);b.run(40)
    was=page();f();b.run(150);at=page()
    if shift:post(b,SHIFT,0,0);b.run(40)
    if not ctl:return
    p=ctl[-1]
    if p in was[2]:
        if at[:2]!=was[:2]:bad.append((nm,p,'left its page',was[:2],at[:2]))
        return
    seen.append((nm,p,at))
    # Shift gives some controls another parameter: the one that the readout names
    q=shown()
    if (p if q is None else q) in NONE:return
    if (p if q is None else q) not in at[2]:bad.append((nm,p,q,was[:2],at))
evs=[]
b.on('sound_view_event',lambda s:(view.__setitem__(0,s.u.reg_read(UC_ARM_REG_R0)),evs.append((s.u.reg_read(UC_ARM_REG_R1),s.u.reg_read(UC_ARM_REG_R3)))))
shown=lambda:next((c for c,t in reversed(evs) if t in(5,14)),None)
def controls(shift=False):
    for home in(OSC_B,MIX_B)[:1 if shift else 2]:
        for c in range(25):
            one(f'dial {c}',lambda:turn(b,c,1,60),shift,home)
            if c<20:one(f'pot {c}',lambda:(post(b,c,300,2),b.run(50),post(b,c,700,2)),shift,home)
press(b,25,500)
controls();n1=len(seen);controls(True)
print('tried',len(seen),'with Shift',len(seen)-n1,'parameters',len({x[1] for x in seen}));print('wrong pages:',bad)
# the four dials below the display never change the page: every one of them, on every page from LFO to VCA, with Shift too
def below():
    moved=[];n=0
    for sec in range(1,8):
        for sub in range(12):
            press(b,sec,120);b.run(330)
            if page()[0]!=sec:break
            cur=page()
            for _ in range(15 if sub==0 else 0):turn(b,PAGE,-1,20)
            b.run(60)
            while page()[1]!=sub:
                was=page()[1];turn(b,PAGE,1,60)
                if page()[1]==was:break
            if page()[1]!=sub:break
            for k in range(4):
                for sh in(0,1):
                    w=page()
                    if sh:post(b,SHIFT,1,0);b.run(40)
                    for d in(1,1,-1,-1):turn(b,12+k,d,60)
                    b.run(350);turn(b,12+k,1,60);b.run(60);n+=1
                    if sh:post(b,SHIFT,0,0);b.run(40)
                    if page()[:2]!=w[:2]:moved.append((w[:2],k,sh,page()[:2]));break
    return n,moved
n4,mv=below();print('dials below the display tried',n4,'moved the page:',mv)
def still(v):b.u.mem_write(S['screen_follows'],bytes([v]));b.u.mem_write(0x200023dc+132+8,bytes([v]))
def stays(f):press(b,OSC_B,250);b.run(350);w=page();f();b.run(200);return page()==w
CUT,OCT=(57,0)
midi=stays(lambda:post(b,CUT|0x10000,90,5))
pot=lambda c,v:post(b,c,v,2)
off=[]
for v in(1,3):still(v);off.append(stays(lambda:pot(6,500)))
on_=[]
for v in(0,2):still(v);on_.append(not stays(lambda:pot(6,300+100*v)))
still(0);print('MIDI leaves the page',midi,'Off and Notes leave it',off,'All and Knobs follow',on_)
# two knobs at once, and notes meanwhile
Q=S['din_event_queue'];ons=[];sel=[]
b.on('dsp_link_send',lambda s:ons.append(s.ms()) if bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),1))[0]==2 else None);b.on('sound_view_select_page',lambda s:sel.append(s.ms()))
def note(*m):
    x,buf,cap,rd,wr,n=struct.unpack('<6I',b.u.mem_read(Q,24));b.u.mem_write(buf+3*wr,bytes(m));b.u.mem_write(Q+16,struct.pack('<2I',(wr+1)%cap,n+1))
def both(v):
    still(v);sel.clear();r=[];t0=b.ms()
    for k in range(40):
        pot((6,0)[k%2],200+15*k);ons.clear();t=b.ms();note(0x90,40+k%30,100);b.run(35);r.append(ons[0]-t if ons else 99);note(0x80,40+k%30,0);b.run(15)
    return len(sel)/(b.ms()-t0)*1000,max(r),sum(r)/len(r)
f=both(0);o=both(1);still(0)
def buttons():
    r=[]
    for k in range(40):
        if k%7==0:post(b,(MIX_B,OSC_B)[k//7%2],1,0)
        if k%7==1:post(b,(OSC_B,MIX_B)[k//7%2],0,0)
        ons.clear();t=b.ms();note(0x90,40+k%30,100);b.run(35);r.append(ons[0]-t if ons else 99);note(0x80,40+k%30,0);b.run(15)
    return max(r),sum(r)/len(r)
g=buttons()
print('two knobs at once: pages a second %.1f, a note goes out after ms %.1f (mean %.1f), without following %.1f (mean %.1f), with as many page buttons %.1f (mean %.1f)'%(f[0],f[1],f[2],o[1],o[2],*g),'no later than with a button and the knob itself:',f[1]<=g[0]+1.2 and f[2]<=g[1]+.5,'calm:',0<f[0]<3.5)
# the page of the symmetry sets its parameters, and the DSPs hear of them
n=len(b.frames);seek(b,1,'LFO>SymmetryMod')
for e,v in((12,3),(13,20),(14,4),(15,-9)):dial(b,e,v,40)
b.run(200);P=lambda k:struct.unpack('<h',b.u.mem_read(PR+26+2*k,2))[0]
sent={f[2]:(f[3]^128)-128 for _,f in b.frames[n:] if f[0]==37 and f[2]>=32}
print('symmetry page:',[P(k) for k in range(192,196)],'sent',sent,'the same:',[sent.get(32+k) for k in range(4)]==[P(192+k) for k in range(4)] and all(P(192+k) for k in range(4)))
print('ok',b.dead)
