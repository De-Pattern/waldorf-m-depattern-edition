"""The patcher page with Waldorf's own zip: every version comes out right, the file is there after a restart of the browser, Forget it works."""
import hashlib,json,shutil,subprocess,sys,time
from playwright.sync_api import sync_playwright
RE='/home/claude/m/re';ZIP='/home/claude/stock/M_FW_1_11.zip';V=[v['version'] for v in json.load(open('/home/claude/m/te/patches/versions.json'))]
want={v:{n:hashlib.sha256(open(f'{RE}/{n}_{"new" if v==V[0] else v}.bin','rb').read()).hexdigest() for n in('host','dsp')} for v in V}
srv=subprocess.Popen([sys.executable,'-m','http.server','8123','--bind','127.0.0.1'],cwd='/home/claude/m/te/site',stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
GOT='''async()=>{const o={};for(const n of["host","dsp"]){const f=new Uint8Array(await(await fetch(document.querySelector("#download-"+n).href)).arrayBuffer()),d=new DataView(f.buffer),z=d.getUint32(289,true),im=f.slice(293,293+z);o[n]=Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256",im)),x=>x.toString(16).padStart(2,"0")).join("")}return o}'''
try:
  with sync_playwright() as w:
    for url in('http://127.0.0.1:8123/patcher.html','file:///home/claude/m/te/site/patcher.html'):
        shutil.rmtree('/tmp/prof',ignore_errors=True)
        def start():
            c=w.chromium.launch_persistent_context('/tmp/prof',executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--allow-file-access-from-files']);p=c.new_page();p.er=[];p.on('pageerror',lambda e:p.er.append(str(e)));p.goto(url);return c,p
        ready=lambda p,v:p.wait_for_function('v=>document.querySelector("#status").textContent.includes(v+" are ready")||document.querySelector("#status").dataset.error=="true"',arg=v,timeout=20000)
        c,p=start();print(url[:5],'first visit asks:',p.is_visible('#firmware'),'kept line shown:',p.is_visible('#stock-kept'))
        p.set_input_files('#firmware','/tmp/thumb_wrong.zip');p.wait_for_function('document.querySelector("#status").dataset.error=="true"');print(' wrong file:',p.inner_text('#status'),'| still asks',p.is_visible('#firmware'))
        p.set_input_files('#firmware',ZIP)
        for v in V if url[0]=='h' else V[:1]:
            p.select_option('#version',v);ready(p,v);print(' ',v,p.inner_text('#status'),p.evaluate(GOT)==want[v])
        print(' asks again:',p.is_visible('#firmware'),'|',p.inner_text('#stock-kept'));c.close()
        c,p=start();ready(p,V[0]);print(' after a restart:',p.inner_text('#status'),p.evaluate(GOT)==want[V[0]],'asks',p.is_visible('#firmware'))
        p.locator('#stock').screenshot(path='/tmp/kept.png');p.click('#forget');p.wait_for_selector('#firmware',state='visible');print(' ',p.inner_text('#status'));c.close()
        c,p=start();p.wait_for_timeout(1500);print(' forgotten after a restart:',p.is_visible('#firmware'),'errors',p.er);c.close()
finally:srv.kill()
