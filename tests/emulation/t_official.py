"""Waldorf's own 1.11 is the base of the bench: 1.3.0 comes out as released, and both patchers make the images under test."""
import sys,os,re,json,base64,hashlib,subprocess
import apply
H=apply.HERE;h=open(f'{H}/patcher13.html').read();p=json.loads(re.search(r'<script id="firmware-data" type="application/json">(.*?)</script>',h,re.S)[1]);r={}
for n in('host','dsp'):
    b=apply.patcher.IMAGES[n].base;s=open(f'{apply.STOCK}/{n}.bin','rb').read();q=p['images'][n];im=bytearray(s)+bytes(q['image_bytes']-len(s))
    for w in q['writes']:d=base64.b64decode(w['data']);a=w['address']-b;im[a:a+len(d)]=d
    for c in q['copies']:f=c['from']-b;a=c['to']-b;im[a:a+c['bytes']]=s[f:f+c['bytes']]
    r[n]=hashlib.sha256(im).hexdigest()==q['result']['image_sha256'] and bytes(im)==open(f'{H}/{n}.bin','rb').read()
print('1.3.0 host',r['host'],'dsp',r['dsp'])
o=subprocess.run([sys.executable,'tools/check_patch.py',f'{apply.STOCK}/M_FW_1_11.zip'],cwd=apply.TE,capture_output=True,text=True);x=o.stdout+o.stderr
own=all(hashlib.sha256(open(f'{H}/{n}_new.bin','rb').read()).hexdigest()[:16] in x for n in('host','dsp'));print('both patchers give the images of the bench:',own,'the same files' in x and o.returncode==0)
