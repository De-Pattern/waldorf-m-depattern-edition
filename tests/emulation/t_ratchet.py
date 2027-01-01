"""Trap under modulation: how much its loudness is chopped. A held chord, one setting after the other moved by a slow LFO."""
import sys;sys.argv=['x']
from t_fx import *
from scipy.signal import butter,sosfiltfilt,hilbert,find_peaks,fftconvolve
T=np.arange(FS*4)/FS;chord=sum(np.sin(2*np.pi*f*h*T+f*h)/h for f in(98,174.6,220) for h in range(1,9))*.12
def chop(y):
    """Ripple of the envelope between 15 and 60 Hz against its mean, in windows of 0.1 s: median and worst; and the strongest period in ms."""
    e=np.sqrt(sosfiltfilt(butter(4,90,fs=FS,output='sos'),y*y).clip(1e-9));r=sosfiltfilt(butter(3,(15,60),'band',fs=FS,output='sos'),e)
    w=[r[i:i+4000].std()/e[i:i+4000].mean() for i in range(FS,len(y)-4000,4000)];q=r[FS:];c=fftconvolve(q,q[::-1])[len(q)-1:];c/=c[0];k=c[600:3200].argmax()+600
    h=sosfiltfilt(butter(4,4000,'high',fs=FS,output='sos'),y)[FS:];a=sosfiltfilt(butter(2,300,fs=FS,output='sos'),abs(h));global click;click=20*np.log10(np.percentile(a,99)/y[FS:].std())
    return np.median(w),max(w),k/FS*1e3,c[k]
def lfo(param,base,depth,hz=.8):return lambda b:[(param,int(np.clip(base+depth*np.sin(2*np.pi*hz*b*16/FS),0,127)))]
K=(110,108,90,0,0,0)        # time, feedback, mix, walk, damping, spread: the picture of Dec 31
if __name__=='__main__':
    for nm,k,s in[q for q in(('still',K,None),('walk by LFO',K,lfo(4,0,47)),('damping by LFO',K,lfo(5,0,75)),('time by LFO',K,lfo(1,110,20)),('time by LFO, a little',K,lfo(1,110,2)),('walk 123',K[:3]+(123,0,0),None),('walk 60',K[:3]+(60,0,0),None),('square LFO as recorded',K,lambda b:[(4,123 if (b*16/FS*.82)%1<.5 else 29),(5,0 if (b*16/FS*.82)%1<.5 else 75)])) if len(sys.argv)<2 or 1]:
        o,_=run(1,k,chord,seq=s);c=chop(o[0]);print('%-24s chopped: usually %.2f worst %.2f  period %.1f ms (%.2f)  clicks %.0f dB'%(nm,*c,click),flush=True);worst=max(globals().get('worst',-99),click)
    print('loudest clicks %.0f dB'%worst)
