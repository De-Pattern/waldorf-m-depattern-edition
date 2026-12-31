"""The program that writes a DSP's flash (dsp_loader.cpp), taken out of a host image and run where the host puts it: at
0x20020010 in the RAM of an emulated STM32F767 with its flash controller. Power cuts at any moment, then again from there."""
import sys,struct,zlib,random,subprocess,re
from unicorn import *;from unicorn.arm_const import *
P='/home/claude/m/tc/xpacks/.bin/arm-none-eabi-'
SEC=[(0x8000*i,0x8000) for i in range(4)]+[(0x20000,0x20000)]+[(0x40000*i,0x40000) for i in(1,2,3)]
class Cut(Exception):pass
def loader(image,elf=None):
    """start and end of the loader, and its entry: from the symbols, or by its first and last instructions."""
    s={}
    for l in subprocess.check_output([P+'nm',elf],text=True).splitlines():
        w=l.split()
        if len(w)==3:s[w[2]]=int(w[0],16)
    d=open(image,'rb').read();a,b=s['dsp_loader_start'],s['dsp_loader_end'];return d[a-0x8008000:b-0x8008000],(s['dsp_loader']&~1)-a
class Dsp:
    def __init__(s,flash):s.flash=bytearray(flash.ljust(1<<20,b'\xff'));s.stat={'erased':[],'programmed':0,'outside':0}
    def start(s,code,entry,image,cut=None):
        blocks=(len(image)+255)//256;im=image.ljust(blocks*256,b'\xff');s.im=im;s.blocks=blocks
        t=b''.join(struct.pack('<I',zlib.crc32(im[i*256:i*256+256])) for i in range(blocks));s.table=t.ljust((len(t)+255)//256*256,b'\0');tc=zlib.crc32(t)
        u=s.u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS);u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M7);s.cut=cut;s.ops=0;s.bad=None
        u.mem_map(0x20000000,0x80000);u.mem_write(0x20000000,random.Random(1).randbytes(0x80000));u.mem_map(0x08000000,0x100000);u.mem_write(0x08000000,bytes(s.flash))
        A=0x20020000;u.mem_write(A,struct.pack('<4I',0x20040000,A+16+entry,blocks,tc));u.mem_write(A+16,code)
        s.r={0x40023C10:0x80000000,0x40023C14:1<<29};s.keys=[];s.rx=[];s.tx=bytearray();s.sel=False;s.dr=[]
        u.mmio_map(0x40000000,0x100000,s.rd,None,s.wr,None);u.mmio_map(0xE0000000,0x100000,lambda *a:0,None,lambda *a:None,None)
        u.hook_add(UC_HOOK_MEM_WRITE,s.fw,begin=0x08000000,end=0x080fffff)
        u.hook_add(UC_HOOK_MEM_INVALID,s.inv);u.hook_add(UC_HOOK_INTR,lambda uc,n,x:(setattr(s,'bad',('exception',n,hex(uc.reg_read(UC_ARM_REG_PC)))),uc.emu_stop()))
        u.reg_write(UC_ARM_REG_MSP,0x20040000);u.reg_write(UC_ARM_REG_SP,0x20040000);s.pc=A+16+entry;s.idle=0
    def inv(s,u,acc,a,n,v,x):s.bad=('bad access',hex(a),'pc',hex(u.reg_read(UC_ARM_REG_PC)));return False
    def tick(s):
        s.ops+=1
        if s.cut is not None and s.ops>=s.cut:s.dead=True;s.u.emu_stop()
    dead=False;early=0
    def fw(s,u,acc,a,n,v,x):
        if s.dead:return
        c=s.r.get(0x40023C10,0)
        if c>>31 or not c&1 or n!=4:s.bad=('program without unlock',hex(a),hex(c),n);u.emu_stop();return
        s.flash[a-0x08000000:a-0x08000000+4]=bytes(x&y for x,y in zip(s.flash[a-0x08000000:a-0x08000000+4],struct.pack('<I',v)));s.stat['programmed']+=1
        # the first word makes a DSP start: nothing else may be missing when it is written
        if a==0x08000000 and bytes(s.flash[:len(s.im)])!=s.im:s.early+=1
        s.tick()
    def rd(s,u,o,sz,x):
        a=0x40000000+o;v=s.r.get(a,0)
        if a in(0x4001101C,0x40023C0C,0x40023000):s.idle=0
        if a==0x40023800:v=(v&~0x02020002)|((v&1)<<1)|((v>>16&1)<<17)|((v>>24&1)<<25)
        elif a==0x40023808:v=(v&~12)|((v&3)<<2)
        elif a==0x40020010:
            v=0 if s.rx else 16          # PA4: selected while a frame comes
            if s.rx:s.idle=0
            else:
                s.idle+=1
                if s.idle>12:u.emu_stop()       # it only waits for a frame
        elif a==0x40015408:v=1 if s.rx else 0
        elif a==0x4001540C:v=s.rx.pop(0) if s.rx else 0
        elif a==0x4001101C:v=0x80
        elif a==0x40023000:v=s.crc()
        return v&((1<<8*sz)-1)
    def crc(s):return zlib.crc32(b''.join(s.dr))^0xffffffff
    def wr(s,u,o,sz,v,x):
        a=0x40000000+o
        if s.dead:return
        if a==0x40023008:s.dr=[]
        elif a==0x40023000:s.dr.append(struct.pack('<I',v&0xffffffff));return
        elif a==0x40011028:s.tx.append(v&255);return
        elif a==0x40023C04:
            s.keys.append(v)
            if s.keys[-2:]==[0x45670123,0xCDEF89AB]:s.r[0x40023C10]&=0x7fffffff
            return
        elif a in(0x40023C08,):s.bad=('option bytes touched',hex(v));u.emu_stop()
        elif a==0x40023C14:s.bad=('option bytes touched',hex(v));u.emu_stop()
        elif a==0x40023C10 and v>>16&1:
            if s.r[a]>>31:s.bad=('erase while locked',);u.emu_stop();return
            assert v&2;n=v>>3&15;b,l=SEC[n];s.stat['erased'].append(n)
            # a cut in the middle of an erase leaves anything behind
            if s.cut is not None and s.ops+400>=s.cut>s.ops:s.flash[b:b+l]=random.Random(s.cut).randbytes(l);s.dead=True;u.emu_stop();return
            s.flash[b:b+l]=b'\xff'*l;u.mem_write(0x08000000+b,b'\xff'*l);s.ops+=400;v&=~(1<<16)
        s.r[a]=v
    def run(s,n):
        s.idle=0
        try:s.u.emu_start(s.pc|1,0xffffffff,count=n)
        except UcError as e:s.bad=s.bad or (str(e),hex(s.u.reg_read(UC_ARM_REG_PC)))
        s.pc=s.u.reg_read(UC_ARM_REG_PC)
        if s.dead:raise Cut
        return not s.bad
    def frame(s,kind,data=b''):
        data=data.ljust(256,b'\0');t=0x5A17C0DE
        for w in struct.unpack('<65I',struct.pack('<I',kind)+data):t=((t<<1|t>>31)+w)&0xffffffff
        f=struct.pack('<I',kind)+data+struct.pack('<I',t);s.rx=list(struct.unpack('<%dH'%(len(f)//2),f))
        for _ in range(4):
            n=len(s.rx)
            if not n or not s.run(30000):break
            if len(s.rx)==n:break
        s.rx=[]         # a program at work misses the frame, as on the unit
        s.run(60000)
    def ask(s):
        for _ in range(4000):
            s.tx.clear();s.frame(0x10000)
            if s.bad:return None
            if len(s.tx)>=8:
                a=struct.unpack('<BBHHBB',s.tx[:8]);c=0x5a
                for b in s.tx[:8]:c^=b
                assert c==0;return a
            s.run(200000)
        return None
    def install(s):
        if not s.run(200000):return s.bad
        for _ in range(9000):
            a=s.ask()
            if a is None:return s.bad or 'no answer'
            st,cnt,first=a[:3]
            if st==3:return 'done'
            if st==4:return 'two banks'
            if st==2:s.frame(0x10001);s.run(100_000_000);continue
            for b in range(first,first+cnt):s.frame(b,s.im[b*256:b*256+256] if b<s.blocks else s.table[(b-s.blocks)*256:(b-s.blocks)*256+256])
        return 'gave up'
if __name__=='__main__':
    old=open('dsp.bin','rb').read();new=open('dsp_new.bin','rb').read()
    code,entry=loader(sys.argv[1],sys.argv[2]);print('loader',len(code),'bytes')
    for n,a,b in(('1.3.0 -> dp',old,new),('dp -> 1.3.0',new,old)):
        d=Dsp(a);d.start(code,entry,b);r=d.install();print(n,r,'flash right',bytes(d.flash[:len(b)])==b,d.stat,'first word too early',d.early,flush=True)
        if r!='done':sys.exit(1)
    first=0;N=int(sys.argv[3]);total=d.ops;rnd=random.Random(5);ok=0;starts=0
    for k in range(N):
        d=Dsp(old);d.start(code,entry,new,cut=rnd.randrange(1,total));cuts=0
        while True:
            try:r=d.install();break
            except Cut:
                cuts+=1;f=bytes(d.flash);
                if f[:4]==b'\0\0\x08\x20':starts+=f[:len(new)]!=new and f[:len(old)]!=old   # would start with half an image
                d.dead=False;d.start(code,entry,new,cut=rnd.randrange(1,total) if cuts<3 else None)
        first+=d.early;ok+=r=='done' and bytes(d.flash[:len(new)])==new
    print('power cuts: %d installs, each cut up to 3 times, %d end right; %d cuts left a half image that looks startable; first word too early: %d'%(N,ok,starts,first))
