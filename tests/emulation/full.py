"""The whole wavetable in place, as in the M a moment after a sound has loaded."""
from t_warp import *
def fill(w,note=45,most=400):
    u=w.s.u;t=int(subprocess.check_output([D.P+'nm','-C',NEW[1]],text=True).split(' b (anonymous namespace)::tables')[0].split()[-1],16)
    w.play(note)
    for i in range(most):
        n=[0];w.s.go(lambda:(n.__setitem__(0,n[0]+1),n[0]>400)[1]);w.blocks(1);q=struct.unpack('<10I',u.mem_read(t,40))
        if q[1]&~q[2]==0xffffffff and q[6]&~q[7]==0xffffffff:break
    return i,q
import subprocess
if __name__=='__main__':
    w=W(NEW,1);print(fill(w)[0],[hex(x) for x in fill(w)[1]]);u=w.s.u
    p=struct.unpack('<I',u.mem_read(w.s.sym['capture_buf'],4))[0]
    x=np.frombuffer(bytes(u.mem_read(p,64*2048)),'<i2').reshape(64,1024);print([int(np.sqrt((x[i,:512].astype(float)**2).mean())) for i in range(64)])
