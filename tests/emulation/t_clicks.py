"""Every warp in every engine in loud and plain mixes: jumps from one end of the converter to the other, samples at its end, clicks against the unwarped sound."""
from t_heavy import *
NAMES='Off Bend+ Bend- Bend+- Asym Sync SyncWin Mirror Squeeze PWM Quant FM1 FM2 AM RM Fold Drive Noise Mask PD Cloud'.split()
def go(img,eng,warp,amt,l1,l2,rm,note,wt,filt,mod=0):
    s=S[img,eng];s.send(bytes([7,0,48,0]));s.send(bytes([10,0,28,wt]),bytes([10,0,34,wt]),bytes([11,0,27,l1]),bytes([11,0,28,l2]),bytes([11,0,87,rm]),bytes([10,0,6,filt]),bytes([10,0,8,0]),bytes([11,0,5,100]),bytes([11,0,6,110 if filt else 0]),bytes([10,0,110,warp]),bytes([10,0,111,warp]),bytes([11,0,1,amt]),bytes([11,0,3,amt]),bytes([10,0,2,3 if mod else 0]),bytes([11,0,2,mod]))
    s.send(*on(0,note));x=np.concatenate([s.block()[0][:,0] for _ in range(30)])[1280:].astype(int);j=abs(np.diff(x));return int((j>45000).sum()),int((abs(x)>=32700).sum()),int(j.max()),int(abs(x).max())
S={}
def make(img,eng):
    s=Synth(*I[img]);TG[0]=0;s.send(*F['start']);s.send(*F['pluck']);s.send(bytes([14,0,eng,0]),bytes([14,0,eng,0]),bytes([10,0,0,eng]));S[img,eng]=s
if __name__=='__main__':
    img=sys.argv[1];eng=int(sys.argv[2]);make(img,eng);top=21 if img!='1.3.0' else 18
    for mix in((112,112,0,0),(112,112,112,0),(112,112,112,1)):
        r=[]
        for w in range(top):
            a=[go(img,eng,w,amt,*mix[:3],note,wt,mix[3]) for amt in(50,110) for note in(36,60) for wt in(0,3,20)];q=(sum(x[0] for x in a),sum(x[1] for x in a),max(x[2] for x in a),max(x[3] for x in a));r.append((w,)+q)
        print(img,'engine',eng,'mix',mix,'| wraps, at the end, largest step, peak:',' '.join('%d:%d/%d/%d/%d'%x for x in r),flush=True)
