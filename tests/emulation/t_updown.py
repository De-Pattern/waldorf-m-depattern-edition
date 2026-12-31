"""Restart, upgrade from 1.3.0 and downgrade to it, over one internal flash."""
import pickle,nor_image
from t_up import *
def look(nor,name,**k):
    b=make(**k);b.nor=bytearray(nor);b.run(3500);b.starting=False
    print(name,'faults',b.dead,'files',len(nor_image.names(b.nor)),'pc ok');return b
c=up(pickle.load(open('nor2.pkl','rb')));watch(c);ims=[];press(c,25,600);n=len(c.frames)
turn(c,24,1,1500);turn(c,24,-1,1500)
seek(c,ENV,'ENV>Punch');c.run(500);snap(c,'after a restart',ims)
old=dict(image='host.bin',elf='/home/claude/m/ref/build/host/patch.elf')
a=look(nor_image.blank(),'1.3.0 first start',**old)
u=up(a.nor);print('upgrade: colour',u.u.mem_read(u.sym['display_color'],1)[0],'dead',u.dead);snap(u,'upgraded',ims)
press(u,25,600);u.run(300);snap(u,'upgraded, sound',ims)
d=look(pickle.load(open('nor2.pkl','rb')),'back to 1.3.0 from dp2',**old);post(d,10,0,0);press(d,25,800);print('downgrade dead',d.dead);print('after a restart dead',c.dead)
sheet(ims,'updown.png',3)
