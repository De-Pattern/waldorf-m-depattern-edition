"""The host of the M in an emulator: Cortex-M4 with FreeRTOS, dumb peripherals, a DSP that only answers. Runs from reset."""
import struct,subprocess,sys,collections
from unicorn import *;from unicorn.arm_const import *
P='/home/claude/m/tc/xpacks/.bin/arm-none-eabi-'
class Fault(Exception):pass
class Board:
    def __init__(s,image,elf,ms_instr=12000,verbose=False):
        s.u=u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS);u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
        s.im=open(image,'rb').read()
        u.mem_map(0,0x10000);u.mem_map(0x1fff0000,0x10000);u.mem_write(0x1fff7590,bytes(range(1,13)));u.mem_map(0x08000000,0x40000);u.mem_write(0x08008000,s.im);u.mem_map(0x20000000,0x28000);u.mem_map(0xFFFFF000,0x1000)
        s.sym={}
        for l in subprocess.check_output([P+'nm','-C',elf],text=True).splitlines():
            w=l.split(None,2)
            if len(w)==3:s.sym[w[2]]=int(w[0],16)
        s.reg={};s.time=0;s.msi=ms_instr;s.pend=set();s.poll=collections.Counter();s.log=[];s.flash_w=[];s.verbose=verbose
        u.mmio_map(0x40000000,0x10000000,s.pr,0x40000000,s.pw,0x40000000)
        u.mmio_map(0x50000000,0x10000000,s.pr,0x50000000,s.pw,0x50000000)
        u.mmio_map(0xA0000000,0x10000,s.pr,0xA0000000,s.pw,0xA0000000)
        u.mmio_map(0xE0000000,0x100000,s.pr,0xE0000000,s.pw,0xE0000000)
        u.hook_add(UC_HOOK_INTR,s.intr)
        u.hook_add(UC_HOOK_MEM_INVALID,s.inv)
        u.hook_add(UC_HOOK_CODE,s.exc_ret,begin=0xFFFFF000,end=0xFFFFFFFF)
        s.svc=False;s.ret=None;s.hooks={};s.enabled=set();s.tasks=0
        u.reg_write(UC_ARM_REG_MSP,0x20028000);u.reg_write(UC_ARM_REG_SP,0x20028000)
        s.pc=struct.unpack_from('<I',s.im,4)[0]
        s.active=[];s.nor=bytearray(b'\xff'*(8<<20));s.nor_ops=collections.Counter();s.q=dict(s.q)
    # -- peripherals
    def ms(s):return s.time/s.msi
    def pr(s,u,off,size,base):
        a=base+off;v=s.reg.get(a&~3,0)
        k=(a,)
        if 0xA0001000<=a<0xA0001034:return s.qr(a-0xA0001000,size)
        if a==0xE0001004:v=int(s.time*(100000/s.msi))&0xffffffff
        elif a in s.special:v=s.special[a](s,v)
        elif 0x40000000<=a<0x40015000 and (a&0x3ff)==0x24 and (a<0x40002000 or a>=0x40010000):v=int(s.time*1000/s.msi)&0xffffffff   # timer counters: us
        else:
            pc=u.reg_read(UC_ARM_REG_PC);k=(pc,a);s.poll[k]+=1
            if s.poll[k]>400 and a<0xE0000000 and not 0x48000000<=a<0x50000000 and not 0x40021000<=a<0x40023000:
                # a loop that waits for a flag: show it both ways
                v=0xffffffff if (s.poll[k]//50)%2 else 0
        return v>>(8*(a&3)) & (0xffffffff if size==4 else (1<<8*size)-1)
    reg_free=set()
    special={0x40021000:lambda s,v:(v&~0x0a020402)|((v&1)<<1)|((v&0x100)<<2)|((v&0x10000)<<1)|((v&0x1000000)<<1)|((v&0x4000000)<<1),
             0x40021008:lambda s,v:(v&~0xc)|((v&3)<<2), 0x40021090:lambda s,v:v|((v&1)<<1),0x40021094:lambda s,v:v|((v&1)<<1),0x40021098:lambda s,v:v|((v&1)<<1),
             0x40007014:lambda s,v:0,0xE000E018:lambda s,v:max(1,int(s.reg.get(0xE000E014,79999)*(1-(s.time%s.msi)/s.msi))),0xE000ED04:lambda s,v:(s.active[-1] if s.active else 0)|((14 in s.pend)<<28)|((15 in s.pend)<<26),0xE000ED00:lambda s,v:0x410fc241,0xE000E400:lambda s,v:v&0xf0f0f0f0}
    def pw(s,u,off,size,v,base):
        a=base+off
        if 0xA0001000<=a<0xA0001034:s.qw(a-0xA0001000,size,v);return
        if size!=4:
            o=s.reg.get(a&~3,0);sh=8*(a&3);m=((1<<8*size)-1)<<sh;v=(o&~m)|((v<<sh)&m)
        s.reg[a&~3]=v
        if a==0xE000ED04 and v>>28&1:
            if s.LATE==1 and not s.again:s.again=True;u.emu_stop()      # the store runs again, by itself: the switch follows it at once
            else:s.again=False;s.pend.add(14)
        if a==0xE000ED0C and v>>16==0x5fa and v&4:raise_=s.log.append('SYSRESETREQ');s.reset=True;u.emu_stop()
        if 0xE000E100<=a<0xE000E120:
            for b in range(32):
                if v>>b&1:s.enabled.add(16+8*(a-0xE000E100)+b)
        if 0x40022000<=a<0x40022040:s.flash_w.append((hex(a),hex(v)))
    # -- the W25Q64 on the QUADSPI
    nor=None;q={'dlr':0,'ccr':0,'ar':0,'pos':0};jedec=bytes([0xef,0x40,0x17]);nor_ops=None
    def qr(s,o,size):
        q=s.q;i=q['ccr']&0xff
        if o==8:return 0x6|(8<<8)           # TCF, FTF, bytes in the FIFO; never busy
        if o!=0x20:return s.reg.get(0xA0001000+(o&~3),0)
        r=0
        for k in range(size):
            if i in(5,0x35,0x15):b=2 if i==0x35 else 0
            elif i==0x9f:b=s.jedec[q['pos']%3]
            elif i==0x90:b=(0xef,0x16)[q['pos']%2]
            elif i in(3,0xb,0x3b,0x6b,0xbb,0xeb):b=s.nor[(q['ar']+q['pos'])%len(s.nor)]
            else:b=0;s.nor_ops[('read?',hex(i))]+=1
            q['pos']+=1;r|=b<<(8*k)
        return r
    def qw(s,o,size,v):
        q=s.q
        if o==0x20:
            for k in range(size):
                b=v>>(8*k)&255;i=q['ccr']&0xff
                if i in(2,0x32):
                    a=q['ar'];a=(a&~255)|((a+q['pos'])&255);s.nor[a]&=b
                q['pos']+=1
            return
        if o==0x10:q['dlr']=v
        elif o==0x14:
            q['ccr']=v;q['pos']=0;i=v&255;s.nor_ops[hex(i)]+=1
            if i in(0x60,0xc7):s.nor[:]=b'\xff'*len(s.nor)
        elif o==0x18:
            q['ar']=v;q['pos']=0;i=q['ccr']&255
            n={0x20:4096,0x52:32768,0xd8:65536}.get(i)
            if n:a=v&~(n-1);s.nor[a:a+n]=b'\xff'*n
        else:s.reg[0xA0001000+o]=v
    reset=False
    def intr(s,u,n,x):
        if n==2:s.svc=True;u.emu_stop()
        elif n==8:s.ret=u.reg_read(UC_ARM_REG_PC)|1;u.emu_stop()
        else:s.log.append(('intr',n,hex(u.reg_read(UC_ARM_REG_PC))));s.dead=('exception',n,hex(u.reg_read(UC_ARM_REG_PC)));u.emu_stop()
    dead=None;step=None;LATE=int(__import__('os').environ.get('LATE','37'));again=False      # instructions that a pending exception can come late; 1: as in the chip
    def inv(s,u,acc,a,n,v,x):s.dead=('bad access',acc,hex(a),'pc',hex(u.reg_read(UC_ARM_REG_PC)),'lr',hex(u.reg_read(UC_ARM_REG_LR)));return False
    def exc_ret(s,u,a,n,x):s.ret=a|1;u.emu_stop()
    # -- exceptions, by hand: the CPU stays in thread mode and only changes its stack
    def push(s,vec):
        u=s.u;sp=u.reg_read(UC_ARM_REG_SP);ctl=u.reg_read(UC_ARM_REG_CONTROL)
        r=[u.reg_read(x) for x in(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R12,UC_ARM_REG_LR)]+[s.pc|1,u.reg_read(UC_ARM_REG_XPSR)|1<<24]
        al=sp&4;sp=(sp-104)&~7;r[7]=(r[7]&~(1<<9))|(0x200 if al else 0)
        u.mem_write(sp,struct.pack('<8I',*[x&0xffffffff for x in r]));u.reg_write(UC_ARM_REG_SP,sp)
        u.mem_write(sp+32,struct.pack('<18I',*[u.reg_read(UC_ARM_REG_S0+i) for i in range(16)],u.reg_read(UC_ARM_REG_FPSCR),0))
        lr=0xFFFFFFED if ctl&2 else 0xFFFFFFE9
        if s.active:lr=0xFFFFFFE1
        u.reg_write(UC_ARM_REG_CONTROL,ctl&~2)
        u.reg_write(UC_ARM_REG_LR,lr);s.pc=struct.unpack_from('<I',s.im,4*vec)[0]
        if s.pc in(0,):raise Fault(f'no handler {vec}')
        s.active.append(vec)
        if vec in(3,4,5,6):raise Fault(f'fault vector {vec}')
    def pop(s,lr):
        u=s.u
        if s.active:s.active.pop()
        c=u.reg_read(UC_ARM_REG_CONTROL)
        u.reg_write(UC_ARM_REG_CONTROL,c|2 if lr&4 else c&~2)
        sp=u.reg_read(UC_ARM_REG_SP);r=struct.unpack('<8I',u.mem_read(sp,32));
        if not lr&0x10:
            f=struct.unpack('<17I',u.mem_read(sp+32,68))
            for i in range(16):u.reg_write(UC_ARM_REG_S0+i,f[i])
            u.reg_write(UC_ARM_REG_FPSCR,f[16]);sp+=72
        sp+=32
        if r[7]&0x200:sp+=4
        for x,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R12,UC_ARM_REG_LR),r):u.reg_write(x,v)
        u.reg_write(UC_ARM_REG_SP,sp);s.pc=r[6];u.reg_write(UC_ARM_REG_XPSR,(r[7]&0xf8000000)|1<<24)
    def on(s,name,f):
        a=(name if isinstance(name,int) else next(v for k,v in s.sym.items() if k==name or k.startswith(name+'(')))&~1
        s.u.hook_add(UC_HOOK_CODE,lambda u,ad,n,x:f(s),begin=a,end=a)
    def ret_(s,v=None):
        if v is not None:s.u.reg_write(UC_ARM_REG_R0,v&0xffffffff)
        s.u.reg_write(UC_ARM_REG_PC,s.u.reg_read(UC_ARM_REG_LR))
    def run(s,ms,chunk=1500,until=None):
        u=s.u;end=s.time+ms*s.msi;nexttick=(s.time//s.msi+1)*s.msi
        while s.time<end:
            s.svc=False;s.ret=None
            n=1 if s.again else (min(chunk,300) if s.LATE==1 else chunk) if not s.pend or s.active else s.LATE
            try:u.emu_start(s.pc|1,0xffffffff,count=n)
            except UcError as e:
                if s.ret is None and not s.svc:raise Fault((str(e),s.dead,hex(u.reg_read(UC_ARM_REG_PC))))
            if s.dead:raise Fault(s.dead)
            if s.reset:raise Fault('reset asked for')
            s.time+=n
            if s.ret is not None:s.pop(s.ret)
            else:
                s.pc=u.reg_read(UC_ARM_REG_PC)
                if s.svc:s.push(11);continue
            if s.time>=nexttick:
                nexttick+=s.msi
                if s.reg.get(0xE000E010,0)&3==3:s.pend.add(15)
                for t,(a,vec) in {}.items():pass
            if s.pend and not u.reg_read(UC_ARM_REG_PRIMASK)&1:
                bp=u.reg_read(UC_ARM_REG_BASEPRI)
                if 15 in s.pend and not s.active and not bp:s.pend.discard(15);s.push(15)
                elif 14 in s.pend and not s.active and not bp:s.pend.discard(14);s.push(14)
            if s.step and not u.reg_read(UC_ARM_REG_PRIMASK)&1:s.step(s)
            if until and until(s):return True
