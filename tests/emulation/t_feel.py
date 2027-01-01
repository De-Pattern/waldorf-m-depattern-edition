"""How the M feels, side by side: knob to DSP, knob to display, button to page, note to DSP; the stacks of the tasks. One line for each image."""
import sys,subprocess,ast,os
def compare(names=('official','moving')):
    """The official 1.11 and the image under test with its pictures moving, at the speed of the real processor."""
    r={}
    for n,p in[(n,subprocess.Popen([sys.executable,__file__,n],stdout=subprocess.PIPE,text=True)) for n in names]:
        o=p.communicate()[0];print(o);r[n]={k.strip():ast.literal_eval(v) for k,v in(l.strip().rsplit('| ',1) for l in o.splitlines()[1:] if '|' in l)}
    a,b=(r[n] for n in names);P=[k for k in b if isinstance(b[k],dict) and 'note' in b[k]];worst=lambda q,x:max(q[k][x][1] for k in q if isinstance(q[k],dict) and 'note' in q[k])
    ok=True
    for t,x,most in(('a note goes out',"note",.2),('a chord of eight',"chord8",.2),('a knob reaches the DSP',"dsp",.2),('a knob shows',"lcd",20)):
        u,v=worst(a,x),worst(b,x);ok&=v<=u+most;print(f'{t} after at most {v} ms, official {u} ms')
    lost=[k for k in P if b[k]['notes']!=24 or b[k]['fast_sent']<30 or b[k]['fast_last_after']>1];u,v=a['page done'][1],b['page done'][1];ok&=v<=u and not lost
    ok&=min(b['stack left'].values())>=2048 and not b['dead'];print(f'a page is complete after at most {v} ms, official {u} ms');print('lost or late',lost,'least stack left',min(b['stack left'].values()));print('feels like the official firmware:',ok)
if len(sys.argv)<2:compare();sys.exit()
WHAT=sys.argv[1];MSI=int(sys.argv[2]) if len(sys.argv)>2 else 80000;sys.argv=['x']
import boot,board;from lcd import *;import lcd,ui
IM={'official':'/home/claude/stock/host.bin','tallent':'host.bin','0.10.0':'host_0.10.0.bin'}.get(WHAT,'host_new.bin')
o=board.Board.__init__
def init(s,image,elf,ms_instr=0,verbose=False):o(s,IM,elf,MSI,verbose)
board.Board.__init__=init;board.Board.LATE=1
b=make2();LFO=1
Q=b.sym['din_event_queue'];CUR=b.sym['pxCurrentTCB'];PR=b.sym['part_records'];sent=[];win=[]
rd=lambda a,n=1:struct.unpack(f'<{n}I',b.u.mem_read(a,4*n))
b.on('dsp_link_send',lambda s:sent.append((s.ms(),bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),1))[0])));b.on('lcd_set_window',lambda s:win.append(s.ms()))
tcb={};
def seen(s):
    t=rd(CUR)[0]
    if t not in tcb:tcb[t]=bytes(s.u.mem_read(t+52,12)).split(b'\0')[0].decode('latin1')
b.on('dsp_link_send',seen);b.on('lcd_set_window',seen)
if WHAT=='official':      # its start-up goes past dsp_link_send
    def first(s):
        f=bytes(s.u.mem_read(s.u.reg_read(UC_ARM_REG_R0),4))
        if s.starting and f[0]==19:s.later.append((s.ms()+1.5,b'DEADBEEF'))
        if s.starting and f[0]==17:s.later.append((s.ms()+1.5,b'0111'))
    b.on(0x0802baec,first)
b.run(12000 if WHAT=='official' else 3000);b.starting=False;post(b,10,0,0);b.run(60);press(b,25,500)
def midi(*m):
    v,buf,cap,r,wr,n=rd(Q,6);b.u.mem_write(buf+3*wr,bytes(m)+b'\0'*(3-len(m)));b.u.mem_write(Q+16,struct.pack('<2I',(wr+1)%cap,n+1))
if WHAT=='still':b.u.mem_write(b.sym['screen_follows'],b'\1');b.u.mem_write(0x200023dc+132+8,b'\1')
S=lambda x:(round(sum(x)/len(x),2),round(max(x),2)) if x else None
R={}
if WHAT not in('official','tallent'):watch(b)
def knobs(name):
    a=[];c=[];d=[]
    for i in range(16):
        if name[:6]=='EFFECT':midi(0x80,60,0);b.run(2);midi(0x90,60,100)
        b.run(330+7*i);sent.clear();win.clear();t=b.ms();post(b,13,1 if i&1 else -1,1);b.run(90)
        s=[x for x,k in sent if k!=2]
        if s:a.append(s[0]-t)
        w=[x for x in win if x>=t]
        if w:c.append(w[0]-t)
    # a fast turn: how long until everything has gone out
    b.run(300);sent.clear();t=b.ms()
    for i in range(30):post(b,14,1,1);b.run(4)
    e=b.ms();b.run(250);s=[x for x,k in sent if k!=2 and x<e+200];R[name]=dict(dsp=S(a),lcd=S(c),fast_last_after=round(max(s)-e,1) if s else None,fast_sent=len(s))
def notes(name):
    r=[];ch=[]
    for i in range(24):
        sent.clear();t=b.ms();midi(0x90,40+i,100);b.run(29+i%5);r+=[x-t for x,k in sent if k==2][:1];midi(0x80,40+i,0);b.run(21)
    for i in range(6):
        sent.clear();t=b.ms()
        for k in range(8):midi(0x90,48+3*k,100)
        b.run(60);z=[x-t for x,k in sent if k==2];ch.append(max(z) if len(z)>=8 else 99)
        for k in range(8):midi(0x80,48+3*k,0)
        b.run(80)
    R[name].update(note=S(r),chord8=S(ch),notes=len(r))
for n,btn in(('OSC',OSC),('ENV',ENV),('MIX',MIX),('LFO',LFO)):
    press(b,btn,600);knobs(n);notes(n)
if WHAT in('moving','still'):
    seek(b,4,'WAV1>Wave1 Warp')
    for i,v in((190,20),(207,60),(208,3),(209,60)):b.u.mem_write(PR+26+2*i,struct.pack('<h',v))
    b.run(500);knobs('WARP moved');notes('WARP moved')
    seek(b,MIX,'MIX>Effect');dial(b,12,3,200)
    for i in range(3):b.u.mem_write(PR+26+2*(238+7+2*i),struct.pack('<2h',5,60))
    b.run(500);knobs('EFFECT moved');notes('EFFECT moved')
p=[]
for k in range(3):
    for btn in(OSC,ENV,MIX,LFO):
        win.clear();t=b.ms();post(b,btn,1,0);b.run(40);post(b,btn,0,0);b.run(260);w=[x-t for x in win];n=next((i for i in range(1,len(w)) if w[i]-w[i-1]>25),len(w));w=w[:n];p.append((w[0],w[-1]) if w else (99,99))
R['page first pixel']=S([x for x,_ in p]);R['page done']=S([y for _,y in p])
st={}
for t,n in tcb.items():
    base=rd(t+48)[0];m=bytes(b.u.mem_read(base,16384));st[n]=len(m)-len(m.lstrip(b'\xa5'))
R['stack left']=st;R['dead']=b.dead
print(WHAT);[print('  ',k,'|',v) for k,v in R.items()]
