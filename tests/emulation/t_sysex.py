import io,contextlib,json
with contextlib.redirect_stdout(io.StringIO()):from t_host import *
from t_up import *
import nor_image
with contextlib.redirect_stdout(io.StringIO()):
    b=up(nor_image.blank());press(b,25,500)
u.mem_write(0x20000000,bytes(b.u.mem_read(0x20000000,0x28000)))
T=0x20027000
got=[]
skip=[k for k in sym if k.split('(')[0] in('din_message','usb_midi_send_sysex','sound_view_show_sound_name','sound_view_refresh_titles','screen_queue_post_redraw','notice_show','waiting_events_handle','part_files_choose','dsps_link_send','dsps_send','dsps_take_blocks','dsp_send_sound_param','dsp_link_send','sound_param_apply_arp_lfo')]
ad={S(k)&~1:k for k in skip}
def hk(uc,a,s,x):
    if a in ad:
        if ad[a].startswith('usb_midi_send_sysex'):
            p=uc.reg_read(UC_ARM_REG_R1);n=struct.unpack('<H',uc.mem_read(p,2))[0];got.append(list(uc.mem_read(p+2,n)))
        uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,hk);u.ctl_flush_tb()
print(skip)
buf=0x20030000
def send(b):
    u.mem_write(buf,struct.pack('<H',len(b))+bytes(b));call(S('sysex_message')&~1,0x20002000,buf)

def dbg():
    n=lambda a:max(((v,k) for k,v in sym.items() if v<=a),default=0)[1]
    print(n(u.reg_read(UC_ARM_REG_PC)),hex(u.reg_read(UC_ARM_REG_LR)),n(u.reg_read(UC_ARM_REG_LR)),[n(w) for w in struct.unpack('<80I',u.mem_read(u.reg_read(UC_ARM_REG_SP),320)) if 0x8008000<w<0x8040000 and w&1][:12])
def part(x):got.clear();send([0xf0,0x3e,0x30,0,0x74,0x10,0,0,0xf7]);return got[-1]
try:send(json.load(open("/tmp/emit.json"))[0]["dp"])
except Exception:dbg()
E=json.load(open('/tmp/emit.json'));ok=0;bad=[]
for i,e in enumerate(E):
    for k in('dp','raw'):
        want=e['want'] if k=='dp' or i%3==0 else None
        send(e[k]);r=part(0)
        if want is None:continue
        d=[(j,x,y) for j,(x,y) in enumerate(zip(r,want)) if x!=y]
        if len(r)==len(want) and not d:ok+=1
        else:bad.append((i,k,len(r),len(want),d[:6]))
print('equal',ok,'different',len(bad),bad[:6])
ok=0;bad=[]
for i,e in enumerate(json.load(open('/tmp/emit14.json'))):
    send(e['raw']);r=part(0);w=e['want'];d=[(j,x,y) for j,(x,y) in enumerate(zip(r,w)) if x!=y]
    if len(r)==len(w) and not d:ok+=1
    else:bad.append((i,len(e['raw']),len(r),len(w),d[:6]))
print('Tallent 1.4.0: equal',ok,'different',len(bad),bad[:6])

# another sound: the settings kept for the effects of the one before are gone
k=sym['kept'];u.mem_write(k,b'\x9c'*100);send(json.load(open('/tmp/emit.json'))[0]['dp']);print('kept settings gone with another sound:',[u.mem_read(k+20*i,1)[0] for i in range(5)]==[0]*5)
