"""The whole DSP with what the host sent under random use (t_chaos_rec.py): nothing stops, every number stays finite, no block is too long, silence after All Notes Off."""
import sys,time,subprocess;A=sys.argv[1:];sys.argv=['x']
if len(A)>1 and A[1].isdigit():print(subprocess.run([sys.executable,'t_chaos_rec.py',A[0],A[1]],capture_output=True,text=True,check=True).stdout,end='');A=A[:1]
from synth import *
IMG=(A[1],A[2]) if len(A)>2 else ('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf')
L=pickle.load(open(f'chaos_{A[0]}.pkl','rb'));s=Synth(*IMG);k=0;t=0;T0=time.time();worst=[];bad=[];peak=0;recent=[]
V=s.sym['mod_sources'];N=39 if 'effect_param_set' in s.sym else 38
ptr=[struct.unpack('<I',s.u.mem_read(V+8*i+4,4))[0] for i in range(N)]
names={0x2001dcc4:'cutoff',0x2001dca4:'res',0x2001dc84:'left',0x2001dc64:'right'}
n=0;prev=None;end=L[-1][0];jump=[]
while t<end:
    q=[]
    while k<len(L) and L[k][0]<=t:
        if L[k][1] and L[k][1][0] not in(42,43,19):q.append(L[k][1])
        k+=1
    try:
        if q:s.send(*q);recent=(recent+q)[-40:]
        if n%40==0:c,(d,l,r,_)=s.counted(s.block);worst.append((c,round(t)))
        else:d,l,r,_=s.block()
    except Exception as e:bad.append(('STOPS',round(t),str(e)[:200],[tuple(x) for x in recent[-8:]]));break
    for a,nm in names.items():
        f=np.frombuffer(bytes(s.u.mem_read(a,32)),'<f4')
        if not np.isfinite(f).all() or abs(f).max()>1e6:bad.append((nm,round(t),f.tolist(),[tuple(x) for x in recent[-8:]]))
    for i,p in enumerate(ptr):
        if 0x20000000<=p<0x20080000:
            f=np.frombuffer(bytes(s.u.mem_read(p,32)),'<f4')
            if not np.isfinite(f).all() or abs(f).max()>8:bad.append((f'source {i}',round(t),f.tolist(),[tuple(x) for x in recent[-8:]]))
    if len(bad)>4:break
    t+=3.2;n+=1
worst.sort(reverse=True);print('seed',A[0],'blocks',n,'real time %.0f s'%(time.time()-T0),'longest (of every 40th)',worst[:3])
if not any(b[0]=='STOPS' for b in bad):
    s.send(bytes([20,0,0,0]));
    for _ in range(400):d,l,r,_=s.block()
    st=[struct.unpack('<i',s.u.mem_read(s.sym['adsr_voice']+56*v+16,4))[0] for v in range(8)] if 'adsr_voice' in s.sym else None
    print('after All Notes Off: stages',st,'left',l.round(3).tolist())
print('bad',bad[:5])
on={}
for _,f in L:
    if f and f[0]==2:on[f[1]&7]=1
    elif f and f[0]==7:on.pop(f[1]&7,None)
    elif f and f[0]==20:on.clear()
print('notes without an end',list(on),'chaos',not bad and not on and st==[0]*8 and worst[0][0]<520000)
