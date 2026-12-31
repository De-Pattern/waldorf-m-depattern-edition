"""The update of the main firmware over USB, from the messages to the restart, in our own compiled code. The boot loader's 32 KiB
hold a pattern; every erase and write is looked at."""
import io,contextlib,json,os,zlib,random,struct
with contextlib.redirect_stdout(io.StringIO()):
    from t_host import *
    from t_up import *
    import nor_image
    b=up(nor_image.blank())
u.mem_write(0x20000000,bytes(b.u.mem_read(0x20000000,0x28000)))
u.mem_write(0x08000000,b'\xff'*0x80000);u.mem_write(0x08008000,open('host_new.bin','rb').read())
boot=random.Random(7).randbytes(0x8000);u.mem_write(0x08000000,boot)
skip=[k for k in sym if k.split('(')[0] in('din_message','usb_midi_send_sysex','screen_queue_post_redraw','notice_show','waiting_events_handle','vTaskDelay','popup_say','widget_clear','dsps_reset','dsp_pin_a_write','ui_set_text','widget_draw')]
ad={S(k)&~1:k for k in skip};out=[];ev={'erase':[],'low':0,'reset':0}
def hk(uc,a,s,x):
    if a in ad:
        if ad[a].startswith('usb_midi_send_sysex'):
            p=uc.reg_read(UC_ARM_REG_R1);n=struct.unpack('<H',uc.mem_read(p,2))[0];out.append(list(uc.mem_read(p+2,n)))
        uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,hk)
def w(uc,acc,a,n,v,x):
    if a==0x40022014 and v>>16&1 and v&2:
        p=0x08000000+(v>>3&0xff)*2048;ev['erase'].append(p);uc.mem_write(p,b'\xff'*2048)
    if a in(0x4002200C,0x40022020):raise SystemExit('option bytes!')
    if 0x08000000<=a<0x08008000:ev['low']+=1
    if 0x08000000<=a<0x08080000:
        if bytes(uc.mem_read(a,n))!=b'\xff'*n:ev['dirty']=ev.get('dirty',0)+1
    if a==0xE000ED0C and v==0x05FA0004:ev['reset']+=1;uc.emu_stop()
u.hook_add(UC_HOOK_MEM_WRITE,w);u.hook_add(UC_HOOK_MEM_READ,lambda uc,acc,a,n,v,x:uc.mem_write(0xE000ED28,b'\0'*4),begin=0xE000ED28,end=0xE000ED2B);u.hook_add(UC_HOOK_MEM_READ,lambda uc,acc,a,n,v,x:uc.mem_write(0x40022010,b'\0'*4),begin=0x40022010,end=0x40022013);u.ctl_flush_tb()
D=lambda v,n:[v>>7*(n-1-i)&127 for i in range(n)]
def pack(b):
    o=[]
    for i in range(0,len(b),7):
        g=b[i:i+7];o.append(sum((x>>7)<<j for j,x in enumerate(g)));o+=[x&127 for x in g]
    return o
def send(cmd,*body):
    m=bytes([0xf0,0x7d,0x4d,cmd,*body,0xf7]);u.mem_write(0x20030000,struct.pack('<H',len(m))+m);out.clear()
    a=S('sysex_message')&~1
    u.reg_write(UC_ARM_REG_R0,0x20002000);u.reg_write(UC_ARM_REG_R1,0x20030000);u.reg_write(UC_ARM_REG_SP,0x20027f00);u.reg_write(UC_ARM_REG_LR,0x080fff01)
    u.emu_start(a|1,0x080fff00,count=80_000_000);return out[-1][4:-1] if out else None
target=open('host.bin','rb').read();img=target+b'\xff'*(-len(target)%256);N=len(img)//256
print('begin',send(0x10,*D(len(img),4),*D(zlib.crc32(img),5)))
bad=img[:256*3]
for i in range(N):
    r=send(0x01,*D(i+1,2),*pack(img[256*i:256*i+256]))
    if not r or r[2] not in(1,2):print('block',i+1,r);break
print('last block says',r,'(2 = checked and right)')
send(0x14);app=bytes(u.mem_read(0x08008000,len(target)))
print('restart asked',ev['reset'],'new firmware in place',app==target,'boot loader untouched',bytes(u.mem_read(0x08000000,0x8000))==boot and not ev['low'],'lowest page erased',hex(min(ev['erase'])),'written without an erase',ev.get('dirty',0))
# a damaged transfer
ev['erase'].clear();u.mem_write(0x08008000,open('host_new.bin','rb').read());u.mem_write(0x20000000,bytes(b.u.mem_read(0x20000000,0x28000)))
send(0x10,*D(len(img),4),*D(zlib.crc32(img)^1,5))
for i in range(N):r=send(0x01,*D(i+1,2),*pack(img[256*i:256*i+256]))
print('wrong check sum: M answers',r,'pages of the running firmware erased',sum(p<0x08044000 for p in ev['erase']))
