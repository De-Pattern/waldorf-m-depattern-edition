from t_up import *
from t_recall_h import bank
import pickle
c=make();watch(c);c.nor=bytearray(pickle.load(open('nor3.pkl','rb')))
a=next(v for k,v in c.sym.items() if k.split('(')[0]=='sound_slot_erase')&~1;c.u.mem_write(a,b'\x00\x20\x70\x47')
c.run(3500);c.starting=False;post(c,10,0,0);c.run(60)
print('bank kept',bank(c.nor)[:16],T);ims=[];press(c,25,600);snap(c,'after restart',ims);seek(c,ENV,'ENV>Punch');c.run(300);snap(c,'recalled',ims);press(c,11,900);snap(c,'11',ims);sheet(ims,'recall.png',3)
print('recall dead',c.dead)
