"""The effect pages: each effect keeps its own settings, every knob changes the picture, and quick turns never leave an old one."""
import sys,random;sys.argv=['x']
from lcd import *
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60);press(b,25,500);b.run(400);seek(b,MIX,'MIX>Effect');settle(b)
PR=next(v for k,v in b.sym.items() if k=='part_records')
P=lambda:list(struct.unpack('<21h',b.u.mem_read(PR+26+2*238,42)))
def pic():settle(b);b.lcd.end();return tuple(b.lcd.px[42*W:150*W])
def page(t):seek(b,MIX,t);settle(b)
N=['Off','Trap','Grains','Hall','VocKeys','Water'];first={};mine={};bad=[];still=[]
for i,n in enumerate(N[1:]):
    page('MIX>Effect');dial(b,12,1,120);settle(b);first[n]=P()[1:]
    a=pic();b.lcd.image().save(f'fx_{n}_0.png')
    for pg,knobs in(('MIX>Effect',((13,1),(14,2),(15,3))),('MIX>Effect2',((12,4),(13,5),(14,6)))):
        page(pg);a=pic()
        for enc,at in knobs:
            v=P()[at];dial(b,enc,-30 if v>70 else 30,12);c=pic()
            if P()[at]==v or c==a:still.append((n,at,v,P()[at]))
            a=c
    page('MIX>EffectMod1');dial(b,12,2+i,20);dial(b,13,10+i,10);settle(b)
    mine[n]=P()[1:];page('MIX>Effect');b.lcd.image().save(f'fx_{n}_1.png')
print('knobs that leave the picture as it is:',still)
fresh=[n for n in first if any(first[n][6:])]
print('modulation in a new effect:',fresh,'first settings differ from the last effect:',all(first[y][:6]!=mine[x][:6] for x,y in zip(N[1:],N[2:])))
for n in reversed(N[1:-1]):
    dial(b,12,-1,120);settle(b)
    if P()[1:]!=mine[n]:bad.append((n,P()[1:],mine[n]))
dial(b,12,4,30);settle(b)
if P()[1:]!=mine['Water']:bad.append(('Water',P()[1:]))
print('settings that did not come back:',bad)
src=[P()[i] for i in range(7,21,2)];amt=[P()[i] for i in range(8,21,2)];print('sources',src,'amounts',amt)
r=random.Random(4);stale=0
A=next(v for k,v in b.sym.items() if k=='screen_follows');b.u.mem_write(A,b'\1');b.u.mem_write(0x200023dc+132+8,b'\1')      # moving pictures differ from one moment to the next
for k in range(16):
    page(('MIX>Effect','MIX>Effect2')[k%2])
    for _ in range(r.randrange(2,10)):dial(b,r.choice([12,13,14]),r.choice([-3,-1,1,3]),r.randrange(1,60))
    a=pic();turn(b,PAGE,1,300);settle(b);turn(b,PAGE,-1,300);stale+=a!=pic()
print('old pictures after quick turns:',stale,'dead',b.dead)
