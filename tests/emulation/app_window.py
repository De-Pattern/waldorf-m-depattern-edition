import subprocess,time,shutil,os
from playwright.sync_api import sync_playwright
A='/tmp/packt/work/M Librarian/m-librarian';shutil.rmtree('/tmp/appprof',ignore_errors=True)
def run(first):
    a=subprocess.Popen(['xvfb-run','-a',A,'--no-sandbox','--disable-gpu','--user-data-dir=/tmp/appprof','--remote-debugging-port=9333','--proxy-server=127.0.0.1:1'],stdout=open('/tmp/app.log','a'),stderr=subprocess.STDOUT,preexec_fn=os.setsid)
    try:
        with sync_playwright() as w:
            def con():
                for _ in range(60):
                    try:return w.chromium.connect_over_cdp('http://127.0.0.1:9333')
                    except Exception:time.sleep(.5)
            c=con().contexts[0];p=c.pages[0];p.wait_for_selector('#links a');p.click('#links a:has-text("Install the firmware")');time.sleep(4)
            c=con().contexts[0];q=next(x for x in c.pages if 'patcher' in x.url);p=next(x for x in c.pages if 'librarian.html' in x.url)
            print('windows',len(c.pages),'| no network, patcher from',q.url[-40:])
            print(' asks for the file:',q.is_visible('#firmware'),'|',q.inner_text('#status'))
            if first:q.set_input_files('#firmware','/home/claude/stock/M_FW_1_11.zip');q.wait_for_function('document.querySelector("#status").textContent.includes("are ready")');print(' ',q.inner_text('#status'));q.wait_for_timeout(500)
            p.click('#links a:has-text("Install the firmware")');time.sleep(1);print(' again: windows',len(con().contexts[0].pages))
            q.evaluate('document.querySelector(".warn a").click()');time.sleep(.5);print(' link to the librarian leaves the patcher in place:','patcher' in q.url,'| MIDI allowed',q.evaluate('navigator.permissions.query({name:"midi",sysex:true}).then(x=>x.state)'))
    finally:
        os.killpg(a.pid,15);time.sleep(2)
run(True);run(False)
