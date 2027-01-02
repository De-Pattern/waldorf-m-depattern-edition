"""The code of 1.11 that runs from the ITCM RAM (src/dsp/moved_code.cpp): every way into it in the flash is an entry, every way out is sent on, the copy
is that of 1.11 but for those, and the flash runs nothing of it but the jumps."""
import sys,struct,json,re;sys.argv=['x']
from synth import *
from capstone import *
md=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_MCLASS);B=0x08000000;TE='/home/claude/m/te'
d=open('/home/claude/stock/dsp.bin','rb').read();L=json.load(open(TE+'/src/dsp/patch_layout.json'))
CH=[tuple(int(x,16)-B for x in r) for r in L['moved']];EN={int(s['address'],16)-B for s in L['sites'] if s['kind']=='entry'};SITES={int(s['address'],16)-B:4 if s['kind']=='call' else s['bytes'] for s in L['sites'] if s['kind']!='entry'}
inn=lambda a:next((c for c in CH if c[0]<=a<c[1]),None)
def target(d,a):
    h,l=struct.unpack_from('<HH',d,a)
    if h&0xf800!=0xf000 or l&0xd000!=0xd000:return None
    s=h>>10&1;o=(s<<24)|((1^(l>>13&1^s))<<23)|((1^(l>>11&1^s))<<22)|((h&0x3ff)<<12)|((l&0x7ff)<<1);return a+4+o-(s<<25)
new=open('dsp_new.bin','rb').read();CODE=0x12000
into={t for a in range(0x200,CODE,2) for t in [target(new,a)] if t and inn(t) and not inn(a)}
ptr={w-1-B for a in range(0,len(d)-4,4) for w in struct.unpack_from('<I',d,a) if w&1 and inn(w-1-B)}
trivial={t for t in ptr if d[t:t+2]==b'\x70\x47'}      # a function that only returns may stay
print('calls and pointers into it that are no entries:',[hex(x) for x in sorted((into|ptr)-EN-trivial)],'entries',len(EN))
# all paths through it, as patched
seen=set();todo=sorted(EN);out=set()
while todo:
    a=todo.pop();h=[]
    while a not in seen and inn(a):
        # an entry has its jump in the flash: the copy gets the bytes of 1.11
        src=d if any(e<=a<e+8 for e in EN) else new
        i=next(md.disasm(src[a:a+4],B+a),None);assert i,hex(a);seen.add(a);m,op,n=i.mnemonic,i.op_str,a+i.size;h.append((m,op))
        if a in SITES and m in('b.w','bl'):out.add(a);todo.append(a+SITES[a]);break
        if m.startswith(('tbb','tbh')):
            k=next(int(o.split('#')[1],0) for q,o in reversed(h) if q.startswith('cmp'))
            todo+=[n+2*(d[n+j] if m.startswith('tbb') else struct.unpack_from('<H',d,n+2*j)[0]) for j in range(k+1)];break
        if '[pc' in op:
            t=(a+4&~3)+int(op.split('#')[-1].split(']')[0],0);assert inn(t),('reads outside',hex(a))
        c=m in('cbz','cbnz') or (m.split('.')[0] in('beq','bne','bhs','blo','bmi','bpl','bvs','bvc','bhi','bls','bge','blt','bgt','ble'))
        if c or m in('b','b.w','bl'):
            t=int(op.split('#')[-1],0)-B
            if inn(t)!=inn(a):out.add(a)
            if inn(t):todo.append(t)
            if m in('b','b.w'):break
        elif (m=='bx' or op.startswith('pc') or ('pc}' in op and m.startswith(('pop','ldm')))) and not any(q.startswith('it') for q,_ in h[-5:-1]):break
        a=n
sent={int(x,16)-B for x in re.findall(r'(?m)^\tsend\((0x[0-9a-f]+),',open(TE+'/src/dsp/moved_code.cpp').read())}
print('branches that leave it and are not sent on:',[hex(x) for x in sorted(out-sent)],'sent',len(sent))
F={k:[f for f in v if f[0] not in(42,43,19)] for k,v in pickle.load(open('frames.pkl','rb')).items()}
s=Synth();m=s.sym['moved_code'];bad=[];at=m;ok=True
for a,b in CH:
    c=bytes(s.u.mem_read(at,b-a));w=bytearray(new[a:b])
    for e in EN:
        if a<=e<b:w[e-a:e-a+8]=d[e:e+8]
    for e in sent:
        if a<=e<b:w[e-a:e-a+4]=c[e-a:e-a+4]
    ok&=c==bytes(w);at+=b-a
for x in sent:
    q=m+sum(z-y for y,z in CH if z<=x)+x-inn(x)[0];i=next(md.disasm(bytes(s.u.mem_read(q,4)),q));t=int(i.op_str.split('#')[-1],0)
    if i.mnemonic not in('bl','b.w') or not 0x20<=t<at:bad.append((hex(x),i.mnemonic,i.op_str))
print('the copy is right:',ok,'branches that lead nowhere:',bad)
H=[0,0];stub=set()
def fl(u,a,n,x):
    if a-B not in EN:stub.add(hex(a))
s.u.hook_add(UC_HOOK_BLOCK,lambda u,a,n,x:H.__setitem__(0,H[0]+1),begin=m,end=at)
for a,b in CH:s.u.hook_add(UC_HOOK_BLOCK,fl,begin=B+a,end=B+b-1)
s.u.ctl_flush_tb();TG[0]=0;s.send(*F['start'],*F['pluck'])
for v in range(8):s.send(*on(v,40+5*v))
for _ in range(20):s.block()
for v in range(8):s.send(*off(v,40+5*v))
for _ in range(20):s.block()
stub-={hex(B+t) for t in trivial};print('runs there:',H[0]>10000,'runs from the flash still:',sorted(stub))
