// The page: choose Waldorf's download, get the new update files, send both to an M that takes them over USB, and load sounds.
import {dfuImage, fromBase64, inflate, patchDownload} from './patcher.mjs';
import {dspVersions, installAll} from './update.mjs';
import {loadBank, readBank} from './sounds.mjs';

const MAX_PICK_BYTES = 8000000;
const element = id => document.querySelector(`#${id}`);
const [firmware, status, downloads] = ['firmware', 'status', 'downloads'].map(element);
const links = {host: element('download-host'), dsp: element('download-dsp')};
const [usb, unsupported, connect, ports, output, input, portsStatus] =
  ['usb', 'usb-unsupported', 'connect', 'ports', 'midi-output', 'midi-input', 'ports-status'].map(element);
const [send, progress, midiStatus] = ['send', 'progress', 'midi-status'].map(element);
const [choice, bankFile, bank, load, loadProgress, loadStatus, backup] =
  ['sounds-choice', 'sounds-file', 'sounds-bank', 'load', 'load-progress', 'load-status', 'backup'].map(element);
const OWN_FILE = 'file', BANKS = 16;                // the sounds go into the last bank, if nobody chooses another
const versions = JSON.parse(element('firmware-data').textContent);      // the newest first; `patch` of each is packed
const [version, versionAbout, onM, plan] = ['version', 'version-about', 'on-m', 'plan'].map(element);
const VERSION_MS = 2500;
const [stockPick, stockKept, forget] = ['stock-pick', 'stock-kept', 'forget'].map(element);
let picked = null, files = null, made = '', running = null, access = null, busy = false;

function show(place, text, error = false) {
  place.textContent = text;
  place.dataset.error = String(error);
}
const reason = error => error instanceof Error ? error.message : 'Something went wrong. Try again.';

function enable() {
  const connected = output.value && input.value;
  send.disabled = busy || !files || !connected;
  send.textContent = `Install ${version.value} over USB`;
  plan.textContent = !files ? 'Choose your stock file in step 1 first.' : running === `Depattern fw ${made}` ? `${running} is on your M already. You can install it again.` : running ? `${running} → Depattern fw ${made}` : `Depattern fw ${made} is ready to install.`;
  load.disabled = busy || !connected || (choice.value === OWN_FILE && !bankFile.files.length);
  for (const control of [firmware, forget, version, output, input, choice, bankFile, bank]) control.disabled = busy;
}

// Runs `work` with the port of the M, and shows how far it is and how it ended.
async function withPort(bar, place, work) {
  busy = true;
  enable();
  bar.value = 0;
  bar.hidden = false;
  let port;
  try {
    port = await openPort();
    show(place, await work(port, text => show(place, text), done => { bar.value = done; }));
  } catch (error) {
    show(place, reason(error), true);
  } finally {
    port?.close();
    bar.hidden = true;
    busy = false;
    enable();
  }
}

// Waldorf's zip stays in the storage of this browser once it was right, so that nobody has to choose it twice. A browser
// that keeps nothing (a private window, say) asks again.
function stored(mode, work) {
  return new Promise((resolve, reject) => {
    const opening = indexedDB.open('depattern-patcher', 1);
    opening.onupgradeneeded = () => opening.result.createObjectStore('files');
    opening.onerror = () => reject(opening.error);
    opening.onsuccess = () => {
      const db = opening.result, change = db.transaction('files', mode), request = work(change.objectStore('files'));
      change.oncomplete = () => { db.close(); resolve(request.result); };
      change.onabort = change.onerror = () => { db.close(); reject(change.error); };
    };
  });
}
const STOCK = 'M_FW_1_11.zip';
const kept = {
  read: () => stored('readonly', files => files.get(STOCK)).catch(() => null),
  write: blob => stored('readwrite', files => files.put(blob, STOCK)).then(() => true, () => false),
  forget: () => stored('readwrite', files => files.delete(STOCK)).catch(() => null),
};
function showKept(is) {
  stockKept.hidden = !is;
  stockPick.hidden = is;
}

// The new files of the chosen version, from Waldorf's zip.
async function prepare() {
  const {version: number, patch} = versions[version.selectedIndex];
  busy = true;
  downloads.hidden = true;
  files = null;
  enable();
  for (const link of Object.values(links)) if (link.href) URL.revokeObjectURL(link.href);
  show(status, `Preparing ${number}…`);
  try {
    if (!globalThis.crypto?.subtle || !globalThis.DecompressionStream) {
      throw new Error('Use a current browser, or open the hosted page over HTTPS.');
    }
    if (picked.size > MAX_PICK_BYTES) throw new Error('Choose M_FW_1_11.zip from Waldorf.');
    const unpacked = JSON.parse(new TextDecoder().decode(await inflate(fromBase64(patch))));
    const zip = await picked.arrayBuffer();
    files = await patchDownload(new Uint8Array(zip), unpacked);
    if (stockKept.hidden) showKept(await kept.write(new Blob([zip])));
    made = number;
    for (const [name, link] of Object.entries(links)) {
      link.href = URL.createObjectURL(new Blob([files[name]], {type: 'application/octet-stream'}));
    }
    downloads.hidden = false;
    show(status, `Your files of Depattern fw ${number} are ready.`);
  } catch (error) {
    picked = null;
    if (!stockKept.hidden) await kept.forget();
    showKept(false);
    show(status, reason(error), true);
  } finally {
    firmware.value = '';
    busy = false;
    enable();
  }
}
firmware.addEventListener('change', () => {
  if (!firmware.files[0]) return;
  picked = firmware.files[0];
  prepare();
});
forget.addEventListener('click', async () => {
  await kept.forget();
  picked = files = null;
  downloads.hidden = true;
  showKept(false);
  show(status, 'Forgotten. Choose the zip again to install.');
  enable();
});
function about() {
  const {what, date} = versions[version.selectedIndex];
  versionAbout.textContent = `${what}. ${version.selectedIndex ? `From ${date}. Sounds that use newer effects play a different one on it.` : 'This is the newest one.'}`;
}
version.replaceChildren(...versions.map(({version}, i) => new Option(i ? version : `${version} (newest)`, version)));
version.addEventListener('change', () => {
  about();
  if (picked) prepare();
  else enable();
});
about();
enable();
kept.read().then(zip => {
  if (!zip || picked) return;
  picked = zip;
  showKept(true);
  prepare();
});

// What runs on the M: the text of its DSPs, which 1.11 has no version in.
const named = text => { const [number] = text.split(' '); return /^\d+\.\d+\.\d+-dp/.test(number) ? `Depattern fw ${number.split('-')[0]}` : /^\d+\.\d+\.\d+$/.test(number) ? `Tallent Edition ${number}` : 'Waldorf firmware'; };
async function look() {
  running = null;
  onM.textContent = '';
  enable();
  if (busy || !output.value || !input.value) return;
  let port;
  busy = true;
  enable();
  onM.textContent = 'Asking the M for its version…';
  try {
    port = await openPort();
    const answer = await dspVersions(port, VERSION_MS);
    running = answer && named(answer.texts[0]);
    onM.replaceChildren(...running ? ['On your M now: ', Object.assign(document.createElement('b'), {textContent: running})] :
      ['The M did not say its version. Check the ports. Waldorf’s 1.11 cannot answer; install it from the SD card first.']);
  } catch (error) {
    onM.textContent = reason(error);
  } finally {
    port?.close();
    busy = false;
    enable();
  }
}

// A port of update.mjs on a pair of Web MIDI ports.
async function openPort() {
  const to = access.outputs.get(output.value), from = access.inputs.get(input.value);
  if (!to || !from) throw new Error('The MIDI port is gone. Choose it again.');
  await Promise.all([to.open(), from.open()]);
  const queue = [];
  let wake = () => {};
  const received = event => {
    if (event.data[0] !== 0xf0) return;
    queue.push(event.data);
    wake();
  };
  from.addEventListener('midimessage', received);
  return {
    send: bytes => to.send(bytes),
    now: () => performance.now(),
    async receive(ms) {
      if (!queue.length) {
        await new Promise(resolve => {
          const timer = setTimeout(resolve, Math.max(ms, 0));
          wake = () => {
            clearTimeout(timer);
            resolve();
          };
        });
        wake = () => {};
      }
      return queue.shift() ?? null;
    },
    close: () => from.removeEventListener('midimessage', received),
  };
}

function list(select, available) {
  const chosen = select.value, options = [...available.values()].filter(port => port.state === 'connected');
  select.replaceChildren(new Option('Choose…', ''), ...options.map(port => new Option(port.name, port.id)));
  if (options.some(port => port.id === chosen)) select.value = chosen;
  else if (options.length === 1) select.value = options[0].id;
}

connect.addEventListener('click', async () => {
  try {
    access = await navigator.requestMIDIAccess({sysex: true});
  } catch {
    return show(portsStatus, 'The browser did not allow MIDI with System Exclusive messages for this page.', true);
  }
  const refresh = () => {
    if (busy) return;
    const before = `${output.value} ${input.value}`;
    list(output, access.outputs);
    list(input, access.inputs);
    if (before !== `${output.value} ${input.value}`) look();
    else enable();
  };
  access.addEventListener('statechange', refresh);
  connect.hidden = true;
  ports.hidden = false;
  show(portsStatus, '');
  refresh();
});

// The input with the name of the chosen output.
output.addEventListener('change', () => {
  const name = output.selectedOptions[0]?.text;
  const same = [...input.options].find(option => option.value && option.text === name);
  if (same && !input.value) input.value = same.value;
  look();
});
input.addEventListener('change', look);

send.addEventListener('click', async () => {
  const number = made, step = `${running ? `${running} → ` : ''}Depattern fw ${number}. `;
  await withPort(progress, midiStatus, async (port, text, done) => {
    await installAll(port, {host: dfuImage(files.host), dsp: dfuImage(files.dsp)}, words => text(step + words), done);
    return `Done. The M runs Depattern fw ${number}.`;
  });
  look();
});

const chosenSounds = async () => readBank(choice.value === OWN_FILE ? new Uint8Array(await bankFile.files[0].arrayBuffer()) :
  await inflate(fromBase64(element('sounds-data').textContent)));

// Saves the bank that goes, as a file this page can load again.
function save(sounds) {
  const time = new Date(Date.now() - new Date().getTimezoneOffset() * 60000).toISOString().slice(0, 16).replace(/[T:]/g, '-');
  if (backup.href) URL.revokeObjectURL(backup.href);
  backup.href = URL.createObjectURL(new Blob(sounds, {type: 'application/octet-stream'}));
  backup.download = `waldorf-m-bank-${bank.value}-${time}.syx`;
  backup.textContent = backup.download;
  backup.parentElement.hidden = false;
  backup.click();
}

bank.replaceChildren(...Array.from({length: BANKS}, (_, i) => new Option(`Bank ${i + 1}`, i + 1)));
bank.value = BANKS;
choice.addEventListener('change', () => {
  bankFile.parentElement.hidden = choice.value !== OWN_FILE;
  if (choice.value !== OWN_FILE) bank.value = BANKS;
  enable();
});
bankFile.addEventListener('change', enable);

load.addEventListener('click', () => {
  backup.parentElement.hidden = true;
  withPort(loadProgress, loadStatus, async (port, text, done) => {
    const loaded = await loadBank(port, await chosenSounds(), Number(bank.value), save, text, done);
    return loaded ? `Done. Load a sound from bank ${bank.value} to hear it.` : `Bank ${bank.value} already has these sounds.`;
  });
});

addEventListener('beforeunload', event => {
  if (busy) event.preventDefault();
});
if (!navigator.requestMIDIAccess) {
  usb.hidden = true;
  unsupported.hidden = false;
}
