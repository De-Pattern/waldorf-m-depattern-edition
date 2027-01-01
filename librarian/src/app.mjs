import {BANKS, FIRMWARE, SLOTS, converted, detuned, effectOf, nameOf, placed, readSyx, renamed, same, shaped, symmetric, toSlot} from './core.mjs';
import {audition, dspLoad, identify, readBank, tooOld, writeSlot} from './device.mjs';
import {BANK_FILE, M_FILES, crc32, kindOf, lookFile, readBankFile, readFile, writeFile} from './files.mjs';
import {ZipWriter, openZip} from './zip.mjs';
const $ = id => document.getElementById(id);
// banks[1..16]: {now, was}. `was` is what the M had when it was read or written last; null when it is not known.
let banks = Array.from({length: BANKS + 1}, () => ({now: Array(SLOTS).fill(null), was: null})), library = [], bank = 1, nextId = 1;
let selected = {where: 'bank', at: new Set(), last: 0}, access = null, device = null, busy = false, stopped = false, shown = [];
const past = [], future = [];
let backup = null;            // a backup that is open: {from, files: name to a file of the zip}

const say = (text, bad = false) => { $('status').textContent = text; $('status').className = bad ? 'bad' : ''; };
const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;
// Asks. With `value` a line of text, with `other` a second way to say yes, with `choices` a list to tick: [name, text].
function ask(text, yes, value = null, {other = null, choices = null} = {}) {
  const box = $('ask'), field = $('answer'), list = box.querySelector('ul'), [no, second, go] = box.querySelectorAll('button');
  box.querySelector('p').textContent = text; go.textContent = yes; field.hidden = value === null; field.value = value ?? ''; second.hidden = !other; second.textContent = other ?? '';
  list.hidden = !choices;
  list.replaceChildren(...(choices ?? []).map(([name, label]) => { const li = document.createElement('li'), l = document.createElement('label'), tick = Object.assign(document.createElement('input'), {type: 'checkbox', checked: true, value: name}); l.append(tick, label); li.append(l); return li; }));
  return new Promise(resolve => {
    const end = answer => { box.oncancel = field.onkeydown = null; box.close(); resolve(answer); };
    no.onclick = () => end(null); second.onclick = () => end('other');
    go.onclick = () => end(choices ? [...list.querySelectorAll(':checked')].map(t => t.value) : value === null ? true : field.value);
    box.oncancel = event => { event.preventDefault(); end(null); };
    field.onkeydown = event => { if (event.key === 'Enter') { event.preventDefault(); go.click(); } };
    box.showModal(); if (value !== null) field.select();
  });
}

// ---- kept in this browser
const db = new Promise(resolve => {
  try {
    const open = indexedDB.open('m-librarian', 1);
    open.onupgradeneeded = () => open.result.createObjectStore('all'); open.onsuccess = () => resolve(open.result); open.onerror = () => resolve(null);
  } catch { resolve(null); }
});
let saving = 0;
function saveSoon() {
  clearTimeout(saving);
  saving = setTimeout(async () => {
    try { (await db)?.transaction('all', 'readwrite').objectStore('all').put({banks, library, nextId}, 'state'); } catch { say('This browser does not keep the library. Save it as files.', true); }
  }, 300);
}
async function load() {
  const store = await db;
  if (!store) return;
  const state = await new Promise(resolve => { const get = store.transaction('all').objectStore('all').get('state'); get.onsuccess = () => resolve(get.result); get.onerror = () => resolve(null); });
  if (state) ({banks, library, nextId} = state);
}
// Every change of the bank or the library goes through here.
function change(action) {
  past.push({banks: banks.map(b => ({now: b.now.slice(), was: b.was})), library: library.slice(), bank});
  if (past.length > 100) past.shift();
  future.length = 0; action(); saveSoon(); draw();
}
function travel(from, to) {
  const state = from.pop();
  if (!state || busy) return;
  to.push({banks: banks.map(b => ({now: b.now.slice(), was: b.was})), library: library.slice(), bank});
  // What the M holds does not change by undoing here.
  banks = state.banks.map((b, i) => ({now: b.now, was: banks[i].was})); library = state.library; if (bank !== state.bank) { bank = state.bank; $("banks").value = bank; selected.at.clear(); } saveSoon(); draw();
}

// ---- drawing
const badge = s => [effectOf(s), shaped(s) ? 'Env' : '', detuned(s) ? 'Det' : '', symmetric(s) ? 'Sym' : ''].filter(Boolean).join(' ');
const changed = i => { const {now, was} = banks[bank]; return now[i] && (!was || !same(now[i], was[i])); };
function span(kind, text) { const e = document.createElement('span'); e.className = kind; e.textContent = text; return e; }
const COLUMN = 32, slots = [], pad = n => String(n).padStart(3, '0');
function draw() {
  const {now} = banks[bank], any = now.some(Boolean), grid = $('grid'), changes = now.filter((s, i) => changed(i)).length;
  $('blank').hidden = any;
  if (!slots.length) for (let i = 0; i < SLOTS; i++) {
    if (i % COLUMN === 0) {              // four boxes of 32 sounds
      const col = document.createElement('div'); col.className = 'col box'; col.role = 'presentation';
      col.append(Object.assign(span('tag', `${pad(i + 1)}–${pad(i + COLUMN)}`), {ariaHidden: 'true'})); col.firstChild.style.display = 'block'; grid.append(col);
    }
    const e = document.createElement('div'); e.className = 'slot'; e.draggable = true; e.dataset.i = i; e.role = 'option'; grid.lastChild.append(e); slots.push(e);
  }
  $('bankname').textContent = `Bank ${bank}`; $('bankinfo').textContent = any ? `${plural(now.filter(Boolean).length, 'sound')}${changes ? `, ${changes} changed` : ''}` : '';
  now.forEach((s, i) => {
    const e = slots[i], on = selected.where === 'bank' && selected.at.has(i);
    e.className = `slot${on ? ' sel' : ''}${changed(i) ? ' changed' : ''}`; e.ariaSelected = on;
    e.replaceChildren(span('n', pad(i + 1)), span('name', s ? nameOf(s) || '(no name)' : ''), span('fx', s ? badge(s) : '')); e.title = s ? nameOf(s) : '';
  });
  const text = $('find').value.toLowerCase(), wanted = $('filter').value;
  shown = library.filter(({sound: s}) => nameOf(s).toLowerCase().includes(text) &&
    (!wanted || (wanted === 'none' ? !effectOf(s) : wanted === 'shape' ? shaped(s) : effectOf(s) === wanted)));
  $('count').textContent = shown.length === library.length ? library.length : `${shown.length} of ${library.length}`;
  $('list').replaceChildren(...shown.map(x => {
    const e = document.createElement('div'), on = selected.where === 'lib' && selected.at.has(x.id);
    e.className = `item${on ? ' sel' : ''}`; e.role = 'option'; e.ariaSelected = on; e.draggable = true; e.dataset.id = x.id; e.title = `${nameOf(x.sound)}, from ${x.from}`;
    e.append(span('name', nameOf(x.sound) || '(no name)'), span('fx', badge(x.sound)), span('src', x.from)); return e;
  }));
  if (!library.length) $('list').append(Object.assign(document.createElement('p'), {className: 'empty', textContent: 'Open .syx files, or drop them here. Sounds stay in this browser.'}));
  const some = chosen().length;
  $('backup').disabled = busy; $('restore').hidden = !backup; $('restore').disabled = busy || !device;
  $('read').disabled = busy || !device; $('write').disabled = busy || !device || !changes; $('write').textContent = changes ? `Write ${plural(changes, 'change')} to the M` : 'Write changes to the M';
  $('play').disabled = busy || !device || !some; $('load').disabled = busy || device?.firmware !== 'dp'; $('rename').disabled = busy || !some; $('keep').disabled = busy || selected.where !== 'bank' || !some;
  $('revert').disabled = busy || selected.where !== 'bank' || !banks[bank].was || ![...selected.at].some(changed);
  $('undo').disabled = busy || !past.length; $('redo').disabled = busy || !future.length; $('savebank').disabled = !any; $('savesel').disabled = !some;
  $('fill').disabled = $('remove').disabled = busy || selected.where !== 'lib' || !some; $('banks').disabled = busy; $('connect').disabled = busy; $('out').disabled = $('in').disabled = busy;
}
const chosen = () => selected.where === 'bank' ? [...selected.at].sort((a, b) => a - b).map(i => ({i, sound: banks[bank].now[i]})).filter(x => x.sound) : shown.filter(x => selected.at.has(x.id));

// ---- choosing and moving
function choose(where, id, order, event) {
  if (selected.where !== where) selected = {where, at: new Set(), last: id};
  if (event.shiftKey) { const [a, b] = [order.indexOf(selected.last), order.indexOf(id)].sort((x, y) => x - y); selected.at = new Set(order.slice(Math.max(a, 0), b + 1)); }
  else { if (event.ctrlKey || event.metaKey) selected.at.has(id) ? selected.at.delete(id) : selected.at.add(id); else selected.at = new Set([id]); selected.last = id; }
  draw();
}
const SLOT_ORDER = Array.from({length: SLOTS}, (_, i) => i);
const slotAt = event => { const e = event.target.closest?.('.slot'); return e ? +e.dataset.i : null; }, itemAt = event => { const e = event.target.closest?.('.item'); return e ? +e.dataset.id : null; };
$('grid').onclick = event => { const i = slotAt(event); if (i !== null) choose('bank', i, SLOT_ORDER, event); if (i !== null && event.detail === 2) rename(); };
$('list').onclick = event => { const id = itemAt(event); if (id !== null) choose('lib', id, shown.map(x => x.id), event); if (id !== null && event.detail === 2) rename(); };
let dragged = null;
$('grid').ondragstart = event => { const i = slotAt(event); if (i === null || !banks[bank].now[i] || busy) return event.preventDefault(); if (selected.where !== 'bank' || !selected.at.has(i)) choose('bank', i, SLOT_ORDER, {}); dragged = {where: 'bank', from: i}; event.dataTransfer.setData('text/plain', 'sound'); };
$('list').ondragstart = event => { const id = itemAt(event); if (id === null || busy) return event.preventDefault(); if (selected.where !== 'lib' || !selected.at.has(id)) choose('lib', id, [], {}); dragged = {where: 'lib'}; event.dataTransfer.setData('text/plain', 'sound'); };
const unmark = () => document.querySelectorAll('.drop,.over').forEach(e => e.classList.remove('drop', 'over'));
$('grid').ondragover = event => { if (!dragged) return; event.preventDefault(); unmark(); event.target.closest('.slot')?.classList.add('drop'); };
$('grid').ondrop = event => {
  const to = slotAt(event); if (!dragged || to === null) return;
  event.preventDefault(); event.stopPropagation(); const list = chosen(), copy = event.altKey || event.ctrlKey, d = dragged; dragged = null; unmark();
  if (d.where === 'lib') return put(list, to);
  if (to === d.from) return;
  change(() => {
    const now = banks[bank].now;
    if (copy) return list.forEach((x, k) => { if (to + k < SLOTS) now[to + k] = x.sound; });
    // One sound changes places with the other. Several move together, and those between move up or down.
    if (list.length === 1) [now[d.from], now[to]] = [now[to], now[d.from]];
    else { const moving = new Set(list.map(x => x.i)), rest = SLOT_ORDER.filter(i => !moving.has(i)), at = to > d.from ? rest.filter(i => i <= to).length : rest.filter(i => i < to).length;
      const order = [...rest.slice(0, at), ...list.map(x => x.i), ...rest.slice(at)]; banks[bank].now = order.map(i => now[i]); selected.at = new Set(list.map((x, k) => at + k)); return; }
    selected.at = new Set([to]);
  });
};
document.ondragend = () => { dragged = null; unmark(); };
function put(list, at) {
  const fits = list.slice(0, SLOTS - at);
  change(() => { fits.forEach((x, k) => { banks[bank].now[at + k] = x.sound; }); selected = {where: 'bank', at: new Set(fits.map((x, k) => at + k)), last: at}; });
  say(fits.length < list.length ? `${plural(list.length - fits.length, 'sound')} did not fit behind slot ${at + 1}.` : `${plural(fits.length, 'sound')} put in from slot ${at + 1}.`);
}
$('fill').onclick = async () => {
  const list = chosen(), empty = banks[bank].now.findIndex(s => !s), answer = await ask(`Put ${plural(list.length, 'sound')} into bank ${bank}, from which slot on? They replace what is there.`, 'Put in', String(empty < 0 ? 1 : empty + 1));
  if (answer === null) return;
  const at = Number(answer); if (!(Number.isInteger(at) && at >= 1 && at <= SLOTS)) return say('Choose a slot from 1 to 128.', true);
  put(list, at - 1);
};
$('remove').onclick = () => { const ids = selected.at; change(() => { library = library.filter(x => !ids.has(x.id)); selected.at = new Set(); }); say('Removed. Undo brings them back.'); };
$('keep').onclick = () => { const list = chosen(); change(() => list.forEach(x => library.push({id: nextId++, sound: x.sound, from: `Bank ${bank}`}))); say(`${plural(list.length, 'sound')} copied to the library.`); };
$('revert').onclick = () => { const at = [...selected.at]; change(() => at.forEach(i => { banks[bank].now[i] = banks[bank].was[i]; })); };
async function rename() {
  const [x] = chosen(); if (!x || busy) return;
  const name = await ask('Name, up to 25 characters', 'Rename', nameOf(x.sound)); if (name === null) return;
  change(() => { const s = renamed(x.sound, name); if (selected.where === 'bank') banks[bank].now[x.i] = s; else library = library.map(y => y.id === x.id ? {...y, sound: s} : y); });
}
$('rename').onclick = rename; $('undo').onclick = () => travel(past, future); $('redo').onclick = () => travel(future, past);

// ---- files
function download(list, name) {
  const target = $('target').value, lost = [];
  const parts = list.map(({sound, i}, k) => { const c = converted(sound, target); if (c.lost.length) lost.push(`${nameOf(sound)}: ${c.lost.join(', ')}`); return toSlot(c.sound, bank, i ?? k); });
  const save = () => { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob(parts, {type: 'application/octet-stream'})); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 10000); };
  if (!lost.length) return save(), say(`Saved ${name}.`);
  return ask(`${plural(lost.length, 'sound')} ${lost.length === 1 ? 'changes' : 'change'} for ${FIRMWARE[target]}:\n\n${lost.slice(0, 8).join('\n')}${lost.length > 8 ? `\nand ${lost.length - 8} more` : ''}`, 'Save anyway').then(yes => { if (yes) { save(); say(`Saved ${name}.`); } });
}
const stamp = () => new Date(Date.now() - new Date().getTimezoneOffset() * 60000).toISOString().slice(0, 16).replace(/[T:]/g, '-');
const suffix = () => ({dp: 'depattern', tallent: 'tallent', stock: 'waldorf'})[$('target').value];
$('savebank').onclick = () => download(banks[bank].now.map((sound, i) => ({sound, i})).filter(x => x.sound), `m-bank-${bank}-${suffix()}-${stamp()}.syx`);
$('savesel').onclick = () => { const list = chosen(); download(list, list.length === 1 ? `${(nameOf(list[0].sound).replace(/[^\w -]/g, '') || 'sound').trim()}-${suffix()}.syx` : `m-sounds-${suffix()}-${stamp()}.syx`); };
async function openFiles(all) {
  const zips = all.filter(f => /\.zip$/i.test(f.name)), files = all.filter(f => !zips.includes(f));
  for (const zip of zips) await openBackup(zip);
  if (!files.length) return;
  let count = 0, other = 0; const found = [];
  for (const file of files) { const r = readSyx(new Uint8Array(await file.arrayBuffer())); other += r.other; count += r.sounds.length; found.push(...placed(r.sounds).sort((a, b) => a.bank - b.bank || a.slot - b.slot).map(x => ({sound: x.sound, from: file.name.replace(/\.syx$/i, '')}))); }
  if (!count) return say('There are no Waldorf M sounds in this file.', true);
  change(() => { const added = found.map(x => ({...x, id: nextId++})); library.push(...added); $('find').value = ''; $('filter').value = ''; selected = {where: 'lib', at: new Set(added.map(x => x.id)), last: added[0].id}; });
  say(`${plural(count, 'sound')} added to the library${other ? `, ${plural(other, 'other message')} left out` : ''}.`);
}
$('open').onclick = () => $('file').click(); $('file').onchange = () => { openFiles([...$('file').files]); $('file').value = ''; };
document.ondragover = event => { if (event.dataTransfer?.types.includes('Files')) { event.preventDefault(); $('lib').classList.add('over'); } };
document.ondragleave = event => { if (!event.relatedTarget) unmark(); };
document.ondrop = event => { if (event.dataTransfer?.files.length) { event.preventDefault(); unmark(); openFiles([...event.dataTransfer.files]); } };

// ---- everything in one zip
const SKIP = /(^|\/)(System Volume Information|\$RECYCLE\.BIN|\.Spotlight-V100|\.Trashes|\.fseventsd|\.TemporaryItems)(\/|$)|(^|\/)(\.DS_Store|\._[^/]*|Thumbs\.db|desktop\.ini)$/i;
const KINDS = {bank: ['sound bank', 'sound banks'], multis: ['bank of Multis', 'banks of Multis'], wavetable: ['user wavetable', 'user wavetables'], transition: ['Transition', 'Transitions'], settings: ['set of settings', 'sets of settings']};
const inWords = names => Object.entries(KINDS).map(([kind, words]) => [names.filter(n => kindOf(n) === kind).length, words]).filter(([n]) => n).map(([n, words]) => `${n} ${words[n === 1 ? 0 : 1]}`).join(', ');
const pickCard = () => new Promise(resolve => { const c = $('card'); c.value = ''; c.onchange = () => resolve([...c.files]); c.oncancel = () => resolve(null); c.click(); });
function hand(blob, name) { const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 60000); }

// Every file that the M has, or from a firmware that does not hand over files, the sounds of its 16 banks.
async function readAll(port, progress) {
  const found = [], files = new Map(), stop = () => stopped; $('stop').hidden = false;
  say('Looking at what the M has.');
  try { for (const f of M_FILES) { if (stop()) throw new Error('Stopped. No backup was made.'); const info = await lookFile(port, f.name); if (info) found.push({...f, ...info}); } }
  catch (error) { if (stopped || device.firmware !== 'stock') throw error; }
  if (found.length) {
    const total = found.reduce((n, f) => n + f.bytes, 0); let done = 0;
    for (const f of found) { say(`Reading ${KINDS[f.kind][0]} ${f.name}, ${Math.round(done / total * 100)} %.`); files.set(`m/${f.name}`, await readFile(port, f.name, f, x => progress((done + x * f.bytes) / total), stop)); done += f.bytes; }
  } else for (let n = 1; n <= BANKS; n++) {
    say(`Reading bank ${n} of ${BANKS}.`); const sounds = await readBank(port, n, x => progress((n - 1 + x) / BANKS), stop); files.set(`banks/bank-${pad(n).slice(1)}.syx`, joined(sounds.map((s, i) => toSlot(s, n, i))));
  }
  $('stop').hidden = true;
  // The banks as .syx too, which other programs open.
  for (const [path, bytes] of [...files]) { const bank = BANK_FILE.exec(path), sounds = bank && readBankFile(bytes); if (sounds) files.set(`banks/bank-${pad(+bank[1] + 1).slice(1)}.syx`, joined(sounds.map((s, i) => s && toSlot(s, +bank[1] + 1, i)).filter(Boolean))); }
  return files;
}
const joined = list => { const out = new Uint8Array(list.reduce((n, b) => n + b.length, 0)); let at = 0; for (const b of list) { out.set(b, at); at += b.length; } return out; };
async function zipOf(files, card, progress = () => {}) {
  const zip = new ZipWriter(), list = [], skipped = []; let done = 0; const total = files.size + (card?.length ?? 0);
  for (const [path, bytes] of files) { await zip.add(path, bytes); list.push({path, bytes: bytes.length, crc32: crc32(bytes)}); progress(++done / total); }
  for (const file of card ?? []) {
    const path = (file.webkitRelativePath || file.name).split('/').slice(1).join('/') || file.name; progress(++done / total);
    if (SKIP.test(path)) continue;
    let bytes; try { bytes = new Uint8Array(await file.arrayBuffer()); } catch { skipped.push(path); continue; }
    await zip.add(`sd/${path}`, bytes); list.push({path: `sd/${path}`, bytes: bytes.length, crc32: crc32(bytes)});
  }
  await zip.add('manifest.json', new TextEncoder().encode(JSON.stringify({format: 'm-librarian-backup', version: 1, made: new Date().toISOString(), firmware: files.size ? device?.firmware : null, firmwareVersion: files.size ? device?.version : null, files: list}, null, 1)));
  return {blob: zip.finish(), skipped};
}
$('backup').onclick = async () => {
  const answer = await ask(device ? 'Saves everything the M has inside in one zip file: sounds, Multis, user wavetables, Transitions and settings.\n\nThe M cannot hand over its SD card. To have the card in the backup too, put it into this computer and choose its top folder.' :
    'The M is not connected, so this saves the SD card only. Put it into this computer and choose its top folder. Connect the M first to have in the backup what is inside of it.', 'Choose the SD card…', null, {other: device ? 'Without the card' : null});
  if (!answer) return;
  const card = answer === 'other' ? null : await pickCard(); if (answer !== 'other' && !card?.length) return say('No folder was chosen. Nothing was saved.');
  const save = async (files, progress) => {
    say('Packing the zip file.'); const {blob, skipped} = await zipOf(files, card, progress), name = `m-backup-${stamp()}.zip`; hand(blob, name);
    const inside = [inWords([...files.keys()].filter(p => p.startsWith('m/')).map(p => p.slice(2))) || (files.size ? `${files.size} sound banks` : ''), card ? plural(card.filter(f => !SKIP.test(f.webkitRelativePath)).length - skipped.length, 'file') + ' of the SD card' : ''].filter(Boolean).join(', ');
    say(`Saved ${name}: ${inside}.${skipped.length ? ` ${plural(skipped.length, 'file')} of the card could not be read, for example ${skipped[0]}.` : ''}`, skipped.length > 0);
  };
  if (device) return withM(async (port, progress) => save(await readAll(port, x => progress(x * .95)), x => progress(.95 + x * .05)));
  busy = true; draw(); $('bar').hidden = false;
  try { await save(new Map(), x => { $('bar').value = x; }); } catch (error) { say(error.message, true); } finally { busy = false; $('bar').hidden = true; draw(); }
};
// A backup, or any zip with banks in it: files of the M (sbank0000 to sbank0015), as on an SD card that the M has written, or .syx.
async function openBackup(blob) {
  let zip, about = null; const files = new Map(), sets = new Map(); let bad = '';
  try {
    zip = await openZip(blob);
    if (zip.has('manifest.json')) try { about = JSON.parse(new TextDecoder().decode(await zip.get('manifest.json').read())); } catch { /* another program's */ }
    const all = [...zip.keys()], paths = all.some(p => p.startsWith('m/')) ? all.filter(p => !p.startsWith('sd/')) : all;      // what was in the M; the card only when there is nothing else
    for (const path of paths) { const name = path.split('/').at(-1).toLowerCase(); if (kindOf(name) && !files.has(name)) files.set(name, zip.get(path)); }
    for (const [name, file] of files) { const bank = BANK_FILE.exec(name), sounds = bank && +bank[1] < BANKS ? readBankFile(await file.read()) : null; if (sounds?.some(Boolean)) sets.set(+bank[1] + 1, sounds); }
    for (const path of paths.filter(p => /\.syx$/i.test(p))) for (const x of readSyx(await zip.get(path).read()).sounds) if (x.bank >= 1 && x.bank <= BANKS && !(sets.get(x.bank)?.fixed ?? files.has(`sbank${String(x.bank - 1).padStart(4, '0')}`))) { if (!sets.has(x.bank)) sets.set(x.bank, Array(SLOTS).fill(null)); sets.get(x.bank)[x.slot] ??= x.sound; }
  } catch (error) { bad = error.message; }
  if (bad) return say(bad, true);
  if (!sets.size && !files.size) return say('There is nothing of a Waldorf M in this zip file.', true);
  const edits = [...sets.keys()].filter(n => banks[n].now.some(Boolean)).length, made = about?.made ? ` from ${new Date(about.made).toLocaleString()}` : '';
  if (sets.size && !await ask(`${blob.name}\nBackup${made}: ${inWords([...files.keys()]) || plural(sets.size, 'sound bank')}.\n\nOpen its ${plural(sets.size, 'bank')} here?${edits ? ` They take the place of ${plural(edits, 'bank')} that ${edits === 1 ? 'is' : 'are'} open. Undo brings them back.` : ''} The M stays as it is.`, 'Open')) return;
  backup = files.size ? {from: blob.name, firmware: about?.firmware ?? null, files} : null;
  change(() => { for (const [n, sounds] of sets) banks[n] = {now: sounds, was: banks[n].was}; const first = Math.min(...sets.keys()); if (sets.size && !sets.has(bank)) { bank = first; $('banks').value = bank; } selected.at.clear(); });
  say(`Opened ${blob.name}: ${plural(sets.size, 'bank')}.${backup ? ' “Restore to the M” writes the backup back.' : ''}`);
}
$('restore').onclick = async () => {
  const names = [...backup.files.keys()].filter(n => kindOf(n) !== 'settings'), kinds = Object.keys(KINDS).filter(k => names.some(n => kindOf(n) === k)), {firmware} = device;
  // Another firmware would lose the effects in a file of ours. Bank by bank the sounds are converted.
  const foreign = backup.firmware === 'dp' && firmware !== 'dp', offered = kinds.filter(k => !(foreign && k === 'bank'));
  if (firmware === 'stock') return say('Restoring needs Depattern fw or the Tallent Edition on the M. Write the banks one by one instead.', true);
  const chosen = await ask(`Write ${backup.from} back to the M? What the M has now is saved as a zip file first. Then these take its place:${foreign ? '\n\nThe sounds are left out, because this M runs another firmware than the backup. Write them bank by bank: then they are converted.' : ''}`, 'Back up, then restore', null, {choices: offered.map(k => [k, inWords(names.filter(n => kindOf(n) === k))])});
  if (!chosen) return; if (!chosen.length) return say('Nothing was chosen.');
  await withM(async (port, progress) => {
    const id = await identify(port); if (!id) throw new Error('The M does not answer. Nothing was changed.');
    if (id.firmware !== firmware) { device = id; throw new Error('The M runs another firmware now. Try again.'); }
    const now = await readAll(port, x => progress(x / 2)), {blob} = await zipOf(now, null); hand(blob, `m-backup-before-restore-${stamp()}.zip`);
    const work = []; for (const name of names.filter(n => chosen.includes(kindOf(n)))) { const bytes = await backup.files.get(name).read(), old = now.get(`m/${name}`); if (!old || old.length !== bytes.length || crc32(old) !== crc32(bytes)) work.push([name, bytes]); }
    if (!work.length) return say('The M has all of this already.');
    let done = 0; for (const [name, bytes] of work) { say(`Writing ${name}, ${done + 1} of ${work.length}. Leave the M on.`); await writeFile(port, name, bytes, x => progress(.5 + (done + x) / work.length / 2)); done++; const bank = BANK_FILE.exec(name), sounds = bank && readBankFile(bytes); if (sounds) banks[+bank[1] + 1].was = sounds; }
    saveSoon(); say(`Restored ${inWords(work.map(([name]) => name))}. Switch the M off and on, so that it plays them. The settings were left as they are.`);
  });
};

// ---- the M
async function openPort() {
  const to = access.outputs.get($('out').value), from = access.inputs.get($('in').value), queue = []; let wake = () => {};
  if (!to || !from) throw new Error('Choose the MIDI ports of the M.');
  await Promise.all([to.open(), from.open()]);
  const heard = event => { if (event.data[0] === 0xf0) { queue.push(event.data); wake(); } };
  from.addEventListener('midimessage', heard);
  return {send: b => to.send(b), now: () => performance.now(), close: () => from.removeEventListener('midimessage', heard),
    async receive(ms) { if (!queue.length) await new Promise(resolve => { const t = setTimeout(resolve, Math.max(ms, 0)); wake = () => { clearTimeout(t); resolve(); }; }); wake = () => {}; return queue.shift() ?? null; }};
}
async function withM(work) {
  let port; if (busy) return; busy = true; stopped = false; draw();
  try { port = await openPort(); return await work(port, x => { $('bar').hidden = false; $('bar').value = x; }); }
  catch (error) { say(error.message, true); }
  finally { port?.close(); busy = false; $('bar').hidden = $('stop').hidden = true; draw(); }
}
function list(select, ports) {
  const old = select.value; select.replaceChildren(...[...ports.values()].map(p => new Option(p.name, p.id))); select.hidden = !select.options.length;
  const m = [...select.options].find(o => o.value === old) ?? [...select.options].find(o => /waldorf|^m( |$)|\bM\b/i.test(o.text)); if (m) select.value = m.value;
}
const look = () => withM(async port => {
  device = null; $('device').className = ''; $('device').textContent = 'Looking for the M…'; device = await identify(port);
  $('device').textContent = device ? `${FIRMWARE[device.firmware]}${device.version ? ` ${device.version}` : ''}` : 'No answer on these ports'; $('device').className = device ? 'on' : '';
  if (device) { $('target').value = device.firmware; say(device.multi ? 'Connected. The M is in Multi mode: switch it to Single before you write.' : 'Connected.'); } else say('The M did not answer. Choose its USB ports.', true);
});
$('connect').onclick = async () => {
  if (!navigator.requestMIDIAccess) return say('This browser has no MIDI. Use Chrome or Edge, or the desktop app.', true);
  try { access ??= await navigator.requestMIDIAccess({sysex: true}); } catch { return say('MIDI with SysEx was not allowed for this page.', true); }
  access.onstatechange = () => { if (busy) return; const had = $('out').value; list($('out'), access.outputs); list($('in'), access.inputs); if (device && $('out').value !== had) { device = null; $('device').className = ''; $('device').textContent = 'Not connected'; draw(); } };
  list($('out'), access.outputs); list($('in'), access.inputs);
  if (!access.outputs.size) return say('No MIDI ports found. Connect the M over USB and switch it on.', true);
  $('connect').textContent = 'Look again'; await look();
};
$('out').onchange = $('in').onchange = look; $('stop').onclick = () => { stopped = true; };
$('read').onclick = async () => {
  const b = banks[bank], n = bank, edits = b.now.filter((s, i) => changed(i)).length;
  if (edits && !await ask(`Reading bank ${n} replaces ${plural(edits, 'change')} you made here. Undo brings them back.`, 'Read')) return;
  await withM(async (port, progress) => { $('stop').hidden = false; say(`Reading bank ${n}.`); const sounds = await readBank(port, n, progress, () => stopped); change(() => { banks[n] = {now: sounds, was: sounds.slice()}; }); say(`Bank ${n} read.`); });
};
$('write').onclick = async () => {
  const n = bank, firmware = device.firmware;
  await withM(async (port, progress) => {
    const id = await identify(port); if (!id) throw new Error('The M does not answer. Nothing was changed.');
    if (id.multi) throw new Error('The M is in Multi mode. Switch it to Single and try again.');
    const needed = tooOld(id, banks[n].now.filter(Boolean));
    if (needed) throw new Error(`Depattern fw ${id.version.replace('-dp', '')} does not know all that is in these sounds. Update the M to ${needed} or newer first, then write. Nothing was changed.`);
    if (id.firmware !== firmware) { device = id; throw new Error('The M runs another firmware now. Look at the bank again, then write.'); }
    // The bank as it is now, so that the backup is what is really replaced.
    say(`Reading bank ${n} for a backup.`); $('stop').hidden = false; const before = await readBank(port, n, x => progress(x / 2), () => stopped); $('stop').hidden = true;
    const work = banks[n].now.map((sound, i) => ({sound, i})).filter(x => x.sound && !same(converted(x.sound, firmware).sound, before[x.i]));
    if (!work.length) { banks[n].was = before; banks[n].now = banks[n].now.map((s, i) => s ?? before[i]); saveSoon(); return say('The M has these sounds already.'); }
    const lost = work.map(x => ({x, lost: converted(x.sound, firmware).lost})).filter(y => y.lost.length);
    if (!await ask(`Replace ${plural(work.length, 'sound')} in bank ${n} of the M? The old bank is saved as a file first.${lost.length ? `\n\n${plural(lost.length, 'sound')} ${lost.length === 1 ? 'changes' : 'change'} for ${FIRMWARE[firmware]}, for example ${nameOf(lost[0].x.sound)}: ${lost[0].lost.join(', ')}.` : ''}`, 'Replace')) return say('Nothing was changed.');
    const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob(before.map((s, i) => toSlot(s, n, i)))); a.download = `m-bank-${n}-backup-${stamp()}.syx`; a.click();
    say('Writing. Leave the M on.'); let done = 0;
    banks[n].was = before;
    for (const x of work) { const back = await writeSlot(port, firmware, x.sound, n, x.i); before[x.i] = back; banks[n].now[x.i] = back; progress(.5 + ++done / work.length / 2); }
    banks[n].now = banks[n].now.map((s, i) => s ?? before[i]); saveSoon(); say(`${plural(done, 'sound')} written to bank ${n} and checked. The backup is in your downloads.`);
  });
};
// Ten seconds of the load while somebody plays.
$('load').onclick = () => withM(async (port, progress) => {
  const most = []; stopped = false; $('stop').hidden = false;
  if (!await dspLoad(port)) throw new Error('This needs Depattern fw 0.12.1 or newer on the M.');
  for (let n = 1; n <= 10 && !stopped; n++) {
    await new Promise(resolve => setTimeout(resolve, 1000));
    const now = await dspLoad(port); if (!now) throw new Error('The M stopped answering.');
    now.forEach((d, i) => { most[i] ??= {longest: 0, late: 0}; most[i].longest = Math.max(most[i].longest, d.longest); most[i].late += d.late; });
    progress(n / 10); say(`Play the M now. ${now.map((d, i) => `Sound processor ${i + 1}: ${d.mean} %, longest block ${d.longest} %`).join('. ')}.`);
  }
  say(`${most.map((d, i) => `Sound processor ${i + 1}: longest block ${d.longest} % of its time, ${d.late ? plural(d.late, 'block') + ' late' : 'none late'}`).join('. ')}.`, most.some(d => d.late));
});
$('play').onclick = () => withM(async port => {
  const [x] = chosen(); if (!x) return;
  if (device.firmware === 'stock') throw new Error('Play needs Depattern fw or the Tallent Edition.');
  const needed = tooOld(device, [x.sound]);
  if (needed) return say(`Update the M to Depattern fw ${needed} or newer to play this sound from here: older versions do not know all that is in it.`, true);
  audition(port, device.firmware, x.sound); await port.receive(120);
  port.send([0x90, 48, 100]); await new Promise(resolve => setTimeout(resolve, 900)); port.send([0x80, 48, 0]); say(`${nameOf(x.sound)} is in the edit buffer. Nothing is stored.`);
});

// The desktop app has no page beside this one, so its links go to the site in the browser.
if (location.protocol === 'file:') $('links').querySelectorAll('a').forEach(a => { if (a.getAttribute('href') === 'patcher.html') a.href = 'https://de-pattern.github.io/waldorf-m-depattern-edition/patcher.html'; });
for (const a of $('links').children) if (location.protocol === 'file:') a.target = '_blank';
for (let i = 1; i <= BANKS; i++) $('banks').append(new Option(`Bank ${i}`, i));
$('banks').onchange = () => { bank = +$('banks').value; selected.at = new Set(); draw(); }; $('find').oninput = $('filter').onchange = () => draw();
addEventListener('keydown', event => {
  if (event.target.matches('input,select') || $('ask').open) return;
  const mod = event.ctrlKey || event.metaKey, key = event.key.toLowerCase(), hit = action => { event.preventDefault(); action(); };
  if (mod && key === 'z') return hit(() => event.shiftKey ? travel(future, past) : travel(past, future)); if (mod && key === 'y') return hit(() => travel(future, past));
  if (event.key === 'F2') return hit(rename); if (event.key === ' ' && !event.target.matches('button')) return hit(() => $('play').click());
  if (mod && key === 'a') return hit(() => { selected.at = new Set(selected.where === 'bank' ? SLOT_ORDER : shown.map(x => x.id)); draw(); });
  if (event.key === 'Delete' && !$('remove').disabled) return hit(() => $('remove').click());
  const order = selected.where === 'bank' ? SLOT_ORDER : shown.map(x => x.id), step = {ArrowDown: 1, ArrowUp: -1, ...(selected.where === 'bank' ? {ArrowRight: 32, ArrowLeft: -32} : {})}[event.key];
  if (step && !event.target.matches('button')) hit(() => { const id = order[order.indexOf(selected.last) + step]; if (id !== undefined) { choose(selected.where, id, order, {}); document.querySelector('.sel')?.scrollIntoView({block: 'nearest'}); } });
});
addEventListener('beforeunload', event => { if (busy) event.preventDefault(); });
await load(); $('banks').value = bank; draw(); if (!navigator.requestMIDIAccess) say('This browser has no MIDI, so it works with files only. Chrome, Edge and the desktop app reach the M.');
