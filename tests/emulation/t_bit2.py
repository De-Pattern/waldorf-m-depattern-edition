"""Random sounds through the whole DSP: ours without curves against 1.3.0, sample by sample."""
import sys,random
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
S=[Synth('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf'),Synth()]
ids=sorted({f[2] for f in F['start'] if f[0]==11 and f[1]==0});seen={}
for f in F['start']:
    if f[0]==10 and f[1]==0:seen.setdefault(f[2],set()).add(f[3])
assert {54,55,56,57}<=set(ids);print(len(ids),'float ids',len(seen),'int ids')
for s in S:s.send(*F['start']);s.send(*F['pluck'])
bad=0;tot=0
for seed in range(int(sys.argv[1])):
    r=random.Random(seed);fr=[]
    for i in ids:
        if r.random()<.45:fr.append(bytes([11,0,i,r.randrange(128)]))
    for i in seen:
        if r.random()<.25:fr.append(bytes([10,0,i,r.randrange(0,8)]))
    # every other sound: a quick attack and an audible decay, held and then let go, so that all stages are played
    if seed%2:fr=[f for f in fr if f[2] not in(54,55,56,57)]+[bytes([11,0,i,x]) for i,x in((54,r.randrange(0,12)),(55,r.randrange(20,70)),(56,r.randrange(10,100)),(57,r.randrange(20,70)))]
    ev={0:fr+sum((on(v,r.randrange(24,96),r.randrange(1,128)) for v in range(8)),[]),(12 if seed%2 else 6):[bytes([7,v,0,0]) for v in range(4)]}
    same=[]
    for i in range(18 if seed%2 else 9):
        o=[]
        for s in S:
            if i in ev:s.send(*ev[i])
            o.append(s.block())
        same.append(all((x==y).all() for x,y in zip(*o)));pk=abs(o[0][0]).max()
    tot+=1;bad+=not all(same);print(seed,'same' if all(same) else ('DIFFERENT',same,abs(o[0][0]-o[1][0]).max(),[abs(o[0][k]-o[1][k]).max() for k in(1,2,3)]),'peak',pk,flush=True)
print('sounds',tot,'different',bad)
