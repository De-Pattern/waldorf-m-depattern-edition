import sys,lcd,tour,screens
from lcd import *
C=int(sys.argv[1])
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60);ims=[]
def expect():
    f=layout()['_ZL5frame'][0];top=layout()['_ZL9frame_top'][0];bot=struct.unpack('<I',b.u.mem_read(f,4))[0]
    st=bytes(b.u.mem_read(f,1200));sh=struct.unpack('<156H',st[PAL+312:PAL+624]);gr=st[PAL+624:PAL+780]
    d=bytes(b.u.mem_read(top,192*W))+bytes(b.u.mem_read(bot,48*W));M=0xffffffff
    hw=lambda h,w:((w^((h>>17|h<<15)&M))*0x9e3779b1)&M
    out=[]
    for y in range(H):
        for x0 in range(0,W,16):
            n=hw(hw(0x811c9dc5,y),x0)
            for i in range(0,16,4):
                g=(n>>i//2)&(((n>>i//2)<<7&M)|n>>25)&0x01010101
                for k in range(4):
                    x=x0+i+k;p=d[y*W+x];q=g>>8*k&1
                    g_=lambda dx,dy:0<=x+dx<W and 0<=y+dy<H and gr[d[(y+dy)*W+x+dx]] or 0
                    L=lambda dx,dy:0<g_(dx,dy)<155
                    if C==1 and gr[p]==154:
                        if L(0,-1) and L(-1,0) and L(1,0) and L(0,1):p=153 if q else 0
                    elif p==0:
                        if C==1:lit=any(L(*o) for o in(((0,-1),(-1,0),(1,0),(0,1))+((0,-2),(-1,-1),(1,-1),(-2,0),(2,0),(-1,1),(1,1),(0,2))*((x+y)%2==0)))
                        else:lit=(x+y)%2==0 and g_(-2,-2) or x&y&1 and g_(-4,-4)
                        if lit:p=152
                        elif q:p=153
                    elif q and gr[p]:p=gr[p]
                    out.append(sh[p])
    return out
def sn(n):
    b.run(900);settle(b)
    if C in(1,3,4):
        e=expect();b.lcd.end();bad=[i for i in range(W*H) if e[i]!=b.lcd.px[i]];print(n,'wrong pixels',len(bad),[(i%W,i//W) for i in bad[:3]],flush=True)
    b.run(1);ims.append((n,b.lcd.image()));ims[-1][1].save(f'lcd_{C}_{n}.png')
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,C,120);b.run(5000);sn('system')      # a new colour is stored by then, and its Done! gone
press(b,25,500);b.run(400);sn('osc')
seek(b,ENV,'VCA ENV>General');dial(b,12,30);dial(b,13,40);dial(b,14,-40);dial(b,15,30);b.run(3500);sn('env')
if C in(1,3,4):
    r,g,l={1:(248,52,40),3:(128,44,60),4:(40,92,96)}[C];n=b.lcd.px.count(l>>3<<11|g>>2<<5|r>>3);print('the colour asked for is on the screen',n>1000)
seek(b,ENV,'ENV>Punch')
for e,v in((12,45),(13,20),(14,38)):dial(b,e,v)
b.run(3500);sn('punch')
seek(b,OSC,'OSC1>Mod1');dial(b,14,20);b.run(3500);sn('modctr')
seek(b,MIX,'MIX>Effect');dial(b,12,1,80);dial(b,13,20);b.run(3500);sn('carter')
press(b,13,300);b.run(600);sn('store')
# what is on the LCD has to be what a full redraw would send
before=b.lcd.image();b.u.mem_write(b.sym['frame'] if 'frame' in b.sym else layout()['_ZL5frame'][0],b'') if 0 else None
ims[2][1].resize((1280,960),0).save(f'big{C}.png')
sheet(ims,f'lcd{C}.png',4);print('ok',b.dead)
