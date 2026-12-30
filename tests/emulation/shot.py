from boot import *
from PIL import Image
import subprocess,re
def layout(elf='/home/claude/m/te/build/host/patch.elf'):
    r={}
    for l in subprocess.check_output([P+'nm','-S',elf],text=True).splitlines():
        w=l.split()
        if len(w)==4 and w[3] in('_ZL5frame','_ZL9frame_top'):r[w[3]]=(int(w[0],16),int(w[1],16))
    return r
W,H=320,240
def shot(b,path=None,scale=1):
    L=layout();f=L['_ZL5frame'][0];top=L['_ZL9frame_top'][0]
    bot=struct.unpack('<I',b.u.mem_read(f,4))[0];n=struct.unpack('<I',b.u.mem_read(f+4,4))[0]
    # palette: after recent[32], hold, held_color, flags
    st=bytes(b.u.mem_read(f,1024));off=PAL
    pal=struct.unpack('<192H',st[off+384:off+768])
    d=bytes(b.u.mem_read(top,192*W))+(bytes(b.u.mem_read(bot,48*W)) if bot else bytes(48*W))
    im=Image.new('RGB',(W,H));im.putdata([((pal[p]&31)*255//31,(pal[p]>>5&63)*255//63,(pal[p]>>11)*255//31) for p in d])
    if scale>1:im=im.resize((W*scale,H*scale),Image.NEAREST)
    if path:im.save(path)
    return im,n
# bottom 0, count 4, recent 8..40, hold 40, held_color 44..47, ready 47, sending 48, bus 49, redraw 50, update 51, blank 52 53, palette 54
PAL=54
if __name__=='__main__':
    b=make()
    for k in range(int(sys.argv[1])):
        try:b.run(1000)
        except Fault as e:print('FAULT',e);break
        im,n=shot(b,f'boot{k}.png');print(k,'colors',n,'frames',len(b.frames),'nor',dict(b.nor_ops),'pc',hex(b.pc),im.getbbox())
