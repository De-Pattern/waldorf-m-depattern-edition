import sys,pickle
from tour import *
import nor_image
nor=pickle.load(open('nor.pkl','rb'))
def up(nor):
    b=make();watch(b);b.nor=bytearray(nor);b.run(3000);b.starting=False;post(b,10,0,0);b.run(60);return b
ims=[];b=up(nor)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,1,120);w=b.nor_ops['0x32'];press(b,13,2500);print('settings writes',b.nor_ops['0x32']-w);snap(b,'saved',ims)
press(b,25,500);seek(b,ENV,'ENV>Punch');dial(b,12,45);dial(b,14,38);b.run(300)
for i in range(4):
    w=b.nor_ops['0x32'];press(b,13,1200);print('store press',i+1,'writes',b.nor_ops['0x32']-w,T[:1]);snap(b,'store %d'%(i+1),ims)
    if b.nor_ops['0x32']-w>3:break
b.run(1500);pickle.dump(bytes(b.nor),open('nor2.pkl','wb'))
c=up(b.nor);print('colour after restart',c.u.mem_read(c.sym['display_color'],1)[0]);snap(c,'restarted',ims)
press(c,25,600);n=len(c.frames);seek(c,ENV,'ENV>Punch');snap(c,'recalled',ims)
sheet(ims,'store.png',4)
