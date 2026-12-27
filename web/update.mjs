// Installs the firmware of the host and the DSPs over USB MIDI. PROTOCOL.md has the messages. A port has send(bytes), receive(ms), which
// resolves to the next System Exclusive message or null, and now() in ms.
import {crc32, require} from './patcher.mjs';

const HEAD = [0xf0, 0x7d, 0x4d], EOX = 0xf7;
const BLOCK = 0x01, BEGIN = 0x10, REPLY = 0x11, CRC_QUERY = 0x12, CRC_REPLY = 0x13, INSTALL = 0x14;
const READY = 0, STORED = 1, VERIFIED = 2, OUT_OF_ORDER = 3, INSTALLING = 8;
const ERRORS = {5: 'The M could not write its flash. Nothing was installed.',
  6: 'The firmware arrived damaged. Nothing was installed. Try again.',
  10: 'This M has no room for an update over USB. Install from the SD card.'};
const BLOCK_BYTES = 256, LENGTH_DIGITS = 4, CRC_DIGITS = 5, BLOCK_DIGITS = 2;
const REPLY_MS = 1500, TRIES = 5, RESTART_MS = 40000, POLL_MS = 1000;
const DSP_WANTED = 0x1c, DSP_BEGIN = 0x1d, DSP_VERSIONS = 0x1e, DSP_VERSIONS_REPLY = 0x1f, NO_DSP = 12, WORD_DIGITS = 5;
const CRC_BYTES = 4;
const DSP_SILENCE_MS = 45000;             // the DSPs write for 3 to 13 s, and the M gives up after 30 s
const RETRY_MS = 200;
const START_MS = 15000;                   // the M takes this long to start at most, when a DSP is missing
const BUILD_TEXT = /\d+\.\d+\.\d+(?:-\w+)? [0-9a-f]{8}(?=\n)/;   // version and CRC of the code; not in 1.11
const AGAIN = 'The M has no sound until the DSP firmware is complete. Send it again.';
const NO_REPLY = 'The M does not answer. Check the ports. The first installation has to be from the SD card.';

const digits = (value, count) => Array.from({length: count}, (_, i) => Math.floor(value / 2 ** (7 * (count - 1 - i))) & 0x7f);
const number = bytes => bytes.reduce((sum, digit) => sum * 128 + digit, 0);
const message = (command, ...body) => Uint8Array.from([...HEAD, command, ...body, EOX]);

// Seven bytes in eight: their high bits, the first in bit 0, then the low seven bits of each.
function pack(bytes) {
  const out = [];
  for (let i = 0; i < bytes.length; i += 7) {
    const group = Array.from(bytes.subarray(i, i + 7));
    out.push(group.reduce((high, byte, j) => high | byte >> 7 << j, 0), ...group.map(byte => byte & 0x7f));
  }
  return out;
}

// The next message with one of the commands within `ms`, or null.
async function next(port, commands, ms) {
  for (const end = port.now() + ms; port.now() < end;) {
    const bytes = await port.receive(end - port.now());
    if (bytes && HEAD.every((byte, i) => bytes[i] === byte) && commands.includes(bytes[HEAD.length]))
      return {command: bytes[HEAD.length], args: Array.from(bytes.slice(HEAD.length + 1, -1))};
  }
  return null;
}

// The arguments of the next message `command` within `ms`, or null.
const answer = async (port, command, ms) => (await next(port, [command], ms))?.args ?? null;

// The answer to a message, which is sent again when none comes. An M that is busy, for example while it starts, answers late
// and then twice: `late` tells the second answer to an earlier message.
async function ask(port, bytes, tries = TRIES, late = () => false) {
  for (; tries > 0; tries--) {
    port.send(bytes);
    for (const end = port.now() + REPLY_MS; port.now() < end;) {
      const args = await answer(port, REPLY, end - port.now());
      if (!args) break;
      const reply = {block: number(args.slice(0, BLOCK_DIGITS)), status: args[BLOCK_DIGITS]};
      if (!late(reply)) return reply;
    }
  }
  return null;
}

// `show` takes a text, `progress` a number from 0 to 1.
export async function install(port, firmware, show, progress) {
  const image = padded(firmware, 0xff);
  const crc = crc32(image), blocks = image.length / BLOCK_BYTES, length = digits(image.length, LENGTH_DIGITS);
  const refuse = status => { throw new Error(ERRORS[status] ?? `The M refused the update (status ${status}).`); };

  show('Sending. Leave the M on.');
  const ready = await ask(port, message(BEGIN, ...length, ...digits(crc, CRC_DIGITS)), 2);
  require(ready, NO_REPLY);
  if (ready.status !== READY) refuse(ready.status);
  for (let index = 1, verified = false; !verified;) {
    const data = image.subarray((index - 1) * BLOCK_BYTES, index * BLOCK_BYTES);
    const reply = await ask(port, message(BLOCK, ...digits(index, BLOCK_DIGITS), ...pack(data)), TRIES,
      ({block, status}) => status === READY || (status === STORED && block < index));
    require(reply, 'The M stopped answering. Nothing was installed. Try again.');
    if (reply.status === OUT_OF_ORDER && reply.block >= 1 && reply.block <= blocks) {
      index = reply.block;
      continue;
    }
    if (reply.status !== STORED && reply.status !== VERIFIED) refuse(reply.status);
    if (reply.block !== index) continue;
    progress(index / blocks);
    verified = reply.status === VERIFIED;
    index++;
  }

  show('Installing. Leave the M on until it has restarted.');
  const started = await ask(port, message(INSTALL), 1, ({status}) => status === STORED || status === VERIFIED);
  if (started && started.status !== INSTALLING) refuse(started.status);
  for (const end = port.now() + RESTART_MS; port.now() < end;) {
    try {
      port.send(message(CRC_QUERY, ...length));
    } catch {
      // The USB port is away while the M restarts.
    }
    const running = await answer(port, CRC_REPLY, POLL_MS);
    if (!running) continue;
    require(number(running.slice(LENGTH_DIGITS)) === crc, 'The M runs another firmware than the one sent. Install from the SD card.');
    return;
  }
  throw new Error('The M has not answered since the installation. Switch it off and on, then look at the first line of its System page.');
}

// How many DSPs the M uses and the text each of the two has for its firmware, or null when no answer comes within `ms`.
// `started`: asks on until the DSPs have started too, which is later than the first answer of the M.
export async function dspVersions(port, ms, started = false) {
  let last = null;
  for (const end = port.now() + ms; port.now() < end;) {
    try {
      port.send(message(DSP_VERSIONS));
    } catch {
      // The USB port is away while the M restarts.
    }
    const reply = await answer(port, DSP_VERSIONS_REPLY, POLL_MS);
    if (reply) {
      const now = {count: reply[0], texts: String.fromCharCode(...reply.slice(1)).split('\0').slice(0, 2)};
      // The M answers while a text is still coming in: it is complete when two answers are the same. A DSP that starts
      // can print something that is no version.
      const same = last && now.texts.join() === last.texts.join();
      last = now;
      if (!started || (same && now.texts.slice(0, now.count).every(text => /^\d/.test(text)))) return now;
      await port.receive(RETRY_MS);
    }
  }
  return last;
}

// The CRC of each block of the image, as the DSPs keep it.
function crcTable(image) {
  const blocks = image.length / BLOCK_BYTES, table = new DataView(new ArrayBuffer(blocks * CRC_BYTES));
  for (let i = 0; i < blocks; i++)
    table.setUint32(i * CRC_BYTES, crc32(image.subarray(i * BLOCK_BYTES, (i + 1) * BLOCK_BYTES)), true);
  return new Uint8Array(table.buffer);
}

function padded(bytes, fill) {
  const blocks = new Uint8Array(Math.ceil(bytes.length / BLOCK_BYTES) * BLOCK_BYTES).fill(fill);
  blocks.set(bytes);
  return blocks;
}

// Hands over what the M asks for: blocks of the image, or of the table behind it. Resolves to the status it ends with.
async function sendDsp(port, image, show, progress) {
  const table = crcTable(image), tableBlocks = padded(table, 0), blocks = image.length / BLOCK_BYTES;
  const view = new DataView(image.buffer), words = [0, 4].flatMap(at => digits(view.getUint32(at, true), WORD_DIGITS));
  const block = index => index <= blocks ? image.subarray((index - 1) * BLOCK_BYTES, index * BLOCK_BYTES) :
    tableBlocks.subarray((index - blocks - 1) * BLOCK_BYTES, (index - blocks) * BLOCK_BYTES);
  port.send(message(DSP_BEGIN, ...digits(image.length, LENGTH_DIGITS), ...words, ...digits(crc32(table), CRC_DIGITS)));
  for (;;) {
    const wanted = await next(port, [DSP_WANTED, REPLY], DSP_SILENCE_MS);
    if (!wanted) return null;
    const first = number(wanted.args.slice(0, BLOCK_DIGITS)), count = wanted.args[BLOCK_DIGITS];
    if (wanted.command === REPLY) return count;
    for (let index = first; index < first + count; index++)
      port.send(message(BLOCK, ...digits(index, BLOCK_DIGITS), ...pack(block(index))));
    if (count === 0) show('Writing to the DSPs. Leave the M on.');
    progress(count === 0 ? 1 : first > blocks ? 0 : first / blocks);
  }
}

export async function installDsp(port, firmware, show, progress) {
  const image = padded(firmware, 0xff);
  const before = await dspVersions(port, START_MS);
  require(before, 'This M cannot take DSP firmware over USB. Install the host firmware first.');
  show('Sending to the DSPs. Leave the M on.');
  progress(0);
  const status = await sendDsp(port, image, show, progress);
  require(status !== null, 'The M stopped answering. ' + AGAIN);
  require(status !== NO_DSP, 'A DSP does not answer. ' + AGAIN);
  require(status === VERIFIED, 'The DSPs did not take the firmware. ' + AGAIN);
  show('Restarting the M.');
  const after = await dspVersions(port, RESTART_MS, true);
  require(after, 'The M has not answered since the installation. Switch it off and on.');
  const [wanted = after.texts[0]] = new TextDecoder('latin1').decode(image).match(BUILD_TEXT) ?? [];
  require(wanted && after.count >= before.count && after.texts.slice(0, after.count).every(text => text === wanted),
    'A DSP does not run the new firmware. Send it again.');
}

// `images` has the firmware of the host, of the DSPs or both. The host comes first: it takes the other one.
export async function installAll(port, images, show, progress) {
  if (images.host) await install(port, images.host, show, progress);
  if (images.dsp) await installDsp(port, images.dsp, show, progress);
}
