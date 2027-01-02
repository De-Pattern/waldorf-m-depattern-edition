"""The estimated time on a real M7 of heavy sounds, and where it goes: python3 m7prof.py image elf "(eng,filt,warp,fx,sym,curves)" ..."""
import sys,subprocess,bisect
AR=sys.argv[1:]
exec(open('/home/claude/m/re/t_cache.py').read().split("W=[")[0])
import m7
IMG,ELF=AR[:2];I['x']=(IMG,ELF);QUIET='-q' in AR
def measure(s,f):
    global T
    T=m7.Timer(s);t=T.measure(f);return t,T.c['imiss'],0
nm=subprocess.check_output(['/home/claude/m/tc/xpacks/.bin/arm-none-eabi-nm','-C',ELF],text=True).splitlines()
K=sorted({int(l[:8],16)&~1:l[11:95].replace('(anonymous namespace)::','') for l in nm if l[9:10] in 'tTwW' and not l[11:].startswith('$')}.items());KA=[k[0] for k in K]
for a in AR[2:]:
    if a=='-q':continue
    _,t,i,_2=run('x',*eval(a));C={}
    for ad,n in T.by.items():
        k=K[bisect.bisect_right(KA,ad)-1][1] if not 0x08000000<=ad<0x080a0000 else 'stock %x'%(ad&~0x3ff)
        C[k]=C.get(k,0)+n
    print(a,'%.0f %%'%(t/6912),dict(T.c),flush=True)
    if not QUIET:
        for k,n in sorted(C.items(),key=lambda x:-x[1])[:26]:print('   %4.1f %%  %s'%(n/6912,k[:90]))
