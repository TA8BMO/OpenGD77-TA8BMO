// What the TA8BMO v2.1 firmware keeps in the radio beside the codeplug: the list of its "repeaters nearby" page, the SSTV pictures and
// the log of 5-Tone and DTMF calls. Layouts: rptList.h (repeaters.js), sstvGallery.h, callLog.c. Nothing else is written here.
'use strict';

Object.assign(CPS_TEXT.tr, {
  memNeeds: 'Bu bölüm, telsiz bağlıyken ve telsizde TA8BMO v2.1 ya da sonrası varken açılır.',
  memFlash: 'Bu telsizin belleği farklı; buraya yazılamaz.', memDbOver: 'Telsizdeki DMR ID veritabanı bu alanı da kaplıyor. Önce daha küçük bir veritabanı yaz.',
  memWriting: 'Yazılıyor: %{p}', memReading: 'Okunuyor: %{p}', memVerify: 'Yazılan geri okununca farklı çıktı (0x{at}). Yeniden dene.',
  rptHint: 'Telsizdeki "Yakındaki röleler" sayfası bu listeyi kullanır. Kendi CSV dosyanı seç: çağrı adı, RX, TX ya da kayma, ton, mod, enlem/boylam ya da locator sütunları yeter. RepeaterBook, CHIRP ve OpenGD77 dosyalarının sütun adları tanınır.',
  rptSample: 'Örnek CSV indir', rptPlace: 'Bulunduğun yer (locator, isteğe bağlı)', rptPlaceHint: 'Örnek: KN41. Telsize en çok {max} röle sığar; liste daha uzunsa buraya en yakın olanlar alınır.',
  rptWrite: 'Listeyi telsize yaz', rptRead: 'Telsizdekini indir', rptReady: '{n} röle hazır.', rptCut: 'Liste {all} röle; sana en yakın {n} tanesi yazılacak.', rptNeedPlace: 'Dosyada {n} röle var, telsize {max} sığar. Bulunduğun yerin locator’ını yaz, en yakınları alınsın.',
  rptBadPlace: 'Locator anlaşılmadı. Örnek: KN41 ya da KN41MA.', rptSkipped: 'Alınmayan satır: {n}', rptLine: '{line}. satır: {why}', rptMore: '… ve {n} satır daha', rptEmpty: 'Dosyada kullanılabilir röle yok.',
  rptWhy_frequency: 'frekans anlaşılmadı', rptWhy_band: 'frekans telsizin bandında değil', rptWhy_position: 'konum yok', rptWhy_name: 'ad yok', rptWhy_mode: 'mod tanınmadı', rptWhy_tone: 'ton anlaşılmadı', rptWhy_code: 'renk kodu / NAC / RAN anlaşılmadı',
  rptNoColumn: 'CSV’de şu sütun yok: {column}', rptTooMany: '{n} röle var, en çok {max} sığar.', rptConfirm: 'Telsizdeki röle listesi {n} röleyle değiştirilsin mi?', rptDone: '{n} röle yazıldı ve geri okunarak doğrulandı.', rptNone: 'Telsizde röle listesi yok.', rptSaved: '{n} röle indirildi.',
  sstvTitle: 'SSTV resimleri', sstvHint: 'Göndermek için telsize iki resim koyabilirsin (1 ve 2). Telsizin aldığı son 6 resmi de buradan indirebilirsin.',
  sstvPick: 'Gönderilecek resim', sstvFit: 'Yerleşim', sstvFits: ['Doldur (kenarlar kırpılır)', 'Sığdır (kenarlarda boşluk)'], sstvText: 'Resmin üstüne yazı (isteğe bağlı)', sstvTextAt: 'Yazının yeri', sstvTextPlaces: ['Üstte', 'Altta'],
  sstvName: 'Telsizde görünecek ad', sstvWrite1: '1. resme yaz', sstvWrite2: '2. resme yaz', sstvDelete: 'Sil', sstvRead: 'Telsizdeki resimleri göster', sstvBadFile: 'Bu dosya resim olarak açılamadı.',
  sstvConfirm: 'Telsizdeki {n}. gönderme resmi değiştirilsin mi?', sstvDeleteAsk: 'Telsizdeki {n}. gönderme resmi silinsin mi? Geri alınamaz.', sstvDone: '{n}. resim yazıldı ve geri okunarak doğrulandı.', sstvDeleted: '{n}. resim silindi.',
  sstvShown: 'Telsizde {rx} alınan, {tx} gönderilecek resim var.', sstvSlot: '{n}. gönderme resmi', sstvPng: 'PNG indir', sstvPart: 'yarım', sstvLocked: 'kilitli',
  logHint: 'Telsizin kaydettiği son 32 çağrıyı indirir. ADIF dosyasında çağrı adı yerine gelen kod yazar; kayıt programına almadan önce düzelt.', logCsv: 'CSV indir', logAdif: 'ADIF indir', logNone: 'Kayıtlı çağrı yok.', logDone: '{n} çağrı indirildi.', logNoTime: '{n} çağrı saati bilinmediği için ADIF’e konmadı.',
});
Object.assign(CPS_TEXT.en, {
  memNeeds: 'This part turns on while a radio with TA8BMO v2.1 or later is connected.',
  memFlash: 'This radio has another memory chip; nothing can be written there.', memDbOver: 'The DMR ID database in the radio takes this place too. Write a smaller one first.',
  memWriting: 'Writing: {p} %', memReading: 'Reading: {p} %', memVerify: 'What was read back differs (0x{at}). Try again.',
  rptHint: 'The radio’s "Repeaters nearby" page uses this list. Choose your own CSV: columns for the callsign, RX, TX or offset, tone, mode and latitude/longitude or locator are enough. The column names of RepeaterBook, CHIRP and OpenGD77 files are known.',
  rptSample: 'Download a sample CSV', rptPlace: 'Where you are (locator, optional)', rptPlaceHint: 'For example KN41. The radio holds {max} repeaters; from a longer list the nearest to here are taken.',
  rptWrite: 'Write the list to the radio', rptRead: 'Download the radio’s', rptReady: 'Repeaters ready: {n}.', rptCut: 'The list has {all} repeaters; the {n} nearest to you will be written.', rptNeedPlace: 'The file has {n} repeaters, the radio holds {max}. Enter the locator of where you are, and the nearest are taken.',
  rptBadPlace: 'Locator not understood. For example KN41 or KN41MA.', rptSkipped: 'Rows left out: {n}', rptLine: 'Row {line}: {why}', rptMore: '… and more rows: {n}', rptEmpty: 'No repeater in the file can be used.',
  rptWhy_frequency: 'frequency not understood', rptWhy_band: 'not in the radio’s bands', rptWhy_position: 'no position', rptWhy_name: 'no name', rptWhy_mode: 'mode not known', rptWhy_tone: 'tone not understood', rptWhy_code: 'colour code / NAC / RAN not understood',
  rptNoColumn: 'The CSV has no such column: {column}', rptTooMany: '{n} repeaters, {max} fit.', rptConfirm: 'Replace the repeater list in the radio? Repeaters in the new one: {n}.', rptDone: 'Written and checked by reading back. Repeaters: {n}.', rptNone: 'There is no repeater list in the radio.', rptSaved: 'Repeaters downloaded: {n}.',
  sstvTitle: 'SSTV pictures', sstvHint: 'You can put two pictures in the radio to be sent (1 and 2), and download the last 6 it received.',
  sstvPick: 'Picture to send', sstvFit: 'Layout', sstvFits: ['Fill (the edges are cut)', 'Fit (with borders)'], sstvText: 'Text on the picture (optional)', sstvTextAt: 'Place of the text', sstvTextPlaces: ['Top', 'Bottom'],
  sstvName: 'Name shown on the radio', sstvWrite1: 'Write as picture 1', sstvWrite2: 'Write as picture 2', sstvDelete: 'Delete', sstvRead: 'Show the radio’s pictures', sstvBadFile: 'This file cannot be opened as a picture.',
  sstvConfirm: 'Replace picture {n} to be sent in the radio?', sstvDeleteAsk: 'Delete picture {n} to be sent from the radio? This cannot be undone.', sstvDone: 'Picture {n} written and checked by reading it back.', sstvDeleted: 'Picture {n} deleted.',
  sstvShown: 'In the radio: received {rx}, to be sent {tx}.', sstvSlot: 'To be sent {n}', sstvPng: 'Download PNG', sstvPart: 'incomplete', sstvLocked: 'locked',
  logHint: 'Downloads the last 32 calls the radio logged. The ADIF file has the code received in the place of a callsign; correct it before a logbook takes it.', logCsv: 'Download CSV', logAdif: 'Download ADIF', logNone: 'No calls are logged.', logDone: 'Calls downloaded: {n}.', logNoTime: 'Without a known time, so not in the ADIF: {n}.',
});

// ---- the radio's memory ----

const MEM = {
  SECTOR: 4096, DB_AREA_1: 0x40000 - 12, DB_START_2: 0xD8000, DB_START_2_OVER_VOICE: 0xAF400, // uiUtilities.c, with the 128 KB offset of these radios
  GALLERY: 0xD68000, TX_SIZE: 0x29000, RX_START: 0xDBA000, RX_SIZE: 0xA000, RX_PLACES: 7, RX_SHOWN: 6, PIXELS: 256, W: 320, H: 256,
  LOG: 0x6600, LOG_ENTRIES: 32, LOG_RECORD: 32, YEAR_2020: 1577836800, // a clock behind that was never set
};

// Where the DMR ID database in the radio ends, from the 12 bytes at its start (dmrIDDatabaseEndAddress()); 0: there is none
function dmrDbEnd(head) {
  const length = (head[3] - 0x4A) & 0xFF, entries = new DataView(head.buffer, head.byteOffset, 12).getUint32(8, true);
  if (head[0] !== 0x49 || head[1] !== 0x64 || length === 0 || entries === 0) return 0;
  const total = entries * length, first = length * Math.floor(MEM.DB_AREA_1 / length);
  return total <= first ? DMR_DB_START + 12 + total : (head[2] === 0x6E ? MEM.DB_START_2_OVER_VOICE : MEM.DB_START_2) + (total - first);
}

async function memAllowed(link, start) {
  if (![0x4018, 0x7018].includes(cps.info.flashId)) throw toldError(t('memFlash')); // 16 MB
  if (dmrDbEnd(await link.read(AREA.FLASH, DMR_DB_START, 12)) > start) throw toldError(t('memDbOver'));
}

// bytes from start on, in sectors of the radio's own. The first sector, which says that the rest is there, is emptied first and
// written last: broken off half way there is nothing, never half of it.
async function memWrite(link, start, bytes, progress) {
  await withRadioHeld(link, () => memWriteSectors(link, start, bytes, progress));
}
async function memWriteSectors(link, start, bytes, progress) {
  const sectors = Math.ceil(bytes.length / MEM.SECTOR);
  const put = async (n, data) => {
    const at = start + n * MEM.SECTOR;
    await link.prepareSector(at / MEM.SECTOR);
    for (let pos = 0; pos < data.length; pos += WRITE_CHUNK) await link.sendData(at + pos, data.subarray(pos, pos + WRITE_CHUNK));
    await link.writeSector();
    const back = await link.read(AREA.FLASH, at, data.length), bad = data.findIndex((v, i) => v !== back[i]);
    if (bad >= 0) throw toldError(t('memVerify', { at: (at + bad).toString(16) }));
  };
  await put(0, new Uint8Array(MEM.SECTOR).fill(0xFF));
  for (let i = 1; i <= sectors; i++) {
    const n = i % sectors, data = new Uint8Array(MEM.SECTOR).fill(0xFF);
    data.set(bytes.subarray(n * MEM.SECTOR, (n + 1) * MEM.SECTOR));
    await put(n, data);
    progress(i, sectors);
  }
}

async function memRead(link, at, length, progress = () => {}) {
  const out = new Uint8Array(length);
  for (let pos = 0; pos < length; pos += 8192) {
    const n = Math.min(8192, length - pos);
    out.set(await link.read(AREA.FLASH, at + pos, n), pos);
    progress(pos + n, length);
  }
  return out;
}

// ---- SSTV pictures ----

// { seq, time, freq, w, h, rows, title, received, locked }, or null: what the radio takes for a picture (sstvGallery.c readPlace())
function sstvHeader(b, toSend) {
  const dv = new DataView(b.buffer, b.byteOffset, 64), p = { seq: dv.getUint32(4, true), time: dv.getUint32(8, true), freq: dv.getUint32(12, true),
    w: dv.getUint16(16, true), h: dv.getUint16(18, true), rows: dv.getUint16(20, true), received: !toSend };
  if (dv.getUint32(0, true) !== 0x31475353 || dv.getUint16(40, true) !== crc16(b.subarray(0, 40), 0x5935) || b[23] !== (toSend ? 2 : 1) || (!toSend && dv.getUint32(52, true) === 0) ||
      !p.w || p.w > (toSend ? MEM.W : 160) || !p.h || p.h > (toSend ? MEM.H : 120) || p.rows > p.h) return null;
  let gone = 0;
  for (let i = 0; i < 64; i++) gone += (b[44 + (i >> 3)] >> (i & 7)) & 1 ? 0 : 1;
  p.locked = !toSend && !!(gone & 1);
  p.title = String.fromCharCode(...b.subarray(24, 39)).replace(/[\0\xFF].*$/s, '');
  return p;
}

function sstvPixels(p, bytes) {
  p.rgba = new Uint8ClampedArray(p.w * p.h * 4);
  for (let i = 0; i < p.w * p.h; i++) {
    const v = i < p.w * p.rows ? bytes[i * 2] | (bytes[i * 2 + 1] << 8) : 0; // it broke off: black
    p.rgba.set([((v >> 11) * 255 / 31) | 0, (((v >> 5) & 63) * 255 / 63) | 0, ((v & 31) * 255 / 31) | 0, 255], i * 4);
  }
  return p;
}

// A place of the radio's with a picture to be sent, from 320 x 256 RGBA
function encodeSstv(rgba, title, seq, time) {
  const out = new Uint8Array(MEM.PIXELS + MEM.W * MEM.H * 2).fill(0xFF, 0, MEM.PIXELS), dv = new DataView(out.buffer);
  dv.setUint32(0, 0x31475353, true); dv.setUint32(4, seq, true); dv.setUint32(8, time, true); dv.setUint32(12, 0, true);
  dv.setUint16(16, MEM.W, true); dv.setUint16(18, MEM.H, true); dv.setUint16(20, MEM.H, true);
  out[22] = 0xFF; out[23] = 2;
  const name = cleanName(title, 15).replace(/[^ -~]/g, '');
  for (let i = 0; i < 16; i++) out[24 + i] = i < name.length ? name.charCodeAt(i) : 0;
  dv.setUint16(40, crc16(out.subarray(0, 40), 0x5935), true);
  for (let i = 0; i < MEM.W * MEM.H; i++) {
    const five = (v) => Math.round(v * 31 / 255), v = (five(rgba[i * 4]) << 11) | (Math.round(rgba[i * 4 + 1] * 63 / 255) << 5) | five(rgba[i * 4 + 2]);
    out[MEM.PIXELS + i * 2] = v & 0xFF; out[MEM.PIXELS + i * 2 + 1] = v >> 8;
  }
  return out;
}

const mem = { rpt: null, rptReady: false, picture: null };

function sstvDraw() {
  const canvas = $('memSstvCanvas'), c = canvas.getContext('2d', { willReadFrequently: true }), img = mem.picture;
  c.fillStyle = '#000'; c.fillRect(0, 0, MEM.W, MEM.H);
  canvas.hidden = !img;
  if (!img) return;
  const scale = ($('memSstvFit').value === '1' ? Math.min : Math.max)(MEM.W / img.width, MEM.H / img.height), w = img.width * scale, h = img.height * scale;
  c.imageSmoothingEnabled = true; c.imageSmoothingQuality = 'high';
  c.drawImage(img, (MEM.W - w) / 2, (MEM.H - h) / 2, w, h);
  const text = $('memSstvText').value.trim();
  if (text) {
    let size = 40;
    do { size -= 2; c.font = 'bold ' + size + 'px Arial, sans-serif'; } while (size > 12 && c.measureText(text).width > MEM.W - 16);
    const y = $('memSstvTextAt').value === '1' ? MEM.H - 10 : size + 6;
    c.textAlign = 'center'; c.lineJoin = 'round'; c.lineWidth = 5; c.strokeStyle = '#000'; c.fillStyle = '#fff';
    c.strokeText(text, MEM.W / 2, y); c.fillText(text, MEM.W / 2, y);
  }
}

function sstvCard(p, name) {
  const canvas = el('canvas', { width: String(p.w), height: String(p.h) });
  canvas.getContext('2d').putImageData(new ImageData(p.rgba, p.w, p.h), 0, 0);
  const about = [name || (p.time > MEM.YEAR_2020 && p.time !== 0xFFFFFFFF ? new Date(p.time * 1000).toLocaleString() : ''), p.freq && p.freq !== 0xFFFFFFFF ? (p.freq / 1e5).toFixed(3) + ' MHz' : '',
    p.title, p.rows < p.h ? t('sstvPart') : '', p.locked ? t('sstvLocked') : ''];
  return el('figure', {}, canvas, el('figcaption', {}, el('span', { text: about.filter(Boolean).join(' · ') }), el('button', { type: 'button', class: 'mini', 'data-i18n': 'sstvPng', text: t('sstvPng'), onclick: async () => {
    const times = p.w > 160 ? 1 : 2, big = el('canvas', { width: String(p.w * times), height: String(p.h * times) }), c = big.getContext('2d');
    c.imageSmoothingQuality = 'high'; c.drawImage(canvas, 0, 0, big.width, big.height);
    const png = await new Promise((r) => big.toBlob(r, 'image/png'));
    downloadBytes(await png.arrayBuffer(), 'sstv_' + String(p.received ? p.seq : 'tx_' + (p.title || p.seq)).replace(/[^\w-]+/g, '_') + '.png', 'image/png');
  } })));
}

async function sstvReadAll(link, status) {
  const places = [];
  for (let i = 0; i < MEM.RX_PLACES + 2; i++) {
    const toSend = i >= MEM.RX_PLACES, at = toSend ? MEM.GALLERY + (i - MEM.RX_PLACES) * MEM.TX_SIZE : MEM.RX_START + i * MEM.RX_SIZE;
    const p = sstvHeader(await link.read(AREA.FLASH, at, 64), toSend);
    if (p) places.push(Object.assign(p, { at, slot: toSend ? i - MEM.RX_PLACES + 1 : 0 }));
  }
  const all = [...places.filter((p) => p.received).sort((a, b) => b.seq - a.seq).slice(0, MEM.RX_SHOWN), ...places.filter((p) => !p.received)];
  const total = all.reduce((n, p) => n + p.w * p.rows * 2, 0) || 1;
  let done = 0;
  for (const p of all) {
    sstvPixels(p, await memRead(link, p.at + MEM.PIXELS, p.w * p.rows * 2, (n) => banner(status, '', t('memReading', { p: Math.floor((done + n) * 100 / total) }))));
    done += p.w * p.rows * 2;
  }
  return all;
}

// ---- the call log ----

function decodeCallLog(bytes) {
  const dv = new DataView(bytes.buffer, bytes.byteOffset), mark = MEM.LOG_ENTRIES * MEM.LOG_RECORD, calls = [];
  const cleared = dv.getUint32(mark, true) === 0x434C5231 ? dv.getUint32(mark + 4, true) : 0;
  for (let i = 0; i < mark; i += MEM.LOG_RECORD) {
    const seq = dv.getUint32(i, true), type = bytes[i + 12];
    if (bytes[i + 13] !== 0xC1 || bytes[i + 14] !== 0x5A || ![1, 2].includes(type) || !seq || seq === 0xFFFFFFFF || seq <= cleared) continue;
    const time = dv.getUint32(i + 4, true);
    calls.push({ seq, time: time > MEM.YEAR_2020 && time !== 0xFFFFFFFF ? time : 0, freq: dv.getUint32(i + 8, true), type: type === 1 ? '5-Tone' : 'DTMF', code: String.fromCharCode(...bytes.subarray(i + 16, i + 32)).replace(/\0.*$/s, '') });
  }
  return calls.sort((a, b) => b.seq - a.seq);
}

const csvText = (rows) => '\uFEFF' + rows.map((row) => row.map((v) => (/[",;\r\n]/.test(String(v)) ? '"' + String(v).replace(/"/g, '""') + '"' : v)).join(',')).join('\r\n') + '\r\n';
const logUtc = (time) => new Date(time * 1000).toISOString();
const callLogCsv = (calls) => csvText([['UTC', 'MHz', 'Type', 'Code'], ...calls.map((c) => [c.time ? logUtc(c.time).slice(0, 19).replace('T', ' ') : '', (c.freq / 1e5).toFixed(5), c.type, c.code])]);
function callLogAdif(calls) {
  const f = (name, v) => '<' + name + ':' + v.length + '>' + v;
  const band = (hz10) => (hz10 >= 14400000 && hz10 <= 14800000 ? '2m' : hz10 >= 42000000 && hz10 <= 45000000 ? '70cm' : '');
  return 'TA8BMO Web CPS\r\n' + f('ADIF_VER', '3.1.4') + f('PROGRAMID', 'TA8BMO Web CPS') + '<EOH>\r\n' + calls.filter((c) => c.time).map((c) => {
    const at = logUtc(c.time).replace(/[-:]/g, ''), b = band(c.freq);
    return f('CALL', c.code) + f('QSO_DATE', at.slice(0, 8)) + f('TIME_ON', at.slice(9, 15)) + (b ? f('BAND', b) : '') + f('FREQ', (c.freq / 1e5).toFixed(5)) + f('MODE', 'FM') + f('COMMENT', c.type + ' ' + c.code) + '<EOR>\r\n';
  }).join('');
}

// ---- repeaters ----

// Only the shape: places in the sea, calls nobody has
const RPT_SAMPLE = '\uFEFF' + ['Callsign,City,RX Frequency,TX Frequency,TX Tone,Mode,Colour Code,Latitude,Longitude,Locator',
  'XX0AAA,Sample FM,145.6500,145.0500,88.5,FM,,0.5000,0.5000,', 'XX0BBB,Sample DMR,438.9875,431.3875,,DMR,1,0.6000,0.4000,', 'XX0CCC B,Sample DSTAR,439.5625,431.9625,,D-STAR,,,,JJ00AA'].join('\r\n') + '\r\n';

function repeatersCsv(list) { // what parseRepeaters() reads back as the same list
  const f = (v) => (v / 1e5).toFixed(5), tone = (v) => (v < 0x8000 ? (v / 10).toFixed(1) : toneToText(v)), code = (r, mode, radix) => (r.mode === mode && r.code !== 0xFFFF ? r.code.toString(radix).toUpperCase() : '');
  return csvText([['Callsign', 'RX Frequency', 'TX Frequency', 'TX Tone', 'RX Tone', 'Mode', 'Colour Code', 'NAC', 'RAN', 'Module', 'Bandwidth (kHz)', 'Latitude', 'Longitude'],
    ...list.map((r) => [r.name, f(r.rx), f(r.tx), tone(r.txTone), tone(r.rxTone), RPT.MODES[r.mode] || '', code(r, 1, 10), code(r, 2, 16), code(r, 4, 10),
      r.mode === 6 ? ' ABCD'[(r.flags >> 4) & 7].trim() : '', (r.flags & 1) ? ((r.flags & 2) ? '25' : '12.5') : '', r.lat.toFixed(5), r.lon.toFixed(5)])]);
}

// The list as it will be written, or null with the reason shown
function rptChosen() {
  const status = $('memRptStatus'), all = mem.rpt?.list, typed = $('memRptPlace').value.trim();
  if (!all) return null;
  const place = typed ? rptLocator(typed) : null;
  if (typed && !place) { banner(status, 'error', t('rptBadPlace')); return null; }
  if (!all.length) { banner(status, 'error', t('rptEmpty')); return null; }
  if (all.length > RPT.MAX && !place) { banner(status, 'warn', t('rptNeedPlace', { n: all.length, max: RPT.MAX })); return null; }
  const list = place ? rptNearest(all, place) : all;
  banner(status, 'ok', list.length < all.length ? t('rptCut', { all: all.length, n: list.length }) : t('rptReady', { n: list.length }));
  return list;
}

function rptShow() {
  const bad = mem.rpt?.bad || [], box = $('memRptBad');
  mem.rptReady = !!rptChosen();
  box.replaceChildren(...(bad.length ? [el('summary', { text: t('rptSkipped', { n: bad.length }) }), ...bad.slice(0, 20).map((b) => el('div', { text: t('rptLine', { line: b.line, why: t('rptWhy_' + b.why) }) })),
    ...(bad.length > 20 ? [el('div', { text: t('rptMore', { n: bad.length - 20 }) })] : [])] : []));
  box.hidden = !bad.length;
  refreshMemory();
}

function refreshMemory() {
  const has = !!cps.info && supportsNewSettings(cps.info), ready = !!cps.link && !cps.busy && has;
  document.querySelectorAll('[data-mem]').forEach((b) => { b.disabled = !ready || (b.id === 'memRptWrite' && !mem.rptReady) || (/^memSstvWrite/.test(b.id) && !mem.picture); });
  document.querySelectorAll('.mem-needs').forEach((p) => { p.hidden = has; });
}

// ---- the page ----

function buildMemory() {
  const text = (tag, key, attrs) => el(tag, Object.assign({ 'data-i18n': key }, attrs)), button = (id, key) => text('button', key, { type: 'button', id, class: 'secondary', 'data-mem': '1' });
  const labelled = (key, input) => el('label', { class: 'field' }, text('span', key), input);
  const status = (id) => el('p', { id, class: 'banner', hidden: true, 'aria-live': 'polite' });
  const needs = () => text('p', 'memNeeds', { class: 'hint mem-needs' });
  const percent = (s, key) => (n, all) => banner(s, '', t(key, { p: Math.floor(n * 100 / all) }));
  document.querySelector('.extras-grid').append(
    el('section', { 'data-tool-page': 'repeaters' }, text('p', 'rptHint', { class: 'hint' }), el('input', { type: 'file', id: 'memRptFile', accept: '.csv,text/csv', 'aria-label': 'CSV' }), text('button', 'rptSample', { type: 'button', class: 'mini', id: 'memRptSample' }),
      labelled('rptPlace', el('input', { id: 'memRptPlace', autocomplete: 'off', maxlength: '8', placeholder: 'KN41' })), el('p', { class: 'hint', id: 'memRptPlaceHint' }),
      el('details', { id: 'memRptBad', class: 'hint', hidden: true }), el('div', { class: 'actions' }, button('memRptWrite', 'rptWrite'), button('memRptRead', 'rptRead')), needs(), status('memRptStatus')),
    el('section', { 'data-tool-page': 'calls' }, text('p', 'logHint', { class: 'hint' }), el('div', { class: 'actions' }, button('memLogCsv', 'logCsv'), button('memLogAdif', 'logAdif')), needs(), status('memLogStatus')),
    el('section', { 'data-tool-page': 'sstv', class: 'mem-wide' }, text('p', 'sstvHint', { class: 'hint' }), el('div', { class: 'mem-sstv' },
      el('div', {}, labelled('sstvPick', el('input', { type: 'file', id: 'memSstvFile', accept: 'image/*' })), el('div', { class: 'grid2' }, labelled('sstvFit', el('select', { id: 'memSstvFit' })), labelled('sstvName', el('input', { id: 'memSstvName', maxlength: '15', autocomplete: 'off' })),
        labelled('sstvText', el('input', { id: 'memSstvText', maxlength: '40', autocomplete: 'off' })), labelled('sstvTextAt', el('select', { id: 'memSstvTextAt' }))),
      el('div', { class: 'actions' }, button('memSstvWrite1', 'sstvWrite1'), button('memSstvWrite2', 'sstvWrite2'), button('memSstvRead', 'sstvRead'))),
      el('canvas', { id: 'memSstvCanvas', width: '320', height: '256', hidden: true })), needs(), status('memSstvStatus'), el('div', { id: 'memSstvShown', class: 'mem-pictures' })));

  $('memRptSample').addEventListener('click', () => downloadBytes(RPT_SAMPLE, 'repeaters_sample.csv', 'text/csv'));
  $('memRptFile').addEventListener('change', async (e) => {
    const file = e.target.files[0];
    mem.rpt = null; mem.rptReady = false;
    $('memRptBad').hidden = true;
    banner($('memRptStatus'), '', '');
    try {
      if (file) { mem.rpt = Object.assign(parseRepeaters(await file.text()), { title: file.name.replace(/\.[^.]*$/, '') }); rptShow(); }
    } catch (x) { banner($('memRptStatus'), 'error', errorText(x)); }
    refreshMemory();
  });
  $('memRptPlace').addEventListener('change', () => { if (mem.rpt) rptShow(); });
  $('memRptWrite').addEventListener('click', () => {
    const list = rptChosen(), s = $('memRptStatus');
    if (!list || !window.confirm(t('rptConfirm', { n: list.length }))) return;
    runExtraRadio(s, async (link) => {
      await memAllowed(link, RPT.START);
      await memWrite(link, RPT.START, encodeRepeaters(list, mem.rpt.title), percent(s, 'memWriting'));
      banner(s, 'ok', t('rptDone', { n: list.length }));
    });
  });
  $('memRptRead').addEventListener('click', () => {
    const s = $('memRptStatus');
    runExtraRadio(s, async (link) => {
      const head = await link.read(AREA.FLASH, RPT.START, RPT.FIRST), count = head[4] | (head[5] << 8);
      const list = head[0] === 0x52 && count <= RPT.MAX ? decodeRepeaters(await memRead(link, RPT.START, RPT.FIRST + count * RPT.RECORD, percent(s, 'memReading'))) : null;
      if (!list || !list.length) { banner(s, 'warn', t('rptNone')); return; }
      downloadBytes(repeatersCsv(list), 'repeaters_' + stamp() + '.csv', 'text/csv');
      banner(s, 'ok', t('rptSaved', { n: list.length }));
    });
  });

  for (const adif of [false, true]) {
    $(adif ? 'memLogAdif' : 'memLogCsv').addEventListener('click', () => {
      const s = $('memLogStatus');
      runExtraRadio(s, async (link) => {
        const calls = decodeCallLog(await link.read(AREA.EEPROM, MEM.LOG, MEM.LOG_ENTRIES * MEM.LOG_RECORD + 8)), timeless = adif ? calls.filter((c) => !c.time).length : 0;
        if (!calls.length) { banner(s, 'warn', t('logNone')); return; }
        if (timeless < calls.length) downloadBytes(adif ? callLogAdif(calls) : callLogCsv(calls), 'calls_' + stamp() + (adif ? '.adi' : '.csv'), 'text/plain');
        banner(s, timeless ? 'warn' : 'ok', [timeless < calls.length ? t('logDone', { n: calls.length - timeless }) : '', timeless ? t('logNoTime', { n: timeless }) : ''].filter(Boolean).join(' '));
      });
    });
  }

  $('memSstvFile').addEventListener('change', async (e) => {
    const file = e.target.files[0];
    mem.picture = null;
    banner($('memSstvStatus'), '', '');
    try {
      if (file) {
        mem.picture = await createImageBitmap(file); // turned the way the camera noted
        $('memSstvName').value = cleanName(file.name.replace(/\.[^.]*$/, ''), 15);
      }
    } catch { banner($('memSstvStatus'), 'error', t('sstvBadFile')); }
    sstvDraw(); refreshMemory();
  });
  for (const id of ['memSstvFit', 'memSstvText', 'memSstvTextAt']) $(id).addEventListener('input', sstvDraw);
  const place = (n) => MEM.GALLERY + (n - 1) * MEM.TX_SIZE;
  const remove = (n, card) => {
    const s = $('memSstvStatus');
    if (!window.confirm(t('sstvDeleteAsk', { n }))) return;
    runExtraRadio(s, async (link) => {
      await memAllowed(link, MEM.GALLERY);
      await memWrite(link, place(n), new Uint8Array(MEM.SECTOR).fill(0xFF), () => {});
      card.remove();
      banner(s, 'ok', t('sstvDeleted', { n }));
    });
  };
  for (const n of [1, 2]) {
    $('memSstvWrite' + n).addEventListener('click', () => {
      const s = $('memSstvStatus');
      if (!mem.picture || !window.confirm(t('sstvConfirm', { n }))) return;
      const rgba = $('memSstvCanvas').getContext('2d').getImageData(0, 0, MEM.W, MEM.H).data;
      runExtraRadio(s, async (link) => {
        await memAllowed(link, MEM.GALLERY);
        await memWrite(link, place(n), encodeSstv(rgba, $('memSstvName').value, n, Math.floor(Date.now() / 1000)), percent(s, 'memWriting'));
        $('memSstvShown').replaceChildren(); // what is shown there is the old one
        banner(s, 'ok', t('sstvDone', { n }));
      });
    });
  }
  $('memSstvRead').addEventListener('click', () => {
    const s = $('memSstvStatus');
    runExtraRadio(s, async (link) => {
      const all = await sstvReadAll(link, s);
      $('memSstvShown').replaceChildren(...all.map((p) => {
        const card = sstvCard(p, p.slot ? t('sstvSlot', { n: p.slot }) : '');
        if (p.slot) card.lastChild.append(el('button', { type: 'button', class: 'mini', 'data-i18n': 'sstvDelete', text: t('sstvDelete'), 'data-mem': '1', onclick: () => remove(p.slot, card) }));
        return card;
      }));
      banner(s, 'ok', t('sstvShown', { rx: all.filter((p) => p.received).length, tx: all.filter((p) => !p.received).length }));
    });
  });
}

// The texts that are not a plain [data-i18n]; setLang() asks for it
function memoryTexts() {
  for (const [id, key] of [['memSstvFit', 'sstvFits'], ['memSstvTextAt', 'sstvTextPlaces']]) {
    const s = $(id), v = s.value || '0';
    s.replaceChildren(...t(key).map((l, i) => el('option', { value: String(i), text: l })));
    s.value = v;
  }
  $('memRptPlaceHint').textContent = t('rptPlaceHint', { max: RPT.MAX });
  for (const id of ['memRptStatus', 'memSstvStatus', 'memLogStatus']) banner($(id), '', ''); // written in the old language
  if (mem.rpt) rptShow();
  if (typeof aesTexts === 'function') aesTexts();
  refreshMemory();
}
buildMemory();
