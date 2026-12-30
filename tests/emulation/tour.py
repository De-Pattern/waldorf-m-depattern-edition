from screens import *
import sys
def dial(b,e,v,ms=3):
    for _ in range(abs(v)):turn(b,e,1 if v>0 else -1,ms)
    b.run(80)
T=['']
def watch(b):
    def f(s):
        p=s.u.reg_read(UC_ARM_REG_R1);T[0]=bytes(s.u.mem_read(p,32)).split(b'\0')[0].decode('latin1')
    b.on('page_set_title',f)
def seek(b,btn,t):
    press(b,btn,300)
    for _ in range(0 if T[0]==t else 30):turn(b,PAGE,-1,12)
    for _ in range(45):
        if T[0]==t:break
        turn(b,PAGE,1,60)
    assert T[0]==t,(T,t);b.run(300)
def tour(color):
    ims=[];b=make();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(50)
    for _ in range(5):turn(b,PAGE,1,200)
    dial(b,12,6,30);dial(b,13,color,120);b.run(400);snap(b,f'{color}_system',ims)
    press(b,25,500)
    seek(b,ENV,'ENV>Punch')
    for e,v in((12,45),(13,20),(14,38)):dial(b,e,v)
    b.run(3500);snap(b,f'{color}_punch',ims)
    seek(b,ENV,'ENV>Curves')
    for e,v in((12,15),(13,30),(14,-40),(15,25)):dial(b,e,v)
    b.run(3500);snap(b,f'{color}_curves',ims)
    seek(b,OSC,'OSC>DetuneMod')
    dial(b,12,3,90);dial(b,13,24);dial(b,14,4,90);dial(b,15,-12);b.run(3500);snap(b,f'{color}_detune',ims)
    seek(b,OSC,'OSC1>Mod1');dial(b,12,0);b.run(200);snap(b,f'{color}_modctr',ims)
    for name,k1,k2 in(('carter',((13,20),(14,-10),(15,30)),((12,70),(13,30),(14,90))),('grains',((13,-10),(15,10)),((12,82),(13,30),(14,-20))),('hall',(),()),('vocoder',((13,-45),(14,-30)),((12,-10),(13,-20),(14,0)))):
        seek(b,MIX,'MIX>Effect');dial(b,12,1,80);[dial(b,e,v) for e,v in k1];b.run(3500)
        if name!='hall':snap(b,f'{color}_{name}1',ims)
        seek(b,MIX,'MIX>Effect2');[dial(b,e,v) for e,v in k2];b.run(3500)
        if name!='hall':snap(b,f'{color}_{name}2',ims)
    return b,ims
if __name__=='__main__':
    c=int(sys.argv[1]);b,ims=tour(c);sheet(ims,f'tour{c}.png',4)
