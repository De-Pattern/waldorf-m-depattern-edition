"""Random use of the whole host, and all that it sends to DSP 0 with its time: chaos_<seed>.pkl."""
import sys,random,pickle,subprocess;SEED=int(sys.argv[1]);SEC=int(sys.argv[2]);sys.argv=['x']
from lcd import *
r=random.Random(SEED);b=make2();watch(b);L=[];held=set()
def f(s):
    x=bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),4));L.append((s.ms(),x))
b.on('dsp_link_send',lambda s:f(s) if s.u.reg_read(UC_ARM_REG_R1)==0 else None);b.on('dsps_link_send',f)
S=b.sym if hasattr(b,'sym') else {}
Q=next(v for k,v in S.items() if k.startswith('din_event_queue'))
def midi(*m):
    x,buf,cap,rd,wr,n=struct.unpack('<6I',b.u.mem_read(Q,24))
    if n>=cap-1:return
    b.u.mem_write(buf+3*wr,bytes(m)+b'\0'*(3-len(m)));b.u.mem_write(Q+16,struct.pack('<2I',(wr+1)%cap,n+1))
b.run(2500);b.starting=False;post(b,10,0,0);b.run(60);press(b,25,400);end=b.ms()+SEC*1000;multi=0;what=collections.Counter() if 'collections' in globals() else __import__('collections').Counter()
def nrpn(p,v,ch=0):
    p+=8192;v+=8192
    for c,x in((99,p>>7),(98,p&127),(6,v>>7&127),(38,v&127)):midi(0xb0|ch,c,x);b.run(1)
while b.ms()<end and not b.dead:
    k=r.random();ch=r.randrange(4) if multi else 0
    if k<.34:
        n=r.randrange(30,90)
        if (ch,n) in held:midi(0x80|ch,n,0);held.discard((ch,n))
        else:midi(0x90|ch,n,r.randrange(1,128));held.add((ch,n))
        what['note']+=1
    elif k<.55:nrpn(r.randrange(0,272),r.choice([0,1,2,3,20,64,100,127,-64,-1,-30,r.randrange(-64,128)]),ch);what['nrpn']+=1
    elif k<.66:nrpn(r.choice([238,200,190,191,239,241,192,193,194,195,220,221]),r.randrange(0,9) if r.random()<.6 else r.randrange(-64,128),ch);what['engine']+=1
    elif k<.78:post(b,r.randrange(0,20),r.randrange(1024),2);what['pot']+=1
    elif k<.86:post(b,r.randrange(0,25),r.choice([-4,-1,1,4]),1);what['dial']+=1
    elif k<.92:c=r.choice([0,1,2,3,4,5,6,7,25]);post(b,c,1,0);b.run(20);post(b,c,0,0);what['button']+=1
    elif k<.95:midi(0xe0|ch,r.randrange(128),r.randrange(128));midi(0xb0|ch,1,r.randrange(128));midi(0xb0|ch,64,r.choice([0,0,127]))
    elif k<.965:midi(0xc0|ch,r.randrange(128));what['program']+=1
    elif k<.97:post(b,26,1,0);b.run(30);post(b,26,0,0);b.run(200);multi^=1;what['multi']+=1
    b.run(r.choice([1,2,5,20,60,200]))
for ch in range(4):
    midi(0xb0|ch,64,0)
    for n in range(128):
        if (ch,n) in held:midi(0x80|ch,n,0);b.run(2)
b.run(500);t=b.ms();L.append((t,None))
pickle.dump(L,open(f'chaos_{SEED}.pkl','wb'));print('seed',SEED,dict(what),'frames',len(L),'dead',b.dead)
