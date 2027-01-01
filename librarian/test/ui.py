import sys
from playwright.sync_api import sync_playwright
U='file:///home/claude/m/te/librarian/dist/m-librarian.html'
def st(p):return p.inner_text('#status')
def wait(p,t):p.wait_for_function('t=>document.getElementById("status").textContent.includes(t)',arg=t,timeout=60000)
with sync_playwright() as w:
    b=w.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
    def new(fw):
        c=b.new_context(viewport={'width':1360,'height':860},accept_downloads=True);p=c.new_page();er=[];p.on('pageerror',lambda e:er.append(str(e)));p.on('console',lambda m:er.append(m.text) if m.type=='error' else None)
        p.add_init_script(f'window.FW="{fw}"');p.add_init_script(path='/tmp/stub.js');p.goto(U);return p,er
    p,er=new('dp');p.screenshot(path='/tmp/a0.png')
    p.click('#connect');wait(p,'Connected');print('device',p.inner_text('#device'));p.click('#read');wait(p,'read.')
    p.set_input_files('#file','/home/claude/m/te/tallent-edition-sounds.syx');wait(p,'added');print(st(p))
    p.fill('#find','bass') ;print('search',p.inner_text('#count'));p.fill('#find','')
    slot=lambda i:p.locator('.slot').nth(i)
    a,z=slot(0).inner_text(),slot(40).inner_text();slot(0).drag_to(slot(40));assert slot(40).inner_text().split('\n')[1]==a.split('\n')[1];print('swap ok')
    p.locator('.item').nth(3).drag_to(slot(5));print('lib drop',slot(5).inner_text().split('\n'),st(p))
    slot(7).dblclick();p.fill('#answer','My Bass');p.click('#ask .main');print(slot(7).inner_text().split('\n'),p.inner_text('#write'))
    p.keyboard.press('Control+z');assert 'My Bass' not in slot(7).inner_text();p.keyboard.press('Control+y');assert 'My Bass' in slot(7).inner_text()
    p.click('#play');wait(p,'edit buffer');print(p.evaluate('[nameOf(M.edit),notes.length]'))
    p.evaluate('M.load=true');p.click('#load');wait(p,'Play the M now');p.screenshot(path='/tmp/a4.png');wait(p,'block');p.wait_for_function('()=>/late|none/.test(document.getElementById("status").textContent)',timeout=60000);print('load:',st(p));p.evaluate('M.load=false')
    p.wait_for_timeout(500);p.screenshot(path='/tmp/a1.png')
    p.click('#write');p.wait_for_selector('#ask[open]',timeout=60000);p.screenshot(path='/tmp/a2.png')
    with p.expect_download() as d:p.click('#ask .main')
    print('backup',d.value.suggested_filename);wait(p,'checked');print(st(p),p.evaluate('[nameOf(M.bank(1)[7]),M.ignored]'),p.is_disabled('#write'))
    import os;assert os.path.getsize(d.value.path())>=128*512
    p.wait_for_timeout(500);p.reload();p.wait_for_timeout(400);assert 'My Bass' in slot(7).inner_text();print('kept after reload',p.inner_text('#count'),er)
    p.set_viewport_size({'width':390,'height':800});p.screenshot(path='/tmp/a3.png')
    p,er=new('tallent');p.click('#connect');wait(p,'Connected');p.click('#read');wait(p,'read.');print(p.inner_text('#device'))
    p.evaluate('M.multi=1');slot2=p.locator('.slot').nth(2);slot2.dblclick();p.fill('#answer','X');p.keyboard.press('Enter');p.click('#write');wait(p,'Multi mode');print(st(p),er)
