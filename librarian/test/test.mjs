import fs from 'node:fs';import assert from 'node:assert';
import * as C from '../src/core.mjs';import * as D from '../src/device.mjs';import {FakeM} from './fake_m.mjs';
const file=new Uint8Array(fs.readFileSync('/home/claude/m/te/tallent-edition-sounds.syx'));
const r=C.readSyx(file);assert.equal(r.sounds.length,128);assert.equal(r.other,0);
const S=r.sounds.map(x=>x.sound);
// bytes come back as they were
let at=0;for(const x of r.sounds){const b=C.toSlot(x.sound,x.bank,x.slot);assert.deepEqual([...b],[...file.slice(at,at+b.length)]);at+=b.length}
// conversion as the firmware's own code did it (emulated effect_read, tests/emulation/t_page.py)
const v=t=>[t,80,90,64,99,33,30,...Array(7).fill([7,9]).flat()];
const want={1:[1,80,90,64,0,33,30,7,9,7,9,7,9,7,9,0,9,7,9,7,9],2:[2,80,90,64,99,0,30,7,9,7,9,7,9,7,9,7,9,0,9,7,9],3:[3,80,90,64,99,33,30,7,9,7,9,7,9,7,9,7,9,7,9,7,9],4:[3,80,90,64,0,33,30,7,9,7,9,7,9,7,9,0,9,7,9,7,9]};
for(const t of[1,2,3,4])assert.deepEqual(C.converted({...S[0],fx:v(t)},'dp').sound.fx.slice(0,21),want[t]);
const dp={...S[0],kind:'dp',fx:[4,...Array(20).fill(5),9,-20,0,0,0,0,0,3,12,0,0]};
assert.deepEqual(C.parse(C.toSlot(dp,1,0)),{...dp,base:[...C.toSlot(dp,1,0).slice(0,511)]});
let c=C.converted(dp,'tallent');assert.equal(c.sound.kind,'stock');assert.deepEqual(c.lost,['VocKeys','envelope curves','detune modulation']);
{const o=(t,x)=>C.converted({...dp,fx:[t,50,30,64,70,81,60,...dp.fx.slice(7)]},'dp').sound.fx.slice(0,13);
 assert.deepEqual(o(4),[6,64,30,64,70,104,60,5,5,5,5,5,5]);assert.deepEqual(o(5),[7,50,64,64,70,81,60,5,5,5,5,5,0]);assert.deepEqual(o(7).slice(0,3),[7,50,30]);}
assert.equal(C.nameOf(C.renamed(dp,'Ünicode name that is far too long for it')).length,25);
// against each firmware
for(const fw of['stock','tallent','dp']){
  const m=new FakeM(fw,S.map(s=>C.converted(s,fw).sound)),p=m.port();
  const id=await D.identify(p);assert.equal(id.firmware,fw);
  const bank=await D.readBank(p,3);assert.equal(bank.length,128);
  await D.writeSlot(p,fw,C.renamed(dp,'New one'),3,7);assert.equal(C.nameOf(m.bank(3)[7]),'New one');assert.equal(m.bank(3)[7].kind,fw==='dp'?'dp':'stock');
  assert.ok(C.same(m.bank(3)[6],bank[6])&&C.same(m.bank(3)[8],bank[8]));assert.equal(m.ignored,0);
  m.drop=1;await D.readSlot(p,3,7);m.drop=1;await D.writeSlot(p,fw,S[5],3,9);assert.equal(C.nameOf(m.bank(3)[9]),C.nameOf(S[5]));
  D.audition(p,fw,dp);assert.equal(C.nameOf(m.edit),C.nameOf(dp));
}
{const m=new FakeM('dp',S),p=m.port();m.multi=1;await assert.rejects(D.writeSlot(p,'dp',dp,1,1));}
{const m=new FakeM('dp',S),p=m.port();m.drop=1e9;assert.equal(await D.identify(p),null);}
assert.equal(C.readSyx(file.slice(0,900)).sounds.length,1);assert.equal(C.readSyx(new Uint8Array([1,2,3])).sounds.length,0);
console.log('all passed');
{ // Tallent 1.4.0: a sound with curves has 558 bytes, its detune lies in 192 to 195
  const t = C.parse(Uint8Array.from([...C.toEdit({...S[0], kind: 'tallent', fx: [3, ...Array(20).fill(7), 40, -20]})]));
  assert.equal(t.fx.length, 23); assert.ok(C.shaped(t)); const put = (i, v) => { t.base[36 + 2 * i] = v + 8192 & 127; t.base[37 + 2 * i] = v + 8192 >> 7; };
  put(192, 38); put(193, 32); put(194, 3); put(195, -8); const d = C.converted(t, 'dp').sound;
  assert.deepEqual(d.fx.slice(21), [0, -30, -15, -30, -15, -15, -15, 38, 46, 3, -23]);
  assert.deepEqual(C.converted({...t, kind: 'stock', fx: null}, 'dp').sound.fx.slice(28), [38, 46, 3, -23]);
  console.log('Tallent 1.4.0 passed'); }
{const {tooOld}=await import('../src/device.mjs');for(const [v,w] of [['0.3.0-dp',true],['0.6.0-dp',true],['0.7.0-dp',false],['0.10.2-dp',false],['1.0.0-dp',false],['1.4.0',false],['',false]])assert.equal(tooOld({version:v}),w,v);assert.equal(tooOld(null),false);console.log('versions that take sounds: right');}
