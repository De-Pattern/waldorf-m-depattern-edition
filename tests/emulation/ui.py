from shot import *
ER=0x2000afb8
def post(b,code,val,typ):
    buf,cap,rd,wr,n=struct.unpack('<5I',b.u.mem_read(ER+4,20))
    b.u.mem_write(buf+12*wr,struct.pack('<3I',code&0xffffffff,val&0xffffffff,typ));b.u.mem_write(ER+16,struct.pack('<2I',(wr+1)%cap,n+1))
def press(b,c,ms=120):
    post(b,c,1,0);b.run(40);post(b,c,0,0);b.run(ms)
def turn(b,c,v,ms=60):post(b,c,v,1);b.run(ms)
def sheet(ims,path,cols=6):
    from PIL import ImageDraw
    w,h=320,256;s=Image.new('RGB',(w*cols,h*((len(ims)+cols-1)//cols)),(60,60,60));d=ImageDraw.Draw(s)
    for i,(t,im) in enumerate(ims):s.paste(im,(i%cols*w,i//cols*h+16));d.text((i%cols*w+4,i//cols*h+2),t,fill=(255,255,255))
    s.save(path)
if __name__=='__main__':
    b=make();b.run(2500);b.starting=False
    ims=[]
    for c in range(0,42):
        try:press(b,c)
        except Fault as e:print(c,e);break
        ims.append((f'btn {c}',shot(b)[0]))
    sheet(ims,'btn.png',7)
