from tour import *
b=make();watch(b);b.run(2500);b.starting=False;press(b,25,500);seek(b,ENV,'VCA ENV>General')
fx=lambda n0:[(f[1][2] if False else f[1][2],) for f in b.frames[n0:]]
def got(n):
    r=[]
    for _,f in b.frames[n:]:
        if f[0]==0x25:
            v=f[1]<<16|f[2]<<8|f[3];r.append((f[2]>>0,f[3] if f[3]<128 else f[3]-256))
        elif f[0] in(10,11):r.append('stock %02x %s'%(f[1],f[2:].hex()))
    return r
nm={22:'VCA.ATK',23:'VCA.DEC',24:'VCF.ATK',25:'VCF.DEC',26:'WAV.CRV',27:'FRE.CRV'}
def t(what,f):
    n=len(b.frames);f();b.run(120);g=got(n);print(what,'->',[(nm.get(x[0],x[0]),x[1]) if isinstance(x,tuple) else x for x in g][-2:])
def shift(on):post(b,10,on,0);b.run(60)
shift(0)
for pg in('VCA ENV>General','WAVE ENV>Pts 3-4','FREE ENV>Pts 1-2','FREE ENV>S/R'):
    try:seek(b,ENV,pg)
    except AssertionError:
        print('no page',pg,'at',T[0]);continue
    for on in(0,1):
        shift(on)
        for e in range(12,16):
            t(f'{pg} {"Shift+" if on else ""}encoder {e-11}',lambda:dial(b,e,2,60))
    shift(0)
press(b,ENV,300);tt=[]
for _ in range(20):tt.append(T[0]);turn(b,PAGE,1,60)
print(tt)
