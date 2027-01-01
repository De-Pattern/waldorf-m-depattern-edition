// Files of the M over USB (commands 15 to 1A of PROTOCOL.md), and its sound banks as they lie in a file.
import {SLOTS, HEAD, DUMP, emptied} from './core.mjs';
const OURS = [0xf0, 0x7d, 0x4d], EOX = 0xf7, BLOCK = 0x01, REPLY = 0x11, CRC_REPLY = 0x13, WRITE = 0x15, CRC_REQUEST = 0x18, READ = 0x19, DATA = 0x1a;
const READY = 0, STORED = 1, VERIFIED = 2, NO_FILE = 9, BYTES = 256, PACKED = 293, AHEAD = 8, REPLY_MS = 1500, TRIES = 5;
export const BANK_FILE = /(?:^|\/)sbank(\d{4})$/i;

const table = Uint32Array.from({length: 256}, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? n >>> 1 ^ 0xedb88320 : n >>> 1; return n >>> 0; });
export function crc32(bytes, crc = 0) { crc = ~crc; for (const b of bytes) crc = table[(crc ^ b) & 255] ^ crc >>> 8; return ~crc >>> 0; }
const digits = (v, n) => Array.from({length: n}, (_, i) => Math.floor(v / 2 ** (7 * (n - 1 - i))) & 127), number = b => b.reduce((s, d) => s * 128 + d, 0);
const letters = s => [...s].map(c => c.charCodeAt(0)), message = (...body) => Uint8Array.from([...OURS, ...body, EOX]);
function pack(bytes) { const out = []; for (let i = 0; i < bytes.length; i += 7) { const g = bytes.slice(i, i + 7); out.push(g.reduce((h, b, j) => h | b >> 7 << j, 0), ...Array.from(g, b => b & 127)); } return out; }
function unpack(b) { const out = new Uint8Array(BYTES); for (let i = 0, at = 0; at < BYTES; i += 8) for (let j = 0; j < 7 && at < BYTES; j++) out[at++] = b[i + 1 + j] | (b[i] >> j & 1) << 7; return out; }

// The next answer with one of the commands, or null.
async function next(port, commands, ms) {
  for (const end = port.now() + ms; port.now() < end;) {
    const b = await port.receive(end - port.now());
    if (b && OURS.every((x, i) => b[i] === x) && commands.includes(b[3])) return {command: b[3], args: Array.from(b.slice(4, -1))};
  }
  return null;
}
async function ask(port, bytes, commands, right = () => true) {
  for (let n = 0; n < TRIES; n++) {
    port.send(bytes);
    for (const end = port.now() + REPLY_MS; port.now() < end;) { const a = await next(port, commands, end - port.now()); if (a && right(a)) return a; }
  }
  throw new Error('The M stopped answering.');
}

// {bytes, crc} of a file, or null when the M has none of that name.
export async function lookFile(port, name) {
  const a = await ask(port, message(CRC_REQUEST, ...letters(name)), [CRC_REPLY, REPLY], x => x.command === CRC_REPLY || x.args[2] !== STORED);
  if (a.command === REPLY) { if (a.args[2] === NO_FILE) return null; throw new Error('This M cannot hand over files. It needs Depattern fw or a newer Tallent Edition.'); }
  return {bytes: number(a.args.slice(0, 4)), crc: number(a.args.slice(4, 9))};
}
export async function readFile(port, name, info, progress = () => {}, stop = () => false) {
  const out = new Uint8Array(info.bytes), blocks = Math.ceil(info.bytes / BYTES);
  for (let round = 0; round < TRIES; round++) {
    const missing = new Set(Array.from({length: blocks}, (_, i) => i + 1)), waiting = new Set(); let todo = [...missing], at = 0, quiet = 0;
    while (missing.size) {
      if (stop()) throw new Error('Stopped. No backup was made.');
      while (waiting.size < AHEAD && at < todo.length) { const i = todo[at++]; if (missing.has(i)) { waiting.add(i); port.send(message(READ, ...digits(i, 2), ...letters(name))); } }
      const a = await next(port, [DATA], REPLY_MS);
      if (!a) { if (++quiet > TRIES) throw new Error('The M stopped answering.'); waiting.clear(); todo = [...missing]; at = 0; continue; }
      const i = number(a.args.slice(0, 2));
      if (!missing.has(i) || a.args.length !== 2 + PACKED) continue;
      quiet = 0; missing.delete(i); waiting.delete(i); out.set(unpack(a.args.slice(2)).subarray(0, Math.min(BYTES, info.bytes - (i - 1) * BYTES)), (i - 1) * BYTES); progress(1 - missing.size / blocks);
    }
    if (crc32(out) === info.crc) return out;
    info = await lookFile(port, name);       // it changed meanwhile, or a block arrived damaged
    if (!info || info.bytes !== out.length) throw new Error(`The file ${name} changed while it was read. Try again.`);
  }
  throw new Error(`The file ${name} does not arrive right.`);
}
// Replaces a file. The M takes only whole blocks, and reads the file back before it says that it is right.
export async function writeFile(port, name, bytes, progress = () => {}) {
  if (!bytes.length || bytes.length % BYTES) throw new Error(`The file ${name} has a length that the M does not take.`);
  const blocks = bytes.length / BYTES, status = a => a.args[2], block = a => number(a.args.slice(0, 2));
  const begun = await ask(port, message(WRITE, ...digits(bytes.length, 4), ...digits(crc32(bytes), 5), ...letters(name)), [REPLY], a => block(a) === 0);
  if (status(begun) !== READY) throw new Error(`The M did not take the file ${name} (status ${status(begun)}).`);
  for (let i = 1; i <= blocks; i++) {
    const a = await ask(port, message(BLOCK, ...digits(i, 2), ...pack(bytes.subarray((i - 1) * BYTES, i * BYTES))), [REPLY], x => block(x) === i);
    if (status(a) !== (i === blocks ? VERIFIED : STORED)) throw new Error(`Writing ${name} failed (status ${status(a)}). Write it again.`);
    progress(i / blocks);
  }
}

// ---- what the M has
const two = n => String(n).padStart(2, '0');
export const M_FILES = [
  ...Array.from({length: 16}, (_, i) => ({name: `sbank${String(i).padStart(4, '0')}`, kind: 'bank'})), {name: 'multisbank', kind: 'multis'},
  ...Array.from({length: 64}, (_, i) => ({name: `wtslot${two(i)}`, kind: 'wavetable'})), ...Array.from({length: 64}, (_, i) => ({name: `trans${two(i)}`, kind: 'transition'})),
  {name: 'globalsset', kind: 'settings'}];
export const kindOf = name => M_FILES.find(f => f.name === name)?.kind ?? null;

// ---- a sound bank as a file: 128 records of 1024 bytes
const RECORD = 1024, PARAMS_AT = 64, PARAMS = 238, SENT = 237, FX_AT = PARAMS_AT + 2 * PARAMS, CURVES_AT = FX_AT + 28, REST_AT = FX_AT + 36, NAME = 25, VALID_AT = 26, FILL = 0x7f;
const START = 233, END = 234, SMOOTH = 237, BIAS = 8192;
function checked(view, at, count, from = FX_AT + 4) {        // as check_of() of the firmware
  let c = 5381;
  for (let i = 0; i < PARAMS; i++) c = (Math.imul(c, 33) ^ view.getUint16(at + PARAMS_AT + 2 * i, true)) >>> 0;
  for (let i = 0; i < count; i++) c = (Math.imul(c, 33) ^ view.getUint8(at + from + i)) >>> 0;
  return c;
}
export function readBankFile(bytes) {
  if (bytes.length !== SLOTS * RECORD) return null;
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
  return Array.from({length: SLOTS}, (_, slot) => {
    const at = slot * RECORD, param = i => view.getInt16(at + PARAMS_AT + 2 * i, true);
    if (view.getUint8(at + VALID_AT) !== 1) return null;
    const base = Array(511).fill(0); [...HEAD, DUMP, 1].forEach((b, i) => { base[i] = b; });
    for (let i = 0, over = false; i < NAME; i++) { const c = view.getUint8(at + i); over ||= c === 0; base[6 + i] = over ? 0 : c & 127; }
    base[33] = slot; base[35] = param(SMOOTH) & 1 | (param(START) >> 14 & 1) << 1 | (param(END) >> 14 & 1) << 2;
    for (let i = 0; i < SENT; i++) { const v = param(i) + (i === START || i === END ? 0 : BIAS); base[36 + 2 * i] = v & 127; base[37 + 2 * i] = v >> 7 & 127; }
    base[510] = FILL;
    const stored = view.getUint32(at + FX_AT, true), kind = stored === checked(view, at, 32) ? 'dp' : stored === checked(view, at, 21) ? 'tallent' : 'stock';
    const fx = kind === 'stock' ? null : Array.from({length: kind === 'dp' ? 32 : 21}, (_, i) => view.getInt8(at + FX_AT + 4 + i));
    // From 0.12.0 on four more, with a check of their own: rest_check_of() of the firmware.
    if (kind === 'dp' && view.getUint32(at + REST_AT + 4, true) === ~(view.getUint32(at + REST_AT, true) ^ stored) >>> 0 && view.getUint32(at + REST_AT, true)) fx.push(...[0, 1, 2, 3].map(i => view.getInt8(at + REST_AT + i)));
    // Tallent 1.4.0 has two curves behind it, with a check of their own.
    if (kind === 'tallent' && view.getUint32(at + CURVES_AT, true) === checked(view, at, 2, CURVES_AT + 4)) { const c = [0, 1].map(i => view.getInt8(at + CURVES_AT + 4 + i)); if (c[0] || c[1]) fx.push(...c); }
    const used = fx && (fx[0] !== 0 || fx.slice(21).some(v => v !== 0));
    const sound = {base, kind: used ? kind : 'stock', fx: used ? fx : null};
    return kind === 'dp' ? emptied(sound) : sound;
  });
}
