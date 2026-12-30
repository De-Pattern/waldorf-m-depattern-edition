"""Older versions on the storage that a newer one has written: sounds with its effects, the Maroon color."""
import sys,pickle,boot
from lcd import *
import lcd,tour
def up_(v,nor):
    d=dict(image='host_new.bin',elf='/home/claude/m/te/build/host/patch.elf') if v=='new' else dict(image=f'host_{v}.bin',elf=f'/home/claude/m/old/{v}/build/host/patch.elf')
    for m in(boot,lcd,tour):
        if hasattr(m,'make'):m.make=lambda _m=M,**k:_m(**{**d,**k})
    b=lcd.make2();watch(b);b.nor=bytearray(nor);er=next(v for k,v in b.sym.items() if k.split('(')[0]=='sound_slot_erase');b.u.mem_write(er&~1,b'\x00\x20\x70\x47');b.run(3500);b.starting=False;post(b,10,0,0);b.run(60);return b
M=boot.make;V=sys.argv[1:];nor=pickle.load(open('nor6.pkl','rb'));I=[]
def shot(b):b.run(1500);I.append(b.lcd.image().convert('RGB').copy())
b=up_('new',nor)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(300);press(b,13,900);b.run(1500);nor=bytes(b.nor)
for v in['new']+V:
    b=up_(v,nor);c=b.u.mem_read(b.sym['display_color'],1)[0];press(b,25,600);b.run(300);r=[]
    for k in range(3):
        if k:turn(b,24,1,1500)
        seek(b,MIX,'MIX>Effect');shot(b);seek(b,MIX,'MIX>Effect2');shot(b);r.append(b.dead)
    f=[x[1] for x in b.frames if x[1][0]==37 and x[1][2]==0]
    print(v,'color',c,'dead',r,b.dead,'effect types sent',[x[3] for x in f][-6:],flush=True)
o=Image.new('RGB',(6*326,(len(I)//6)*246))
for i,x in enumerate(I):o.paste(x,(i%6*326,i//6*246))
o.save('/tmp/down.png')
