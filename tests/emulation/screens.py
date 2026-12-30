from ui import *
ENV,OSC,MIX,PAGE=2,3,5,10
def start():
    b=make();b.run(2500);b.starting=False;press(b,25,400);return b
def goto(b,btn,pages):
    press(b,btn,300)
    for _ in range(pages):turn(b,PAGE,1,25)
    b.run(300)
def params(b,n0):
    # effect parameters that went to the DSP: message, part, number, value
    return [(f[1]) for f in b.frames[n0:]]
def snap(b,name,ims):
    im,_=shot(b);im.save(f'scr_{name}.png');ims.append((name,im))
if __name__=='__main__':
    b=start();ims=[]
    goto(b,ENV,18);snap(b,'env_punch_0',ims)
    n=len(b.frames)
    for e,v in((12,45),(13,20),(14,38)):
        for _ in range(abs(v)):turn(b,e,1,3)
        b.run(60)
    print('ENV>Punch sent',[f.hex() for f in params(b,n)][-3:],len(b.frames)-n)
    b.run(300);snap(b,'env_punch',ims)
    turn(b,PAGE,1,400);n=len(b.frames)
    for e,v in((12,15),(13,30),(14,-40),(15,25)):
        for _ in range(abs(v)):turn(b,e,1 if v>0 else -1,3)
        b.run(60)
    print('ENV>Curves sent',[f.hex() for f in params(b,n)][-2:]);b.run(300);snap(b,'env_curves',ims)
    goto(b,OSC,12);n=len(b.frames)
    for e,v in((12,3),(13,24),(14,5),(15,-12)):
        for _ in range(abs(v)):turn(b,e,1 if v>0 else -1,3)
        b.run(60)
    print('OSC>Detune sent',[f.hex() for f in params(b,n)][-2:]);b.run(300);snap(b,'osc_detune',ims)
    press(b,MIX,300)
    for p in range(12):b.run(200);snap(b,f'mix_{p}',ims);turn(b,PAGE,1,150)
    sheet(ims,'scr.png',5)
