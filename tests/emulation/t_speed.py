"""Instructions from a page change to the last pixel on the LCD, by display color."""
from lcd import *
for C in(0,3,4):
    b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
    for _ in range(5):turn(b,PAGE,1,200)
    dial(b,12,6,30)
    if C:dial(b,13,C,900)
    last=[0,0];w=b.lcd.window
    b.on('lcd_set_window',lambda s:(last.__setitem__(0,s.time),last.__setitem__(1,last[1]+1)))
    r=[]
    press(b,25,1500);b.run(500)
    for btn in(OSC,ENV,5,OSC,ENV):
        t=b.time;last[1]=0;post(b,btn,1,0);b.run(40);post(b,btn,0,0);b.run(1500);r.append((round((last[0]-t)/1e3),last[1]))
    f=layout()['_ZL5frame'][0];print(C,'thousand instructions, windows',r,'colours',struct.unpack('<I',b.u.mem_read(f+4,4))[0],flush=True)
