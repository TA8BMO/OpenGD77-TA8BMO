// CSV export/import in the official OpenGD77 CPS layout: Channels.csv, Contacts.csv,
// TG_Lists.csv and Zones.csv, with the same column names and value spellings
// ("Analogue"/"Digital", "Master"/"P1".."P9"/"-W+", "Disabled"/"Open"/"Closed"/"n%", tones "88.5" / "D023N").
// Numbers are written with a leading tab, as the official CPS does, so spreadsheets keep them as text.
'use strict';

const CSV_POWER = ['Master', 'P1', 'P2', 'P3', 'P4', 'P5', 'P6', 'P7', 'P8', 'P9', '-W+'];
const CSV_TA = ['Off', 'APRS', 'Text', 'APRS+Text'];
const CHANNEL_COLUMNS = ['Channel Number', 'Channel Name', 'Channel Type', 'Rx Frequency', 'Tx Frequency', 'Bandwidth (kHz)',
  'Colour Code', 'Timeslot', 'Contact', 'TG List', 'DMR ID', 'TS1_TA_Tx', 'TS2_TA_Tx ID', 'RX Tone', 'TX Tone', 'Squelch',
  'Power', 'Rx Only', 'Zone Skip', 'All Skip', 'TOT', 'VOX', 'No Beep', 'No Eco', 'APRS', 'Latitude', 'Longitude', 'Use Location'];

function csvCell(s) {
  s = String(s);
  return /[",\r\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
}
function csvNum(s) { // numbers and number-like names get a leading tab, as in the official CPS
  s = String(s);
  return (s !== '' && !isNaN(Number(s))) ? '\t' + s : s;
}
function csvLines(rows) { return rows.map((r) => r.map(csvCell).join(',')).join('\r\n') + '\r\n'; }

function csvParse(text) {
  text = text.replace(/^﻿/, '');
  const firstLine = text.split(/\r?\n/, 1)[0];
  const sep = (firstLine.split(';').length > firstLine.split(',').length) ? ';' : ',';
  const rows = [];
  let row = [], cell = '', quoted = false;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (quoted) {
      if (c === '"') { if (text[i + 1] === '"') { cell += '"'; i++; } else quoted = false; } else cell += c;
    } else if (c === '"') quoted = true;
    else if (c === sep) { row.push(cell); cell = ''; }
    else if (c === '\n' || c === '\r') {
      if (c === '\r' && text[i + 1] === '\n') i++;
      row.push(cell); rows.push(row); row = []; cell = '';
    } else cell += c;
  }
  if (cell !== '' || row.length) { row.push(cell); rows.push(row); }
  // Only the leading tab the official CPS adds to numbers is removed: names may end in spaces.
  return rows.map((r) => r.map((v) => v.replace(/^\t+/, ''))).filter((r) => r.some((v) => v.trim() !== ''));
}

function freqText(hz) { return (hz === null) ? '' : (hz / 1e6).toFixed(5); }
function sqlText(v) {
  if (v === 0) return 'Disabled';
  if (v === 1) return 'Open';
  if (v > 20) return 'Closed';
  return ((v - 1) * 5) + '%';
}
function sqlParse(s) {
  if (s === 'Disabled' || s === '') return 0;
  if (s === 'Open') return 1;
  if (s === 'Closed') return 21;
  const m = s.match(/^(\d+)\s*%$/);
  return m ? Math.min(21, Math.floor(parseInt(m[1], 10) / 5) + 1) : null;
}
function latLonText(b2, b1, b0) {
  const v = (b2 << 16) | (b1 << 8) | b0;
  let n = ((v & 0x7FFFFF) >> 15) + ((v & 0x7FFF) / 10000);
  if (v & 0x800000) n = -n;
  return String(Number(n.toFixed(4)));
}
function aprsName(cp, index) {
  return cp.aprsProfiles.get(index)?.name || 'None';
}

function channelsCsv(cp) {
  const rows = [CHANNEL_COLUMNS];
  const contactName = (n) => (cp.contacts.has(n) ? cp.contacts.get(n).name : 'None');
  const tglName = (n) => (cp.tgLists.has(n) ? cp.tgLists.get(n).name : 'None');
  for (const ch of [...cp.channels.values()].sort((a, b) => a.number - b.number)) {
    if (ch.dirty) encodeChannel(ch);
    const r = ch.raw;
    const row = [String(ch.number), csvNum(ch.name), ch.digital ? 'Digital' : 'Analogue', '\t' + freqText(ch.rxHz), '\t' + freqText(ch.txHz)];
    if (ch.digital) {
      const optId = (r[41]) | (r[40] << 8) | (r[39] << 16);
      row.push('', String(ch.colorCode), ch.ts2 ? '2' : '1', csvNum(contactName(ch.contact)), csvNum(tglName(ch.tgList)),
        (optId > 0 && (r[38] & 0x80)) ? String(optId) : 'None', CSV_TA[r[48] & 3], CSV_TA[(r[48] >> 2) & 3], '', '', '');
    } else {
      row.push(ch.wide ? '25' : '12.5', '', '', '', '', '', '', '', toneToText(ch.rxTone) || 'None', toneToText(ch.txTone) || 'None', sqlText(ch.sql));
    }
    row.push(CSV_POWER[ch.power] || 'Master', (ch.rxOnly || hasModeSettings(ch.mode)) ? 'Yes' : 'No', ch.zoneSkip ? 'Yes' : 'No', ch.allSkip ? 'Yes' : 'No',
      String(ch.tot * 15), ch.vox ? 'On' : 'Off', ch.noBeep ? 'Yes' : 'No', ch.noEco ? 'Yes' : 'No', csvNum(aprsName(cp, ch.aprsConfigIndex)),
      latLonText(r[29], r[28], r[26]), latLonText(r[36], r[31], r[30]), (r[38] & 0x08) ? 'Yes' : 'No');
    rows.push(row);
  }
  return csvLines(rows);
}

function contactsCsv(cp) {
  const rows = [['Contact Name', 'ID', 'ID Type', 'TS Override']];
  for (const c of [...cp.contacts.values()].sort((a, b) => a.number - b.number)) {
    rows.push([csvNum(c.name), String(c.id), ['Group', 'Private', 'AllCall'][c.callType] || 'Group', c.tsOverride ? String(c.tsOverride) : 'Disabled']);
  }
  return csvLines(rows);
}

function tgListsCsv(cp) {
  const head = ['TG List Name'];
  for (let i = 1; i <= M.TGL_CONTACT_MAX; i++) head.push('Contact' + i);
  const rows = [head];
  for (const t of [...cp.tgLists.values()].sort((a, b) => a.number - b.number)) {
    const row = [csvNum(t.name)];
    for (let i = 0; i < M.TGL_CONTACT_MAX; i++) row.push((i < t.contacts.length && cp.contacts.has(t.contacts[i])) ? csvNum(cp.contacts.get(t.contacts[i]).name) : '');
    rows.push(row);
  }
  return csvLines(rows);
}

function zonesCsv(cp) {
  const head = ['Zone Name'];
  for (let i = 1; i <= M.ZONE_CH_MAX; i++) head.push('Channel' + i);
  const rows = [head];
  for (const z of [...cp.zones.values()].sort((a, b) => a.number - b.number)) {
    const row = [csvNum(z.name)];
    for (let i = 0; i < M.ZONE_CH_MAX; i++) row.push((i < z.channels.length && cp.channels.has(z.channels[i])) ? csvNum(cp.channels.get(z.channels[i]).name) : '');
    rows.push(row);
  }
  return csvLines(rows);
}

// ---- import: each file replaces its whole table. Problems are collected, not thrown. ----
// Columns are found by their header name, so a reordered file reads correctly. Every value is
// checked whole: "145.123xyz", a frequency in Hz or "1xyz" is a problem, never a partial number.
// The editor refuses the whole import while any problem remains (see editor importCsv).

const intStrict = (s) => (/^\s*\d+\s*$/.test(String(s ?? '')) ? parseInt(s, 10) : NaN);
function freqStrict(s) { // MHz with up to 5 decimals, 100-600 MHz; returns Hz or NaN
  const v = String(s ?? '').trim().replace(',', '.');
  if (!/^\d{2,3}(\.\d{1,5})?$/.test(v)) return NaN;
  const mhz = Number(v);
  return (mhz >= 100 && mhz <= 600) ? Math.round(mhz * 1e5) * 10 : NaN;
}
function yesNo(s) { return s === 'Yes' ? true : (s === 'No' ? false : null); }
function latLonParse(s, max) { // inverse of latLonText; max: 90 (latitude) or 180 (longitude) degrees; returns [b2, b1, b0] or null
  const v = String(s ?? '').trim();
  if (!/^-?\d{1,3}(\.\d{1,4})?$/.test(v)) return null;
  const n = Math.abs(Number(v)), whole = Math.floor(n), frac = Math.round((n - whole) * 10000);
  if (n > max) return null;
  const x = (v.startsWith('-') && (whole || frac) ? 0x800000 : 0) | (whole << 15) | frac;
  return [(x >> 16) & 0xFF, (x >> 8) & 0xFF, x & 0xFF];
}

// Header row -> column lookup. `known` are the columns this importer reads; others are reported as ignored.
function columns(header, required, known, fatal, file) {
  const at = new Map();
  for (const [i, h] of header.entries()) {
    const k = String(h).replace(/^\uFEFF/, '').trim();
    if (!k) continue;
    if (at.has(k)) { fatal.push([file, 'dupColumn', k]); return null; }
    at.set(k, i);
  }
  const missing = required.filter((c) => !at.has(c));
  if (missing.length) { fatal.push([file, 'missing', missing.join(', ')]); return null; }
  const ignored = [...at.keys()].filter((k) => !known(k));
  const get = (r, c) => (at.has(c) ? (r[at.get(c)] ?? '') : undefined);
  return { get, has: (c) => at.has(c), ignored, at };
}

// name -> number, or -1 when two entries share the name (ambiguous).
function byNameUnique(map) {
  const out = new Map();
  for (const v of map.values()) out.set(v.name, out.has(v.name) ? -1 : v.number);
  return out;
}
function lookup(map, name, problems, file, line, kind) {
  if (!name || name === 'None') return 0;
  const n = map.get(name);
  if (n === -1) { problems.push([file, line, 'ambiguous', name]); return 0; }
  if (!n) { problems.push([file, line, kind, name]); return 0; }
  return n;
}
function clearTable(cp, key) {
  const old = new Map(cp[key]);
  for (const n of old.keys()) { cp[key].delete(n); cp.removed[key].add(n); }
  return old;
}

const CONTACT_COLUMNS = ['Contact Name', 'ID', 'ID Type', 'TS Override'];
function importContactsCsv(cp, rows, problems, col) {
  const F = 'Contacts.csv';
  const old = clearTable(cp, 'contacts');
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    const name = col.get(r, 'Contact Name'), id = intStrict(col.get(r, 'ID'));
    const type = { Group: 0, Private: 1, AllCall: 2 }[col.get(r, 'ID Type')];
    const tso = col.has('TS Override') ? col.get(r, 'TS Override') : 'Disabled';
    if (!name || !(id >= 1 && id <= 16777215) || type === undefined || !['Disabled', '', '1', '2'].includes(tso)) {
      problems.push([F, line, 'value']); continue;
    }
    const c = cp.addContact();
    if (!c) { problems.push([F, line, 'full']); break; }
    c.name = cleanLabel(name, 16); c.id = id; c.callType = type;
    c.tsOverride = (tso === '1') ? 1 : ((tso === '2') ? 2 : 0);
  }
  // References follow a contact by its DMR ID and call type (a rename keeps them), else by a unique name.
  const byId = new Map();
  for (const c of cp.contacts.values()) { const k = c.id + '/' + c.callType; byId.set(k, byId.has(k) ? -1 : c.number); }
  const newByName = byNameUnique(cp.contacts);
  const map = (n) => {
    const o = old.get(n);
    if (!o) return 0;
    const a = byId.get(o.id + '/' + o.callType);
    if (a > 0) return a;
    const b = newByName.get(o.name);
    return b > 0 ? b : 0;
  };
  for (const t of cp.tgLists.values()) { t.contacts = t.contacts.map(map).filter((n) => n); t.dirty = true; }
  for (const ch of cp.channels.values()) { const n = map(ch.contact); if (n !== ch.contact) { ch.contact = n; ch.dirty = true; } }
}

function importTgListsCsv(cp, rows, problems, col) {
  const F = 'TG_Lists.csv';
  const old = clearTable(cp, 'tgLists');
  const contactByName = byNameUnique(cp.contacts);
  const slots = [...col.at.keys()].map((k) => /^Contact(\d+)$/.exec(k)).filter((m) => m && +m[1] >= 1 && +m[1] <= M.TGL_CONTACT_MAX)
    .sort((a, b) => a[1] - b[1]).map((m) => m[0]);
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    const name = col.get(r, 'TG List Name');
    if (!name) { problems.push([F, line, 'value']); continue; }
    const t = cp.addTgList();
    if (!t) { problems.push([F, line, 'full']); break; }
    t.name = cleanLabel(name, 16);
    for (const c of slots) {
      const n = lookup(contactByName, col.get(r, c), problems, F, line, 'contact');
      if (n) t.contacts.push(n);
    }
  }
  // A TG list is known only by its name: a renamed list loses its channels (counted in the confirmation).
  const newByName = byNameUnique(cp.tgLists);
  const map = (n) => { const o = old.get(n); const m = o ? newByName.get(o.name) : 0; return m > 0 ? m : 0; };
  for (const ch of cp.channels.values()) { const n = map(ch.tgList); if (n !== ch.tgList) { ch.tgList = n; ch.dirty = true; } }
}

// A channel's stored position: its "Use Location" bit or any coordinate byte (latitude 26, 28, 29; longitude 30, 31, 36).
function channelHasGps(raw) {
  return !!(raw[38] & 0x08) || [26, 28, 29, 30, 31, 36].some((i) => raw[i] !== 0);
}

// notes.gpsKept: numbers of the channels replaced by one of another name and other frequencies that keep the old
// channel's position, because the CSV has no location columns (GitHub issue #27). The editor asks what to do with them.
function importChannelsCsv(cp, rows, problems, col, notes = {}) {
  const hasLocation = col.has('Latitude') || col.has('Longitude') || col.has('Use Location');
  const F = 'Channels.csv';
  const old = clearTable(cp, 'channels');
  const contactByName = byNameUnique(cp.contacts);
  const tglByName = byNameUnique(cp.tgLists);
  const aprsByName = byNameUnique(cp.aprsProfiles);
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    const bad = (what) => problems.push([F, line, what || 'value']);
    const number = intStrict(col.get(r, 'Channel Number'));
    const name = col.get(r, 'Channel Name');
    const type = col.get(r, 'Channel Type');
    const rx = freqStrict(col.get(r, 'Rx Frequency')), tx = freqStrict(col.get(r, 'Tx Frequency'));
    const digital = (type === 'Digital');
    if (!(number >= 1 && number <= M.CH_MAX) || cp.channels.has(number) || !name || (!digital && type !== 'Analogue')) { bad(); continue; }
    if (!(rx > 0) || !(tx > 0)) { bad('freq'); continue; }
    const power = CSV_POWER.indexOf(col.get(r, 'Power'));
    const rxOnly = yesNo(col.get(r, 'Rx Only')), zoneSkip = yesNo(col.get(r, 'Zone Skip')), allSkip = yesNo(col.get(r, 'All Skip'));
    const tot = intStrict(col.get(r, 'TOT')), vox = col.get(r, 'VOX');
    const noBeep = col.has('No Beep') ? yesNo(col.get(r, 'No Beep')) : false, noEco = col.has('No Eco') ? yesNo(col.get(r, 'No Eco')) : false;
    if (power < 0 || rxOnly === null || zoneSkip === null || allSkip === null || !(tot >= 0 && tot <= 255 * 15) || (vox !== 'On' && vox !== 'Off')
      || noBeep === null || noEco === null) { bad(); continue; }

    // Keep fields not supplied by the CSV.
    const prev = old.get(number);
    const ch = decodeChannel(prev ? new Uint8Array(prev.raw) : newChannelRaw(), number);
    ch.name = cleanLabel(name, 16); ch.rxHz = rx; ch.txHz = tx;
    ch.digital = digital;
    // Official CPS CSV has no All Mode columns. The settings stay with the same channel number when its
    // name or its frequencies are unchanged; a channel that is really new never inherits them.
    const sameChannel = prev && (prev.name === ch.name || (prev.rxHz === rx && prev.txHz === tx));
    if (!sameChannel) ch.aprsConfigIndex = 0;
    if (!sameChannel && !hasLocation && prev && channelHasGps(ch.raw)) (notes.gpsKept = notes.gpsKept || []).push(number);
    if (col.has('APRS')) ch.aprsConfigIndex = lookup(aprsByName, String(col.get(r, 'APRS')).trim(), problems, F, line, 'aprs');
    if (!digital || !sameChannel || ch.mode < 2) ch.mode = digital ? 1 : 0;
    if (!sameChannel) ch.aes = 0; // the key of the channel that was there
    const raw = ch.raw;
    if (digital && !hasModeSettings(ch.mode)) {
      const cc = intStrict(col.get(r, 'Colour Code')), ts = col.get(r, 'Timeslot');
      if (!(cc >= 0 && cc <= 15) || (ts !== '1' && ts !== '2')) { bad(); continue; }
      ch.colorCode = cc; ch.ts2 = (ts === '2');
      ch.contact = lookup(contactByName, col.get(r, 'Contact'), problems, F, line, 'contact');
      ch.tgList = lookup(tglByName, col.get(r, 'TG List'), problems, F, line, 'tgList');
      if (col.has('DMR ID')) {
        const v = String(col.get(r, 'DMR ID')).trim();
        if (v === 'None' || v === '') raw[38] &= 0x7F;
        else {
          const id = intStrict(v);
          if (!(id >= 1 && id <= 16777215)) { bad(); continue; }
          raw[38] |= 0x80; raw[39] = (id >> 16) & 0xFF; raw[40] = (id >> 8) & 0xFF; raw[41] = id & 0xFF;
        }
      }
      if (col.has('TS1_TA_Tx') || col.has('TS2_TA_Tx ID')) {
        const a = col.has('TS1_TA_Tx') ? CSV_TA.indexOf(col.get(r, 'TS1_TA_Tx')) : (raw[48] & 3);
        const b = col.has('TS2_TA_Tx ID') ? CSV_TA.indexOf(col.get(r, 'TS2_TA_Tx ID')) : ((raw[48] >> 2) & 3);
        if (a < 0 || b < 0) { bad(); continue; }
        raw[48] = (raw[48] & ~0x0F) | a | (b << 2);
      }
    } else if (!digital) {
      const bw = col.get(r, 'Bandwidth (kHz)');
      const rt = textToTone(col.get(r, 'RX Tone')), tt = textToTone(col.get(r, 'TX Tone')), sq = sqlParse(col.get(r, 'Squelch'));
      if ((bw !== '25' && bw !== '12.5') || rt === null || tt === null || sq === null) { bad('tone'); continue; }
      ch.wide = (bw === '25'); ch.rxTone = rt; ch.txTone = tt; ch.sql = sq;
    }
    if (col.has('Latitude') || col.has('Longitude') || col.has('Use Location')) {
      const la = col.has('Latitude') ? latLonParse(col.get(r, 'Latitude'), 90) : [raw[29], raw[28], raw[26]];
      const lo = col.has('Longitude') ? latLonParse(col.get(r, 'Longitude'), 180) : [raw[36], raw[31], raw[30]];
      const use = col.has('Use Location') ? yesNo(col.get(r, 'Use Location')) : !!(raw[38] & 0x08);
      if (!la || !lo || use === null) { bad(); continue; }
      [raw[29], raw[28], raw[26]] = la; [raw[36], raw[31], raw[30]] = lo;
      raw[38] = (raw[38] & ~0x08) | (use ? 0x08 : 0);
    }
    ch.power = power;
    if (!hasModeSettings(ch.mode)) ch.rxOnly = rxOnly;
    ch.zoneSkip = zoneSkip; ch.allSkip = allSkip;
    ch.tot = Math.min(255, Math.floor(tot / 15));
    ch.vox = (vox === 'On'); ch.noBeep = noBeep; ch.noEco = noEco;
    ch.dirty = true;
    cp.channels.set(number, ch); cp.removed.channels.delete(number);
  }
  // Zones follow a channel by its number, so a renamed channel keeps its zones.
  for (const z of cp.zones.values()) { z.channels = z.channels.filter((n) => cp.channels.has(n)); z.dirty = true; }
}

function importZonesCsv(cp, rows, problems, col) {
  const F = 'Zones.csv';
  clearTable(cp, 'zones');
  const chByName = byNameUnique(cp.channels);
  const slots = [...col.at.keys()].map((k) => /^Channel(\d+)$/.exec(k)).filter((m) => m && +m[1] >= 1 && +m[1] <= M.ZONE_CH_MAX)
    .sort((a, b) => a[1] - b[1]).map((m) => m[0]);
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    const name = col.get(r, 'Zone Name');
    if (!name) { problems.push([F, line, 'value']); continue; }
    const z = cp.addZone();
    if (!z) { problems.push([F, line, 'full']); break; }
    z.name = cleanLabel(name, 16);
    for (const c of slots) {
      const n = lookup(chByName, col.get(r, c), problems, F, line, 'channel');
      if (n) z.channels.push(n);
    }
  }
}

// files: [{name, text}]. Imported in the order the references need: contacts, TG lists, channels, zones.
// Each file replaces its whole table, so call this on a copy of the codeplug (see editor importCsv):
// a file with a wrong header, missing columns, no rows or no valid row is reported in `fatal`.
// `ignored` collects columns that were not read ([file, names]).
function importCsvFiles(cp, files, problems, fatal, ignored = [], notes = {}) {
  const steps = [
    [/contacts/i, importContactsCsv, 'Contact Name', 'contacts', ['Contact Name', 'ID', 'ID Type'], (k) => CONTACT_COLUMNS.includes(k)],
    [/tg.?lists?/i, importTgListsCsv, 'TG List Name', 'tgLists', ['TG List Name'], (k) => k === 'TG List Name' || /^Contact\d+$/.test(k)],
    [/channels/i, importChannelsCsv, 'Channel Number', 'channels', CHANNEL_COLUMNS.slice(0, 22), (k) => CHANNEL_COLUMNS.includes(k)],
    [/zones/i, importZonesCsv, 'Zone Name', 'zones', ['Zone Name'], (k) => k === 'Zone Name' || /^Channel\d+$/.test(k)]];
  const done = [];
  for (const [re, fn, header, table, required, known] of steps) {
    const f = files.find((x) => re.test(x.name));
    if (!f) continue;
    const rows = csvParse(f.text).filter((r) => r.some((c) => String(c).trim() !== ''));
    const first = rows.length ? String(rows[0][0]).replace(/^\uFEFF/, '').trim() : '';
    if (!rows.length) { fatal.push([f.name, 'empty']); continue; }
    if (first !== header) { fatal.push([f.name, 'header', header]); continue; }
    if (rows.length < 2) { fatal.push([f.name, 'empty']); continue; }
    const col = columns(rows[0], required, known, fatal, f.name);
    if (!col) continue;
    if (col.ignored.length) ignored.push([f.name, col.ignored]);
    fn(cp, rows, problems, col, notes);
    if (!cp[table].size) { fatal.push([f.name, 'noValid']); continue; }
    done.push(f.name);
  }
  return done;
}
