// The repeater list of the radio's "repeaters nearby" page (All Mode v2.1 and later): read from the user's
// own CSV, written to a place of its own in the radio's flash. The layout is the firmware's rptList.h.
'use strict';

const RPT = {
  START: 0xD56000, SIZE: 0x10000, FIRST: 64, RECORD: 40, MAX: 1636,
  MODES: ['FM', 'DMR', 'P25', 'YSF', 'NXDN', 'M17', 'D-STAR'],
};

// The columns taken, by the names other programs use too (the OpenGD77 and CHIRP exports, RepeaterBook, Turkish)
const RPT_COLUMNS = {
  name: ['callsign', 'call', 'repeater', 'cagriadi', 'cagriisareti', 'role', 'roleadi', 'channelname', 'name', 'ad', 'isim'],
  place: ['city', 'nearestcity', 'location', 'landmark', 'town', 'sehir', 'il', 'yer', 'ilce'],
  rx: ['rx', 'rxfrequency', 'rxfreq', 'rxmhz', 'output', 'outputfreq', 'outputfrequency', 'downlink', 'frequency', 'freq', 'cikis', 'rolecikis', 'dinleme', 'frekans'],
  tx: ['tx', 'txfrequency', 'txfreq', 'txmhz', 'input', 'inputfreq', 'inputfrequency', 'uplink', 'giris', 'gonderme'],
  offset: ['offset', 'shift', 'offsetmhz', 'kayma', 'sift'],
  duplex: ['duplex'],
  txTone: ['txtone', 'uplinktone', 'tone', 'ctcss', 'pl', 'rtonefreq', 'ton', 'gondermetonu'],
  rxTone: ['rxtone', 'downlinktone', 'tsq', 'ctonefreq', 'dinlemetonu'],
  mode: ['mode', 'modes', 'channeltype', 'type', 'mod', 'tur'],
  cc: ['colourcode', 'colorcode', 'cc', 'dmrcolorcode', 'dmrcolourcode', 'renkkodu'],
  nac: ['nac', 'p25nac'],
  ran: ['ran', 'nxdnran'],
  module: ['module', 'dstarmodule', 'modul'],
  lat: ['latitude', 'lat', 'enlem'],
  lon: ['longitude', 'long', 'lon', 'lng', 'boylam'],
  locator: ['locator', 'grid', 'gridsquare', 'qthlocator', 'qth', 'lokator'],
  width: ['bandwidthkhz', 'bandwidth', 'bantgenisligi'],
};

function rptKey(text) {
  return cleanName(String(text), 60).toLowerCase().replace(/[^a-z0-9]/g, '');
}

function rptNumber(text) {
  const s = String(text ?? '').trim().replace(/\s|MHz|kHz|Hz/gi, '');
  if (s === '') return null;
  const n = Number(s.includes('.') ? s.replace(/,/g, '') : s.replace(',', '.'));
  return Number.isFinite(n) ? n : NaN;
}

// "439.0125" MHz, "439012.5" kHz or "439012500" Hz -> in 10 Hz steps
function rptFrequency(text) {
  const n = rptNumber(text);
  if (n === null || Number.isNaN(n)) return n;
  return Math.round((n < 3000) ? n * 1e5 : ((n < 3e6) ? n * 100 : n / 10));
}

// "-7.6" MHz, "-7600" kHz or "-7600000" Hz
function rptOffset(text) {
  const n = rptNumber(text);
  if (n === null || Number.isNaN(n)) return n;
  const size = Math.abs(n);
  return Math.round((size < 100) ? n * 1e5 : ((size < 1e5) ? n * 100 : n / 10));
}

function rptInBand(f) {
  return (f >= 13600000 && f <= 17400000) || (f >= 40000000 && f <= 48000000);
}

// "88.5", "D023N", "023" -> as the radio has it in memory: tenths of Hz, or 0x8000 | the code
function rptTone(text) {
  let s = String(text ?? '').trim().replace(/\s*hz$/i, '');
  if (s === '' || /^(none|yok|off|csq|-|0|0\.0)$/i.test(s)) return 0xFFFF;
  if (/^\d{2,3}$/.test(s) && !CTCSS_TONES.includes(Number(s) * 10)) s = 'D' + s;
  s = s.replace(/^(\d{2,3}[.,]\d)0+$/, '$1');
  const v = textToTone(s);
  if (v === null) return null;
  if (v === 0xFFFF || (v & 0xC000)) return v;
  return bcdDigits([v >> 8, v & 0xFF]);
}

const RPT_MODE_WORDS = [
  [/^(fm|nfm|wfm|analog|analogue|analogo|fmn)$/, 0], [/^(dmr|digital|mototrbo|trbo)$/, 1], [/^(p25|p25phase1|apco25)$/, 2],
  [/^(ysf|c4fm|fusion|systemfusion)$/, 3], [/^nxdn$/, 4], [/^m17$/, 5], [/^(dstar|dst|dv)$/, 6],
];

// "FM DMR", "Analogue / D-Star": one repeater can have several
function rptModes(text) {
  const s = String(text ?? '').toLowerCase().replace(/d[\s_-]star/g, 'dstar').replace(/system\s+fusion/g, 'fusion').replace(/p-?25/g, 'p25');
  if (s.trim() === '') return [0];
  const found = [];
  for (const word of s.split(/[\s,;/+|&()]+/)) {
    const key = word.replace(/[^a-z0-9]/g, '');
    for (const [test, mode] of RPT_MODE_WORDS) if (test.test(key) && !found.includes(mode)) found.push(mode);
  }
  return found;
}

// "KN41ma", "KN41" -> the middle of the square
function rptLocator(text) {
  const m = String(text ?? '').trim().toUpperCase().match(/^([A-R])([A-R])(\d)(\d)(?:([A-X])([A-X])(?:(\d)(\d))?)?$/);
  if (!m) return null;
  const at = (c, base) => c.charCodeAt(0) - base;
  let lon = (at(m[1], 65) * 20) - 180 + (Number(m[3]) * 2), lat = (at(m[2], 65) * 10) - 90 + Number(m[4]);
  if (!m[5]) return { lat: lat + 0.5, lon: lon + 1 };
  lon += at(m[5], 65) / 12; lat += at(m[6], 65) / 24;
  if (!m[7]) return { lat: lat + (1 / 48), lon: lon + (1 / 24) };
  return { lat: lat + (Number(m[8]) / 240) + (1 / 480), lon: lon + (Number(m[7]) / 120) + (1 / 240) };
}

function rptPlace(read) {
  const lat = rptNumber(read('lat')), lon = rptNumber(read('lon'));
  if (lat !== null && lon !== null && Math.abs(lat) <= 90 && Math.abs(lon) <= 180 && !(lat === 0 && lon === 0)) return { lat, lon };
  return rptLocator(read('locator'));
}

function rptName(call, place) {
  call = cleanName(call, 16).trim();
  place = cleanName(place, 40).trim();
  if (!call) return place.slice(0, 16).trim();
  return (place && rptKey(call) !== rptKey(place)) ? (call + ' ' + place).slice(0, 16).trim() : call;
}

// { list, bad: [{ line, why }] }. A row that cannot be used is left out and told, not guessed.
function parseRepeaters(text) {
  const [headers = [], ...rows] = csvParse(text);
  const keys = headers.map(rptKey), at = {};
  for (const [field, names] of Object.entries(RPT_COLUMNS)) {
    at[field] = names.map((name) => keys.indexOf(name.toLowerCase())).find((i) => i >= 0) ?? -1;
  }
  if (at.rx < 0) throw toldError(t('rptNoColumn', { column: 'RX' }));
  if (at.tx < 0 && at.offset < 0) throw toldError(t('rptNoColumn', { column: 'TX / Offset' }));
  if ((at.lat < 0 || at.lon < 0) && at.locator < 0) throw toldError(t('rptNoColumn', { column: 'Latitude + Longitude / Locator' }));
  if (at.name < 0 && at.place < 0) throw toldError(t('rptNoColumn', { column: 'Callsign' }));
  const list = [], bad = [], seen = new Set();
  rows.forEach((row, index) => {
    const read = (field) => (at[field] >= 0 ? (row[at[field]] ?? '').trim() : '');
    const no = (why) => bad.push({ line: index + 2, why });
    const rx = rptFrequency(read('rx'));
    if (rx === null || Number.isNaN(rx)) return no('frequency');
    let tx = rptFrequency(read('tx'));
    if (tx === null) {
      let offset = rptOffset(read('offset'));
      if (Number.isNaN(offset)) return no('frequency');
      const duplex = read('duplex');
      if (duplex === '-' && offset > 0) offset = -offset;
      if (duplex === 'split' && offset !== null) tx = rptFrequency(read('offset'));
      else tx = rx + ((at.duplex >= 0 && duplex === '') ? 0 : (offset ?? 0));
    }
    if (Number.isNaN(tx)) return no('frequency');
    if (!rptInBand(rx) || !rptInBand(tx)) return no('band');
    const place = rptPlace(read);
    if (!place) return no('position');
    const name = rptName(read('name'), read('place'));
    if (!name) return no('name');
    const modes = rptModes(read('mode'));
    if (!modes.length) return no('mode');
    const txTone = rptTone(read('txTone')), rxTone = rptTone(read('rxTone'));
    if (txTone === null || rxTone === null) return no('tone');
    const width = rptNumber(read('width'));
    for (const mode of modes) {
      const r = { name, rx, tx, lat: place.lat, lon: place.lon, mode, txTone: 0xFFFF, rxTone: 0xFFFF, code: 0xFFFF, flags: 0 };
      if (mode === 0) {
        r.txTone = txTone;
        r.rxTone = rxTone;
        const narrow = /nfm|fmn/i.test(read('mode')) || (width > 0 && width < 20);
        if (narrow || width >= 20) r.flags = narrow ? 1 : 3;
      }
      const code = { 1: ['cc', 15, 10], 2: ['nac', 0xFFF, 16], 4: ['ran', 63, 10] }[mode];
      if (code && read(code[0]) !== '') {
        const v = parseInt(read(code[0]).replace(/^(CC|0x|\$)/i, ''), code[2]);
        if (!(v >= 0 && v <= code[1])) return no('code');
        r.code = v;
      }
      if (mode === 6) {
        const m = (read('module') || (read('name').trim().match(/\s([A-D])$/i) || [])[1] || '').toUpperCase();
        // Not given: B on 70 cm and C on 2 m, as nearly all of them are
        r.flags = ('ABCD'.indexOf(m) >= 0 && m.length === 1 ? 'ABCD'.indexOf(m) + 1 : (rx > 40000000 ? 2 : 3)) << 4;
      }
      const same = [r.name, rx, tx, mode].join('|');
      if (!seen.has(same)) list.push(r);
      seen.add(same);
    }
  });
  return { list, bad };
}

function rptDistance(a, b) { // only to choose the nearer one
  const rad = Math.PI / 180;
  const s = Math.sin((a.lat - b.lat) * rad / 2), q = Math.sin((a.lon - b.lon) * rad / 2);
  return (s * s) + (Math.cos(a.lat * rad) * Math.cos(b.lat * rad) * q * q);
}

// More than the radio has room for: the ones nearest to this place
function rptNearest(list, place) {
  return [...list].sort((a, b) => rptDistance(a, place) - rptDistance(b, place)).slice(0, RPT.MAX);
}

function rptSum(bytes) { // Adler-32
  let a = 1, b = 0;
  for (const v of bytes) { a = (a + v) % 65521; b = (b + a) % 65521; }
  return ((b * 65536) + a) >>> 0;
}

function encodeRepeaters(list, title = '') {
  if (list.length > RPT.MAX) throw toldError(t('rptTooMany', { n: list.length, max: RPT.MAX }));
  const bytes = new Uint8Array(RPT.FIRST + (list.length * RPT.RECORD)).fill(0xFF, 40, RPT.FIRST);
  const dv = new DataView(bytes.buffer);
  const text = (at, s) => { for (let i = 0; i < 16; i++) bytes[at + i] = (i < s.length) ? s.charCodeAt(i) & 0xFF : 0; };
  list.forEach((r, i) => {
    const at = RPT.FIRST + (i * RPT.RECORD);
    dv.setInt32(at, Math.round(r.lat * 1e5), true);
    dv.setInt32(at + 4, Math.round(r.lon * 1e5), true);
    dv.setUint32(at + 8, r.rx, true);
    dv.setUint32(at + 12, r.tx, true);
    dv.setUint16(at + 16, r.txTone, true);
    dv.setUint16(at + 18, r.rxTone, true);
    dv.setUint16(at + 20, r.code, true);
    bytes[at + 22] = r.mode;
    bytes[at + 23] = r.flags;
    text(at + 24, r.name);
  });
  bytes.set([0x52, 0x50, 0x4C, 0x31]); // "RPL1"
  dv.setUint16(4, list.length, true);
  dv.setUint16(6, RPT.RECORD, true);
  text(8, cleanName(title, 16));
  dv.setUint32(24, rptSum(bytes.subarray(RPT.FIRST)), true);
  dv.setUint32(28, rptSum(bytes.subarray(0, 28)), true);
  return bytes;
}

function decodeRepeaters(bytes) { // as the radio reads it: null, there is no list
  const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength), count = dv.getUint16(4, true);
  if (dv.getUint32(0, true) !== 0x314C5052 || dv.getUint16(6, true) !== RPT.RECORD || count > RPT.MAX ||
      dv.getUint32(28, true) !== rptSum(bytes.subarray(0, 28)) ||
      bytes.length < RPT.FIRST + (count * RPT.RECORD) ||
      dv.getUint32(24, true) !== rptSum(bytes.subarray(RPT.FIRST, RPT.FIRST + (count * RPT.RECORD)))) return null;
  return Array.from({ length: count }, (_, i) => {
    const at = RPT.FIRST + (i * RPT.RECORD);
    return { lat: dv.getInt32(at, true) / 1e5, lon: dv.getInt32(at + 4, true) / 1e5, rx: dv.getUint32(at + 8, true), tx: dv.getUint32(at + 12, true),
      txTone: dv.getUint16(at + 16, true), rxTone: dv.getUint16(at + 18, true), code: dv.getUint16(at + 20, true), mode: bytes[at + 22], flags: bytes[at + 23],
      name: String.fromCharCode(...bytes.subarray(at + 24, at + 40)).replace(/\0.*$/, '') };
  });
}
