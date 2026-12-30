import fs from 'node:fs';import * as C from '../src/core.mjs';
const S=C.readSyx(new Uint8Array(fs.readFileSync('/home/claude/m/te/tallent-edition-sounds.syx'))).sounds.map(x=>x.sound);
const o=[];S.slice(0,24).forEach((s,i)=>{const d=C.converted(s,'dp').sound;
 if(i%3==1)d.fx=[...d.fx.slice(0,21),40,-20,30,5,-64,63,12,3,20,7,-9];if(i%3==2){d.fx=[...d.fx];d.fx[0]=4}
 o.push({raw:[...C.toEdit(s)],dp:[...C.toEdit(d)],want:[...C.toEdit(d)]})});
fs.writeFileSync('/tmp/emit.json',JSON.stringify(o));
