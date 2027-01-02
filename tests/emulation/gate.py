"""The gate: every check has a hard verdict. A build is packed (package.py) only when all pass on the very same images.
    python3 gate.py            all checks        python3 gate.py bit load   some of them (never enough to pack)
Writes gate-<version>.json: verdicts, checksums of both images and the commit."""
import sys,os,re,subprocess,hashlib,json,time,datetime
from concurrent.futures import ThreadPoolExecutor
H=os.path.dirname(os.path.abspath(__file__));TE=os.path.join(os.path.dirname(H),'te')
ROOM=10150                  # weighted instructions of the dearest effect of Tallent 1.3.0, Room, worst block of this same test (REF=1 T=4)
def has(*pats):
    def f(o):
        for p in pats:
            if not re.search(p,o,re.M):return 'missing: '+p
    return f
def cost(o):
    r=re.findall(r'^(\S+)\s+instructions.*weighted mean \d+ worst (\d+)',o,re.M)
    if len(r)!=5:return f'{len(r)} effects measured, not 5'
    b=[(n,int(w)) for n,w in r if int(w)>ROOM]
    if b:return f'over {ROOM}: {b}'
def load(o):
    r={k.strip():int(v) for k,v in re.findall(r'^(.{26})(\d+)$',o,re.M)};a=[v for k,v in r.items() if k.startswith('1.3.0')];b={k:v for k,v in r.items() if k.startswith('new')}
    if len(a)!=4 or len(b)!=7:return f'{len(a)}+{len(b)} runs, not 4+7'
    w={k:v for k,v in b.items() if v>max(a)}
    if w:return f'more than 1.3.0 at its worst ({max(a)}): {w}'
def maroon(o):
    r=re.findall(r'^(\S+) wrong pixels (\d+)',o,re.M)
    if len(r)!=7:return f'{len(r)} pages compared, not 7'
    b=[x for x in r if x[1]!='0']
    return f'wrong pixels: {b}' if b else has(r'^the colour asked for is on the screen True',r'^ok None$')(o)
def fields(o):
    r=re.findall(r'^0\.6\.0 type \d.*as wanted (\w+)$',o,re.M)
    if 'is kept as [3, 6, 7, 6, 7]' not in o:return 'a retired effect number stays in a sound'
    for w in('a sound of 0.11.2 -> True','0.11.2 reads one of 0.12.0: True','round trip True'):
        if w not in o:return 'missing: '+w
    return None if r==['True']*4 else f'conversion of old sounds: {r}'
def tail(o):
    r=[float(x) for x in re.findall(r'at the event [0-9.]+ = ([0-9.]+) times',o)]
    return None if len(r)==8 and max(r)<1.05 else f'steps at the end of an effect: {r}'
def install(o):
    m=re.search(r'power cuts: (\d+) installs.*?(\d+) end right; (\d+) cuts left',o)
    if not m:return 'no result'
    if m[1]!=m[2] or m[3]!='0' or int(m[1])<40:return m[0]
    if len(re.findall('first word too early:? 0$',o,re.M))!=3:return 'a DSP could start with half an image'
    return None if len(re.findall(r"done flash right True .*'outside': 0\}",o))==2 else 'a plain install went wrong'
def sound(o):
    m=re.search(r'^high movement (\S+) (\S+) (\S+) cut (\d+)',o,re.M)
    if not m:return 'no result'
    if max(map(float,m.groups()[:3]))>0.10 or int(m[4])>12:return m[0]
def own_flash(o):
    m=re.search(r'flash registers \[(.*?)\] option key \[\]',o)
    if not m or 'stores into program flash []' not in o:return 'writes into its own flash'
    b=[a for a in re.findall(r"\('(0x\w+)'",m[1]) if a!='0x40022000']      # that one sets wait states and caches
    return f'flash controller used: {b}' if b else None
def warps(o):
    m=re.search(r'^dearest (\d+) of (\d+)$',o,re.M);a=re.search(r'Modern (-\d+) dB',o);l=re.findall(r'^(?:Mask|PD) level (\S+) to (\S+) dB',o,re.M);c=re.search(r'at 0 the plain wave: (\w+) least change from 16 up: (\S+)',o)
    if not(m and a and len(l)==2 and c):return 'no result'
    if int(m[1])>int(m[2]):return f'dearer than any warp of 1.3.0: {m[0]}'
    if int(a[1])>-25:return a[0]+' of tones that do not belong'
    if any(float(x)<-3 or float(y)>4 for x,y in l):return f'levels {l}'
    if c[1]!='True' or float(c[2])<.04:return c[0]
    q=re.findall(r'^Cloud \w+ level (\S+) to (\S+) dB silent stretches (\d+)',o,re.M)
    if len(q)!=2 or any(float(x)<-7 or float(y)>3 or int(z) for x,y,z in q):return f'Cloud: {q}'
    return has(r'^random blocks without a fault: 1560$')(o)
def boots(o):return has(r'^1\.3\.0 .*bad None',r'^dp2 .*bad None')(o)
def main_loop(o):return boots(o) or has(r'^dp2 .*\n   main loop reached True')(o)
def steady(o):
    m=re.search(r'worst movement (\S+)',o)
    return 'no result' if not m else f'overtones move by {float(m[1]):.0%}' if float(m[1])>.08 else None
def soak(o):
    m=re.search(r'notes, latest after (\S+) ms not sent (\d+)\n.*heap the same True still draws True dead None',o)
    return 'no result' if not m else f'a note goes out after {m[1]} ms, {m[2]} never' if float(m[1])>1.3 or m[2]!='0' else None
def ratchet(o):
    m=re.search(r'^loudest clicks (\S+) dB',o,re.M)
    return 'no result' if not m else f'clicks at {m[1]} dB' if float(m[1])>-43 else None
def redpage(o):
    m=re.search(r'page complete after (\S+) ms \(mean (\S+)\) a knob shows after (\S+),.* None$',o,re.M)
    return 'no result' if not m else f'page {m[1]} ms, mean {m[2]}, knob {m[3]}' if float(m[1])>44.2 or float(m[2])>39.7 or float(m[3])>8 else None
def amps(o):
    m=re.search(r'^steps of a late amplifier (\S+) dB, .*: \[(\d+), (\d+), (\d+), (\d+)\]$',o,re.M)
    if not re.search(r'no click from 0: True$',o,re.M):return 'the samples leave the middle at volume 0'
    return 'no result' if not m else f'steps {m[1]} dB, open {m.groups()[1:]}' if float(m[1])>-51 or len(set(m.groups()[1:]))>1 else None
#   name: command, verdict, what it catches, what it cannot see
C={
'bit':(['t_bit.py'],has(r'^samples equal True gains equal True'),'any change of the plain sound against 1.3.0','sounds that use new features'),
'bit60':(['t_bit2.py','60'],has(r'^sounds 60 different 0$'),'the same in 60 random sounds','parameters that these 60 miss'),
'load':(['t_load.py'],load,'more work for the DSP than 1.3.0 at its worst','real clock cycles: waits for memory and caches'),
'cost':(['t_cost.py'],cost,'an effect dearer than Room','the same'),
'sound':(['t_sound.py'],sound,'VocKeys: overtones that come and go, cut peaks','other effects, taste'),
'steady':(['t_vocal.py'],steady,'overtones of VocKeys that tremble','the rest of the chain'),
'warps':(['t_warp.py'],warps,'Mask, PD and Cloud: cost, false tones, level, faults in random use','the older warps, taste'),
'warppage':(['t_warppage.py'],has(r"^names \['FM Noise', 'Mask', 'PD', 'Cloud', 'Cloud'\]",r'^amounts that leave the picture as it is: \[\]',r'^dead None'),'a wrong name or picture on the warp page','the real panel'),
'moving':(['t_moving.py'],has(r'^LFO mark runs and leaves no trace True envelope moves True nothing drawn at rest True',r'^no trace of the mark: True',r'no later: True$',r'^warp under an LFO: pictures 0 still 0$',r'only for the envelope: True$',r'^ok None'),'moving pictures: a mark that stands or leaves traces, also of an LFO, drawing at rest, notes that wait','how smooth it looks, exact times of a real M'),
'feel':(['t_feel.py'],has(r'^feels like the official firmware: True'),'notes, knobs or pages slower than on the official 1.11, lost turns, a stack that runs full','the DSP side, MIDI over real wires'),
'redpage':(['t_redpage.py','1'],redpage,'pages in Red that take longer than on the official 1.11, a knob that shows late','the real panel'),
'soak':(['t_soak.py','25'],soak,'late or lost notes, a stop, lost memory in random playing and editing with moving pictures','hours of use'),
'arp':(['t_arp.py'],has(r'^arp plays: True dead None'),'an arpeggiator that stays silent or stumbles: every mode, its own clock, one from outside that stops or goes away','the keys of a real keyboard'),
'ratchet':(['t_ratchet.py'],ratchet,'Trap: clicks when it walks or when a setting is moved by an LFO','how it sounds'),
'power':(['t_power.py'],has(r'^stored by itself once: True',r'^after power off and on: 3 stored 0 dead None'),'a display colour that is lost at power off, stores without an end','a power cut in the very second of the store'),
'official':(['t_official.py'],has(r'^1\.3\.0 host True dsp True',r'^both patchers give the images of the bench: True True'),'test images that differ from what the patcher makes of the official 1.11','-'),
'fuzz':(['t_fuzz.py'],has(r'^effects: 12 random runs.*no stray write, no bad value'),'effects that write outside their memory, NaN','rare combinations'),
'envelopes':(['t_efuzz.py'],has(r'^neutral with only detune set: identical True',r'^envelopes: 25 random players'),'levels out of range, a changed neutral curve','the analog VCA'),
'dspboot':(['dspboot.py','3000000'],main_loop,'a DSP image that does not start','clock, codec and links are answered, not modelled'),
'dsprun':(['dsprun.py','200'],lambda o:boots(o) or has(r'^dp2 rounds 200 .*no return \{\}')(o),'faults in the interrupts','their real timing'),
'link':(['t_link.py'],has(r'^single frames through the interrupt equal: True',r"^batch answered \['0x6'\] equal: True",r"^damaged batch answered \['0x15'\] nothing changed: True",r"^sent again \['0x6'\] equal: True"),'messages from the host that get lost or are taken damaged','noise on the wires, exact timing'),
'update':(['t_hostupdate.py'],has(r'\[6, 126, 2\]',r'new firmware in place True boot loader untouched True lowest page erased 0x8008000 written without an erase 0$',r'M answers \[6, 126, 6\] pages of the running firmware erased 0'),'an update that touches the boot loader or takes a damaged file','Waldorf\'s boot loader: we do not have its code'),
'install':(['t_install.py','host_new.bin','../te/build/host/patch.elf','40'],install,'a DSP that cannot be repaired after a power cut','a power cut that damages the chip'),
'flash':(['t_flash.py'],own_flash,'firmware that writes to its own flash or the option bytes in use','functions that the run does not reach'),
'updown':(['t_updown.py'],has(r'1\.3\.0 first start faults None',r'^upgrade: .*dead None',r'^downgrade dead None',r'^after a restart dead None'),'a start with old or newer storage that hangs','a real, worn flash chip'),
'recall':(['t_recall3.py'],has(r"^bank kept b'Init Random RAM",r'^recall dead None'),'sounds lost over a restart','the same'),
'sysex':(['t_sysex.py'],has(r'^equal 32 different 0',r'^Tallent 1\.4\.0: equal 40 different 0',r'^kept settings gone with another sound: True'),'sounds that change on the way from or to the librarian','a slow or broken USB link'),
'fields':(['t_page.py'],fields,'old sounds that are converted wrongly, sounds that an older version cannot read','-'),
'follow':(['t_follow.py'],has(r'^tried (1\d\d|[2-9]\d\d) ',r'^wrong pages: \[\]$',r'^dials below the display tried \d\d+ moved the page: \[\]$',r'^MIDI leaves the page True Off and Notes leave it \[True, True\] All and Knobs follow \[True, True\]',r"no later than with a button and the knob itself: True calm: True$",r'^symmetry page: .*the same: True$',r'^ok None'),'a knob that opens the wrong page, a page that jumps with MIDI or between two knobs, notes that wait for it','how it feels'),
'symmetry':(['t_symmetry.py'],has(r'^symmetry True$'),'an LFO symmetry that modulation moves past its ends or for the wrong LFO','how it sounds'),
'aux':(['t_aux.py'],has(r'stays whole there: True the part of the effect plays through it: True$'),'a part of a Multi that loses its sound to an effect on another output','the switches on the board'),
'fxvolume':(['t_fxvolume.py'],has(r'^curves 0 .*effect: 0,',r'^curves 1 .*effect: 0,'),'an effect that crackles while the volume moves','-'),
'tail':(['t_tail.py'],tail,'an effect that ends with a click','how it sounds'),
'cache':(['t_cache.py'],has(r'^longest \d+ %, .*: True$'),'code that waits for the flash too often: instruction counts do not show it','the real waits, which the load meter shows on the M'),
'chaos':(['t_chaos.py','11','20'],has(r' chaos True$'),'what the host sends under random use and the DSP does not take: a stop, a number that is none, a note without an end','hours of use'),
'host':(['t_host.py'],has(r'^every source once: True'),'a modulation source missing on the dials','-'),
'red':(['t_maroon.py','1'],maroon,'any wrong pixel on seven pages in Red, its glow and its outlines','the other pages, the look of the real panel'),
'moved':(['t_moved.py'],has(r'no entries: \[\] ',r'not sent on: \[\] ',r'^the copy is right: True branches that lead nowhere: \[\]$',r'^runs there: True runs from the flash still: \[\]$'),'a way into or out of the code of 1.11 in the ITCM RAM that leads to the wrong place','-'),
'amps':(['t_zipper.py'],amps,'steps of the amplifiers in a bent envelope, amplifiers of an effect that close at volume 0 and open with a click','the real amplifiers'),
'maroon':(['t_maroon.py','3'],maroon,'any wrong pixel on seven pages','the other pages, the look of the real panel'),
'teal':(['t_maroon.py','4'],maroon,'the same in Teal','the same'),
'colour0':(['t_maroon.py','0'],has(r'^ok None$'),'a crash with the stock colours','-'),
'effects':(['t_effects.py'],has(r'^knobs that leave the picture as it is: \[\]',r'^modulation in a new effect: \[\] first settings differ from the last effect: True',r'^settings that did not come back: \[\]',r'^old pictures after quick turns: 0 dead None'),'settings of one effect in another, knobs without a picture, old pictures','the effect pages with the lock or in Multi'),
'effectpage':(['t_water.py'],has(r'^effect page dead None'),'a crash on the effect page','-'),
}
def one(n):
    cmd,ok,_,_=C[n];t=time.time()
    try:p=subprocess.run([sys.executable,*cmd],cwd=H,capture_output=True,text=True,timeout=int(os.environ.get('LIMIT','2400')),env={**os.environ,'T':'1,2,3,6,7'});o=p.stdout+p.stderr;why=f'exit code {p.returncode}: '+o.strip().splitlines()[-1][:160] if p.returncode else ok(o)
    except subprocess.TimeoutExpired as e:o=str(e.stdout);why='no end'
    open(f'{H}/g_{n}.txt','w').write(o);print(f'{"FAIL" if why else "pass"}  {n:11s}{time.time()-t:5.0f} s  {why or ""}',flush=True);return n,why
def sums():return {n:hashlib.sha256(open(f'{H}/{n}_new.bin','rb').read()).hexdigest() for n in('host','dsp')}
if __name__=='__main__':
    want=[a for a in sys.argv[1:]] or list(C);before=sums()
    # the images have to be what the build directory holds
    sys.path.insert(0,H);sys.argv=['x'];import apply
    for n in('host','dsp'):
        if apply.build(n)[0]!=open(f'{H}/{n}_new.bin','rb').read():sys.exit(f'FAIL  {n}_new.bin is not the image of the build')
    if 'sysex' in want:
        for f in('/tmp/emit.json','/tmp/emit14.json'):
            if os.path.exists(f):os.remove(f)
        subprocess.run(['node','test/emit.mjs'],cwd=TE+'/librarian',check=True)
    slow=['feel','chaos','cache','redpage','soak','ratchet','arp','install','bit60','warps','load','cost','fuzz'];want.sort(key=lambda n:slow.index(n) if n in slow else 99)
    with ThreadPoolExecutor(int(os.environ.get('J','2'))) as x:r=dict(x.map(one,want))
    if sums()!=before:sys.exit('FAIL  the images changed during the checks')
    bad=[n for n in r if r[n]];v=open(TE+'/VERSION').read().strip()
    git=lambda *a:subprocess.run(['git',*a],cwd=TE,capture_output=True,text=True).stdout.strip()
    if set(r)==set(C):
        json.dump({'version':v,'date':datetime.datetime.now(datetime.timezone.utc).isoformat(timespec='seconds'),'commit':git('rev-parse','HEAD'),'clean':not git('status','--porcelain','--','src','include','lib','image.mk','Makefile','tools'),'passed':not bad,'images':before,'checks':{n:r[n] or 'pass' for n in C}},open(f'{H}/gate-{v}.json','w'),indent=1)
    print('GATE CLOSED: '+', '.join(bad) if bad else f'{len(r)} of {len(C)} checks passed'+(' — GATE OPEN for '+v if set(r)==set(C) else ''));sys.exit(bool(bad))
