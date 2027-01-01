import fs from 'node:fs';import * as C from '../src/core.mjs';
const S=C.readSyx(new Uint8Array(fs.readFileSync('/home/claude/m/te/tallent-edition-sounds.syx'))).sounds.map(x=>x.sound);
const o=[];S.slice(0,24).forEach((s,i)=>{const d=C.converted(s,'dp').sound;
 if(i%3==1)d.fx=[...d.fx.slice(0,21),40,-20,30,5,-64,63,12,3,20,7,-9];if(i%3==2){d.fx=[...d.fx];d.fx[0]=[4,5,6,7][(i-2)/3%4]}
 if(i%4==2&&i%3)d.fx=[...d.fx,i%39,30-i,(7*i)%39,i*3-40];   // from 0.12.0 on
 const w=C.converted(d,'dp').sound;o.push({raw:[...C.toEdit(s)],dp:[...C.toEdit(d)],want:[...C.toEdit(w)]})});
fs.writeFileSync('/tmp/emit.json',JSON.stringify(o));
// Tallent 1.4.0
const o4=[];S.slice(0,40).forEach((s,i)=>{const r=(n,m)=>(i*n+7)%m,b=s.base.slice(),put=(p,v)=>{b[36+2*p]=v+8192&127;b[37+2*p]=v+8192>>7};
 if(i%2){put(192,r(5,39));put(193,r(11,128)-64);put(194,r(3,39));put(195,r(17,128)-64)}
 const t={...s,base:b,kind:i%4==3?'stock':'tallent',fx:i%4==3?null:[i%5,80,90,64,20,33,30,...Array(7).fill([7,9]).flat(),r(23,192)-64,r(31,192)-64]};
 o4.push({raw:[...C.toEdit(t)],want:[...C.toEdit(C.converted(t,'dp').sound)]})});
fs.writeFileSync('/tmp/emit14.json',JSON.stringify(o4));
