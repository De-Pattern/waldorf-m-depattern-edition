// Zip files: what every system opens, with each file compressed when that makes it smaller. Up to 4 GB.
import {crc32} from './files.mjs';
const LOCAL = 0x04034b50, CENTRAL = 0x02014b50, ENDING = 0x06054b50, DEFLATED = 8, UTF8 = 0x800, LIMIT = 0xfffffff0;
const through = async (bytes, stream) => new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer());

export class ZipWriter {
  constructor(when = new Date()) {
    this.parts = []; this.list = []; this.size = 0;
    this.time = when.getHours() << 11 | when.getMinutes() << 5 | when.getSeconds() >> 1; this.date = when.getFullYear() - 1980 << 9 | when.getMonth() + 1 << 5 | when.getDate();
  }
  async add(name, bytes) {
    const packed = bytes.length ? await through(bytes, new CompressionStream('deflate-raw')) : bytes, smaller = packed.length < bytes.length, data = smaller ? packed : bytes;
    const path = new TextEncoder().encode(name), entry = {path, crc: crc32(bytes), packed: data.length, bytes: bytes.length, method: smaller ? DEFLATED : 0, at: this.size};
    if (this.size + data.length > LIMIT) throw new Error('This is more than a zip file holds (4 GB).');
    const h = new DataView(new ArrayBuffer(30)); h.setUint32(0, LOCAL, true); h.setUint16(4, 20, true); this.fields(h, 6, entry);
    this.parts.push(new Uint8Array(h.buffer), path, new Blob([data])); this.size += 30 + path.length + data.length; this.list.push(entry);
  }
  fields(v, at, e) { [[UTF8, 2], [e.method, 2], [this.time, 2], [this.date, 2], [e.crc, 4], [e.packed, 4], [e.bytes, 4], [e.path.length, 2], [0, 2]].forEach(([n, w]) => { w === 2 ? v.setUint16(at, n, true) : v.setUint32(at, n, true); at += w; }); }
  finish() {
    const start = this.size; let size = 0;
    for (const e of this.list) { const h = new DataView(new ArrayBuffer(46)); h.setUint32(0, CENTRAL, true); h.setUint16(4, 20, true); h.setUint16(6, 20, true); this.fields(h, 8, e); h.setUint32(42, e.at, true); this.parts.push(new Uint8Array(h.buffer), e.path); size += 46 + e.path.length; }
    const h = new DataView(new ArrayBuffer(22)); h.setUint32(0, ENDING, true); h.setUint16(8, this.list.length, true); h.setUint16(10, this.list.length, true); h.setUint32(12, size, true); h.setUint32(16, start, true);
    return new Blob([...this.parts, new Uint8Array(h.buffer)], {type: 'application/zip'});
  }
}

// The files of a zip: a map of path to {bytes, read()}. Reads from the Blob only what is asked for.
export async function openZip(blob) {
  const tail = new Uint8Array(await blob.slice(Math.max(0, blob.size - 65557)).arrayBuffer()), t = new DataView(tail.buffer), files = new Map();
  let at = tail.length - 22; while (at >= 0 && t.getUint32(at, true) !== ENDING) at--;
  if (at < 0) throw new Error('This is not a complete zip file.');
  const count = t.getUint16(at + 10, true), size = t.getUint32(at + 12, true), from = t.getUint32(at + 16, true);
  const c = new Uint8Array(await blob.slice(from, from + size).arrayBuffer()), v = new DataView(c.buffer);
  for (let i = 0, p = 0; i < count; i++) {
    if (p + 46 > c.length || v.getUint32(p, true) !== CENTRAL) throw new Error('This zip file is damaged.');
    const method = v.getUint16(p + 10, true), crc = v.getUint32(p + 16, true), packed = v.getUint32(p + 20, true), bytes = v.getUint32(p + 24, true), n = v.getUint16(p + 28, true), start = v.getUint32(p + 42, true);
    const path = new TextDecoder().decode(c.subarray(p + 46, p + 46 + n)).replaceAll('\\', '/');
    p += 46 + n + v.getUint16(p + 30, true) + v.getUint16(p + 32, true);
    if (path.endsWith('/')) continue;
    files.set(path, {bytes, async read() {
      const h = new DataView(await blob.slice(start, start + 30).arrayBuffer()), data = start + 30 + h.getUint16(26, true) + h.getUint16(28, true);
      if (method !== 0 && method !== DEFLATED) throw new Error(`${path} is packed in a way that this page cannot read.`);
      let out = new Uint8Array(await blob.slice(data, data + packed).arrayBuffer());
      if (method === DEFLATED) out = await through(out, new DecompressionStream('deflate-raw'));
      if (out.length !== bytes || crc32(out) !== crc) throw new Error(`${path} in this zip file is damaged.`);
      return out;
    }});
  }
  return files;
}
