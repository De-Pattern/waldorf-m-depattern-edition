"""The arpeggiator: every mode, its own clock and one from outside that starts, stops, runs on and goes away; and while pictures move."""
import sys
WHO=sys.argv[1] if len(sys.argv)>1 else 'moving';sys.argv=['t_feel.py',WHO]
exec(open('t_feel.py').read().split("S=lambda")[0])
N=[];b.on('dsp_link_send',lambda s:(lambda f:N.append((s.ms(),f[2]&127)) if f[0]==2 else None)(bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),4))))
K=(48,55,60)
def clocks(ms):
    e=b.ms()+ms
    while b.ms()<e:midi(0xf8);b.run(20.8333)
LOG=[]
def play(name,clock=False,ms=1500,least=40):
    N.clear();[midi(0x90,k,100) for k in K];clocks(ms) if clock else b.run(ms);r=[t for t,n in N];seq=[n for t,n in N][:6];[midi(0x80,k,0) for k in K];clocks(300) if clock else b.run(300)
    g=[b-a for a,b in zip(r,r[1:])];print('%-34s notes %3d %s gaps %.0f to %.0f ms'%(name,len(r),seq,min(g or[0]),max(g or[0])),'ok' if len(r)>=least and (least==0)==(len(r)<=3) and (least==0 or max(g)<23) else LOG.append('FEW') or 'FEW',flush=True)
press(b,0,600)
for _ in range(85):post(b,13,1,1);b.run(6)
for _ in range(20):post(b,14,1,1);b.run(20)
post(b,12,1,1);b.run(300);play('own clock');clocks(500);play('clock from outside',True);midi(0xfc);b.run(5);clocks(500);play('it runs on after a Stop',True);midi(0xfa);clocks(500);play('after a Start',True)
midi(0xfc);b.run(5);play('Stop, and no clock any more',least=0);b.run(1000);play('a second later',least=0);press(b,8,0) if 0 else None;post(b,10,1,0);b.run(60);press(b,9,200);post(b,10,0,0);b.run(200);play('Shift + OK: Arp play');post(b,10,1,0);b.run(60);press(b,8,200);post(b,10,0,0);b.run(200);play('Shift + Cancel: Arp stop',least=0);midi(0xfb);clocks(300);play('Continue',True);b.run(1500);play('the clock went away without a Stop')
for btn,nm in((1,'LFO'),(ENV,'ENV'),(4,'WAV'),(MIX,'MIX')):press(b,btn,400);play(nm+' page');play(nm+' page, clock from outside',True);b.run(800)
press(b,0,300);post(b,12,1,1);b.run(300);play('mode 2, one shot',least=12);post(b,12,1,1);b.run(300);play('mode 3, hold')
print('arp plays:','FEW' not in LOG,'dead',b.dead)
