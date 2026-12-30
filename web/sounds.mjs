// Loads a bank of sounds over USB MIDI. PROTOCOL.md has the messages and update.mjs describes a port.
import {dspVersions} from './update.mjs';
import {require} from './patcher.mjs';

const HEAD = [0xf0, 0x3e, 0x30, 0x00], EOX = 0xf7;
const DUMP = 0x72, REQUEST = 0x74, STATE_REQUEST = 0x60, STATE = 0x61;
const STORED = 0x01;                            // byte 5: a sound in a slot
const NAME_AT = 6, BANK_AT = 32, SLOT_AT = 33, VALUES_AT = 35;
const DUMP_BYTES = [512, 554, 576];             // without and with an effect, and with envelope shapes
const SLOTS = 128, BANKS = 16;
const REPLY_MS = 1500, QUIET_MS = 500, TRIES = 4, VERSION_MS = 3000;
const TALLENT_DSP = /^\d+\.\d+\.\d+(-\w+)? [0-9a-f]{8}$/;

const starts = (bytes, ...head) => head.every((byte, i) => bytes[i] === byte);
const isDump = bytes => starts(bytes, ...HEAD, DUMP) && DUMP_BYTES.includes(bytes.length);

// The sounds of a .syx file with one bank.
export function readBank(file) {
  const sounds = [];
  for (let at = 0; at < file.length;) {
    const end = file.indexOf(EOX, at) + 1;
    require(file[at] === HEAD[0] && end, 'This is not a complete .syx file.');
    const bytes = file.slice(at, end);
    if (isDump(bytes) && bytes[5] === STORED) sounds.push(bytes);
    at = end;
  }
  const slots = new Set(sounds.map(sound => sound[SLOT_AT]));
  require(sounds.length, 'This file has no Waldorf M sounds.');
  require(sounds.length <= SLOTS && new Set(sounds.map(sound => sound[BANK_AT])).size === 1, 'This file has more than one bank. Choose a file with one.');
  // The M leaves the slot out of a sound it was asked for. A file of those goes in from the first slot on.
  if (slots.size < sounds.length) sounds.forEach((sound, slot) => { sound[SLOT_AT] = slot; });
  return sounds;
}

// The answer to a message, which is sent again when none comes. The answers do not say what they answer, so a late one to an
// earlier try has to be gone before the next message.
async function ask(port, bytes, wanted) {
  for (let tries = 1; tries <= TRIES; tries++) {
    port.send(Uint8Array.from(bytes));
    for (const end = port.now() + REPLY_MS; port.now() < end;) {
      const reply = await port.receive(end - port.now());
      if (!reply || !wanted(reply)) continue;
      while (tries > 1 && await port.receive(QUIET_MS));
      return reply;
    }
  }
  return null;
}

const readSound = (port, bank, slot) => ask(port, [...HEAD, REQUEST, 0, bank, slot, EOX], isDump);

// The name and the values: a reply has 0 for the bank and the slot.
const same = (a, b) => a.length === b.length && a.every((byte, i) => byte === b[i] || i < NAME_AT || (i >= BANK_AT && i < VALUES_AT));
const sameName = (a, b) => a.slice(NAME_AT, BANK_AT).every((byte, i) => byte === b[NAME_AT + i]);

const placed = (sound, bank, slot) => {
  const bytes = Uint8Array.from(sound);
  bytes[5] = STORED;
  [bytes[BANK_AT], bytes[SLOT_AT]] = [bank, slot];
  return bytes;
};

async function store(port, sound) {
  let last;
  for (let tries = TRIES; tries > 0; tries--) {
    port.send(sound);
    const reply = await readSound(port, sound[BANK_AT], sound[SLOT_AT]);
    if (reply && same(reply, sound)) return true;
    // The M limits a value that is out of range, so the sound comes back with another one, the same each time.
    if (reply && last && same(reply, last) && sameName(reply, sound)) return true;
    last = reply;
  }
  return false;
}

// Loads `sounds` into the slots of `bank` they name and reads each of them back. `keep` takes the .syx file of the bank as it was.
// Resolves to the number of sounds that were not there yet.
export async function loadBank(port, sounds, bank, keep, show, progress) {
  require(bank >= 1 && bank <= BANKS, 'Choose a bank from 1 to 16.');
  show('Reading the bank.');
  const state = await ask(port, [...HEAD, STATE_REQUEST, 1, 0, 0, EOX], bytes => starts(bytes, ...HEAD, STATE));
  require(state, 'The M does not answer. Check the ports.');
  const dsp = await dspVersions(port, VERSION_MS);
  require(dsp && dsp.texts.slice(0, dsp.count).every(text => TALLENT_DSP.test(text)), 'The sounds need this firmware, or Tallent Edition 1.2.0 or later. Install it first.');
  require(state[5] === 0, 'The M is in Multi mode. Switch it to Single mode and try again.');
  const before = [];
  for (let slot = 0; slot < SLOTS; slot++) {
    const sound = await readSound(port, bank, slot);
    require(sound, 'The M stopped answering. Nothing was changed. Try again.');
    before.push(placed(sound, bank, slot));
    progress(before.length / SLOTS / 2);
  }
  const wanted = sounds.map(sound => placed(sound, bank, sound[SLOT_AT])).filter(sound => !same(sound, before[sound[SLOT_AT]]));
  if (!wanted.length) return 0;
  keep(before);
  show('Loading the sounds. Leave the M on.');
  for (const [index, sound] of wanted.entries()) {
    require(await store(port, sound), `The M did not take sound ${sound[SLOT_AT] + 1}. Try again.`);
    progress((1 + (index + 1) / wanted.length) / 2);
  }
  return wanted.length;
}
