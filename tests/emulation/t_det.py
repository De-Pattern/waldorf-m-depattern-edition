from emu import *
V=3;SP=0x2000c000;OSC=0x2002fc60;PP=0x2001e4c4
def pitch(knob,amount=0,src=30,val=1.0,which=0):
    d=new();u=d.u
    ps=d.sym['effect_param_set(unsigned int, unsigned int, signed char)']
    d.call(ps,0,28+2*which,src);d.call(ps,0,29+2*which,amount)
    vals=d.ri(d.sym['mod_sources']+8*src+4);d.wf(vals+4*V,val)
    u.mem_write(PP+0x18+16*which,struct.pack('<h',knob))   # OSC1_DETUNE id 12, OSC2 id 20
    osc=OSC+0x1b8*V;d.wf(osc+8,1.0);d.wf(osc+12,1.0);d.wf(0x2002ec80+4*V,69.0)
    for o,v in((4,0),(8,0x2002ec80),(0x70,0x2002e9a0),(0x74,0),(0,0x2001d464),(0x14,0x20013800),(0x68,0x20013800),(0x18,0x20013800),(0x10,0x20013800)):d.wi(SP+o,v)
    for r,v in((UC_ARM_REG_R4,0),(UC_ARM_REG_R5,4*V),(UC_ARM_REG_R6,V),(UC_ARM_REG_R8,PP),(UC_ARM_REG_R9,osc),(UC_ARM_REG_R10,OSC),(UC_ARM_REG_R11,PP),(UC_ARM_REG_SP,SP),(UC_ARM_REG_S16,0)):u.reg_write(r,v)
    u.emu_start(0x080081e3,0x08008394)
    assert u.reg_read(UC_ARM_REG_SP)==SP
    return d.rf(osc+0x94,2)
b=pitch(0);c=lambda x:1200*np.log2(np.array(x)/np.array(b))
print('base',b)
print('knob +64 osc1',c(pitch(64)).round(1),' knob +32',c(pitch(32)).round(1))
for a in(63,32,8,-64):print('MAX source, amount',a,'->cents',c(pitch(0,a)).round(2))
print('osc2',c(pitch(0,63,which=1)).round(2),' half source',c(pitch(0,63,val=.5)).round(2),' source off',c(pitch(0,63,src=0)))
