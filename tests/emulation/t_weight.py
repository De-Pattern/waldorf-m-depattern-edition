"""What the Screen Task does, in instructions: a redraw of pages against 0.10.0, and the moving pictures."""
import sys,subprocess;OLD='old' in sys.argv;sys.argv=['x']
import boot,lcd,tour
from lcd import *
K=dict(image='/home/claude/m/dev/re/host_new.bin',elf='/home/claude/m/dev/te/build/host/patch.elf') if OLD else {}
M=boot.make
for m in(boot,lcd,tour):
    if hasattr(m,'make'):m.make=lambda **k:M(**{**K,**k})
b=lcd.make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(4000);press(b,25,500);b.run(400)
TCB=0x2000b2e8;T=struct.unpack('<I',b.u.mem_read(b.sym['ui_task_ctx'],16)[0:4])[0]
import re
off=int(subprocess.check_output("grep -n 'task' /dev/null; echo 0",shell=True,text=True).split()[-1])
ctx=struct.unpack('<8I',b.u.mem_read(b.sym['ui_task_ctx'],32))
n={}
def hk(u,a,s,x):
    t=u.mem_read(TCB,4);t=bytes(t);n[t]=n.get(t,0)+(s>>1)
cur=lambda:{struct.unpack('<I',k)[0]:v for k,v in n.items()}
def measure(ms):
    n.clear();h=b.u.hook_add(UC_HOOK_BLOCK,hk);b.u.ctl_flush_tb();t=b.ms();b.run(ms);b.u.hook_del(h);b.u.ctl_flush_tb();r=cur();return sum(v for k,v in r.items() if k in ctx),b.ms()-t,sum(r.values())
def page(btn,t):
    seek(b,btn,t);settle(b);b.run(500);b.u.mem_write(b.sym['frame'] if 0 else 0x20000000,bytes(b.u.mem_read(0x20000000,1)))
import subprocess as sp
if __name__=='__main__':
    for btn,t in((4,'WAV1>Wave'),(2,'VCA ENV>General'),(5,'MIX>Effect')):
        seek(b,btn,t);settle(b);b.run(1500);press(b,24,0) if 0 else None
        # a full redraw of the page
        b.u.mem_write(b.sym['ui_task_ctx'],bytes(b.u.mem_read(b.sym['ui_task_ctx'],1)))
        n.clear();h=b.u.hook_add(UC_HOOK_BLOCK,hk);b.u.ctl_flush_tb();press(b,1 if btn!=1 else 2,1200);b.u.hook_del(h);b.u.ctl_flush_tb();print('to the LFO page from',t,sum(v for k,v in cur().items() if k in ctx))
    page(1,'LFO1>General')
    for name,ms in(('LFO page at rest',2000),):s,t,a=measure(ms);print(name,'Screen Task',s,'in',round(t),'ms')
