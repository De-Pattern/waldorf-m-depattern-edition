"""VocKeys alone, compiled for this computer, on a plain saw: the overtones have to hold still. 0.6.0 moved by up to 80 %."""
import subprocess,tempfile,os,numpy as np
from scipy.signal import butter,sosfiltfilt
R=40000;S='/home/claude/m/te';t=tempfile.mkdtemp()
subprocess.run(['g++','-O2','-I'+S+'/src/dsp','-I'+S+'/include/dsp','vocoder_native.cpp',S+'/src/dsp/vocoder.cpp','-o',t+'/k'],check=True)
worst=0
for f0,below in((110,0),(146.83,0),(220,0),(440,0),(110,1),(220,1),(440,1)):
    x=np.arange(R*5)/R;x=sum(np.sin(2*np.pi*f0*h*x)/h for h in range(1,int(19000/f0)))*.5
    k=np.zeros((len(x)//16,13));k[:,0]=2*f0/R;k[:,6]=1;x.astype('<f4').tofile(t+'/a');k.astype('<f4').tofile(t+'/b')
    subprocess.run([t+'/k',t+'/a',t+'/b',t+'/c','0','36','0',str(127*below),'0','0'],check=True);y=np.fromfile(t+'/c','<f4').reshape(-1,2)[R*2:,0].astype(float);o=[]
    for f in(500,1500,3000,4500):
        b=sosfiltfilt(butter(3,[f*.8,f*1.2],'band',fs=R,output='sos'),y);q=np.sqrt(sosfiltfilt(butter(6,30,fs=R,output='sos'),b*b).clip(1e-12))[8000:-8000:200];o.append(float(q.std()/q.mean()*1.41))
    worst=max(worst,*o);print(f0,'below',below,['%.3f'%v for v in o])
print('steadiest it gets: worst movement %.3f'%worst)
