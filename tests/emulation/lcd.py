"""What the LCD gets: the bytes on its bus, put into the windows that lcd_set_window opens."""
from tour import *
from unicorn.arm_const import *
class Lcd:
    def __init__(s,b):
        s.px=[0]*(W*H);s.win=None;s.by=bytearray();s.last=0;s.b=b
        old=b.pw
        def pw(u,off,size,v,base):
            if base+off==0x48001018 and size==4:
                if v==1<<10:s.by.append(s.last)
                elif v>>16&0xff==0xff:s.last=v&0xff
            old(u,off,size,v,base)
        b.pw=pw
    def window(s,m):
        s.end();s.win=None;r=[m.u.reg_read(x) for x in(UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];r.append(struct.unpack('<I',m.u.mem_read(m.u.reg_read(UC_ARM_REG_SP),4))[0]);s.win=r;s.by.clear()
    def end(s):
        if not s.win:return
        x,y,x1,y1=s.win;w=x1-x+1;n=w*(y1-y+1)
        if len(s.by)<2*n+1:return          # still on its way: do not lose it
        d=s.by[-2*n:]
        if 1:
            for i in range(n):s.px[(y+i//w)*W+x+i%w]=d[2*i]<<8|d[2*i+1]
        s.win=None
    def image(s):
        s.end();im=Image.new('RGB',(W,H));im.putdata([((p&31)*255//31,(p>>5&63)*255//63,(p>>11)*255//31) for p in s.px]);return im
def settle(b,quiet=400,most=20000):
    """Runs until nothing has gone to the LCD for a while. The main processor is slower here than in the M."""
    t0=b.ms();n=-1;q=b.ms()
    while b.ms()-t0<most:
        b.run(100);k=(len(b.lcd.by),tuple(b.lcd.win or()))
        if k!=n:n=k;q=b.ms()
        elif b.ms()-q>=quiet:return
    raise AssertionError('the screen never comes to rest')
def make2():
    import board
    b=None
    orig=board.Board.pw
    # the model has to be there before the peripherals are mapped
    holder={}
    def pw(self,u,off,size,v,base):
        l=holder.get('l')
        if l is not None and base+off==0x48001018 and size==4:
            if v==1<<10:l.by.append(l.last)
            elif v>>16&0xff==0xff:l.last=v&0xff
        return orig(self,u,off,size,v,base)
    board.Board.pw=pw
    b=make();l=Lcd.__new__(Lcd);l.px=[0]*(W*H);l.win=None;l.by=bytearray();l.last=0;l.b=b;holder['l']=l
    b.on('lcd_set_window',l.window);b.lcd=l;return b
