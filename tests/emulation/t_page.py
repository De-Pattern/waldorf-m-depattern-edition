from t_host import *
u.mem_map(0,0x10000)
def page(vt,n,label):
    pg=T+0x400;u.mem_write(pg,bytes(0x100));u.mem_write(pg,struct.pack('<3I',vt,0,{0x803d3a8:18,0x803d43c:12,0x803d3d8:7}[vt]));u.mem_write(pg+0x21,b'\5\6')
    # listen to what 1.11 is asked to bind and to title
    got=[]
    def hk(uc,a,s,x):
        if a==0x0800a090:got.append((uc.reg_read(UC_ARM_REG_R1),s32(uc.reg_read(UC_ARM_REG_R2))));uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
        if a==0x0800a2d8:got.append(cs(uc.reg_read(UC_ARM_REG_R1)));uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
        if a in(UG,S('screen_queue_post_update')&~1):got.append('graph' if a==UG else 'draw');uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
    UG=struct.unpack('<I',u.mem_read(vt+0x1c,4))[0]&~1
    h=u.hook_add(UC_HOOK_CODE,hk);u.ctl_flush_tb()
    call(struct.unpack('<I',u.mem_read(vt+0x24,4))[0]&~1,pg,n);u.hook_del(h);u.ctl_flush_tb()
    f=struct.unpack('<3I',u.mem_read(pg+4,12));print(label,n,got,'subpage',f[0],'pages',f[1],'groups',list(u.mem_read(pg+0x20,3)))
ENV,OSC,LFO=0x803d3a8,0x803d43c,0x803d3d8
for n in(0,6,7):page(LFO,n,'LFO')
for n in(0,4,17,18,19):page(ENV,n,'ENV')
for n in(0,11,12):page(OSC,n,'OSC')
# ---- sounds
slot=T+0x800;par=slot+64;eff=T+0xe00
import random
random.seed(1);params=[random.randrange(0,60) for _ in range(238)]
def put(p,v):u.mem_write(p,struct.pack(f'<{len(v)}h',*v))
def rd():
    call('effect_read(SoundSlot const&, short const*, EffectValues&)',slot,par,eff);return list(struct.unpack('<36b',u.mem_read(eff,36)))
u.mem_write(slot,bytes(1024));put(par,params);print('sound without effect ->',rd())
new=[1,80,90,64,10,20,30]+[3,4]*7+[50,20,-30,5,6,-64,63,30,25,38,-7]+[3,40,0,-64]
u.mem_write(eff,struct.pack('<36b',*new));call('effect_write(SoundSlot&, short const*, EffectValues const&)',slot,par,eff);u.mem_write(eff,bytes(36));print('round trip',rd()==new)
def tallent(v):
    c=5381
    for x in params:c=(c*33^(x&0xffff))&0xffffffff
    for x in v:c=(c*33^(x&255))&0xffffffff
    u.mem_write(slot+64+476,struct.pack('<I21b',c,*v)+b'\x55'*20);return rd()
for nm,ty in(('Spiral',1),('Crystal',2),('Hall',3),('Room',4)):
    r=tallent([ty,80,90,64,99,33,30]+[7,9]*7);print('Tallent',nm,'->',['Off','Carter','Grains','Hall','Vocoder'][r[0]],r[:21],'shapes',set(r[21:]))
# 1.4.0: curves behind the effect, detune in 192 to 195
for a,k in((40,-20),(-64,127),(0,0)):
    params[192:196]=[38,32,3,-8];put(par,params);tallent([3,80,90,64,99,33,30]+[7,9]*7)
    c=5381
    for x in params:c=(c*33^(x&0xffff))&0xffffffff
    for x in(a,k):c=(c*33^(x&255))&0xffffffff
    u.mem_write(slot+64+476+28,struct.pack('<I2b',c,a,k));print('Tallent 1.4.0 curves',a,k,'->',rd()[21:])

# up to 0.11.2: nothing behind the 32, whatever lies there; and what 0.12.0 writes is right for 0.11.2
params[192:196]=[7,8,9,10];put(par,params);old=new[:32];c=5381
for x in params+[0]*0:c=(c*33^(x&0xffff))&0xffffffff
for x in old:c=(c*33^(x&255))&0xffffffff
u.mem_write(slot+64+476,struct.pack('<I32b',c,*old)+b'\x77'*12);print('a sound of 0.11.2 ->',rd()==old+[0]*4)
u.mem_write(eff,struct.pack('<36b',*new));call('effect_write(SoundSlot&, short const*, EffectValues const&)',slot,par,eff);print('0.11.2 reads one of 0.12.0:',struct.unpack('<I32b',u.mem_read(slot+64+476,36))==(c,*old))
# sounds of 0.6.0: a Vocoder and a Water with bubbles
params[192:196]=[0]*4;put(par,params)
for ty in(4,5,6,7):
    v=[ty,50,30,90,70,81,60]+[7,9]*7+[50,20,-30,5,6,-64,63,30,25,38,-7]+[5,-9,4,63]
    u.mem_write(eff,struct.pack('<36b',*v));call('effect_write(SoundSlot&, short const*, EffectValues const&)',slot,par,eff);r=rd()
    w=list(v)
    if ty==4:w[0],w[1],w[5]=6,64,64
    if ty==5:w[0],w[2],w[12]=7,64,0
    print('0.6.0 type',ty,'->',r[:7],'as wanted',r==w)
kept=[]
for v in(3,4,5,6,7):
    call('sound_set_param_clamped(SoundRecord*, long, long)' if 'sound_set_param_clamped(SoundRecord*, long, long)' in sym else next(k for k in sym if k.startswith('sound_set_param_clamped')),0x20024000,238,v)
    kept.append(struct.unpack('<h',u.mem_read(0x20024000+26+2*238,2))[0])
print('effect set to 3 4 5 6 7 is kept as',kept)
