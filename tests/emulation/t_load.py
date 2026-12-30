"""Load of the whole DSP: six voices and an effect, blocks of 128 frames, against 1.3.0 with Room."""
from synth import *
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
def run(img,elf,typ,par):
    s=Synth(img,elf);TG[0]=0;s.send(*F['start']);s.send(*F['pluck'])
    e=lambda k,v:bytes([37,0,k,v&255])
    if typ:s.send(e(1,70),e(2,60),e(3,90),e(4,64),e(5,64),e(6,60),*[e(k,v) for k,v in par.items()],e(0,typ),bytes([38,0,1,0]))
    else:s.send(*[e(k,v) for k,v in par.items()])
    n=[]
    for i in range(16):
        if i==1:
            for v in range(6 if typ else 8):s.send(*on(v,45+5*v))
        if i in(4,9,15):n.append(s.counted(s.block)[0])
        else:s.block()
    return max(n)
C={21:30,22:-20,23:40,24:20,25:30,26:20,27:-20,28:7,29:20,30:7,31:-20}
O=('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf');N=('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf');Q=('dsp050.bin','/home/claude/m/pub/build/dsp/patch.elf')
for n,a in {'1.3.0 no effect':(*O,0,{}),'1.3.0 Spiral':(*O,1,{}),'1.3.0 Crystal':(*O,2,{}),'1.3.0 Room':(*O,4,{}),'0.5.0 Vocoder, curves':(*Q,4,C),'new no effect':(*N,0,{}),'new no effect, curves':(*N,0,C),'new Carter, curves':(*N,1,C),'new Vocoder, curves':(*N,4,C),'new Water, curves':(*N,5,C),'new VocKeys, curves':(*N,6,C),'new VocKeys own, curves':(*N,6,{**C,5:20})}.items():print(f'{n:26s}{run(*a)}',flush=True)
