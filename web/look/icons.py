"""The mark of Depattern fw: a D of pixels that comes apart to the right, on a maroon tile with a shadow of pixels.
Drawn once on a grid of 16 by 16 and made larger in whole steps. Writes icon.svg, icon.ico and the PNG files.  icons.py"""
import struct,zlib
from pathlib import Path
HERE=Path(__file__).parent/'icons'
D=['#####.o...','######.o..','##..###.o.','##...##o.o','##...##.o.','##..###o..','######.o..','#####.o...']
TILE,EDGE,PALE,DUST,SHADE=(127,47,62),(152,64,79),(244,238,238),(211,166,171),(100,40,52)
N=16
def grid():
    g=[[None]*N for _ in range(N)]
    for y in range(N):
        for x in range(N):
            if x<14 and y<14:g[y][x]=TILE
            elif x>=1 and y>=1 and (x+y)%2==0:g[y][x]=SHADE       # the shadow: every second pixel
    for i in range(14):g[0][i]=g[i][0]=EDGE
    for y,row in enumerate(D):
        for x,c in enumerate(row):
            if c!='.':g[y+3][x+2]=PALE if c=='#' else DUST
    return g
def png(size):
    g=grid();k=size//N;pad=(size-k*N)//2;raw=b''
    for y in range(size):
        raw+=b'\0'
        for x in range(size):
            gx,gy=(x-pad)//k,(y-pad)//k;c=g[gy][gx] if 0<=gx<N and 0<=gy<N and x>=pad and y>=pad else None
            raw+=bytes(c+(255,)) if c else b'\0\0\0\0'
    ch=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    return b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>2I5B',size,size,8,6,0,0,0))+ch(b'IDAT',zlib.compress(raw,9))+ch(b'IEND',b'')
def svg(cells,size=N,extra=''):
    by={}
    for y,row in enumerate(cells):
        x=0
        while x<len(row):
            c=row[x];n=1
            while x+n<len(row) and row[x+n]==c:n+=1
            if c:by.setdefault(c,[]).append(f'M{x} {y}h{n}v1h-{n}z')
            x+=n
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size} {size}" shape-rendering="crispEdges">'+''.join('<path fill="#%02x%02x%02x" d="%s"/>'%(*c,''.join(d)) for c,d in by.items())+'</svg>'
def ico(sizes):
    p=[png(s) for s in sizes];at=6+16*len(p);h=struct.pack('<3H',0,1,len(p))
    for s,d in zip(sizes,p):h+=struct.pack('<4B2H2I',s%256,s%256,0,0,1,32,len(d),at);at+=len(d)
    return h+b''.join(p)
if __name__=='__main__':
    HERE.mkdir(exist_ok=True)
    (HERE/'icon.svg').write_text(svg(grid()));(HERE/'icon.ico').write_bytes(ico((16,32,48,64,128,256)))
    for s in(32,180,192,512):(HERE/f'icon-{s}.png').write_bytes(png(s))
