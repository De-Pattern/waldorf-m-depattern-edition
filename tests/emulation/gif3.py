"""Frames of one pane: gif3.py PANE. Dials go round a closed loop, each frame is what the display shows when it has settled."""
import sys,math,os
from lcd import *
K=sys.argv[1];N=48
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(500)
press(b,25,500);b.run(400)
S=lambda c,a,ph=0,k=1:(lambda i:round(c+a*math.sin(2*math.pi*(k*i/N+ph))))
def to(d,start,goal):          # from a known value
    dial(b,d,goal-start)
if K=='env':
    seek(b,ENV,'VCA ENV>General');
    for d,x in zip((12,13,14,15),(46,62,58,50)):dial(b,d,-130,1);dial(b,d,x,1)
    seek(b,ENV,'ENV>Punch');z=()
    path={12:S(40,40,-.25),13:S(0,50,.0),14:S(0,50,.4)}
elif K=='adsr':
    seek(b,ENV,'VCA ENV>General');z=(12,13,14,15)
    for d in z:dial(b,d,-130,1)
    path={12:S(34,20),13:S(66,18,.3),14:S(66,34,.55),15:S(48,18,.8)}
elif K=='wave':
    for page,v in(('WAVE ENV>Pts 3-4',(50,110,45,25)),('WAVE ENV>Pts 5-6',(55,80,50,60)),('WAVE ENV>Pts 7-8',(45,20,60,0))):
        seek(b,ENV,page)
        for d,x in zip((12,13,14,15),v):dial(b,d,-130,1);dial(b,d,x,1)
    seek(b,ENV,'ENV>Curves');dial(b,14,-22,1)
    seek(b,ENV,'WAVE ENV>Loop');dial(b,12,3);dial(b,13,1);dial(b,14,3)
    seek(b,ENV,'WAVE ENV>Pts 1-2')
    for d in(12,13,14,15):dial(b,d,-130,1)
    path={12:S(48,14),13:S(80,44,.25),14:S(52,12,.6),15:S(56,48,.75)}
elif K=='carter':
    seek(b,MIX,'MIX>Effect');dial(b,12,1,80);dial(b,13,-130,1);dial(b,14,-130,1)
    path={13:S(92,30,-.25),14:S(104,8,.25)}
else:
    seek(b,MIX,'MIX>Effect');dial(b,12,5,80);dial(b,13,-130,1);dial(b,14,-130,1)
    path={13:S(50,24,.1),14:S(62,62,-.25)}
now={d:0 for d in path}
os.makedirs('/tmp/gf',exist_ok=True)
for i in range(-1,N):
    for d,f in path.items():
        n=f(max(i,0))-now[d];now[d]+=n
        while n:
            s=max(-6,min(6,n));turn(b,d,s,4);n-=s
    b.run(3500 if i<0 else 560)
    if i>=0:b.lcd.image().save(f'/tmp/gf/{K}{i:02d}.png')
print(K,now,flush=True)
