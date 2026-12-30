from unicorn import *;from unicorn.arm_const import *
import struct,subprocess
P='/home/claude/m/tc/xpacks/.bin/arm-none-eabi-'
im=open('host_new.bin','rb').read()
sym={}
for l in subprocess.check_output([P+'nm','-C','/home/claude/m/te/build/host/patch.elf'],text=True).splitlines():
    w=l.split(None,2)
    if len(w)==3:sym[w[2]]=int(w[0],16)
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS);u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
u.mem_map(0x08000000,0x100000);u.mem_map(0x20000000,0x40000);u.mem_map(0x10000000,0x10000);u.mem_map(0x40000000,0x20000000);u.mem_map(0xE0000000,0x100000)
u.mem_write(0x08008000,im);u.mem_write(0xE000ED88,struct.pack('<I',0xF00000))
def S(n):
    m=[k for k in sym if k==n or k.startswith(n+'(')];assert len(m)>=1,n;return sym[m[0]]
def call(n,*r,stop=2000000):
    a=S(n) if isinstance(n,str) else n
    for i,v in enumerate(r):u.reg_write(UC_ARM_REG_R0+i,v&0xffffffff)
    u.reg_write(UC_ARM_REG_SP,0x20027f00);u.reg_write(UC_ARM_REG_LR,0x080fff01)
    u.emu_start(a|1,0x080fff00,count=stop);assert u.reg_read(UC_ARM_REG_PC)==0x080fff00,hex(u.reg_read(UC_ARM_REG_PC))
    return u.reg_read(UC_ARM_REG_R0)
def cs(a):
    return bytes(u.mem_read(a,24)).split(b'\0')[0].decode()
T=0x20020000
def s32(v):return struct.unpack('<i',struct.pack('<I',v))[0]
if __name__=='__main__':
    parts=S('part_records') if 'part_records' in sym else None
    print('defaults of the controls:',[ (u.mem_write(T,struct.pack('<i',p)),call(0x08011544,T))[1] for p in(7,21,37,50,76,87,224)],' others 6,8:',[(u.mem_write(T,struct.pack('<i',p)),call(0x08011544,T))[1] for p in(6,20,22)])
    seq=[0]
    for i in range(40):seq.append(s32(call('mod_step(int, int, int)',7,seq[-1],1)))
    print('up from Off:',seq[:41]);back=[38]
    for i in range(40):back.append(s32(call('mod_step(int, int, int)',7,back[-1],-1)))
    print('down:',back);print('every source once:',sorted(set(seq))[:39]==list(range(39)));print('other params:',s32(call('mod_step(int, int, int)',6,3,1)),s32(call('mod_step(int, int, int)',69,100,-4)))
    for p in range(238,271):
        u.mem_write(T,struct.pack('<iI',p,0));call('effect_param_name(int, char const**)',p,T+4);nm=cs(struct.unpack('<I',u.mem_read(T+4,4))[0])
        call('effect_param_text(int, int, char*)',p,5,T+16);tx=cs(T+16)
        lo,hi=s32(call('param_limited(int, int)',p,-999)),s32(call('param_limited(int, int)',p,999))
        print(p,nm,repr(tx),(lo,hi),end=' | ')
    print()
