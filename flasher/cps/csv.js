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
    row.push(CSV_POWER[ch.power] || 'Master', (ch.rxOnly || ch.mode >= 2) ? 'Yes' : 'No', ch.zoneSkip ? 'Yes' : 'No', ch.allSkip ? 'Yes' : 'No',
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

function byName(map) {
  const out = new Map();
  for (const v of map.values()) if (!out.has(v.name)) out.set(v.name, v.number);
  return out;
}
// After a table is replaced, its numbers mean other things: follow the old references by name.
function remapper(oldMap, newMap) {
  const oldNames = new Map([...oldMap.values()].map((v) => [v.number, v.name]));
  const newByName = byName(newMap);
  return (n) => (oldNames.has(n) ? (newByName.get(oldNames.get(n)) || 0) : 0);
}
function clearTable(cp, key) {
  const old = new Map(cp[key]);
  for (const n of old.keys()) { cp[key].delete(n); cp.removed[key].add(n); }
  return old;
}

function importContactsCsv(cp, rows, problems) {
  const old = clearTable(cp, 'contacts');
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    if (r.length < 3) { problems.push(['Contacts.csv', line, 'columns']); continue; }
    const id = parseInt(r[1], 10);
    const type = { Group: 0, Private: 1, AllCall: 2 }[r[2]];
    if (!r[0] || !(id >= 1 && id <= 16777215) || type === undefined) { problems.push(['Contacts.csv', line, 'value']); continue; }
    const c = cp.addContact();
    if (!c) { problems.push(['Contacts.csv', line, 'full']); break; }
    c.name = cleanName(r[0], 16); c.id = id; c.callType = type;
    c.tsOverride = (r[3] === '1') ? 1 : ((r[3] === '2') ? 2 : 0);
  }
  const map = remapper(old, cp.contacts);
  for (const t of cp.tgLists.values()) { t.contacts = t.contacts.map(map).filter((n) => n); t.dirty = true; }
  for (const ch of cp.channels.values()) { const n = map(ch.contact); if (n !== ch.contact) { ch.contact = n; ch.dirty = true; } }
}

function importTgListsCsv(cp, rows, problems) {
  const old = clearTable(cp, 'tgLists');
  const contactByName = byName(cp.contacts);
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    if (!r[0]) { problems.push(['TG_Lists.csv', line, 'value']); continue; }
    const t = cp.addTgList();
    if (!t) { problems.push(['TG_Lists.csv', line, 'full']); break; }
    t.name = cleanName(r[0], 16);
    for (const name of r.slice(1, 1 + M.TGL_CONTACT_MAX)) {
      if (!name) continue;
      if (contactByName.has(name)) t.contacts.push(contactByName.get(name)); else problems.push(['TG_Lists.csv', line, 'contact', name]);
    }
  }
  const map = remapper(old, cp.tgLists);
  for (const ch of cp.channels.values()) { const n = map(ch.tgList); if (n !== ch.tgList) { ch.tgList = n; ch.dirty = true; } }
}

function importChannelsCsv(cp, rows, problems) {
  const old = clearTable(cp, 'channels');
  const contactByName = byName(cp.contacts);
  const tglByName = byName(cp.tgLists);
  const aprsByName = byName(cp.aprsProfiles);
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    if (r.length < 22) { problems.push(['Channels.csv', line, 'columns']); continue; }
    const number = parseInt(r[0], 10);
    const rx = parseFloat(r[3].replace(',', '.')), tx = parseFloat(r[4].replace(',', '.'));
    const digital = (r[2] === 'Digital');
    if (!(number >= 1 && number <= M.CH_MAX) || cp.channels.has(number) || !r[1] || !(rx > 0) || !(tx > 0) || (!digital && r[2] !== 'Analogue')) {
      problems.push(['Channels.csv', line, 'value']); continue;
    }
    // Keep fields not supplied by the CSV, including location.
    const prev = old.get(number);
    const ch = decodeChannel(prev ? new Uint8Array(prev.raw) : newChannelRaw(), number);
    ch.name = cleanName(r[1], 16); ch.rxHz = Math.round(rx * 1e5) * 10; ch.txHz = Math.round(tx * 1e5) * 10;
    ch.digital = digital;
    // Official CPS CSV has no All Mode columns. Preserve settings only for the
    // same channel, never let a new channel inherit the slot's old settings.
    const sameChannel = prev && prev.name === ch.name && prev.rxHz === ch.rxHz && prev.txHz === ch.txHz;
    if (!sameChannel) ch.aprsConfigIndex = 0;
    if (r[24] !== undefined) {
      const name = r[24].trim();
      ch.aprsConfigIndex = aprsByName.get(name) || 0;
      if (name && name !== 'None' && !ch.aprsConfigIndex) problems.push(['Channels.csv', line, 'aprs', name]);
    }
    if (!digital || !sameChannel || ch.mode < 2) ch.mode = digital ? 1 : 0;
    if (digital && ch.mode < 2) {
      const cc = parseInt(r[6], 10);
      if (cc >= 0 && cc <= 15) ch.colorCode = cc;
      ch.ts2 = (r[7] === '2');
      ch.contact = (r[8] && r[8] !== 'None') ? (contactByName.get(r[8]) || 0) : 0;
      if (r[8] && r[8] !== 'None' && !ch.contact) problems.push(['Channels.csv', line, 'contact', r[8]]);
      ch.tgList = (r[9] && r[9] !== 'None') ? (tglByName.get(r[9]) || 0) : 0;
      if (r[9] && r[9] !== 'None' && !ch.tgList) problems.push(['Channels.csv', line, 'tgList', r[9]]);
    } else if (!digital) {
      ch.wide = (r[5] === '25');
      const rt = textToTone(r[13]), tt = textToTone(r[14]), sq = sqlParse(r[15]);
      if (rt === null || tt === null || sq === null) problems.push(['Channels.csv', line, 'tone']);
      if (rt !== null) ch.rxTone = rt;
      if (tt !== null) ch.txTone = tt;
      if (sq !== null) ch.sql = sq;
    }
    const p = CSV_POWER.indexOf(r[16]);
    ch.power = (p >= 0) ? p : 0;
    if (ch.mode < 2) ch.rxOnly = (r[17] === 'Yes');
    ch.zoneSkip = (r[18] === 'Yes'); ch.allSkip = (r[19] === 'Yes');
    const tot = parseInt(r[20], 10);
    ch.tot = (tot > 0) ? Math.min(255, Math.floor(tot / 15)) : 0;
    ch.vox = (r[21] === 'On');
    if (r.length > 23) { ch.noBeep = (r[22] === 'Yes'); ch.noEco = (r[23] === 'Yes'); }
    ch.dirty = true;
    cp.channels.set(number, ch); cp.removed.channels.delete(number);
  }
  const map = remapper(old, cp.channels);
  for (const z of cp.zones.values()) { z.channels = z.channels.map(map).filter((n) => n); z.dirty = true; }
}

function importZonesCsv(cp, rows, problems) {
  clearTable(cp, 'zones');
  const chByName = byName(cp.channels);
  for (const [i, r] of rows.slice(1).entries()) {
    const line = i + 2;
    if (!r[0]) { problems.push(['Zones.csv', line, 'value']); continue; }
    const z = cp.addZone();
    if (!z) { problems.push(['Zones.csv', line, 'full']); break; }
    z.name = cleanName(r[0], 16);
    for (const name of r.slice(1, 1 + M.ZONE_CH_MAX)) {
      if (!name) continue;
      if (chByName.has(name)) z.channels.push(chByName.get(name)); else problems.push(['Zones.csv', line, 'channel', name]);
    }
  }
}

// files: [{name, text}]. Imported in the order the references need: contacts, TG lists, channels, zones.
// Each file replaces its whole table, so call this on a copy of the codeplug (see editor importCsv):
// a file with the wrong header, no rows or no valid row is reported in `fatal` and the copy is thrown away.
function importCsvFiles(cp, files, problems, fatal) {
  const steps = [[/contacts/i, importContactsCsv, 'Contact Name', 'contacts'], [/tg.?lists?/i, importTgListsCsv, 'TG List Name', 'tgLists'],
    [/channels/i, importChannelsCsv, 'Channel Number', 'channels'], [/zones/i, importZonesCsv, 'Zone Name', 'zones']];
  const done = [];
  for (const [re, fn, header, table] of steps) {
    const f = files.find((x) => re.test(x.name));
    if (!f) continue;
    const rows = csvParse(f.text).filter((r) => r.some((c) => String(c).trim() !== ''));
    const first = rows.length ? String(rows[0][0]).replace(/^\uFEFF/, '').trim() : '';
    if (!rows.length) { fatal.push([f.name, 'empty']); continue; }
    if (first !== header) { fatal.push([f.name, 'header', header]); continue; }
    if (rows.length < 2) { fatal.push([f.name, 'empty']); continue; }
    fn(cp, rows, problems);
    if (!cp[table].size) { fatal.push([f.name, 'noValid']); continue; }
    done.push(f.name);
  }
  return done;
}
