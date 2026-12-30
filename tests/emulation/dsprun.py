"""After the boot: the interrupts that the DSP switched on, thousands of times, with the main loop between them."""
import dspboot as D,struct,sys
from unicorn import *;from unicorn.arm_const import *
R=[UC_ARM_REG_R0+i for i in range(13)]+[UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_XPSR,UC_ARM_REG_FPSCR]+[UC_ARM_REG_S0+i for i in range(32)]
def go(image,elf,rounds):
    u,st,tr,hot,near,reg,done=D.boot(image,elf,60_000_000)
    irqs=sorted({32*((int(a,16)-0xE000E100)//4)+b for a,v in st['en'] for b in range(32) if int(v,16)>>b&1})
    im=open(image,'rb').read();vt={n:struct.unpack_from('<I',im,4*(16+n))[0] for n in irqs}
    u.mem_map(0x10000000,0x1000);pc=u.reg_read(UC_ARM_REG_PC);ran={}
    for k in range(rounds):
        for n in irqs:
            reg[0x40026400]=reg[0x40026404]=(0x08200820 if k&1 else 0x04100410)   # DMA2: complete, or half
            sv=[u.reg_read(r) for r in R];sp=(sv[13]-256)&~7;u.reg_write(UC_ARM_REG_SP,sp);u.reg_write(UC_ARM_REG_LR,0x10000101)
            try:u.emu_start(vt[n]|1,0x10000100,count=3_000_000)
            except UcError as e:st['bad']=st['bad'] or (n,str(e),hex(u.reg_read(UC_ARM_REG_PC)))
            if st['bad']:return irqs,vt,near,st,k,ran
            if u.reg_read(UC_ARM_REG_PC)!=0x10000100:ran[n]=('did not return',hex(u.reg_read(UC_ARM_REG_PC)),near(u.reg_read(UC_ARM_REG_PC)))
            for r,v in zip(R,sv):u.reg_write(r,v)
            u.emu_start(pc|1,0xffffffff,count=4000);pc=u.reg_read(UC_ARM_REG_PC)
            if st['bad']:return irqs,vt,near,st,k,ran
    return irqs,vt,near,st,rounds,ran
for n,(i,e) in {'1.3.0':('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf'),'dp2':('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf')}.items():
    irqs,vt,near,st,k,ran=go(i,e,int(sys.argv[1]))
    print(n,'rounds',k,'bad',st['bad'],'no return',ran,'flash',st['fl'],[(q,near(vt[q])) for q in irqs])
