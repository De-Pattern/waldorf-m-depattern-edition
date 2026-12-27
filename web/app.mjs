// The page: choose Waldorf's download, get the new update files, send both to an M that takes them over USB, and load sounds.
import {dfuImage, fromBase64, inflate, patchDownload} from './patcher.mjs';
import {installAll} from './update.mjs';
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
const patch = JSON.parse(element('firmware-data').textContent);
let files = null, access = null, busy = false;

function show(place, text, error = false) {
  place.textContent = text;
  place.dataset.error = String(error);
}
const reason = error => error instanceof Error ? error.message : 'Something went wrong. Try again.';

function enable() {
  const connected = output.value && input.value;
  send.disabled = busy || !files || !connected;
  load.disabled = busy || !connected || (choice.value === OWN_FILE && !bankFile.files.length);
  for (const control of [firmware, output, input, choice, bankFile, bank]) control.disabled = busy;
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

firmware.addEventListener('change', async () => {
  const picked = firmware.files[0];
  if (!picked) return;
  firmware.disabled = true;
  downloads.hidden = true;
  files = null;
  for (const link of Object.values(links)) if (link.href) URL.revokeObjectURL(link.href);
  show(status, 'Preparing…');
  try {
    if (!globalThis.crypto?.subtle || !globalThis.DecompressionStream) {
      throw new Error('Use a current browser, or open the hosted page over HTTPS.');
    }
    if (picked.size > MAX_PICK_BYTES) throw new Error('Choose M_FW_1_11.zip from Waldorf.');
    files = await patchDownload(new Uint8Array(await picked.arrayBuffer()), patch);
    for (const [name, link] of Object.entries(links)) {
      link.href = URL.createObjectURL(new Blob([files[name]], {type: 'application/octet-stream'}));
    }
    downloads.hidden = false;
    show(status, 'Your firmware files are ready.');
  } catch (error) {
    show(status, reason(error), true);
  } finally {
    firmware.value = '';
    enable();
  }
});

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
    list(output, access.outputs);
    list(input, access.inputs);
    enable();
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
  enable();
});
input.addEventListener('change', enable);

send.addEventListener('click', () => withPort(progress, midiStatus, async (port, text, done) => {
  await installAll(port, {host: dfuImage(files.host), dsp: dfuImage(files.dsp)}, text, done);
  return 'Done. The M runs the new firmware.';
}));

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
