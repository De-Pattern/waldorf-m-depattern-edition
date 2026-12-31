"""The patch on Waldorf's own 1.11."""
import sys,os,json,base64,hashlib
TE=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),"te");sys.path.insert(0,TE)
import patcher
HERE=os.path.dirname(os.path.abspath(__file__));STOCK=os.environ.get('M_STOCK','/home/claude/stock')
def build(name):
    """The new image from Waldorf's own 1.11 (host.bin and dsp.bin out of M_FW_1_11.zip, in M_STOCK): the patch names its checksum."""
    t=patcher.IMAGES[name];s=open(f'{STOCK}/{name}.bin','rb').read();p=json.load(open(f'{TE}/build/{name}/{name}.wmpatch'));p=p['images'][name] if 'images' in p else p
    assert hashlib.sha256(s).hexdigest()==p['firmware']['image_sha256'],'not 1.11 as Waldorf released it'
    im=bytearray(s)+bytes(p['image_bytes']-len(s))
    for w in p['writes']:
        d=base64.b64decode(w['data']);a=w['address']-t.base;im[a:a+len(d)]=d
    for c in p['copies']:
        f=c['from']-t.base;a=c['to']-t.base;n=c['bytes'];im[a:a+n]=s[f:f+n]
    return bytes(im),t
if __name__=='__main__':
    for n in sys.argv[1:]:
        im,t=build(n);print(n,len(im),'bytes from the official 1.11, sha256',hashlib.sha256(im).hexdigest()[:16])
        open(f'{HERE}/{n}_new.bin','wb').write(im)
