"""The display colour over power off: set on the System page, nothing pressed, power gone, started again on the same storage."""
import sys,pickle;sys.argv=['x']
from lcd import *
calls=[]
def start(nor):
    b=make2();watch(b);b.nor=bytearray(nor);b.on('globals_save_with_progress',lambda s:calls.append(round(s.ms())));b.run(3500);b.starting=False;post(b,10,0,0);b.run(60);return b
C=lambda b:b.u.mem_read(b.sym['display_color'],1)[0]
b=start(pickle.load(open('nor6.pkl','rb')));was=C(b)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30)
for i in range(3-was):dial(b,13,1,500)
print('from',was,'to',C(b),'stored while turning',len(calls));b.run(11000);print('stored by itself once:',len(calls)==1);n=b.nor;calls.clear()
c=start(n);c.run(4000);print('after power off and on:',C(c),'stored',len(calls),'dead',c.dead)
