"""What the host sends to DSP 0 from its start and for a few sounds, as frames: frames.pkl."""
import sys,pickle
from lcd import *
L=[]
b=make2();watch(b)
def f(s):
    r=bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),4))
    if not L or L[-1]!=r:L.append(r)
def g(s):
    if s.u.reg_read(UC_ARM_REG_R1)==0:f(s)
b.on('dsps_link_send',f);b.on('dsp_link_send',g)
b.run(2500);b.starting=False;post(b,10,0,0);b.run(300);out={'start':list(L)};L.clear()
import collections
print('start',len(out['start']),collections.Counter(x[0] for x in out['start']))
for _ in range(5):turn(b,PAGE,1,200)
press(b,25,500);b.run(400)
def rec(n,f):
    L.clear();f();b.run(300);out[n]=list(L);print(n,len(L),[tuple(x) for x in L[:6]],flush=True)
def env():
    seek(b,ENV,'VCA ENV>General');dial(b,12,-130,1);dial(b,13,-130,1);dial(b,13,45,1);dial(b,14,-130,1);dial(b,15,-130,1);dial(b,15,30,1)
rec('pluck',env)
pickle.dump(out,open('frames.pkl','wb'))
