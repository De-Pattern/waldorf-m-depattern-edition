from board import *
import time
RX=0x20009ae4
def make(image='host_new.bin',elf='/home/claude/m/te/build/host/patch.elf',**k):
    b=Board(image,elf,**k);b.later=[];b.frames=[];b.route=0;b.starting=True
    def say(s,t,ms=1.5):s.later.append((s.ms()+ms,t))
    def link(s):
        f=bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),4));d=s.u.reg_read(UC_ARM_REG_R1);s.frames.append((d,f))
        if d!=0:return
        if f[0]==43 and not b.starting:say(s,b'\x15',.3)      # asked whether it takes blocks: single frames, please
        if f[0]==19 and s.route==0:say(s,b'DEADBEEF\n')
        if f[0]==17 and s.route==0 and b.starting and f[2] in(15,16,17,18,19,20,21,22,23,24,25):say(s,b'0111')
    def route(s):
        s.route=s.u.reg_read(UC_ARM_REG_R0)&255
        if s.route==0 and b.starting:say(s,b'RDY!\n',3)
    b.on('dsp_link_send',link);b.on('dsp_route_pin_write',route)
    def step(s):
        while s.later and s.later[0][0]<=s.ms():
            for c in s.later.pop(0)[1]:
                buf,cap,rd,wr,n=struct.unpack('<5I',s.u.mem_read(RX+4,20))
                s.u.mem_write(buf+wr,bytes([c]));s.u.mem_write(RX+16,struct.pack('<2I',(wr+1)%cap,n+1&0xffffffff))
    b.step=step
    return b
if __name__=='__main__':
    b=make();t=time.time()
    try:b.run(float(sys.argv[1]))
    except Fault as e:print('FAULT',e)
    near=lambda a:max(((v,k) for k,v in b.sym.items() if v<=a),default=(0,'?'))
    print('regs',{hex(k):hex(v) for k,v in b.reg.items() if k>0xE0000000 or k>=0xA0000000 and k<0xB0000000});print('ms',round(b.ms()),'pc',hex(b.pc),'time',round(time.time()-t,1),'log',b.log[:5],'polls',[(hex(k[0]),hex(k[1]),n) for k,n in b.poll.most_common(12)],'active',b.active,'nor',dict(b.nor_ops),'frames',len(b.frames),b.frames[:6],'in',near(b.pc)[1])
