// Waldorf M sounds: .syx files, the lengths of a sound message, and conversion between the firmwares.
// Message layout from PROTOCOL.md of the Tallent Edition (MIT, Brandon Tallent) and of its De-Pattern fork.
export const HEAD = [0xf0, 0x3e, 0x30, 0x00], EOX = 0xf7, DUMP = 0x72;
const STORED = 1, PART = 0x10, NAME_AT = 6, NAME_LEN = 25, BANK_AT = 32, SLOT_AT = 33, BIAS = 8192;
const PLAIN = 512, FX_AT = PLAIN - 1, TALLENT_FX = 21, CURVED_FX = 23, DP_FX = 32, DP_MORE = 36;     // 23: Tallent Edition 1.4.0 with its two curves; 36: from 0.12.0 on, if the symmetry of an LFO is modulated
const DETUNE = 192, DETUNES = 4;       // parameters of 1.11 where Tallent 1.4.0 has its modulation of Detune
export const SLOTS = 128, BANKS = 16;
const LENGTHS = {[PLAIN]: 0, [PLAIN + 2 * TALLENT_FX]: TALLENT_FX, [PLAIN + 2 * CURVED_FX]: CURVED_FX, [PLAIN + 2 * DP_FX]: DP_FX, [PLAIN + 2 * DP_MORE]: DP_MORE};
export const FIRMWARE = {stock: 'Waldorf 1.11', tallent: 'Tallent Edition', dp: 'Depattern fw'};
const TYPES = {tallent: ['', 'Spiral', 'Crystal', 'Hall', 'Room'], dp: ['', 'Trap', 'Grains', 'Hall', 'VocKeys', 'Water', 'VocKeys', 'Water']};    // 4 and 5: a Vocoder and a Water of up to 0.6.0
const HALL = 3, CARTER = 1, GRAINS = 2, FOURTH = 4, SHIFT = 4, DAMPING = 5, SHIFT_MOD = 15, DAMPING_MOD = 17, CENTRE = 64;

export const isDump = b => HEAD.every((x, i) => b[i] === x) && b[4] === DUMP && b.length in LENGTHS && b[b.length - 1] === EOX;

// As the M sends it: the last four only if one of them is not 0.
export const trimmed = fx => fx.length === DP_MORE && fx.slice(DP_FX).every(v => v === 0) ? fx.slice(0, DP_FX) : fx;

// A sound: base has the bytes of 1.11's message up to its F7, fx the parameters behind it (or null), kind whose they are.
export function parse(b) {
  if (!isDump(b)) return null;
  const count = LENGTHS[b.length];
  return {base: Array.from(b.slice(0, FX_AT)), kind: count >= DP_FX ? 'dp' : count ? 'tallent' : 'stock',
    fx: count ? trimmed(Array.from({length: count}, (_, i) => (b[FX_AT + 2 * i] | b[FX_AT + 1 + 2 * i] << 7) - BIAS)) : null};
}

export function nameOf(s) {
  const end = s.base.indexOf(0, NAME_AT);
  return String.fromCharCode(...s.base.slice(NAME_AT, end < 0 || end > NAME_AT + NAME_LEN ? NAME_AT + NAME_LEN : end)).trimEnd();
}
export function renamed(s, name) {
  const base = s.base.slice(), text = name.replace(/[^\x20-\x7e]/g, '').slice(0, NAME_LEN);
  for (let i = 0; i <= NAME_LEN; i++) base[NAME_AT + i] = i < text.length ? text.charCodeAt(i) : 0;
  return {...s, base};
}

export const effectOf = s => s.fx ? TYPES[s.kind][s.fx[0]] ?? '' : '';
// Its warps that only Depattern fw from 0.9.0 plays; another firmware plays the plain wave.
const newWarps = s => [190, 191].map(i => (s.base[36 + 2 * i] | s.base[37 + 2 * i] << 7) - BIAS).filter(mode => mode >= 18 && mode <= 20).map(mode => `the warp ${['Mask', 'PD', 'Cloud'][mode - 18]}`);
export const shaped = s => !!s.fx && s.fx.slice(TALLENT_FX, 28).some(v => v !== 0);
export const detuned = s => s.kind === 'dp' ? s.fx[29] !== 0 || s.fx[31] !== 0 : tallentDetune(s).some(v => v !== 0);

export const symmetric = s => s.kind === 'dp' && s.fx.length === DP_MORE;

// What Tallent 1.4.0 has more, as ours: the same sums as in effect_slot.cpp of the firmware.
const curve = c => Math.max(-64, Math.trunc(c > 0 ? c / 4 : c * 3 / 4));
export const emptied = s => { const base = s.base.slice(); for (let i = DETUNE; i < DETUNE + DETUNES; i++) { base[36 + 2 * i] = 0; base[37 + 2 * i] = BIAS >> 7; } return {...s, base}; };       // of its detune, which is behind the effect then
function tallentDetune(s) {                // [source, amount] of each oscillator
  const p = Array.from({length: DETUNES}, (_, i) => (s.base[36 + 2 * (DETUNE + i)] | s.base[37 + 2 * (DETUNE + i)] << 7) - BIAS), out = [0, 0, 0, 0];
  for (let i = 0; i < DETUNES; i += 2) {
    const size = Math.abs(p[i + 1]); let root = 0;
    if (p[i] <= 0 || p[i] > 38 || size > 64) continue;
    while (root < 63 && root * root < size * 64) root++;
    out[i] = p[i]; out[i + 1] = p[i + 1] < 0 ? -root : root;
  }
  return out;
}
function added(s) {
  const [attack, decay] = s.fx?.length === CURVED_FX ? s.fx.slice(TALLENT_FX) : [0, 0], both = Math.trunc((decay - attack) / 4);
  return [0, curve(-attack), curve(decay), curve(-attack), curve(decay), both, both, ...tallentDetune(s)];
}

// A sound of up to 0.6.0 as 0.7.0 takes it: effect_from_before() of the firmware.
function newer(sound) {
  const s = emptied(sound), fx = s.fx?.slice();
  if (fx?.[0] === 4) { fx[0] = 6; fx[1] = CENTRE; fx[DAMPING] = CENTRE; return {sound: {...s, fx}, lost: ['The Vocoder becomes VocKeys']}; }
  if (fx?.[0] === 5) { fx[0] = 7; fx[2] = CENTRE; fx[12] = 0; return {sound: {...s, fx}, lost: ['the bubbles of Water']}; }
  return {sound: s, lost: []};
}

// The sound as another firmware takes it, and what it loses on the way.
export function converted(s, to) {
  const lost = to === 'dp' ? [] : [...new Set(newWarps(s))];
  if (to === 'stock') {
    if (effectOf(s)) lost.push(effectOf(s));
    if (shaped(s)) lost.push('envelope curves');
    if (detuned(s)) lost.push('detune modulation');
    if (symmetric(s)) lost.push('symmetry modulation');
    return {sound: {base: s.base, kind: 'stock', fx: null}, lost};
  }
  if (s.kind === to) return to === 'dp' ? newer(s) : {sound: s, lost};
  if (!s.fx) return {sound: to === 'dp' && detuned(s) ? {...s, kind: to, fx: [0, 80, 90, CENTRE, ...Array(TALLENT_FX - 4).fill(0), ...added(s)], base: emptied(s).base} : to === 'dp' ? emptied(s) : s, lost};
  const fx = s.fx.slice(0, TALLENT_FX), type = fx[0];
  if (to === 'dp') {                        // as effect_from_tallent() of the firmware does it
    if (type === HALL) return {sound: {...s, kind: to, fx: [...fx, ...added(s)], base: emptied(s).base}, lost};
    if (type) lost.push(`${TYPES.tallent[type]} becomes ${TYPES.dp[type === FOURTH ? HALL : type]}`);
    if (type === FOURTH) fx[0] = HALL;
    fx[type === GRAINS ? DAMPING : SHIFT] = 0;
    fx[type === GRAINS ? DAMPING_MOD : SHIFT_MOD] = 0;
    return {sound: {...s, kind: to, fx: [...fx, ...added(s)], base: emptied(s).base}, lost};
  }
  if (type === CARTER) { fx[SHIFT] = CENTRE; fx[SHIFT_MOD] = fx[SHIFT_MOD + 1] = 0; lost.push('Trap becomes Spiral'); }
  if (type === GRAINS) { fx[DAMPING] = 0; fx[DAMPING_MOD] = fx[DAMPING_MOD + 1] = 0; lost.push('Grains becomes Crystal'); }
  if (type >= FOURTH) { fx[0] = 0; lost.push(TYPES.dp[type]); }
  if (shaped(s)) lost.push('envelope curves');
  if (detuned(s)) lost.push('detune modulation');
  if (symmetric(s)) lost.push('symmetry modulation');
  return {sound: fx[0] ? {...s, kind: to, fx} : {base: s.base, kind: 'stock', fx: null}, lost};
}

function bytes(s) {
  const out = new Uint8Array(s.base.length + (s.fx ? 2 * s.fx.length : 0) + 1);
  out.set(s.base);
  s.fx?.forEach((v, i) => { out[FX_AT + 2 * i] = v + BIAS & 0x7f; out[FX_AT + 1 + 2 * i] = v + BIAS >> 7 & 0x7f; });
  out[out.length - 1] = EOX;
  return out;
}
// The message that stores a sound: bank 1 to 16, slot 0 to 127.
export function toSlot(s, bank, slot) { const b = bytes(s); b[5] = STORED; b[BANK_AT] = bank; b[SLOT_AT] = slot; return b; }
// The message that plays a sound in the first part and stores nothing.
export function toEdit(s) { const b = bytes(s); b[5] = PART; b[BANK_AT] = b[SLOT_AT] = 0; return b; }

// Name and values, without the bank, the slot and the firmware they were written for.
export function key(s) {
  const b = bytes(s); b[5] = b[BANK_AT] = b[SLOT_AT] = b[34] = 0;
  return `${s.kind === 'stock' ? '' : s.kind}:${String.fromCharCode(...b)}`;
}
export const same = (a, b) => key(a) === key(b);

// The sounds of a .syx file with their places in it. Other messages are counted, broken ones too.
export function readSyx(file) {
  const sounds = [];
  let other = 0;
  for (let at = 0; at < file.length;) {
    if (file[at] !== 0xf0) { at++; continue; }
    let end = at + 1;
    while (end < file.length && file[end] < 0x80) end++;
    const message = file.slice(at, end + 1), s = file[end] === EOX && parse(message);
    if (s) sounds.push({sound: s, bank: message[5] === STORED ? message[BANK_AT] : 0, slot: message[SLOT_AT]});
    else other++;
    at = file[end] === EOX ? end + 1 : end;
  }
  return {sounds, other};
}
// Sounds asked for one by one do not say their slot: they then go in order.
export function placed(list) {
  const slots = new Set(list.map(x => x.slot));
  return slots.size === list.length ? list : list.map((x, slot) => ({...x, slot}));
}
