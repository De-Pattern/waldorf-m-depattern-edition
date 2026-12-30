// An M for the tests: answers as PROTOCOL.md says. `length` rules: each firmware ignores the lengths it does not know.
import {HEAD, EOX, parse, converted, toSlot, isDump} from '../src/core.mjs';
export class FakeM {
  constructor(firmware, sounds, o = {}) { Object.assign(this, {firmware, banks: new Map(), first: sounds, out: [], drop: 0, multi: 0, ignored: 0, t: 0}, o); }
  bank(n) { if (!this.banks.has(n)) this.banks.set(n, this.first.map(s => structuredClone(s))); return this.banks.get(n); }
  receiveBytes(b) {
    if (this.drop > 0) { this.drop--; return []; }
    if (b[1] === 0x7d) return this.firmware === 'stock' ? [] : [Uint8Array.from([0xf0, 0x7d, 0x4d, 0x1f, 1, ...Buffer_((this.firmware === 'dp' ? '0.3.0-dp' : '1.3.0') + ' 1a2b3c4d'), 0, 0, EOX])];
    if (b[4] === 0x60) return [Uint8Array.from([...HEAD, 0x61, this.multi, 0, 0, 0, this.firmware === 'stock' ? 0 : 8, 0, 0, EOX])];
    if (b[4] === 0x74) { const m = toSlot(this.bank(b[6])[b[7]], 0, 0); return [m]; }
    if (b[4] === 0x72) {
      const max = {stock: 512, tallent: 554, dp: 576}[this.firmware];
      if (!isDump(b) || b.length > max || (this.multi && b[5] !== 0x10)) { this.ignored++; return []; }
      const s = converted(parse(b), this.firmware).sound;
      if (b[5] === 0x10) this.edit = s; else this.bank(b[32])[b[33]] = s;
    }
    return [];
  }
  port() { const m = this; return {send(b) { m.out.push(...m.receiveBytes(b)); }, async receive(ms) { if (!m.out.length) { m.t += ms; return null; } m.t++; return m.out.shift(); }, now: () => m.t}; }
}
const Buffer_ = s => [...s].map(c => c.charCodeAt(0));
