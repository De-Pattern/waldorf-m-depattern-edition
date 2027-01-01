// The Waldorf M over USB MIDI. A port has send(bytes), receive(ms) for the next SysEx message or null, and now().
// The way of asking and of checking what was stored follows sounds.mjs of the Tallent Edition (MIT, Brandon Tallent).
import {BANKS, EOX, HEAD, SLOTS, converted, isDump, nameOf, parse, same, symmetric, toEdit, toSlot} from './core.mjs';
const STATE_REQUEST = 0x60, STATE = 0x61, REQUEST = 0x74, OURS = [0xf0, 0x7d, 0x4d], VERSIONS = 0x1e, VERSIONS_REPLY = 0x1f;
const REPLY_MS = 1500, QUIET_MS = 400, TRIES = 4;
const starts = (b, head) => head.every((x, i) => b[i] === x);

async function ask(port, message, wanted, tries = TRIES) {
  for (let n = 1; n <= tries; n++) {
    port.send(Uint8Array.from(message));
    for (const end = port.now() + REPLY_MS; port.now() < end;) {
      const reply = await port.receive(end - port.now());
      if (!reply || !wanted(reply)) continue;
      while (n > 1 && await port.receive(QUIET_MS));    // a late answer to an earlier try
      return reply;
    }
  }
  return null;
}

// {firmware, version, multi}, or null when no M answers.
export async function identify(port) {
  const state = await ask(port, [...HEAD, STATE_REQUEST, 1, 0, 0, EOX], b => starts(b, [...HEAD, STATE]), 2);
  if (!state) return null;
  const reply = state[9] ? await ask(port, [...OURS, VERSIONS, EOX], b => starts(b, [...OURS, VERSIONS_REPLY]), 2) : null;
  const text = reply ? String.fromCharCode(...reply.slice(5, -1)).split('\0')[0] : '';
  const version = text.split(' ')[0];
  return {firmware: /-dp/.test(version) ? 'dp' : /^1\.[2-9]/.test(version) ? 'tallent' : 'stock', version, multi: state[5] === 1};
}

// How busy the sound processors are since the last time they were asked: mean and longest block in percent of the time there is, and how
// many blocks were late. null: the firmware does not know the question (before 0.12.1).
export async function dspLoad(port) {
  const reply = await ask(port, [...OURS, VERSIONS, 2, EOX], b => starts(b, [...OURS, VERSIONS_REPLY]), 2);
  if (!reply) return null;
  const all = String.fromCharCode(...reply.slice(5, -1)).split('\0').slice(0, reply[4]).map(t => /^(\d+) (\d+) (\d+)$/.exec(t.trim())).filter(Boolean);
  return all.length ? all.map(([, mean, longest, late]) => ({mean: +mean, longest: +longest, late: +late})) : null;
}

export async function readSlot(port, bank, slot) {
  const reply = await ask(port, [...HEAD, REQUEST, 0, bank, slot, EOX], isDump);
  if (!reply) throw new Error('The M stopped answering.');
  return parse(reply);
}
export async function readBank(port, bank, progress = () => {}, stop = () => false) {
  if (!(bank >= 1 && bank <= BANKS)) throw new Error('Choose a bank from 1 to 16.');
  const sounds = [];
  for (let slot = 0; slot < SLOTS; slot++) {
    if (stop()) throw new Error('Stopped. Nothing was changed.');
    sounds.push(await readSlot(port, bank, slot));
    progress((slot + 1) / SLOTS);
  }
  return sounds;
}

// Up to 0.6.0 the effects had other numbers: the M would store another effect than the one shown, without a word. Before 0.12.0 it
// takes no sound with a modulated symmetry. The version that it needs for these sounds, or ''.
export function tooOld(id, sounds = []) {
  const v = /^(\d+)\.(\d+)\.(\d+)-dp/.exec(id?.version ?? '');
  const least = sounds.some(symmetric) ? 12 : 7;
  return v && +v[1] === 0 && +v[2] < least ? `0.${least}.0` : '';
}

// Stores one sound and reads it back. The M limits a value that is out of range: then it comes back the same each time,
// with the name that was sent.
export async function writeSlot(port, firmware, sound, bank, slot) {
  const out = converted(sound, firmware).sound;
  let last = null;
  for (let n = 0; n < TRIES; n++) {
    port.send(toSlot(out, bank, slot));
    const back = await readSlot(port, bank, slot);
    if (same(back, out) || (last && same(back, last) && nameOf(back) === nameOf(out))) return back;
    last = back;
  }
  throw new Error(`The M did not keep sound ${slot + 1}. The sounds before it are stored.`);
}
export const audition = (port, firmware, sound) => port.send(toEdit(converted(sound, firmware).sound));
