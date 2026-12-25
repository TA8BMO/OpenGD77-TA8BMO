// Codeplug model for the editor: channels, zones, contacts and TG lists, decoded from the
// 128 KB .g77 image and written back into a copy of it.
// Layouts from the firmware (include/functions/codeplug.h, source/functions/codeplug.c).
// Every item keeps its original bytes; only items the user changed are re-encoded, so an
// unedited codeplug comes back byte for byte, and fields the editor does not show survive.
'use strict';

const M = {
  CALLSIGN: 0x00E0, DMR_ID: 0x00E8,
  BOOT_TYPE: 0x7518, PASSWORD: 0x7519, BOOT_LINE_1: 0x7540, BOOT_LINE_2: 0x7550,
  VFO_A: 0x7590, VFO_B: 0x7590 + 56, APRS: 0x1588, APRS_SIZE: 64, APRS_MAX: 8, CUSTOM: 0x1EE60, CUSTOM_LEN: 0x1160,
  CH_SIZE: 56, CH_PER_BANK: 128, CH_BANKS: 8, CH_MAX: 1024,
  ZONE_INUSE: 0x8010, ZONE_LIST: 0x8030, ZONE_SIZE: 176, ZONE_MAX: 68, ZONE_CH_MAX: 80,
  CONTACTS: 0x87620 - 0x70000, CONTACT_SIZE: 24, CONTACT_MAX: 1024,
  TGL_LEN: 0x8D620 - 0x70000, TGL: 0x8D6A0 - 0x70000, TGL_SIZE: 80, TGL_MAX: 76, TGL_CONTACT_MAX: 32,
};

function chBankHeader(bank) {
  return (bank === 0) ? 0x3780 : (0x7B1B0 - 0x70000) + ((bank - 1) * ((M.CH_PER_BANK * M.CH_SIZE) + 16));
}
function chSlotAddr(number) { // number 1..1024
  const i = number - 1, bank = Math.floor(i / M.CH_PER_BANK);
  return chBankHeader(bank) + 16 + ((i % M.CH_PER_BANK) * M.CH_SIZE);
}

// ---- small codecs ----

function readName(b, at, len) {
  let s = '';
  for (let i = 0; i < len; i++) {
    const c = b[at + i];
    if (c === 0x00 || c === 0xFF) break;
    s += String.fromCharCode(c);
  }
  return s;
}
function writeName(b, at, len, s) {
  // Keep the slot's own padding byte (radios pad with 0x00, the official CPS with 0xFF; both read the same).
  const pad = (b[at + len - 1] === 0x00) ? 0x00 : 0xFF;
  for (let i = 0; i < len; i++) b[at + i] = (i < s.length) ? (s.charCodeAt(i) & 0xFF) : pad;
}
// An error whose text is already what the user should read
function toldError(text) { return Object.assign(new Error(text), { told: true }); }

// Names are stored as single bytes; keep to printable ASCII so the radio's font shows them. A letter that is not of that kind
// becomes the nearest one that is: ş s, Ł L, Ж Zh. Bytes 0x80..0xFF already in a codeplug (written by other programs) stay.
const PLAIN_LETTERS = { ç: 'c', ğ: 'g', ı: 'i', ö: 'o', ş: 's', ü: 'u', ł: 'l', ø: 'o', đ: 'd', ð: 'd', ß: 'ss', æ: 'ae', œ: 'oe',
  ...Object.fromEntries([...'абвгдеёжзийклмнопрстуфхцчшщъыьэюяіїєґ'].map((c, i) => [c, 'a b v g d e e zh z i y k l m n o p r s t u f h c ch sh sch  y  e yu ya i yi ye g'.split(' ')[i]])) };
function plainLetter(c) {
  const small = c.toLocaleLowerCase('tr'), p = PLAIN_LETTERS[small] ?? PLAIN_LETTERS[c.toLowerCase()];
  if (p !== undefined) return c === small ? p : p.charAt(0).toUpperCase() + p.slice(1);
  return c.normalize('NFD').replace(/[^\x20-\x7E]/g, '');
}
function cleanName(s, len) {
  return String(s).normalize('NFC').replace(/[^\x20-\x7E]/g, (c) => (/[çÇöÖüÜ]/.test(c) || c > '\xFF' ? plainLetter(c) : c >= '\x80' ? c : '')).slice(0, len);
}

// The names of channels, contacts, zones and TG lists can have national letters too, when the user asks for them. The radio has one
// page of letters for all the languages it writes in Latin letters, and in Russian the Cyrillic ones in their place.
const FONT_LETTERS = 'čĆćĄąĘęŁłŃŠńŚśŽŹźŻżıİŞşĞğŘšřĚěžŸŮů\xA2\xA3\xA4\xA5Ňň\xA8Ďď'; // from 0x80, as in the font (HX8353E_charset.h); its bold one has no Hungarian ő ű
const letterCodes = { english: new Map(), latin: new Map([...FONT_LETTERS].map((c, i) => [0x80 + i, c]).filter(([, c]) => c > '\xFF')), cyrillic: new Map([[0xA8, 'Ё'], [0xB8, 'ё'], ...Array.from({ length: 63 }, (_, i) => [0xC0 + i, String.fromCharCode(0x410 + i)])]) }; // no я: 0xFF ends a name
const letterBytes = Object.fromEntries(Object.entries(letterCodes).map(([page, map]) => [page, new Map([...map].map(([b, c]) => [c, b]))]));
let nameLetters = 'english';
const labelOf = (s, page = nameLetters) => s.replace(/[\x80-\xFF]/g, (c) => letterCodes[page].get(c.charCodeAt(0)) || c); // the bytes as letters
const labelBytes = (s, page = nameLetters) => s.replace(/[^\x20-\x7E]/g, (c) => (letterBytes[page].has(c) ? String.fromCharCode(letterBytes[page].get(c)) : c));
const readLabel = (b, at, len) => labelOf(readName(b, at, len));
const writeLabel = (b, at, len, s) => writeName(b, at, len, labelBytes(s));
function cleanLabel(s, len) {
  if (nameLetters === 'english') return cleanName(s, len);
  const codes = letterCodes[nameLetters], bytes = letterBytes[nameLetters];
  return String(s).normalize('NFC').replace(/[^\x20-\x7E]/g, (c) => {
    if (bytes.has(c)) return c;
    if (c === 'я' && nameLetters === 'cyrillic') return 'Я';
    return c >= '\x80' && c <= '\xFF' && !codes.has(c.charCodeAt(0)) && nameLetters === 'latin' ? c : plainLetter(c);
  }).slice(0, len);
}

function bcdDigits(bytes) { // big-endian BCD bytes -> number, null if not BCD
  let n = 0;
  for (const v of bytes) {
    const hi = v >> 4, lo = v & 15;
    if (hi > 9 || lo > 9) return null;
    n = (n * 100) + (hi * 10) + lo;
  }
  return n;
}
function toBcdBytes(n, count) { // number -> big-endian BCD bytes
  const out = new Array(count).fill(0);
  for (let i = count - 1; i >= 0; i--) {
    const lo = n % 10; n = Math.floor(n / 10);
    const hi = n % 10; n = Math.floor(n / 10);
    out[i] = (hi << 4) | lo;
  }
  return out;
}

// Frequencies: 32-bit little-endian BCD in 10 Hz units.
const VFO_BOOT_TYPE = 0x54410001; // firmware CODEPLUG_CUSTOM_DATA_TYPE_VFO_BOOT
function readFreq(b, at) {
  const v = bcdDigits([b[at + 3], b[at + 2], b[at + 1], b[at]]);
  return (v === null) ? null : v * 10; // Hz
}
function writeFreq(b, at, hz) {
  const bytes = toBcdBytes(Math.round(hz / 10), 4);
  b[at] = bytes[3]; b[at + 1] = bytes[2]; b[at + 2] = bytes[1]; b[at + 3] = bytes[0];
}

const CTCSS_TONES = [670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273,
  1318, 1365, 1413, 1462, 1514, 1567, 1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995,
  2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541];
const DCS_CODES = [0x023, 0x025, 0x026, 0x031, 0x032, 0x043, 0x047, 0x051, 0x054, 0x065, 0x071, 0x072, 0x073, 0x074,
  0x114, 0x115, 0x116, 0x125, 0x131, 0x132, 0x134, 0x143, 0x152, 0x155, 0x156, 0x162, 0x165, 0x172, 0x174,
  0x205, 0x223, 0x226, 0x243, 0x244, 0x245, 0x251, 0x261, 0x263, 0x265, 0x271,
  0x306, 0x311, 0x315, 0x325, 0x331, 0x343, 0x346, 0x351, 0x364, 0x365, 0x371,
  0x411, 0x412, 0x413, 0x423, 0x431, 0x432, 0x445, 0x464, 0x465, 0x466,
  0x503, 0x506, 0x516, 0x532, 0x546, 0x565,
  0x606, 0x612, 0x624, 0x627, 0x631, 0x632, 0x654, 0x662, 0x664,
  0x703, 0x712, 0x723, 0x731, 0x732, 0x734, 0x743, 0x754];

// CTCSS/DCS: 0xFFFF none; CTCSS = BCD of tenths of Hz; DCS = 0x8000 | octal digits as nibbles (+0x4000 inverted).
function toneToText(v) {
  if (v === 0xFFFF || v === 0) return '';
  if ((v & 0xC000) === 0) {
    const n = bcdDigits([v >> 8, v & 0xFF]);
    return (n === null) ? '?' : (n / 10).toFixed(1);
  }
  if ((v & 0x0FFF) === 0x345) v += 1; // the lists had D345 for D346 up to v2.1, and the radio could not send it (codeplug.c)
  return 'D' + (v & 0x0FFF).toString(16).padStart(3, '0') + ((v & 0x4000) ? 'I' : 'N');
}
function textToTone(s) {
  s = String(s || '').trim().toUpperCase();
  if (s === '' || s === 'NONE' || s === 'YOK' || s === 'OFF') return 0xFFFF;
  let m = s.match(/^(\d{2,3})(?:[.,](\d))?$/);
  if (m) {
    const tenths = (parseInt(m[1], 10) * 10) + (m[2] ? parseInt(m[2], 10) : 0);
    if (!CTCSS_TONES.includes(tenths)) return null;
    const b = toBcdBytes(tenths, 2);
    return (b[0] << 8) | b[1];
  }
  m = s.match(/^D?([0-7]{3})([NI])?$/);
  if (m) {
    let code = parseInt(m[1], 16);
    if (code === 0x345) code = 0x346;
    if (!DCS_CODES.includes(code)) return null;
    return 0x8000 | code | ((m[2] === 'I') ? 0x4000 : 0);
  }
  return null;
}

// Power: 0 = the radio's master setting, 1..10 = level index + 1.
const POWER_LABELS = {
  '10W': ['50 mW', '250 mW', '500 mW', '750 mW', '1 W', '2 W', '3 W', '5 W', '10 W', '+W-'],
  '5W': ['50 mW', '250 mW', '500 mW', '750 mW', '1 W', '2 W', '3 W', '4 W', '5 W', '+W-'],
  'DM1701': ['50 mW', '250 mW', '500 mW', '750 mW', '1 W', '2 W', '3 W', '4 W', '5 W', '+W-'],
};

// ---- decode / encode ----

// TA8BMO channel extension, mirrored by firmware codeplugChannelDigitalMode().
// The normal digital bit and slot size stay compatible with existing CPS files.
// An older radio sees an RX-only digital channel. Its DMR engine cannot TX on it.
const CHANNEL_MODES = ['analog', 'DMR', 'P25', 'YSF', 'NXDN', 'M17', 'D-STAR', 'ALL'];
const hasModeSettings = (mode) => mode >= 2 && mode <= 6;
// ALL (v2.1): the radio finds out the mode by itself. A DMR channel with a mark (firmware digModeIsAll()): its settings are
// DMR's, and any other firmware sees an ordinary DMR channel.
const CH_MODE_ALL = 7, CH_ALL_MARK = 0x7C;
const channelIsAll = (raw) => raw[24] !== 0 && (raw[42] & 0xFC) === CH_ALL_MARK;

function extendedChannelMode(raw) {
  const mode = (raw[42] >> 2) & 7;
  return raw[24] && (raw[42] & 0xE0) === 0xA0 && (raw[37] & 0x80) &&
    hasModeSettings(mode) ? mode : 0;
}

function channelModeSettings(raw, mode) {
  const value = raw[52] | (raw[53] << 8);
  const extra = raw[39] | (raw[40] << 8);
  const option = raw[41];
  switch (mode) {
    case 2: return { tg: value, nac: extra <= 0xFFF ? extra : 0xFFFF, trunk: option <= 2 ? option : 0 };
    case 3: return { dgid: value <= 99 ? value : 0 };
    case 4: return { tg: value, id: extra, ran: option <= 63 ? option : 0xFF,
      correction: (raw[37] & 0x3F) === 63 ? 0 : (raw[37] & 0x3F) - 31 };
    case 5: return { can: value & 15, target: option <= 4 ? option : 0 };
    case 6: return { reflector: Math.min(value, 999), reflectorType: (extra >> 8) & 3,
      reflectorModule: Math.min(extra & 31, 25), module: Math.min((extra >> 5) & 7, 4), target: option <= 4 ? option : 0 };
    default: return {};
  }
}

function encodeChannelMode(ch) {
  const raw = ch.raw;
  if (!hasModeSettings(ch.mode)) {
    if (extendedChannelMode(raw)) {
      raw[42] &= 3;
      for (const byte of [37, 39, 40, 41, 52, 53]) raw[byte] = 0;
    }
    if (ch.mode === CH_MODE_ALL) raw[42] = (raw[42] & 3) | CH_ALL_MARK;
    else if ((raw[42] & 0xFC) === CH_ALL_MARK) raw[42] &= 3;
    return;
  }
  const s = ch.modeSettings;
  let value = 0, extra = 0, option = 0, correction = 0;
  switch (ch.mode) {
    case 2: value = s.tg; extra = s.nac; option = s.trunk; break;
    case 3: value = s.dgid; break;
    case 4: value = s.tg; extra = s.id; option = s.ran; correction = s.correction + 31; break;
    case 5: value = s.can; option = s.target; break;
    case 6:
      value = s.reflector;
      extra = s.reflectorModule | (s.module << 5) | (s.reflectorType << 8);
      option = s.target;
      break;
  }
  raw[37] = 0x80 | (ch.rxOnly ? 0x40 : 0) | correction;
  raw[38] &= 0x7F; // The three following bytes no longer contain an optional DMR ID.
  raw[39] = extra & 0xFF;
  raw[40] = extra >> 8;
  raw[41] = option;
  raw[42] = (raw[42] & 3) | 0xA0 | (ch.mode << 2);
  raw[52] = value & 0xFF;
  raw[53] = value >> 8;
}

// The AES key of a DMR channel (v2.1, dmrAes.c dmrAesChannelSlot()): 0 none, else its place 1..4. The keys are only in the radio (aes.js).
const CH_AES_TAG = 0x58, CH_AES_MASK = 0xFC;
const channelAes = (raw) => (raw[24] && !extendedChannelMode(raw) && (raw[37] & CH_AES_MASK) === CH_AES_TAG ? (raw[37] & 3) + 1 : 0);

function encodeChannelAes(ch) {
  const raw = ch.raw, dmr = ch.mode === 1 || ch.mode === CH_MODE_ALL;
  if (dmr && ch.aes) raw[37] = CH_AES_TAG | (ch.aes - 1);
  else if ((raw[37] & CH_AES_MASK) === CH_AES_TAG) raw[37] = 0;
}

function decodeChannel(raw, number) {
  const dv = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  const extended = extendedChannelMode(raw);
  return {
    number,
    raw,
    name: readLabel(raw, 0, 16),
    rxHz: readFreq(raw, 16),
    txHz: readFreq(raw, 20),
    digital: raw[24] !== 0,
    mode: extended || (channelIsAll(raw) ? CH_MODE_ALL : raw[24] ? 1 : 0),
    modeSettings: channelModeSettings(raw, extended),
    aes: channelAes(raw),
    aprsConfigIndex: raw[45],
    power: raw[25],
    tot: raw[27],                       // x15 s, 0 = off
    rxTone: dv.getUint16(32, true),
    txTone: dv.getUint16(34, true),
    noBeep: !!(raw[38] & 0x40),
    noEco: !!(raw[38] & 0x20),
    tgList: raw[43],                    // 0 = none
    colorCode: raw[44],
    contact: dv.getUint16(46, true),    // 0 = none
    ts2: !!(raw[49] & 0x40),
    wide: !!(raw[51] & 0x02),
    rxOnly: extended ? !!(raw[37] & 0x40) : !!(raw[51] & 0x04),
    allSkip: !!(raw[51] & 0x10),
    zoneSkip: !!(raw[51] & 0x20),
    vox: !!(raw[51] & 0x40),
    sql: raw[55],                       // 0 = master, 1..21 = 0..100 %
    dirty: false,
  };
}

function encodeChannel(ch) {
  const raw = ch.raw;
  const dv = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  writeLabel(raw, 0, 16, ch.name);
  writeFreq(raw, 16, ch.rxHz);
  writeFreq(raw, 20, ch.txHz);
  encodeChannelMode(ch);
  encodeChannelAes(ch);
  raw[24] = ch.digital ? 1 : 0;
  raw[25] = ch.power;
  raw[27] = ch.tot;
  dv.setUint16(32, ch.rxTone, true);
  dv.setUint16(34, ch.txTone, true);
  raw[38] = (raw[38] & ~0x60) | (ch.noBeep ? 0x40 : 0) | (ch.noEco ? 0x20 : 0);
  raw[43] = ch.tgList;
  raw[44] = ch.colorCode;
  raw[45] = ch.aprsConfigIndex;
  dv.setUint16(46, ch.contact, true);
  raw[49] = (raw[49] & ~0x40) | (ch.ts2 ? 0x40 : 0);
  raw[51] = (raw[51] & ~0x76) | (ch.wide ? 0x02 : 0) | ((ch.rxOnly || hasModeSettings(ch.mode)) ? 0x04 : 0) | (ch.allSkip ? 0x10 : 0)
    | (ch.zoneSkip ? 0x20 : 0) | (ch.vox ? 0x40 : 0);
  raw[55] = ch.sql;
}

function newChannelRaw() {
  const raw = new Uint8Array(M.CH_SIZE); // zeros
  writeName(raw, 0, 16, '');
  raw[32] = 0xFF; raw[33] = 0xFF; raw[34] = 0xFF; raw[35] = 0xFF; // no tones
  raw[44] = 1;                                                    // colour code 1
  return raw;
}

function decodeContact(raw, number) {
  const r = raw[23];
  return {
    number,
    raw,
    name: readLabel(raw, 0, 16),
    id: bcdDigits([raw[16], raw[17], raw[18], raw[19]]),
    callType: raw[20],                                   // 0 group, 1 private, 2 all call
    tsOverride: (r & 0x01) ? 0 : (((r >> 1) & 1) + 1),    // 0 none, 1 TS1, 2 TS2
    dirty: false,
  };
}
function encodeContact(c) {
  const raw = c.raw;
  writeLabel(raw, 0, 16, c.name);
  raw.set(toBcdBytes(c.id, 4), 16);
  raw[20] = c.callType;
  raw[23] = (raw[23] & ~0x03) | ((c.tsOverride === 0) ? 0x01 : ((c.tsOverride === 2) ? 0x02 : 0x00));
}
function newContactRaw() {
  const raw = new Uint8Array(M.CONTACT_SIZE);
  raw[23] = 0x01; // no timeslot override
  return raw;
}

function decodeNumberList(raw, max) {
  const dv = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  const out = [];
  for (let i = 0; i < max; i++) {
    const n = dv.getUint16(16 + (i * 2), true);
    if (n === 0 || n === 0xFFFF) break;
    out.push(n);
  }
  return out;
}
function encodeNamedList(raw, name, list, max) {
  const dv = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  writeLabel(raw, 0, 16, name);
  for (let i = 0; i < max; i++) dv.setUint16(16 + (i * 2), (i < list.length) ? list[i] : 0, true);
}

// A slot counts as used only if its name starts with a printable character: radios and old
// CPS versions leave leftovers (0x00 or control bytes) in slots marked used. Such slots are
// not shown, and their bytes are kept as they are.
function hasName(b, at) { return b[at] >= 0x20 && b[at] !== 0xFF; }

// True when the zones are in the old layout (16 channels each). Zone 1 in use: the firmware's own test is enough.
// Zone 1 free: its bytes may be blank (0xFF), which looks like the old layout, so the zones that are in use decide.
function zonesAreOld(image) {
  if (image[0x806F] <= 4) return false;
  const used = [];
  for (let i = 0; i < 256; i++) if (image[M.ZONE_INUSE + (i >> 3)] & (1 << (i & 7))) used.push(i);
  if (!used.length) return false;
  if (used[0] === 0 && hasName(image, M.ZONE_LIST)) return true;
  const good = (size, channels, max) => used.filter((i) => {
    const at = M.ZONE_LIST + (i * size);
    if (i >= max || !hasName(image, at)) return false;
    for (let c = 0; c < channels; c++) {
      if ((image[at + 16 + (c * 2)] | (image[at + 17 + (c * 2)] << 8)) > 1024) return false;
    }
    return true;
  }).length;
  const old = good(48, 16, 250);
  return old > 0 && old >= good(M.ZONE_SIZE, M.ZONE_CH_MAX, M.ZONE_MAX);
}

function aprsFixed24ToDegrees(bytes) {
  const value = bytes[0] | (bytes[1] << 8) | ((bytes[2] & 0x7F) << 16);
  const degrees = (value >>> 15) & 0xFF;
  const fraction = (value & 0x7FFF) / 10000;
  return ((bytes[2] & 0x80) ? -1 : 1) * (degrees + fraction);
}
function degreesToAprsFixed24(value) {
  const sign = value < 0 ? 0x800000 : 0;
  const units = Math.round(Math.abs(value) * 10000);
  const encoded = sign | (Math.floor(units / 10000) << 15) | (units % 10000);
  return [encoded & 0xFF, (encoded >>> 8) & 0xFF, (encoded >>> 16) & 0xFF];
}
function decodeAprsProfile(raw, number) {
  const str = (at, length) => readName(raw, at, length);
  const path = (at) => {
    const name = str(at, 6), ssid = raw[at + 6];
    return name && ssid ? name + '-' + ssid : name;
  };
  // Offsets match the packed firmware codeplugAPRS_Config_t.
  const view = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  const modern = view.getUint16(62, true) === 0x4153;
  const txUnits = view.getUint32(55, true);
  const flags = raw[61];
  return { number, raw, name: str(0, 8), ssid: raw[8], latitude: aprsFixed24ToDegrees(raw.subarray(9, 12)),
    longitude: aprsFixed24ToDegrees(raw.subarray(12, 15)), path1: path(15), path2: path(22), iconTable: raw[29],
    iconIndex: raw[30], comment: str(31, 24), txHz: modern && txUnits !== 0xFFFFFFFF ? txUnits * 10 : 0,
    fixedPosition: !!(flags & 2), baud300: !!(flags & 1), ambiguity: flags >> (modern ? 5 : 4),
    dirty: false };
}
function encodeAprsProfile(profile) {
  const raw = profile.raw;
  writeName(raw, 0, 8, cleanName(profile.name, 8)); raw[8] = profile.ssid;
  raw.set(degreesToAprsFixed24(profile.latitude), 9); raw.set(degreesToAprsFixed24(profile.longitude), 12);
  const putPath = (text, at) => {
    const match = String(text || '').trim().match(/^([A-Za-z0-9]{1,6})(?:-(\d{1,2}))?$/);
    const name = match ? match[1].toUpperCase() : '';
    writeName(raw, at, 6, name); raw[at + 6] = match ? Number(match[2] || 0) : 0;
  };
  putPath(profile.path1, 15); putPath(profile.path2, 22);
  raw[29] = profile.iconTable; raw[30] = profile.iconIndex;
  writeName(raw, 31, 24, cleanName(profile.comment, 24));
  const view = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  const wasModern = view.getUint16(62, true) === 0x4153;
  const modern = wasModern || profile.txHz !== 0;
  if (modern) {
    view.setUint32(55, Math.round(profile.txHz / 10), true);
    if (!wasModern) raw.fill(0, 59, 61);
  }
  raw[61] = (raw[61] & (wasModern ? 0x1C : 0x0C))
    | (profile.fixedPosition ? 2 : 0) | (profile.baud300 ? 1 : 0)
    | (profile.ambiguity << (modern ? 5 : 4));
  view.setUint16(62, modern ? 0x4153 : 0x4152, true);
}

// ---- the settings of the v2.1 firmware (codeplug.js NEW_SETTINGS), as the editor has them ----
// [field, offset in the record, 'u8' | 'u16' | 'u32' | a number: that many bytes of text with a zero after it, the value of a radio
// where it was never set (the firmware's ...Defaults()), the largest value it takes, the smallest]

const NET_REMINDERS = 4, DIGI_CALLS = 8, KEY_SLOTS = 5, KEY_ACTIONS = 15, MIC_MODES = 5;
const range = (n, fn) => Array.from({ length: n }, (_, i) => fn(i)).flat();
const NEW_SETTINGS_FIELDS = {
  keys: range(KEY_SLOTS, (i) => [['act' + i, 4 + i, 'u8', [0, 0, 1, 3, 0][i], KEY_ACTIONS - 1]]),
  mic: range(MIC_MODES, (i) => [['gain' + i, 4 + i, 'u8', 0xFF, 15]]), // 0xFF: not set
  keep: [['temporary', 4, 'u8', 0, 1]],
  modes: [['p25Nac', 8, 'u16', 0xFFFF, 0xFFF]], // the VFO's; 0xFFFF: automatic
  auto: [['freq', 4, 'u32', 14480000, 60000000, 10000000], ['on', 8, 'u8', 0, 1], ['interval', 9, 'u8', 1, 7], ['freqBusy', 10, 'u8', 0, 2],
    ['chanBusy', 11, 'u8', 0, 1], ['maxWait', 12, 'u8', 2, 3], ['position', 13, 'u8', 1, 2], ['profile', 14, 'u8', 0, 8], ['power', 15, 'u8', 0, 9]],
  battery: [['warnAt', 4, 'u8', 30, 50], ['stretch', 5, 'u8', 1, 1], ['screenUp', 6, 'u8', 0, 8]],
  net: range(NET_REMINDERS, (i) => [['on' + i, 4 + i * 8, 'u8', 0, 1], ['day' + i, 5 + i * 8, 'u8', 0, 7], ['hour' + i, 6 + i * 8, 'u8', 21, 23], ['minute' + i, 7 + i * 8, 'u8', 0, 59],
    ['channel' + i, 8 + i * 8, 'u16', 0, 1024], ['before' + i, 10 + i * 8, 'u8', 0, 3], ['go' + i, 11 + i * 8, 'u8', 1, 1]]),
  priority: [['channel', 4, 'u16', 0, 1024], ['every', 6, 'u8', 1, 4], ['inTalk', 7, 'u8', 0, 1], ['nearest', 8, 'u8', 0, 1], ['roam', 9, 'u8', 0, 1]],
  digi: [['freq', 4, 'u32', 14480000, 60000000, 10000000], ['power', 8, 'u8', 4, 9], ['ssid', 9, 'u8', 1, 15], ['path', 10, 'u8', 0, 1], ['distance', 11, 'u8', 0, 5],
    ['noPosition', 12, 'u8', 1, 1], ['listMode', 13, 'u8', 0, 2], ['beacon', 14, 'u8', 3, 4], ['position', 15, 'u8', 1, 2], ['symbol', 16, 'u8', 0, 7],
    ['beaconWide', 17, 'u8', 0, 1], ['perHour', 18, 'u8', 1, 3], ...range(DIGI_CALLS, (i) => [['call' + i, 20 + i * 10, 10, '']]), ['comment', 100, 33, 'OpenGD77 digi']],
};

function newSettingOk(key, [name, , kind, , max, min = 0], v) {
  if (typeof kind === 'number') {
    return typeof v === 'string' && v.length < kind && (name.startsWith('call') ? /^[!-`{-~]*$/ : /^[ -~]*$/).test(v);
  }
  if (!Number.isInteger(v)) return false;
  if ((key === 'mic' && v === 0xFF) || (key === 'modes' && v === 0xFFFF)) return true;
  if (name === 'warnAt') return [0, 20, 30, 40, 50].includes(v);
  return v >= min && v <= max;
}

// { field: value }, with "stored": the image has the record. One value the radio would not take: it uses the defaults, so they are shown
function readNewSettings(image, key) {
  const rec = newSettingsRecord(image, key), fields = NEW_SETTINGS_FIELDS[key], out = { stored: !!rec };
  if (rec) {
    const dv = new DataView(rec.buffer, rec.byteOffset, rec.length);
    for (const [name, at, kind] of fields) {
      if (typeof kind === 'number') {
        const end = rec.subarray(at, at + kind).indexOf(0);
        out[name] = String.fromCharCode(...rec.subarray(at, end < 0 ? at + kind : at + end));
      } else out[name] = kind === 'u8' ? rec[at] : kind === 'u16' ? dv.getUint16(at, true) : dv.getUint32(at, true);
    }
    if (fields.every((f) => newSettingOk(key, f, out[f[0]]))) return out;
    out.stored = false;
  }
  for (const f of fields) out[f[0]] = f[3];
  return out;
}

function writeNewSettings(image, key, values) {
  const stored = values.stored && newSettingsRecord(image, key); // what is not edited here stays (the DMR filters, the battery's rate)
  const rec = stored || new Uint8Array(NEW_SETTINGS[key].length);
  if (!stored && key === 'mic') rec.fill(0xFF, 4, 4 + MIC_MODES);
  if (!stored && key === 'modes') rec[10] = 0xFF; // NXDN RAN: automatic. The D-STAR part has no mark of its own then: the radio's defaults
  const dv = new DataView(rec.buffer, rec.byteOffset, rec.length);
  for (const f of NEW_SETTINGS_FIELDS[key]) {
    const [name, at, kind] = f, v = values[name];
    if (!newSettingOk(key, f, v)) throw new Error(key + '.' + name + ' = ' + v);
    if (typeof kind === 'number') { rec.fill(0, at, at + kind); for (let i = 0; i < v.length; i++) rec[at + i] = v.charCodeAt(i); }
    else if (kind === 'u8') rec[at] = v;
    else if (kind === 'u16') dv.setUint16(at, v, true);
    else dv.setUint32(at, v, true);
  }
  writeNewSettingsRecord(image, key, rec);
}

class Codeplug {
  constructor(image) {
    if (image.length !== CODEPLUG_SIZE) throw new Error('size');
    this.base = new Uint8Array(image); // never changed: unedited bytes come from here
    this.callsign = readName(image, M.CALLSIGN, 8);
    this.dmrId = bcdDigits(Array.from(image.subarray(M.DMR_ID, M.DMR_ID + 4)));
    this.generalDirty = false;
    this.settingsDirty = false;
    this.customDirty = false;
    this.customData = new Map();
    this.readCustomData(image);
    const pinNibbles = [];
    for (let i = 0; i < 6; i++) {
      const byte = image[M.PASSWORD + 3 + (i >> 1)];
      const nibble = (i & 1) ? byte & 15 : byte >> 4;
      if (nibble > 9) break;
      pinNibbles.push(String(nibble));
    }
    this.radio = {
      bootType: image[M.BOOT_TYPE] === 1 ? 1 : 0,
      passwordEnabled: !!(image[M.PASSWORD] & 1),
      password: pinNibbles.join(''),
      bootLine1: readLabel(image, M.BOOT_LINE_1, 16),
      bootLine2: readLabel(image, M.BOOT_LINE_2, 16),
      vfo: [M.VFO_A, M.VFO_B].map(at => ({rxHz: readFreq(image, at + 16), txHz: readFreq(image, at + 20)})),
    };
    this.vfoBoot = this.readVfoBoot();
    this.dstarRpt = readDstarRpt(image); // null: not in this codeplug, the radio keeps its own
    this.extra = Object.fromEntries(Object.keys(NEW_SETTINGS_FIELDS).map((key) => [key, readNewSettings(image, key)])); // v2.1
    this.extraDirty = new Set();
    this.aprsProfiles = new Map();
    this.aprsRemoved = new Set();
    this.aprsDirty = false;
    this.vfoAprs = [M.VFO_A, M.VFO_B].map(at => image[at + 45]);
    this.vfoLinks = [M.VFO_A, M.VFO_B].map(at => ({ tgList: image[at + 43], contact: image[at + 46] | (image[at + 47] << 8) }));
    this.vfoLinksDirty = false;
    for (let i = 1; i <= M.APRS_MAX; i++) {
      const at = M.APRS + (i - 1) * M.APRS_SIZE;
      const raw = image.slice(at, at + M.APRS_SIZE);
      const magic = raw[62] | (raw[63] << 8);
      if (raw[0] === 0xFF || (magic !== 0x4152 && magic !== 0x4153)) break;
      this.aprsProfiles.set(i, decodeAprsProfile(raw, i));
    }
    this.removed = { channels: new Set(), contacts: new Set(), zones: new Set(), tgLists: new Set() };

    this.channels = new Map();
    for (let bank = 0; bank < M.CH_BANKS; bank++) {
      const head = chBankHeader(bank);
      for (let i = 0; i < M.CH_PER_BANK; i++) {
        if (!(image[head + (i >> 3)] & (1 << (i & 7)))) continue;
        const number = (bank * M.CH_PER_BANK) + i + 1;
        const at = chSlotAddr(number);
        this.channels.set(number, decodeChannel(image.slice(at, at + M.CH_SIZE), number));
      }
    }
    this.contacts = new Map();
    for (let i = 0; i < M.CONTACT_MAX; i++) {
      const at = M.CONTACTS + (i * M.CONTACT_SIZE);
      if (!hasName(image, at)) continue;
      this.contacts.set(i + 1, decodeContact(image.slice(at, at + M.CONTACT_SIZE), i + 1));
    }
    // Same test as the firmware (codeplugInitChannelsPerZone): with 80 channels per zone, 0x806F is the high
    // byte of a channel number (0..4); with the old 16-channel layout it is the 0xFF end of zone 2's name.
    // With no zone in use there is nothing to misread, and zones added here use the 80-channel layout.
    const oldZones = zonesAreOld(image);
    const zoneSize = oldZones ? 48 : M.ZONE_SIZE, zoneChannels = oldZones ? 16 : M.ZONE_CH_MAX;
    this.zones = new Map();
    let zonesPastEnd = false;
    for (let i = 0; i < (oldZones ? 250 : M.ZONE_MAX); i++) {
      if (!(image[M.ZONE_INUSE + (i >> 3)] & (1 << (i & 7)))) continue;
      const at = M.ZONE_LIST + (i * zoneSize);
      if (!hasName(image, at)) continue;
      if (i >= M.ZONE_MAX) { zonesPastEnd = true; continue; }
      const raw = image.slice(at, at + zoneSize);
      this.zones.set(i + 1, { number: i + 1, raw, name: readLabel(raw, 0, 16), channels: decodeNumberList(raw, zoneChannels), dirty: false });
    }
    // The old layout is turned into the 80-channel one here, in memory, and can then be edited and written like any
    // other. Only a codeplug with a zone past number 68, which has no place in the new layout, stays read-only.
    this.legacyZones = oldZones && zonesPastEnd;
    this.zonesConverted = oldZones && !zonesPastEnd;
    if (this.zonesConverted) {
      for (const z of this.zones.values()) { z.raw = new Uint8Array(M.ZONE_SIZE); z.dirty = true; }
    }
    this.tgLists = new Map();
    for (let i = 0; i < M.TGL_MAX; i++) {
      if (!image[M.TGL_LEN + i]) continue;
      const at = M.TGL + (i * M.TGL_SIZE);
      if (!hasName(image, at)) continue;
      const raw = image.slice(at, at + M.TGL_SIZE);
      this.tgLists.set(i + 1, { number: i + 1, raw, name: readLabel(raw, 0, 16), contacts: decodeNumberList(raw, M.TGL_CONTACT_MAX), dirty: false });
    }
  }

  readCustomData(image) {
    const base = M.CUSTOM;
    if (String.fromCharCode(...image.subarray(base, base + 8)) !== 'OpenGD77') return;
    let at = base + 12;
    const end = base + M.CUSTOM_LEN;
    while (at + 8 <= end) {
      const type = new DataView(image.buffer, image.byteOffset + at, 8).getUint32(0, true);
      const length = new DataView(image.buffer, image.byteOffset + at, 8).getUint32(4, true);
      if (type === 0xFFFFFFFF || length === 0 || length === 0xFFFFFFFF) break;
      if (length > end - at - 8) break;
      this.customData.set(type, image.slice(at + 8, at + 8 + length));
      at += 8 + length;
    }
  }
  setCustomData(type, data) {
    this.customData.set(type, new Uint8Array(data));
    this.customDirty = true;
  }
  // True when a block of this type and length still fits, counting the one it would replace.
  customDataFits(type, length) {
    const used = [...this.customData.entries()].filter(([t]) => t !== type).reduce((n, [, d]) => n + 8 + d.length, 12);
    return used + 8 + length <= M.CUSTOM_LEN;
  }
  // How each VFO starts (firmware settings.c): last frequency, or a fixed one. 20-byte block,
  // version 1, flags bit 0 = A fixed, bit 1 = B fixed, then A RX, A TX, B RX, B TX in 10 Hz units.
  readVfoBoot() {
    const out = this.radio.vfo.map(v => ({ fixed: false, rxHz: v.rxHz, txHz: v.txHz }));
    const rec = this.customData.get(VFO_BOOT_TYPE);
    if (rec && rec.length === 20 && rec[0] === 1) {
      const dv = new DataView(rec.buffer, rec.byteOffset, 20);
      for (let i = 0; i < 2; i++) {
        if (rec[1] & (1 << i)) out[i] = { fixed: true, rxHz: dv.getUint32(4 + i * 8, true) * 10, txHz: dv.getUint32(8 + i * 8, true) * 10 };
      }
    }
    return out;
  }
  setVfoBoot(list) {
    this.vfoBoot = list.map(v => ({ ...v }));
    if (!list.some(v => v.fixed) && !this.customData.has(VFO_BOOT_TYPE)) return; // nothing to keep: add no block
    const rec = new Uint8Array(20), dv = new DataView(rec.buffer);
    rec[0] = 1;
    list.forEach((v, i) => {
      if (v.fixed) rec[1] |= 1 << i;
      dv.setUint32(4 + i * 8, Math.round(v.rxHz / 10), true);
      dv.setUint32(8 + i * 8, Math.round(v.txHz / 10), true);
    });
    this.setCustomData(VFO_BOOT_TYPE, rec);
  }
  newAprsProfile() {
    const number = this.aprsProfiles.size + 1;
    if (number > M.APRS_MAX) return null;
    const raw = new Uint8Array(M.APRS_SIZE);
    raw.set([0x52, 0x41], 62);
    return Object.assign(decodeAprsProfile(raw, number), {
      name: 'APRS' + number, ssid: 7, path1: 'WIDE1-1', path2: 'WIDE2-1', iconIndex: '['.charCodeAt(0) - 33,
    });
  }
  saveAprsProfile(profile) {
    profile.dirty = true;
    this.aprsProfiles.set(profile.number, profile);
    this.aprsRemoved.delete(profile.number);
    this.aprsDirty = true;
  }
  deleteAprsProfile(number) {
    this.aprsProfiles.delete(number);
    for (let index = number + 1; index <= this.aprsProfiles.size + 1; index++) {
      const profile = this.aprsProfiles.get(index);
      this.aprsProfiles.delete(index);
      profile.number = index - 1;
      this.aprsProfiles.set(profile.number, profile);
    }
    this.aprsRemoved.add(this.aprsProfiles.size + 1);
    const renumber = index => index === number ? 0 : index > number && index <= M.APRS_MAX ? index - 1 : index;
    for (const ch of this.channels.values()) {
      ch.aprsConfigIndex = renumber(ch.aprsConfigIndex);
      ch.raw[45] = ch.aprsConfigIndex;
    }
    this.vfoAprs = this.vfoAprs.map(renumber);
    this.aprsDirty = true;
  }
  writeCustomData(image) {
    const base = M.CUSTOM;
    if (String.fromCharCode(...image.subarray(base, base + 8)) !== 'OpenGD77') {
      image.set(new TextEncoder().encode('OpenGD77'), base);
      image.fill(0xFF, base + 8, base + 12);
    }
    let blocks = [...this.customData.entries()];
    const required = blocks.reduce((n, [, data]) => n + 8 + data.length, 12);
    if (required > M.CUSTOM_LEN) throw new Error('Startup media exceeds codeplug custom data space.');
    let at = base + 12;
    for (const [type, data] of blocks) {
      const header = new DataView(image.buffer, image.byteOffset + at, 8);
      header.setUint32(0, type, true);
      header.setUint32(4, data.length, true);
      image.set(data, at + 8);
      at += 8 + data.length;
    }
    if (at + 8 <= base + M.CUSTOM_LEN) {
      const header = new DataView(image.buffer, image.byteOffset + at, 8);
      header.setUint32(0, 0xFFFFFFFF, true);
      header.setUint32(4, 0xFFFFFFFF, true);
    }
  }
  get dirty() {
    if (this.generalDirty || this.settingsDirty || this.customDirty || this.aprsDirty || this.vfoLinksDirty || this.extraDirty.size) return true;
    for (const k of ['channels', 'contacts', 'zones', 'tgLists']) {
      if (this.removed[k].size) return true;
      for (const v of this[k].values()) if (v.dirty) return true;
    }
    return false;
  }

  freeNumber(map, max) {
    for (let n = 1; n <= max; n++) if (!map.has(n)) return n;
    return 0;
  }

  addChannel() {
    const n = this.freeNumber(this.channels, M.CH_MAX);
    if (!n) return null;
    const ch = decodeChannel(newChannelRaw(), n);
    Object.assign(ch, { name: 'CH ' + n, rxHz: 145500000, txHz: 145500000, wide: true, dirty: true });
    this.channels.set(n, ch); this.removed.channels.delete(n);
    return ch;
  }
  deleteChannel(n) {
    this.channels.delete(n); this.removed.channels.add(n);
    for (const z of this.zones.values()) {
      if (z.channels.includes(n)) { z.channels = z.channels.filter((x) => x !== n); z.dirty = true; }
    }
    this.repointChannel(n, 0);
  }
  // The names in memory written in other letters: the bytes stay the same
  changeLetters(from, to) {
    const turn = (o, key) => { o[key] = labelOf(labelBytes(o[key], from), to); };
    for (const kind of ['channels', 'contacts', 'zones', 'tgLists']) for (const item of this[kind].values()) turn(item, 'name');
    turn(this.radio, 'bootLine1'); turn(this.radio, 'bootLine2');
  }
  // The settings that name a channel by its number (v2.1): its new one, 0: there is none any more
  repointChannel(from, to) { this.repointChannels((n) => (n === from ? to : n)); }
  repointChannels(to) {
    const { priority, net } = this.extra;
    if (priority.channel && to(priority.channel) !== priority.channel) { priority.channel = to(priority.channel); this.extraDirty.add('priority'); }
    for (let i = 0; i < NET_REMINDERS; i++) {
      const n = net['channel' + i];
      if (!n || to(n) === n) continue;
      net['channel' + i] = to(n);
      if (!to(n)) net['on' + i] = 0;
      this.extraDirty.add('net');
    }
  }
  // The contact and the TG list of the two VFOs
  repointVfo(key, to) {
    for (const v of this.vfoLinks) if (v[key] && to(v[key]) !== v[key]) { v[key] = to(v[key]); this.vfoLinksDirty = true; }
  }
  // Channel edits repoint the selected channel, never rewrite a shared contact.
  ensureChannelContact(id, callType, preferredNumber) {
    if (!Number.isInteger(id) || id < 1 || id > 16777215 || ![0, 1, 2].includes(callType)) return null;
    const preferred = this.contacts.get(preferredNumber);
    if (preferred && preferred.id === id && preferred.callType === callType) return preferred;
    const existing = [...this.contacts.values()].find(c => c.id === id && c.callType === callType && c.tsOverride === 0);
    if (existing) return existing;
    const c = this.addContact();
    if (!c) return null;
    Object.assign(c, { name: (callType === 0 ? 'TG ' : callType === 1 ? 'PC ' : 'ALL ') + id, id, callType, tsOverride: 0 });
    return c;
  }
  addContact() {
    const n = this.freeNumber(this.contacts, M.CONTACT_MAX);
    if (!n) return null;
    const c = decodeContact(newContactRaw(), n);
    Object.assign(c, { name: 'TG ' + n, id: 1, dirty: true });
    this.contacts.set(n, c); this.removed.contacts.delete(n);
    return c;
  }
  deleteContact(n) {
    this.contacts.delete(n); this.removed.contacts.add(n);
    for (const t of this.tgLists.values()) {
      if (t.contacts.includes(n)) { t.contacts = t.contacts.filter((x) => x !== n); t.dirty = true; }
    }
    for (const ch of this.channels.values()) if (ch.contact === n) { ch.contact = 0; ch.dirty = true; }
    this.repointVfo('contact', (x) => (x === n ? 0 : x));
  }
  addZone() {
    const n = this.freeNumber(this.zones, M.ZONE_MAX);
    if (!n) return null;
    const z = { number: n, raw: new Uint8Array(M.ZONE_SIZE), name: 'Zone ' + n, channels: [], dirty: true };
    this.zones.set(n, z); this.removed.zones.delete(n);
    return z;
  }
  deleteZone(n) { this.zones.delete(n); this.removed.zones.add(n); }
  addTgList() {
    const n = this.freeNumber(this.tgLists, M.TGL_MAX);
    if (!n) return null;
    const t = { number: n, raw: new Uint8Array(M.TGL_SIZE), name: 'TGL ' + n, contacts: [], dirty: true };
    this.tgLists.set(n, t); this.removed.tgLists.delete(n);
    return t;
  }
  deleteTgList(n) {
    this.tgLists.delete(n); this.removed.tgLists.add(n);
    for (const ch of this.channels.values()) if (ch.tgList === n) { ch.tgList = 0; ch.dirty = true; }
    this.repointVfo('tgList', (x) => (x === n ? 0 : x));
  }

  // Build the .g77 image: the original bytes, with changed and removed items written over them.
  toImage() {
    const img = new Uint8Array(this.base);
    if (this.generalDirty) {
      writeName(img, M.CALLSIGN, 8, this.callsign);
      img.set(toBcdBytes(this.dmrId || 0, 4), M.DMR_ID);
    }
    if (this.settingsDirty) {
      img[M.BOOT_TYPE] = this.radio.bootType ? 1 : 0;
      img[M.PASSWORD] = (img[M.PASSWORD] & 0xFE) | (this.radio.passwordEnabled ? 1 : 0);
      img.fill(0xFF, M.PASSWORD + 3, M.PASSWORD + 6);
      for (let i = 0; i < this.radio.password.length; i++) {
        const at = M.PASSWORD + 3 + (i >> 1);
        const digit = Number(this.radio.password[i]);
        img[at] = (i & 1) ? ((img[at] & 0xF0) | digit) : ((img[at] & 0x0F) | (digit << 4));
      }
      writeLabel(img, M.BOOT_LINE_1, 16, cleanLabel(this.radio.bootLine1, 16));
      writeLabel(img, M.BOOT_LINE_2, 16, cleanLabel(this.radio.bootLine2, 16));
      [M.VFO_A, M.VFO_B].forEach((at, i) => {
        const vfo = this.radio.vfo[i];
        if (Number.isFinite(vfo.rxHz)) writeFreq(img, at + 16, vfo.rxHz);
        if (Number.isFinite(vfo.txHz)) writeFreq(img, at + 20, vfo.txHz);
      });
    }
    if (this.dstarRpt && this.settingsDirty) writeDstarRpt(img, this.dstarRpt);
    for (const key of this.extraDirty) writeNewSettings(img, key, this.extra[key]);
    if (this.customDirty) this.writeCustomData(img);
    if (this.aprsDirty) {
      for (const number of this.aprsRemoved) img.fill(0xFF, M.APRS + (number - 1) * M.APRS_SIZE, M.APRS + number * M.APRS_SIZE);
      for (const profile of this.aprsProfiles.values()) if (profile.dirty) encodeAprsProfile(profile);
      for (const profile of this.aprsProfiles.values()) img.set(profile.raw, M.APRS + (profile.number - 1) * M.APRS_SIZE);
      [M.VFO_A, M.VFO_B].forEach((at, index) => { img[at + 45] = this.vfoAprs[index]; });
    }
    if (this.vfoLinksDirty) [M.VFO_A, M.VFO_B].forEach((at, i) => { const v = this.vfoLinks[i]; img[at + 43] = v.tgList; img[at + 46] = v.contact & 0xFF; img[at + 47] = v.contact >> 8; });
    // Channels: slot bytes, then each bank's in-use bitmap
    for (const n of this.removed.channels) {
      const at = chSlotAddr(n);
      img.fill(0xFF, at, at + M.CH_SIZE);
    }
    for (const ch of this.channels.values()) {
      if (ch.dirty) encodeChannel(ch);
      img.set(ch.raw, chSlotAddr(ch.number));
    }
    for (let bank = 0; bank < M.CH_BANKS; bank++) {
      const head = chBankHeader(bank);
      for (let i = 0; i < M.CH_PER_BANK; i++) {
        const bit = 1 << (i & 7);
        if (this.channels.has((bank * M.CH_PER_BANK) + i + 1)) img[head + (i >> 3)] |= bit; else img[head + (i >> 3)] &= ~bit;
      }
    }
    // Contacts: an unused slot is all 0xFF
    for (const n of this.removed.contacts) {
      const at = M.CONTACTS + ((n - 1) * M.CONTACT_SIZE);
      img.fill(0xFF, at, at + M.CONTACT_SIZE);
    }
    for (const c of this.contacts.values()) {
      if (c.dirty) encodeContact(c);
      img.set(c.raw, M.CONTACTS + ((c.number - 1) * M.CONTACT_SIZE));
    }
    // Zones: slot bytes and the in-use bitmap (the old 16-channel layout is never rewritten)
    if (!this.legacyZones) {
    // A free slot: no name, and no channels (0). Never 0xFF in the channel numbers: the radio and this editor tell the
    // zone layout from one of them (0x806F, in zone 1), and 0xFF there means the old layout.
    const freeSlot = (n) => {
      const at = M.ZONE_LIST + ((n - 1) * M.ZONE_SIZE);
      img.fill(0xFF, at, at + 16);
      img.fill(0x00, at + 16, at + M.ZONE_SIZE);
    };
    if (this.zonesConverted) {
      img.fill(0x00, M.ZONE_INUSE, M.ZONE_INUSE + 32);
      for (let n = 1; n <= M.ZONE_MAX; n++) freeSlot(n);
    }
    for (const n of this.removed.zones) freeSlot(n);
    if (!this.zones.has(1) && img[0x806F] > 4) freeSlot(1);
    for (const z of this.zones.values()) {
      if (z.dirty) encodeNamedList(z.raw, z.name, z.channels, M.ZONE_CH_MAX);
      img.set(z.raw, M.ZONE_LIST + ((z.number - 1) * M.ZONE_SIZE));
    }
    // Only the bits of zones added or removed here change.
    for (const z of this.zones.values()) img[M.ZONE_INUSE + ((z.number - 1) >> 3)] |= 1 << ((z.number - 1) & 7);
    for (const n of this.removed.zones) img[M.ZONE_INUSE + ((n - 1) >> 3)] &= ~(1 << ((n - 1) & 7));
    }
    // TG lists: the length byte is the number of contacts + 1, 0 = unused
    for (const n of this.removed.tgLists) {
      const at = M.TGL + ((n - 1) * M.TGL_SIZE);
      img.fill(0x00, at, at + M.TGL_SIZE);
      img[M.TGL_LEN + n - 1] = 0;
    }
    for (const t of this.tgLists.values()) {
      if (t.dirty) {
        encodeNamedList(t.raw, t.name, t.contacts, M.TGL_CONTACT_MAX);
        img[M.TGL_LEN + t.number - 1] = t.contacts.length + 1;
      }
      img.set(t.raw, M.TGL + ((t.number - 1) * M.TGL_SIZE));
    }
    return img;
  }
}
