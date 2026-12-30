// The librarian against the real firmware in the emulator (tests/emulation/m_bridge.py): real.mjs BRIDGE.py [IMAGE NOR OFFSET]
import {spawn} from 'node:child_process';import readline from 'node:readline';import fs from 'node:fs';import assert from 'node:assert';
import * as C from '../src/core.mjs';import * as D from '../src/device.mjs';import * as F from '../src/files.mjs';import {ZipWriter,openZip} from '../src/zip.mjs';
const hex=b=>Buffer.from(b).toString('hex');
export async function connect(...args){
  const p=spawn('python3',args,{cwd:'/home/claude/m/re',stdio:['pipe','pipe','inherit']}),lines=readline.createInterface({input:p.stdout})[Symbol.asyncIterator]();
  let now=0,q=Promise.resolve();const line=async()=>{const l=(await lines.next()).value;if(l===undefined)throw new Error('bridge gone');now=parseFloat(l.split(' ').at(-1).replace(/^t/,''));return l};
  await line();const pending=[];
  const call=async s=>{p.stdin.write(s+'\n');return line()};
  return {now:()=>now,send(b){pending.push('s'+hex(b))},async receive(ms){while(pending.length)await call(pending.shift());const l=await call('r'+Math.max(1,Math.min(ms,3000)));return l[0]==='m'?Uint8Array.from(Buffer.from(l.slice(1).split(' ')[0],'hex')):null},
    async file(f){while(pending.length)await call(pending.shift());await call('w'+f)},async restart(){while(pending.length)await call(pending.shift());await call('n')},close(){p.stdin.end();p.kill()}};
}
if(process.argv[2]&&process.argv[1].endsWith("real.mjs")){
  const [,,bridge,off]=process.argv,S=C.readSyx(new Uint8Array(fs.readFileSync('/home/claude/m/te/tallent-edition-sounds.syx'))).sounds.map(x=>x.sound);
  const m=await connect(bridge,'new','nor.pkl',off);
  console.log(await D.identify(m));
  const dp={...C.converted(S[3],'dp').sound,fx:[...C.converted(S[3],'dp').sound.fx.slice(0,21),40,-20,30,5,-64,63,12,3,20,7,-9]};
  const put=[[1,0,dp],[1,5,S[1]],[1,127,{...S[2],kind:'stock',fx:null}],[3,7,C.renamed(dp,'In bank three')]];
  for(const [b,s,x] of put)await D.writeSlot(m,'dp',x,b,s);console.log('stored',put.length);
  const files=new Map();let t=Date.now();
  for(const f of F.M_FILES){const info=await F.lookFile(m,f.name);if(!info)continue;files.set(f.name,await F.readFile(m,f.name,info))}
  console.log('files',[...files].map(([n,b])=>`${n} ${b.length}`).join(', '),'in',Math.round(m.now()),'ms of the M');
  for(const [n,b] of files){const bank=F.BANK_FILE.exec(n);if(!bank)continue;const at=+bank[1]+1,sounds=F.readBankFile(b);let same=0;
    for(const s of[0,1,5,7,64,126,127]){const live=await D.readSlot(m,at,s);assert.ok(sounds[s],`${n} ${s}`);assert.ok(C.same(live,sounds[s]),`bank ${at} slot ${s}: ${C.nameOf(live)} / ${C.nameOf(sounds[s])}`);same++}
    console.log(n,'file and SysEx agree',same,C.nameOf(sounds[0]),'|',C.nameOf(sounds[7]))}
  const w=new ZipWriter();for(const [n,b] of files)await w.add('m/'+n,b);const zip=w.finish(),back=await openZip(zip);console.log('zip',zip.size);
  // onto another M
  const o=await connect(bridge,'new','nor.pkl',off);
  for(const n of['sbank0000','sbank0002','multisbank'])if(files.has(n)){await F.writeFile(o,n,await back.get('m/'+n).read());console.log('restored',n)}
  assert.equal(C.nameOf(await D.readSlot(o,3,7)),'In bank three');assert.ok(C.same(await D.readSlot(o,1,0),dp));
  await o.restart();assert.ok(C.same(await D.readSlot(o,1,0),dp));assert.equal(C.nameOf(await D.readSlot(o,3,7)),'In bank three');
  await D.writeSlot(o,'dp',S[9],3,7);assert.equal(C.nameOf(await D.readSlot(o,3,7)),C.nameOf(S[9]));assert.equal(C.nameOf(await D.readSlot(o,3,8)),C.nameOf(F.readBankFile(files.get('sbank0002')??files.get('sbank0000'))[8]));
  console.log('restored, restarted, and still right');m.close();o.close();
}
if(process.argv[2]&&process.argv[4]==='tallent'){
  const m=await connect(process.argv[2],'ref','nor.pkl',process.argv[3]);
  const S=C.readSyx(new Uint8Array(fs.readFileSync('/home/claude/m/te/tallent-edition-sounds.syx'))).sounds.map(x=>x.sound);
  await D.writeSlot(m,'tallent',S[3],1,4);const wt=Uint8Array.from({length:131072},(_,i)=>i*7+(i>>8)&255),tr=Uint8Array.from({length:65536},(_,i)=>i*3+(i>>7)&255);
  await F.writeFile(m,'wtslot03',wt);await F.writeFile(m,'trans05',tr);
  const names=[];for(const f of F.M_FILES){const i=await F.lookFile(m,f.name);if(i){names.push(f.name);if(f.kind!=='bank'){const b=await F.readFile(m,f.name,i);if(f.name==='wtslot03')assert.deepEqual(b,wt);if(f.name==='trans05')assert.deepEqual(b,tr)}}}
  const b=F.readBankFile(await F.readFile(m,'sbank0000',await F.lookFile(m,'sbank0000')));assert.ok(C.same(b[4],S[3]));assert.equal(b[4].kind,'tallent');
  await assert.rejects(F.writeFile(m,'globalsset',new Uint8Array(278)));
  console.log('Tallent 1.3.0:',names.join(' '),'| sound',C.nameOf(b[4]),C.effectOf(b[4]));m.close();
}
