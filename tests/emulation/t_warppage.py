"""The warp page with the new modes: their names on the dial, a picture for every amount, no fault."""
import sys;sys.argv=['x','3']
from lcd import *
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(500);press(b,25,500);b.run(400)
PR=next(v for k,v in b.sym.items() if k=='part_records');text={};wait=[];seen=set()
def back(u,a,n,x):
    if wait:v,o=wait.pop();text[v]=bytes(u.mem_read(o,10)).split(b'\0')[0].decode('latin1')
def entry(s):
    u=s.u;p=struct.unpack('<I',u.mem_read(u.reg_read(UC_ARM_REG_R0),4))[0]
    if p!=190:return
    wait[:]=[(u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2))];l=u.reg_read(UC_ARM_REG_LR)&~1
    if l not in seen:seen.add(l);u.hook_add(UC_HOOK_CODE,back,begin=l,end=l);u.ctl_flush_tb()
b.on('warp_param_text',entry)
P=lambda i:struct.unpack('<h',b.u.mem_read(PR+26+2*i,2))[0]
def pic():settle(b);b.lcd.end();return tuple(b.lcd.px[42*W:150*W])
seek(b,4,'WAV1>Wave1 Warp');settle(b);names=[];still=[]
for want in(17,18,19,20,21):
    for _ in range(200):
        if P(190)>=min(want,20):break
        dial(b,12,1,30)
    if want==21:dial(b,12,3,60)
    settle(b);names.append(text.get(P(190)))
    if want in(18,19,20):
        dial(b,13,-127);old=pic()
        for a in range(8):
            dial(b,13,16);new=pic()
            if new==old:still.append((names[-1],P(100) if 0 else a))
            if a==3:b.lcd.image().save(f'warp_{want}.png')
            old=new
        b.lcd.image().save(f'warp_{want}_full.png')
print('names',names);print('amounts that leave the picture as it is:',still);print('dead',b.dead)
