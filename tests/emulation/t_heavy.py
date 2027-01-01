"""Load of the whole DSP in heavy sounds: every engine, the digital filter, warps on both oscillators, an effect; all voices that there are."""
from synth import *
import sys
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
TE='/home/claude/m/te/build/dsp/patch.elf'
I={'1.11':('/home/claude/stock/dsp.bin',TE),'1.3.0':('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf'),'0.10.0':('dsp_0.10.0.bin',TE),'new':('dsp_new.bin',TE)}
def run(img,eng,filt,warp,fx,curves=0):
    s=Synth(*I[img]);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);e=lambda k,v:bytes([37,0,k,v&255])
    s.send(bytes([14,0,eng,0]),bytes([14,0,eng,0]),bytes([10,0,0,eng]),bytes([10,0,28,3]),bytes([10,0,34,5]),bytes([11,0,27,100]),bytes([11,0,28,100]))
    if filt is not None:s.send(bytes([10,0,6,1]),bytes([10,0,8,filt]),bytes([11,0,5,90]),bytes([11,0,6,60]))
    if warp:s.send(bytes([10,0,110,warp]),bytes([10,0,111,warp]),bytes([11,0,1,90]),bytes([11,0,3,90]))
    if curves:s.send(*[e(k,v) for k,v in {21:30,22:-20,23:40,24:20,25:30,26:20,27:-20,28:7,29:20,30:7,31:-20}.items()])
    if fx:s.send(e(1,70),e(2,60),e(3,90),e(4,64),e(5,64),e(6,60),e(0,fx),bytes([38,0,1,0]))
    n=[]
    for i in range(12):
        if i==1:
            for v in range(6 if fx else 8):s.send(*on(v,45+5*v))
        if i in(4,8,11):n.append(s.counted(s.block)[0])
        else:s.block()
    return max(n)
if __name__=='__main__':
    for eng in(0,1,2):
        for filt in(None,0):
            r=[]
            for img in('1.11','1.3.0','0.10.0','new'):
                for w in((0,) if img=='1.11' or eng==2 else (0,15)):
                    for fx in((0,) if img=='1.11' else (0,4 if img=='1.3.0' else 6)):
                        try:r.append('%s%s%s %d'%(img,' warp' if w else '',' fx' if fx else '',run(img,eng,filt,w,fx)//1000))
                        except Exception as x:r.append(f'{img} {w} {fx} {str(x)[:60]}')
            print('engine',eng,'digital filter',filt is not None,'|',' | '.join(r),flush=True)
