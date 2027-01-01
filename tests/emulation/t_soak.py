"""Minutes of random playing and editing at the speed of the real processor, with moving pictures: every note goes out at once, nothing stops."""
import sys,random;SEC=int(sys.argv[1]) if len(sys.argv)>1 else 90;SEED=int(sys.argv[2]) if len(sys.argv)>2 else 1;WHO=sys.argv[3] if len(sys.argv)>3 else 'moving';sys.argv=['t_feel.py',WHO]
exec(open('t_feel.py').read().split("S=lambda")[0])
r=random.Random(SEED);on={};late=[];lost=0;events=0;h=0;end=b.ms()+SEC*1000;drawn=0
def heap():return b.u.mem_read(b.sym['xFreeBytesRemaining'],4) if 'xFreeBytesRemaining' in b.sym else b''
press(b,LFO,600);h0=heap()
while b.ms()<end:
    k=r.random();events+=1;hist=(globals().get('hist',[])+[(round(b.ms()%100000),round(k,2))])[-6:]
    if k<.12:post(b,r.choice([OSC,ENV,MIX,LFO,4,5]),1,0);b.run(r.randrange(5,40));post(b,OSC,0,0)
    elif k<.25:post(b,PAGE,r.choice([-1,1]),1)
    elif k<.6:post(b,r.choice([12,13,14,15]),r.choice([-5,-1,1,5]),1)
    elif k<.65:       # a modulation on a warp and on the effect
        for p in(190,207,209,245,247,249):b.u.mem_write(PR+26+2*p,struct.pack('<h',r.choice([3,4,5,6]) if p!=190 else r.randrange(21)))
        for p in(208,210,246,248,250):b.u.mem_write(PR+26+2*p,struct.pack('<h',r.randrange(-64,64)))
    elif k<.95:
        n=r.randrange(36,84);sent.clear();t=b.ms();off=n in on
        midi(0x80 if off else 0x90,n,0 if off else r.randrange(1,128));b.run(3)
        if off:del on[n]
        else:
            on[n]=1;z=[x-t for x,c in sent if c==2]
            if z:late.append(z[0])
            else:
                b.run(60);z=[x-t for x,c in sent if c==2];late.append(z[0] if z else 0);lost+=not z
            if not z or z[0]>1.2:print('SLOW' if z else 'NEVER',n,z[:1],'before',hist,[(round(x-t,1),c) for x,c in sent[:8]],'held',len(on),flush=True)
    else:b.run(r.randrange(100,900))
    if r.random()<.5:b.run(r.randrange(0,30)+r.random())
win.clear();press(b,ENV,400);st=min(len(m)-len(m.lstrip(b'\xa5')) for m in(bytes(b.u.mem_read(rd(t+48)[0],16384)) for t in tcb))
print('random',SEC,'seconds,',events,'events,',len(late),'notes, latest after %.2f ms'%max(late),'not sent',lost)
print('least stack left',st,'heap the same',heap()==h0,'still draws',len(win)>0,'dead',b.dead)
