"""VocKeys in the whole DSP on held notes: overtones must hold still and peaks must not be cut. 0.6.0 scratched, and nothing here saw it."""
import sys,subprocess,numpy as np
from scipy.signal import butter,sosfiltfilt
FS=40000
def moves(y,f):
    b=sosfiltfilt(butter(3,[f*.8,f*1.2],'band',fs=FS,output='sos'),y);q=np.sqrt(sosfiltfilt(butter(4,25,fs=FS,output='sos'),b*b).clip(1e-9))[4000:-4000:200]
    t=np.arange(len(q));l=np.log(q+1e-9);return float((l-np.polyval(np.polyfit(t,l,3),t)).std())
def look(path):
    o=np.load(path)['o'].astype(float);y=o.mean(1)[20000:84000];m=[moves(y,f) for f in(1500,3000,4500)]
    top=abs(o).max();cut=0
    for c in o.T:
        a=abs(c)>.999*top;cut=max(cut,int((a[1:]&a[:-1]).sum()))
    return m,cut
if __name__=='__main__':
    if len(sys.argv)<2:subprocess.run([sys.executable,'cap.py','high'],check=True)
    for n in('high',):
        m,cut=look((sys.argv[1] if len(sys.argv)>1 else '')+f'cap_{n}.npz');print(n,'movement',' '.join('%.3f'%x for x in m),'cut',cut)
