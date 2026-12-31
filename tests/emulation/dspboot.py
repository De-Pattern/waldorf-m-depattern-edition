"""The DSP image from its reset vector, Cortex-M7 with dumb peripherals. Compares ours with the released 1.3.0."""
import sys,struct,collections,subprocess
from unicorn import *;from unicorn.arm_const import *
P='/home/claude/m/tc/xpacks/.bin/arm-none-eabi-'
def boot(image,elf,limit=400_000_000,irq=()):
    im=open(image,'rb').read();u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS);u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M7)
    u.mem_map(0,0x10000);u.mem_map(0x08000000,0x100000);u.mem_write(0x08000000,im);u.mem_map(0x20000000,0x80000)
    st=dict(n=0,fl=[],bad=None,last={},poll=collections.Counter(),en=[],vtor=None)
    reg={}
    def rd(uc,o,sz,base):
        a=base+o;v=reg.get(a&~3,0)
        if a==0x40023800:v=(v&~0x2a020002)|((v&1)<<1)|((v>>16&1)<<17)|((v>>24&1)<<25)|((v>>26&1)<<27)|((v>>28&1)<<29)
        elif a==0x40023808:v=(v&~12)|((v&3)<<2)
        elif a==0x40007004:v=0xffffffff      # PWR: regulator ready, overdrive ready
        elif a==0xE0001004:st['n']+=50;v=st['n']&0xffffffff
        elif 0xE0000000<=a:pass
        else:
            k=(uc.reg_read(UC_ARM_REG_PC),a);st['poll'][k]+=1
            if st['poll'][k]>200:v=0xffffffff if st['poll'][k]//20%2 else 0
        return v>>(8*(a&3))&((1<<8*sz)-1)
    def wr(uc,o,sz,v,base):
        a=base+o
        if sz!=4:
            old=reg.get(a&~3,0);sh=8*(a&3);m=((1<<8*sz)-1)<<sh;v=(old&~m)|(v<<sh&m)
        reg[a&~3]=v
        if 0x40023C00<=a<0x40023C20:st['fl'].append((hex(a),hex(v)))
        if 0xE000E100<=a<0xE000E120:st['en'].append((hex(a),hex(v)))
        if a==0xE000ED0C and v&4:st['bad']='reset asked for';uc.emu_stop()
    for b,s in((0x40000000,0x20000000),(0xE0000000,0x100000),(0xA0000000,0x10000)):u.mmio_map(b,s,rd,b,wr,b)
    def inv(uc,acc,a,n,v,x):st['bad']=('bad access',hex(a),'pc',hex(uc.reg_read(UC_ARM_REG_PC)),'lr',hex(uc.reg_read(UC_ARM_REG_LR)));return False
    u.hook_add(UC_HOOK_MEM_INVALID,inv)
    def it(uc,n,x):st['bad']=('exception',n,hex(uc.reg_read(UC_ARM_REG_PC)));uc.emu_stop()
    u.hook_add(UC_HOOK_INTR,it)
    # anything written into the program flash by a plain store
    u.hook_add(UC_HOOK_MEM_WRITE,lambda uc,acc,a,n,v,x:st['fl'].append(('store',hex(a),hex(uc.reg_read(UC_ARM_REG_PC)))),begin=0x08000000,end=0x080fffff)
    sp,pc=struct.unpack('<2I',im[:8]);u.reg_write(UC_ARM_REG_MSP,sp);u.reg_write(UC_ARM_REG_SP,sp)
    sym=[]
    if elf:
        for l in subprocess.check_output([P+'nm','-C',elf],text=True).splitlines():
            w=l.split(None,2)
            if len(w)==3 and w[1] in'tTA':sym.append((int(w[0],16)&~1,w[2]))
    near=lambda a:max((s for s in sym if s[0]<=a),default=(0,'?'))[1]
    trail=[];hot=collections.Counter();done=0
    while done<limit and not st['bad']:
        try:u.emu_start(pc|1,0xffffffff,count=20000)
        except UcError as e:
            st['bad']=st['bad'] or (str(e),hex(u.reg_read(UC_ARM_REG_PC)));break
        done+=20000;pc=u.reg_read(UC_ARM_REG_PC);hot[pc&~0x3f]+=1;trail.append(pc)
        if irq and done%100000==0:pass
    return u,st,trail,hot,near,reg,done
if __name__=='__main__':
    import time
    for n,(i,e) in {'1.3.0':('dsp.bin','/home/claude/m/ref/build/dsp/patch.elf'),'dp2':('dsp_new.bin','/home/claude/m/te/build/dsp/patch.elf')}.items():
        t=time.time();u,st,tr,hot,near,reg,done=boot(i,e,int(sys.argv[1]))
        print(n,'ran',done,'bad',st['bad'],'flash writes',len(st['fl']),st['fl'][:4],'irqs',st['en'][:8],'time',round(time.time()-t))
        print('   main loop reached',any(near(p)=='stock_0800b6a4' for p in tr[-60:]))
        print('   where',[(hex(a),near(a),c) for a,c in hot.most_common(6)],'sp',hex(u.reg_read(UC_ARM_REG_SP)),'primask',u.reg_read(UC_ARM_REG_PRIMASK))
        print('   polls',[(hex(k[0]),hex(k[1]),c) for k,c in st['poll'].most_common(6)])
