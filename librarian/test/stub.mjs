import fs from 'node:fs';
const page=fs.readFileSync('dist/m-librarian.html','utf8'),core=page.match(/const \{HEAD[\s\S]*?\n\}\)\(\);/)[0].replace(/^const \{/,'const {');
const fake=fs.readFileSync('test/fake_m.mjs','utf8').replace(/^import .*$/m,'').replace('export ','');
const syx=fs.readFileSync('/home/claude/m/te/tallent-edition-sounds.syx').toString('base64');
fs.writeFileSync('/tmp/stub.js',`(()=>{${core}\n${fake}
const S=readSyx(Uint8Array.from(atob("${syx}"),c=>c.charCodeAt(0))).sounds.map(x=>x.sound);
const m=window.M=new FakeM(window.FW??'dp',S.map(s=>converted(s,window.FW??'dp').sound));window.nameOf=nameOf;window.notes=[];
let h=[];const inp={id:'i',name:'Waldorf M',open:async()=>{},addEventListener:(t,f)=>h.push(f),removeEventListener:(t,f)=>{h=h.filter(x=>x!==f)}};
const out={id:'o',name:'Waldorf M',open:async()=>{},send(b){b=Uint8Array.from(b);if(b[0]!==0xf0){notes.push([...b]);return}for(const r of m.receiveBytes(b))setTimeout(()=>h.forEach(f=>f({data:r})),1)}};
navigator.requestMIDIAccess=async()=>({outputs:new Map([['x',{id:'x',name:'Evo 16'}],['o',out]]),inputs:new Map([['x',{id:'x',name:'Evo 16'}],['i',inp]])});})()`);
