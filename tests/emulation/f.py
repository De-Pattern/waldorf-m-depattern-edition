import struct,sys
from capstone import *
b=open('dsp.bin','rb').read();B=0x08000000
md=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_MCLASS)
def dis(a,n):
    pos=a
    while pos<a+n:
        got=False
        for i in md.disasm(b[pos-B:a+n-B],pos):
            s=f"{i.address:#x}: {i.mnemonic} {i.op_str}"
            if 'pc, #' in i.op_str and i.mnemonic.startswith(('ldr','vldr')):
                t=((i.address+4)&~3)+int(i.op_str.split('#')[1].rstrip(']'),0)
                w=struct.unpack_from('<I',b,t-B)[0];s+=f"   ; {w:#x} {struct.unpack('<f',struct.pack('<I',w))[0]:.6g}"
            print(s);pos=i.address+i.size;got=True
        if pos<a+n: print(f"{pos:#x}: .hword {struct.unpack_from('<H',b,pos-B)[0]:#x}");pos+=2
if __name__=='__main__': dis(int(sys.argv[1],0),int(sys.argv[2],0))
