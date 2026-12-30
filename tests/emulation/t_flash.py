# every write to the program flash or its registers, over a boot and a panel session with stores
from t_up import *
import nor_image
b=make();watch(b);b.nor=nor_image.blank();st=[]
b.u.hook_add(UC_HOOK_MEM_WRITE,lambda u,acc,a,n,v,x:st.append((hex(a),hex(u.reg_read(UC_ARM_REG_PC)))),begin=0x08000000,end=0x0803ffff)
b.run(3000);b.starting=False;post(b,10,0,0);b.run(60)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,1,120);press(b,13,2500);press(b,25,500)
for btn in(ENV,OSC,5):
    press(b,btn,300)
    for _ in range(14):turn(b,PAGE,1,60);dial(b,12,3);dial(b,13,2)
press(b,13,300);press(b,9,2500)
print('ms',round(b.ms()),'stores into program flash',st,'flash registers',sorted(set(b.flash_w)),'option key',[x for x in b.flash_w if x[0]=='0x4002200c'],'NOR writes',b.nor_ops['0x32'])
