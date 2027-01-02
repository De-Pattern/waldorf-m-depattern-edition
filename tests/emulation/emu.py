import struct,subprocess,numpy as np
from unicorn import *
from unicorn.arm_const import *
P='/home/claude/m/tc/xpacks/.bin/arm-none-eabi-'
class Dsp:
    def __init__(s,image,elf=None):
        s.u=u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
        u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M7)
        u.mem_map(0,0x10000);u.mem_map(0x08000000,0x100000);u.mem_map(0x20000000,0x80000);u.mem_map(0xE0000000,0x100000);u.mem_map(0x40000000,0x10000000)
        s.im=open(image,'rb').read();u.mem_write(0x08000000,s.im)
        u.reg_write(UC_ARM_REG_CPACR,0xF00000) if hasattr(__import__('unicorn.arm_const'),'x') else None
        u.mem_write(0xE000ED88,struct.pack('<I',0xF00000))
        try:
            u.reg_write(UC_ARM_REG_FPEXC,0x40000000)
        except Exception as e: pass
        s.sym={}
        if elf:
            for l in subprocess.check_output([P+'nm','-C',elf],text=True).splitlines():
                w=l.split(None,2)
                if len(w)==3:s.sym[w[2]]=int(w[0],16)
        s.count=0
    def call(s,a,*r,f=(),count=False,sp=0x2000f000):
        u=s.u
        for i,v in enumerate(r):u.reg_write(UC_ARM_REG_R0+i,v&0xffffffff)
        for i,v in enumerate(f):u.reg_write(UC_ARM_REG_S0+i,struct.unpack('<I',struct.pack('<f',v))[0])
        u.reg_write(UC_ARM_REG_SP,sp);u.reg_write(UC_ARM_REG_LR,0x0807ff01|0)
        s.count=0;h=None
        if count:
            def hk(uc,ad,sz,x):s.count+=1
            h=u.hook_add(UC_HOOK_CODE,hk)
            u.ctl_flush_tb()
        u.emu_start(a|1,0x0807ff00,count=0)
        if h:
            u.hook_del(h);u.ctl_flush_tb()
        return u.reg_read(UC_ARM_REG_R0)
    def rf(s,a,n=1):
        v=struct.unpack(f'<{n}f',s.u.mem_read(a,4*n));return v[0] if n==1 else v
    def wf(s,a,*v):s.u.mem_write(a,struct.pack(f'<{len(v)}f',*v))
    def ri(s,a):return struct.unpack('<i',s.u.mem_read(a,4))[0]
    def wi(s,a,v):s.u.mem_write(a,struct.pack('<I',v&0xffffffff))
    def w8(s,a,v):s.u.mem_write(a,bytes([v&255]))
import os
REF=os.environ.get('REF')
def new():
    d=Dsp('dsp_ref.bin' if REF else 'dsp_new.bin','/home/claude/m/ref/build/dsp/patch.elf' if REF else '/home/claude/m/te/build/dsp/patch.elf')
    y=d.sym
    # start as features_run does, without app_main
    d.u.mem_write(0x20016000,bytes(0x2000))
    a,b,l=y['itcm_start'],y['itcm_end'],y['itcm_load'];d.u.mem_write(a,d.im[l-0x08000000:l-0x08000000+b-a])
    if 'moved_code_init()' in y:d.call(y['moved_code_init()'])
    d.call(y['mod_sources_init()']);d.call(y['effects_init()'])
    return d
