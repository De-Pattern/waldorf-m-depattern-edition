"""Moving pictures: the mark of the LFOs and envelopes, pictures under modulation; at rest nothing is drawn; notes do not wait; no trace stays."""
import sys,subprocess;sys.argv=['x']
from lcd import *
import numpy as np
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
S={l.split(None,2)[2]:int(l.split()[0],16) for l in subprocess.check_output(['/home/claude/m/tc/xpacks/.bin/arm-none-eabi-nm','-C','/home/claude/m/te/build/host/patch.elf'],text=True).splitlines() if len(l.split())>2}
PR=S['part_records'];Q=S['din_event_queue'];draws=[];ons=[]
b.on('main_view_draw_first',lambda s:draws.append(s.ms()));b.on('dsp_link_send',lambda s:ons.append(s.ms()) if bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),1))[0]==2 else None)
def midi(*m):
    v,buf,cap,rd,wr,n=struct.unpack('<6I',b.u.mem_read(Q,24));z=TRIPLET
    b.u.mem_write(buf+z*wr,bytes(m)+b'\0'*(z-3));b.u.mem_write(Q+16,struct.pack('<2I',(wr+1)%cap,n+1))
TRIPLET=4 if 'x4' in sys.argv else 3
def setp(i,v):b.u.mem_write(PR+26+2*i,struct.pack('<h',v))
def still(v):b.u.mem_write(S['screen_follows'],bytes([v]));b.u.mem_write(0x200023dc+132+8,bytes([v]))      # as if it were stored
def dot():
    """The column of the mark: five white pixels in a square inside the picture."""
    b.lcd.end();a=np.array(b.lcd.px).reshape(H,W)[62:162]==0xffff;s=sum(np.roll(np.roll(a,-y,0),-x,1).astype(int) for y in range(5) for x in range(5));y,x=np.where(s==25);return int(x[0]) if len(x)==1 else None
def film(n,ms=300):
    r=[];draws.clear()
    for _ in range(n):b.run(ms);r.append(dot())
    return r,len(draws)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(5000);press(b,25,500);b.run(400)
seek(b,1,'LFO1>General');dial(b,12,-17);b.run(1500)
def bare():settle(b);b.lcd.end();return np.array(b.lcd.px).reshape(H,W)[62:162].copy()
def marks():
    # the picture is the still one, but for one white square: nothing of an old mark stays
    # (a look while the two squares are on their way to the display is tried again)
    for _ in range(5):
        b.lcd.end();a=np.array(b.lcd.px).reshape(H,W)[62:162];y,x=np.where(a!=ref)
        if 0<len(x)<=45 and np.ptp(x)<10 and np.ptp(y)<10:return True      # with its glow
        b.run(13)
    print('left:',len(x),sorted(set(x))[:12],sorted(set(y))[:12]);return False
again=lambda:(press(b,2,500),press(b,1,900))
still(1);again();ref=bare();still(0);again()
lfo=True
for r8 in(0,20,20):
    if r8:still(1);dial(b,12,r8);b.run(900);again();ref=bare();still(0);again()
    d=[];c=[];draws.clear()
    for _ in range(14):b.run(97);d.append(dot());c.append(marks())
    q=[x for x in d if x is not None];lfo&=len(set(q))>=5 and all(c) and not draws;print('LFO',d,'clean',all(c),'whole pictures',len(draws))
still(1);again();r,n=film(5);print('still',r,n);quiet=n==0;still(0)
seek(b,2,'VCA ENV>General');dial(b,12,44);dial(b,13,44);dial(b,14,-60);dial(b,15,20);settle(b);b.run(1200);clean=tuple(b.lcd.px[62*W:162*W])
r,n=film(4);print('envelope without a note',r,n);quiet&=n==0
midi(0x90,60,100);b.run(200);h=film(10)[0];b.run(6000);r,n=film(3);print('held',h,'then',r,n,'notes sent',len(ons));quiet&=n<=1
midi(0x80,60,0);b.run(150);g=film(8)[0];b.run(9000);r,n=film(3);print('released',g,'then',r,n);quiet&=n==0
q=[x for x in h if x is not None];env=len(set(q))>=3 and q==sorted(q);q=[x for x in g if x is not None];env&=len(set(q))>=2 and q==sorted(q) and r==[None]*3
still(1);b.run(600);midi(0x90,60,100);b.run(200);r,n=film(6);midi(0x80,60,0);r2,n2=film(4);print('a note while set to still',r,n+n2);quiet&=n+n2==0;still(0);b.run(9000)
settle(b);dot();print('no trace of the mark:',tuple(b.lcd.px[62*W:162*W])==clean)
print('LFO mark runs and leaves no trace',lfo,'envelope moves',env,'nothing drawn at rest',quiet)
def late(k=14):
    r=[]
    for i in range(k):
        ons.clear();t=b.ms();midi(0x90,50+i,100);b.run(47);r.append(ons[0]-t if ons else 99);midi(0x80,50+i,0);b.run(23)
    return max(r),float(np.mean(r))
seek(b,4,'WAV1>Wave1 Warp');setp(190,20);setp(207,60);setp(208,3);setp(209,60);b.run(700);draws.clear();b.run(1500);n=len(draws);a=late();still(1);b.run(500);draws.clear();b.run(800);m=len(draws);c=late()
print('warp under an LFO: pictures',n,'still',m);print('a note goes out after ms: moving %.1f (mean %.1f), still %.1f (mean %.1f)'%(*a,*c),'no later:',a[0]<=c[0]+1.5)
still(0);seek(b,MIX,'MIX>Effect');dial(b,12,3,200);eff=[]
for src in(3,4,5):
    for i in range(3):setp(238+7+2*i,src);setp(238+8+2*i,60)
    b.run(900);midi(0x90,60,100);draws.clear();b.run(1500);eff.append(len(draws));midi(0x80,60,0);b.run(900)
print('effect under LFO 1, LFO 2, an envelope: pictures',eff,'only for the envelope:',eff[:2]==[0,0] and eff[2]>0)
print('ok',b.dead)
