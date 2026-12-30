"""The patch on an owner's own 1.3.0 files. Stock bytes at the old sites come back from the copies that 1.3.0 made of them."""
import sys,re,json,base64,struct
sys.path.insert(0,'/home/claude/m/te')
import patcher
def official():
    h=open('/home/claude/m/re/patcher13.html').read()
    m=re.search(r'<script id="firmware-data" type="application/json">(.*?)</script>',h,re.S)
    return json.loads(m.group(1))
def stocklike(name):
    im=bytearray(open(f'/home/claude/m/re/{name}.bin','rb').read());p=official()['images'][name];base=patcher.IMAGES[name].base
    known=bytearray(b'\1'*len(im))
    for w in p['writes']:
        n=len(base64.b64decode(w['data']));a=w['address']-base
        known[a:a+n]=b'\0'*n
    src=bytes(im)
    import hashlib
    assert hashlib.sha256(src).hexdigest()==p['result']['image_sha256'],'not the released 1.3.0'
    # a check that these files are 1.3.0 as released
    for c in p['copies']:
        t=c['to']-base;f=c['from']-base;n=c['bytes']
        im[f:f+n]=src[t:t+n];known[f:f+n]=b'\1'*n
    return bytes(im),known,p
def build(name):
    s,known,off=stocklike(name);t=patcher.IMAGES[name]
    p=json.load(open('/home/claude/m/te/build/waldorf-m.wmpatch' if len(sys.argv)<0 else f'/home/claude/m/te/build/{name}/{name}.wmpatch'))
    p=p['images'][name] if 'images' in p else p
    stock_len={'dsp':719792}.get(name) or json.load(open('/home/claude/m/te/src/patch_layout.json'))['firmware']['image_bytes']
    size=p['image_bytes'];im=bytearray(s[:stock_len])+bytes(size-stock_len);k=bytearray(known[:stock_len])+b'\1'*(size-stock_len)
    for w in p['writes']:
        d=base64.b64decode(w['data']);a=w['address']-t.base;im[a:a+len(d)]=d;k[a:a+len(d)]=b'\1'*len(d)
    for c in p['copies']:
        f=c['from']-t.base;a=c['to']-t.base;n=c['bytes']
        assert all(known[f:f+n]),('unknown stock bytes',hex(c['from']))
        im[a:a+n]=s[f:f+n];k[a:a+n]=b'\1'*n
    bad=[i for i in range(len(im)) if not k[i]]
    return bytes(im),bad,t
if __name__=='__main__':
    for n in sys.argv[1:]:
        im,bad,t=build(n);print(n,len(im),'bytes not known from stock:',len(bad),[hex(t.base+i) for i in bad[:8]])
        open(f'/home/claude/m/re/{n}_new.bin','wb').write(im)
