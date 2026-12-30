"""The backup in the page: M and card into a zip, open it again, restore; a zip of a card alone."""
import os,json,zipfile,shutil
from playwright.sync_api import sync_playwright
U='file:///home/claude/m/te/librarian/dist/m-librarian.html'
def bank(tag):
    o=bytearray()
    for i in range(128):
        r=bytearray(1024);n=f'{tag} {i+1}'.encode();r[:len(n)]=n;r[26]=1;r[540:544]=b'\1\2\3\4';o+=r
    return bytes(o)
D='/tmp/card';shutil.rmtree(D,ignore_errors=True)
for p,b in {'M/sbank0004':bank('Card'),'M/wtslot03':os.urandom(8192),'Wavs/a b.wav':os.urandom(5000),'System Volume Information/x':b'1','.DS_Store':b'2','empty.txt':b''}.items():
    os.makedirs(os.path.dirname(f'{D}/{p}') or D,exist_ok=True);open(f'{D}/{p}','wb').write(b)
def st(p):return p.inner_text('#status')
def wait(p,t):p.wait_for_function('t=>document.getElementById("status").textContent.includes(t)',arg=t,timeout=60000)
with sync_playwright() as w:
    b=w.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
    def new(fw='dp',width=1360):
        c=b.new_context(viewport={'width':width,'height':860},accept_downloads=True);p=c.new_page();er=[];p.on('pageerror',lambda e:er.append(str(e)));p.on('console',lambda m:er.append(m.text) if m.type=='error' else None)
        p.add_init_script(f'window.FW="{fw}"');p.add_init_script(path='/tmp/stub.js');p.goto(U);return p,er
    def fill(p,files):p.evaluate('f=>{M.files=new Map(Object.entries(f).map(([n,b])=>[n,Uint8Array.from(b)]))}',{n:list(v) for n,v in files.items()})
    inside={'sbank0000':bank('One'),'sbank0002':bank('Three'),'multisbank':os.urandom(4096),'wtslot07':os.urandom(8192),'globalsset':os.urandom(278)}
    p,er=new();p.click('#connect');wait(p,'Connected');fill(p,inside);p.screenshot(path='/tmp/b0.png')
    p.click('#backup');p.wait_for_selector('#ask[open]');p.screenshot(path='/tmp/b1.png')
    with p.expect_download(timeout=60000) as d:
        with p.expect_file_chooser() as f:p.click('#ask .main')
        f.value.set_files(D)
    z='/tmp/full.zip';d.value.save_as(z);wait(p,'Saved');print(d.value.suggested_filename,'|',st(p))
    Z=zipfile.ZipFile(z);assert Z.testzip() is None;print(sorted(Z.namelist()))
    for n,v in inside.items():assert Z.read('m/'+n)==v
    assert Z.read('sd/Wavs/a b.wav')==open(D+'/Wavs/a b.wav','rb').read()
    # a new M and a new page
    q,e2=new();q.set_input_files('#file',z);q.wait_for_selector('#ask[open]');print(q.inner_text('#ask p'));q.click('#ask .main');wait(q,'Opened');print(st(q));print(q.locator('.slot').nth(4).inner_text().split('\n'))
    q.click('#connect');wait(q,'Connected');changed=dict(inside,sbank0000=bank('Other'),globalsset=os.urandom(278));keep=changed['globalsset'];del changed['wtslot07'];fill(q,changed)
    q.click('#restore');q.wait_for_selector('#ask[open]');q.screenshot(path='/tmp/b2.png')
    with q.expect_download() as d:q.click('#ask .main')
    wait(q,'Restored');assert 'sbank0004' not in q.evaluate('[...M.files.keys()]');print(d.value.suggested_filename,'|',st(q))
    got=q.evaluate('Object.fromEntries([...M.files].map(([n,b])=>[n,[...b]]))')
    for n,v in inside.items():assert bytes(got[n])==(keep if n=='globalsset' else v),n
    q.click('#restore');q.wait_for_selector('#ask[open]');q.click('#ask .main');wait(q,'all of this already');print(st(q))
    # the card alone, without an M
    r,e3=new();r.click('#backup')
    with r.expect_download() as d:
        with r.expect_file_chooser() as f:r.click('#ask .main')
        f.value.set_files(D)
    d.value.save_as('/tmp/sd.zip');wait(r,'Saved');print(st(r));r.set_input_files('#file','/tmp/sd.zip');r.wait_for_selector('#ask[open]');r.click('#ask .main');wait(r,'Opened');print(st(r),r.locator('.slot').nth(0).inner_text().split('\n'))
    # 1.11 hands over no files: its sounds
    s,e4=new('stock');s.click('#connect');wait(s,'Connected');s.click('#backup')
    with s.expect_download(timeout=120000) as d:s.locator('#ask button').nth(1).click()
    d.value.save_as('/tmp/st.zip');s.wait_for_timeout(300);print(st(s),len(zipfile.ZipFile('/tmp/st.zip').namelist()))
    open('/tmp/bad.zip','wb').write(open(z,'rb').read()[:5000]);s.set_input_files('#file','/tmp/bad.zip');s.wait_for_timeout(500);print(st(s))
    t,_=new(width=390);t.screenshot(path='/tmp/b3.png')
    print('page errors',er+e2+e3+e4)
