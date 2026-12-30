// Builds dist/m-librarian.html, one file with everything in it. Run it in this folder.
import fs from 'node:fs';
const version=fs.readFileSync('VERSION','utf8').trim();
const icon=fs.readFileSync('../web/look/icons/icon.svg','utf8');
const strip=f=>fs.readFileSync(f,'utf8').replace(/^import [^;]*;$/gm,'').replace(/^export (?=const|class|function|async|let)/gm,'');
// one scope each, so that names in one file do not meet those in another
const wrap=(f,names)=>`const {${names}} = (() => {\n${strip(f)}\nreturn {${names}};\n})();`;
const names=f=>[...fs.readFileSync(f,'utf8').matchAll(/^export (?:const|class|(?:async )?function) (\w+)(.*)$/gm)].flatMap(m=>[m[1],...[...m[2].matchAll(/, ([A-Z]+) =/g)].map(x=>x[1])]).join(', ');
const js=[wrap('src/core.mjs',names('src/core.mjs')),wrap('src/device.mjs',names('src/device.mjs')),wrap('src/files.mjs',names('src/files.mjs')),wrap('src/zip.mjs',names('src/zip.mjs')),strip('src/app.mjs')].join('\n');
fs.mkdirSync('dist',{recursive:true});fs.writeFileSync('dist/m-librarian.html',fs.readFileSync('src/page.html','utf8').replace('/*LOOK*/',()=>fs.readFileSync('../web/look/look.css','utf8')).replace('<!-- ICON -->',()=>`<link rel="icon" href="data:image/svg+xml;base64,${Buffer.from(icon).toString('base64')}">`).replace('<!-- MARK -->',()=>icon.replace('<svg ','<svg aria-hidden="true" ')).replace('{{VERSION}}',version).replace('/*CORE*/',()=>js));
