import sys,json,hashlib,os
sys.path.insert(0,'/home/claude/m/re');sys.path.insert(0,'/home/claude/m/te')
import patcher,apply
v=open('/home/claude/m/te/VERSION').read().strip()
# Only what went through the whole gate is packed: the same version, the same images.
try:gate=json.load(open(f'/home/claude/m/re/gate-{v}.json'))
except FileNotFoundError:sys.exit(f'NOT PACKED: the gate has not run for {v} (python3 gate.py)')
now={n:hashlib.sha256(open(f'/home/claude/m/re/{n}_new.bin','rb').read()).hexdigest() for n in('host','dsp')}
if not gate['passed'] or gate['version']!=v or gate['images']!=now or not gate['clean'] or set(gate['checks'])!=set(__import__('gate').C):sys.exit('NOT PACKED: '+('checks failed' if not gate['passed'] else 'the gate saw other images' if gate['images']!=now else 'the source was not committed' if not gate['clean'] else 'there are newer checks'))
out=f'out/{v}/';os.makedirs(out,exist_ok=True)
for n,f in(('host','M_Host_Firmware.dfu'),('dsp','M_DSP_Firmware.dfu')):
    im,t=apply.build(n)
    assert im==open(f'/home/claude/m/re/{n}_new.bin','rb').read(),'not the tested image '+n
    r=json.load(open(f'/home/claude/m/te/patches/{v}.wmpatch'))['images'][n].get('result');assert r and r['image_sha256']==now[n],'the patch on the page gives another image '+n
    assert len(im)<=(0x3FFFC-0x8000 if n=="host" else 1<<20)
    d=patcher.dfu_file(im,t.base);assert patcher.dfu_image(d)==im;open(out+f,'wb').write(d)
    print(f,len(d),hashlib.sha256(d).hexdigest()[:16])
# one zip with the version in its name, for the owner (it holds Waldorf's code: never public)
import zipfile
z=f'{out}Depattern-fw-{v}.zip'
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as f:
    for n in('M_Host_Firmware.dfu','M_DSP_Firmware.dfu'):f.write(out+n,f'Depattern-fw-{v}/{n}')
    f.write(f'/home/claude/m/te/docs/releases/{v}.md',f'Depattern-fw-{v}/What is new in {v}.txt')
    f.writestr(f'Depattern-fw-{v}/Checks and checksums.txt',f'Depattern fw {v}, commit {gate["commit"]}\nChecked {gate["date"]}: {len(gate["checks"])} checks passed in emulators.\n\n'+''.join(f'{hashlib.sha256(open(out+n,"rb").read()).hexdigest()}  {n}\n' for n in('M_Host_Firmware.dfu','M_DSP_Firmware.dfu')))
print(z)
