"""The whole DSP: boots an image, takes frames as from the host, renders blocks of 128 frames, and counts instructions."""
import struct,sys,pickle,numpy as np
import dspboot as D
from unicorn import *;from unicorn.arm_const import *
RING=0x20034fe0;READY=0x20039678;OFF=0x2003967a;TX=0x20018318;POLL=0x0800e966
class Synth:
    def __init__(s,image='dsp_new.bin',elf='/home/claude/m/te/build/dsp/patch.elf',boot=8_000_000):
        s.u,s.st,*_ ,s.near,s.reg,_d=D.boot(image,elf,boot);assert not s.st['bad'],s.st['bad']
        s.sym={}
        import subprocess
        for l in subprocess.check_output([D.P+'nm','-C',elf],text=True).splitlines():
            w=l.split(None,2)
            if len(w)==3:s.sym[w[2].split('(')[0]]=int(w[0],16)&~1
        s.pc=s.u.reg_read(UC_ARM_REG_PC);s.n=0;s.off=0;s.tick=0;s.stop=None;s.master=30000.0
        s.u.hook_add(UC_HOOK_BLOCK,s._b);s.count=False;s.stop=None
        s.u.hook_add(UC_HOOK_CODE,s._at,begin=POLL,end=POLL);s.u.ctl_flush_tb();s.go(lambda:True)
    def _b(s,uc,a,sz,x):
        if s.count:s.n+=1
    def go(s,stop,most=60_000_000):
        """Runs until the main loop looks around and stop() holds."""
        s.stop=stop;s.hit=False;s.skip=True
        for _ in range(most//20000):
            s.u.emu_start(s.pc|1,0xffffffff,count=20000);s.pc=s.u.reg_read(UC_ARM_REG_PC)
            if s.st['bad']:raise Exception(s.st['bad'])
            if s.hit:return
            s.ms()
        raise Exception('does not come back, at %x %s'%(s.pc,s.near(s.pc)))
    def _at(s,uc,a,sz,x):
        if s.stop and s.stop():s.hit=True;s.stop=None;uc.emu_stop()
    def ms(s):
        s.tick+=1;s.u.mem_write(0x20030bf0,struct.pack('<I',s.tick+1000))
    def send(s,*frames):
        for i in range(0,len(frames),100):
            h=s.u.mem_read(RING+0x400,1)[0]
            for f in frames[i:i+100]:s.u.mem_write(RING+4*h,bytes(f));h=h+1&255
            s.u.mem_write(RING+0x400,bytes([h]));s.ms();s.go(lambda:s.u.mem_read(RING+0x400,1)==s.u.mem_read(RING+0x401,1))
    def block(s):
        """128 frames of the 8 voices, 3.2 ms, as (128, 8) with voice 0 first."""
        s.u.mem_write(0x20039680,struct.pack('<f',s.master))
        s.u.mem_write(0x2001813e,bytes([min(127,max(int(s.master/512),s.master>0))]))
        for _ in range(3):s.ms()
        s.off^=1024;s.u.mem_write(OFF,struct.pack('<H',s.off));s.u.mem_write(READY,b'\1')
        s.go(lambda:s.u.mem_read(READY,1)==b'\0')
        d=np.frombuffer(bytes(s.u.mem_read(TX+2*s.off,2048)),'<u2').reshape(128,8)[:,::-1].astype(int)-32767
        f=lambda a:np.array(struct.unpack('<8f',s.u.mem_read(a,32)))
        return d,f(0x2001dc84),f(0x2001dc64),f(0x2001dcc4)
    def counted(s,f):
        n=[0]
        h=s.u.hook_add(UC_HOOK_CODE,lambda *a:n.__setitem__(0,n[0]+1));s.u.ctl_flush_tb();r=f();s.u.hook_del(h);s.u.ctl_flush_tb();return n[0],r
TG=[0]
def on(v,note,vel=110):TG[0]^=1;return [bytes([35,v,0,0]),bytes([2,v,note|TG[0]<<7,vel])]
def off(v,note):return [bytes([7,v,note,0])]
