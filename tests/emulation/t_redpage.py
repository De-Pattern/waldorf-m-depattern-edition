"""How long a page takes to draw in a display colour, at the speed of the real processor: from the button to the last pixel of the first drawing."""
import sys;C=int(sys.argv[1]);IMG=sys.argv[2] if len(sys.argv)>2 else 'moving';sys.argv=['t_feel.py','moving']
src=open('t_feel.py').read().split("S=lambda")[0]
if IMG!='moving':src=src.replace("'host_new.bin')","'%s')"%IMG)
src=src.replace("post(b,10,0,0);b.run(60);press(b,25,500)","post(b,10,0,0);b.run(60)\nfor _ in range(5):turn(b,PAGE,1,60)\ndial(b,12,6,20)\nif C:dial(b,13,C,60)\nb.run(4000);press(b,25,500)")
exec(src);r=[];k=[]
for i in range(3):
    for btn in(OSC,ENV,MIX,1,4):
        b.run(150);win.clear();t=b.ms();post(b,btn,1,0);b.run(20);post(b,btn,0,0);b.run(280);w=[x-t for x in win];n=next((i for i in range(1,len(w)) if w[i]-w[i-1]>25),len(w));r.append(w[n-1] if w else 999)
press(b,ENV,500)
for i in range(10):b.run(300);win.clear();t=b.ms();post(b,13,1 if i%2 else -1,1);b.run(120);w=[x-t for x in win];k.append((w[0],w[-1]) if w else (999,999))
print('colour',C,IMG,'page complete after %.1f ms (mean %.1f)'%(max(r),sum(r)/len(r)),'a knob shows after %.1f, all of it after %.1f ms'%(max(a for a,_ in k),max(b for _,b in k)),b.dead)
