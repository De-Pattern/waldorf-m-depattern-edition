// An M for the tests: answers as PROTOCOL.md says. `length` rules: each firmware ignores the lengths it does not know.
import {HEAD, EOX, parse, converted, toSlot, isDump} from '../src/core.mjs';
export class FakeM {
  constructor(firmware, sounds, o = {}) { Object.assign(this, {firmware, banks: new Map(), first: sounds, out: [], drop: 0, multi: 0, ignored: 0, t: 0}, o); }
  bank(n) { if (!this.banks.has(n)) this.banks.set(n, this.first.map(s => structuredClone(s))); return this.banks.get(n); }
  receiveBytes(b) {
    if (this.drop > 0) { this.drop--; return []; }
    if (b[1] === 0x7d && this.files && [0x01, 0x15, 0x18, 0x19].includes(b[3])) return this.file(b[3], Array.from(b.slice(4, -1)));
    if (b[1] === 0x7d && b[3] === 0x1e && b[4] === 2 && this.load) return [Uint8Array.from([0xf0, 0x7d, 0x4d, 0x1f, 2, ...Buffer_('61 83 0'), 0, ...Buffer_('58 102 3'), 0, EOX])];
    if (b[1] === 0x7d) return this.firmware === 'stock' ? [] : [Uint8Array.from([0xf0, 0x7d, 0x4d, 0x1f, 1, ...Buffer_((this.firmware === 'dp' ? (this.version ?? '0.7.1') + '-dp' : '1.3.0') + ' 1a2b3c4d'), 0, 0, EOX])];
    if (b[4] === 0x60) return [Uint8Array.from([...HEAD, 0x61, this.multi, 0, 0, 0, this.firmware === 'stock' ? 0 : 8, 0, 0, EOX])];
    if (b[4] === 0x74) { const m = toSlot(this.bank(b[6])[b[7]], 0, 0); return [m]; }
    if (b[4] === 0x72) {
      const max = {stock: 512, tallent: 558, dp: /^0\.(\d|1[01])\./.test(this.version ?? '') ? 576 : 584}[this.firmware];
      if (!isDump(b) || b.length > max || (this.multi && b[5] !== 0x10)) { this.ignored++; return []; }
      const s = converted(parse(b), this.firmware).sound;
      if (b[5] === 0x10) this.edit = s; else this.bank(b[32])[b[33]] = s;
    }
    return [];
  }
  // The files of the M, name to bytes.
  file(command, a) {
    const num = d => d.reduce((s, x) => s * 128 + x, 0), dig = (v, n) => Array.from({length: n}, (_, i) => Math.floor(v / 2 ** (7 * (n - 1 - i))) & 127), text = d => String.fromCharCode(...d);
    const crc = d => { let c = ~0; for (const x of d) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? c >>> 1 ^ 0xedb88320 : c >>> 1; } return ~c >>> 0; };
    const send = (...x) => [Uint8Array.from([0xf0, 0x7d, 0x4d, ...x, EOX])], reply = (n, status) => send(0x11, ...dig(n, 2), status);
    if (command === 0x18) { const f = this.files.get(text(a)); return f ? send(0x13, ...dig(f.length, 4), ...dig(crc(f), 5)) : reply(0, 9); }
    if (command === 0x19) {
      const n = num(a.slice(0, 2)), f = this.files.get(text(a.slice(2))), d = new Uint8Array(256), out = []; d.set(f.slice((n - 1) * 256, n * 256));
      for (let i = 0; i < 256; i += 7) { const g = d.slice(i, i + 7); out.push(g.reduce((h, x, j) => h | x >> 7 << j, 0), ...Array.from(g, x => x & 127)); }
      return send(0x1a, ...dig(n, 2), ...out);
    }
    if (command === 0x15) { this.taking = {name: text(a.slice(9)), crc: num(a.slice(4, 9)), bytes: new Uint8Array(num(a.slice(0, 4)))}; return reply(0, 0); }
    const n = num(a.slice(0, 2)), t = this.taking; a = a.slice(2);
    for (let i = 0, at = (n - 1) * 256; i < a.length; i += 8) for (let j = 0; j < 7 && at < n * 256; j++) t.bytes[at++] = a[i + 1 + j] | (a[i] >> j & 1) << 7;
    if (n * 256 < t.bytes.length) return reply(n, 1);
    const right = crc(t.bytes) === t.crc; if (right) this.files.set(t.name, t.bytes); return reply(n, right ? 2 : 3);
  }
  port() { const m = this; return {send(b) { m.out.push(...m.receiveBytes(b)); }, async receive(ms) { if (!m.out.length) { m.t += ms; return null; } m.t++; return m.out.shift(); }, now: () => m.t}; }
}
const Buffer_ = s => [...s].map(c => c.charCodeAt(0));
