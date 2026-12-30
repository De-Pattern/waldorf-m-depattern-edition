import sys,json,hashlib,os
sys.path.insert(0,'/home/claude/m/re');sys.path.insert(0,'/home/claude/m/te')
import patcher,apply
out='/mnt/user-data/outputs/m-firmware-dp2/';os.makedirs(out,exist_ok=True)
for n,f in(('host','M_Host_Firmware.dfu'),('dsp','M_DSP_Firmware.dfu')):
    im,bad,t=apply.build(n);p=json.load(open(f'/home/claude/m/te/build/{n}/{n}.wmpatch'));p=p['images'][n] if 'images' in p else p
    assert im==open(f'/home/claude/m/re/{n}_new.bin','rb').read(),'not the tested image '+n
    lay=json.load(open('/home/claude/m/te/src/patch_layout.json' if n=='host' else '/home/claude/m/te/src/dsp/patch_layout.json'))
    g=[(int(str(x['address'] if isinstance(x,dict) else x[0]),0),int(str(x.get('bytes',x.get('size')) if isinstance(x,dict) else x[1]),0)) for x in lay['gaps']] if bad else []
    out_of=[hex(t.base+i) for i in bad if not any(a<=t.base+i<k for a,k in g)]
    assert not out_of,(out_of,lay['gaps'][:2])
    assert len(im)<=(0x3FFFC-0x8000 if n=="host" else 1<<20)
    d=patcher.dfu_file(im,t.base);assert patcher.dfu_image(d)==im;open(out+f,'wb').write(d)
    print(f,len(d),hashlib.sha256(d).hexdigest()[:16],'unknown',len(bad),'in unused gaps')
