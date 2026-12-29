'use strict';

Object.assign(CPS_TEXT.tr, {
  dmrDb: 'DMR ID veritabanı', dmrDbWrite: 'Veritabanını telsize yaz',
  dmrDbHint: 'RADIO_ID, CALLSIGN ve isteğe bağlı NAME sütunlarını içeren CSV. Telsizdeki DMR ID listesinin yerini alır.',
  dmrDbConfirm: 'Telsizdeki DMR ID veritabanı {n} kayıtla değiştirilsin mi?',
  dmrDbPrefix: 'DMR ID öneki', dmrDbFetch: 'RadioID’den getir', dmrDbDownload: 'RadioID CSV dosyasını indir',
  dmrDbPrefixHint: 'Örneğin 286. Önek, RadioID sorgusuna ve içe aktarılan CSV’ye uygulanır. CSV’nin tamamını almak için alanı boş bırak.',
  dmrDbPrefixError: 'RadioID araması için 3–8 rakamlı bir DMR ID öneki gir.',
  dmrDbNoMatches: 'Bu DMR ID önekiyle eşleşen kayıt bulunamadı.',
  dmrDbFetching: 'RadioID listesi alınıyor…', dmrDbPage: 'RadioID sayfası {page} / {pages}',
  dmrDbFetchError: 'RadioID yanıtı alınamadı. Yerel Web CPS’i serve_cps.py ile açabilir veya RadioID CSV dosyasını burada içe aktarabilirsin.',
  dmrDbQueryTooLarge: 'Bu önek telsizin kapasitesinden fazla kayıt döndürüyor. Daha uzun bir önek gir.',
  clockSync: 'Saati eşitle', screenshot: 'Ekran görüntüsü al',
  radioToolsHint: 'Bu düğmeler telsiz bağlıyken açılır. Saati eşitle, telsizin saatini bilgisayarın saatine ayarlar; Ekran görüntüsü al, telsizin ekranını PNG olarak indirir.',
  clockSent: 'Bilgisayarın UTC saati telsize gönderildi.', screenshotDone: 'Ekran görüntüsü PNG olarak indirildi.',
  extrasReady: '{n} kayıt hazır.', extrasRow: '{n}. kayıt geçersiz.',
  extrasDbSize: 'DMR ID listesi {max} kaydı geçemez.',
  extrasProgress: '{done} / {total} bayt', extrasVerified: 'DMR ID veritabanı yazıldı ve geri okunarak doğrulandı.',
});
Object.assign(CPS_TEXT.en, {
  dmrDb: 'DMR ID database', dmrDbWrite: 'Write database to radio',
  dmrDbHint: 'CSV with RADIO_ID, CALLSIGN and optional NAME columns. Replaces the DMR ID list on the radio.',
  dmrDbConfirm: 'Replace the radio DMR ID database with {n} records?',
  dmrDbPrefix: 'DMR ID prefix', dmrDbFetch: 'Fetch from RadioID', dmrDbDownload: 'Download the RadioID CSV',
  dmrDbPrefixHint: 'For example, 286. The prefix filters RadioID queries and CSV imports. Leave it blank to use the whole CSV.',
  dmrDbPrefixError: 'Enter a numeric DMR ID prefix of 3–8 digits to search RadioID.',
  dmrDbNoMatches: 'No records matched this DMR ID prefix.',
  dmrDbFetching: 'Fetching the RadioID list…', dmrDbPage: 'RadioID page {page} / {pages}',
  dmrDbFetchError: 'RadioID could not be reached. Start the local Web CPS with serve_cps.py or import the RadioID CSV here.',
  dmrDbQueryTooLarge: 'This prefix returns more records than the radio can hold. Enter a longer prefix.',
  clockSync: 'Sync clock', screenshot: 'Capture screen',
  radioToolsHint: 'These buttons turn on while the radio is connected. Sync clock sets the radio\u2019s clock from the computer; Capture screen downloads the radio\u2019s screen as a PNG.',
  clockSent: 'Sent the computer’s UTC time to the radio.', screenshotDone: 'Downloaded the radio screen as PNG.',
  extrasReady: '{n} records ready.', extrasRow: 'Record {n} is invalid.',
  extrasDbSize: 'The DMR ID list is limited to {max} records.',
  extrasProgress: '{done} / {total} bytes', extrasVerified: 'The DMR ID database was written and verified by reading it back.',
});

const extras = { database: null, databaseLoading: false };

function extraCsv(text) {
  const [headers = [], ...rows] = csvParse(text);
  const columns = headers.map(value => value.toLowerCase().replace(/[^a-z0-9]/g, ''));
  return rows.map(row => (...aliases) => {
    const index = aliases.map(alias => columns.indexOf(alias)).find(pos => pos >= 0);
    return row[index]?.trim() ?? '';
  });
}

function extraRowError(index) {
  return toldError(t('extrasRow', { n: index + 1 }));
}

// STM32 MD-UV380/390, first DMR-ID flash bank. Each record has 4 BCD ID bytes and NUL-terminated text.
const DMR_DB_START = 0x50000;
const DMR_DB_CAPACITY = 0x40000;
const DMR_DB_HEADER = 12;
const DMR_DB_MIN_RECORD = 17; // room for the 4-byte ID, a 12-character callsign and NUL
const DMR_DB_MAX_RECORD = 54;
const DMR_DB_MAX = Math.floor((DMR_DB_CAPACITY - DMR_DB_HEADER) / DMR_DB_MIN_RECORD);
const RADIOID_PAGE_SIZE = 200;

function encodeExtraDmrDb(text, prefix = '') {
  const rows = extraCsv(text).map(read => ({
    id: read('radioid', 'dmrid', 'id'), call: read('callsign', 'call'), name: read('name', 'firstname'),
  }));
  return encodeExtraDmrRecords(rows.filter(record => record.id.startsWith(prefix)));
}

function encodeExtraDmrRecords(rows) {
  if (rows.length > DMR_DB_MAX) throw toldError(t('extrasDbSize', { max: DMR_DB_MAX }));
  if (!rows.length) throw toldError(t('dmrDbNoMatches'));
  const recordLength = Math.min(DMR_DB_MAX_RECORD, Math.floor((DMR_DB_CAPACITY - DMR_DB_HEADER) / rows.length));
  const records = new Map();
  rows.forEach(({ id: rawId, call: rawCall, name }, index) => {
    const id = Number(rawId);
    const call = rawCall.toUpperCase();
    if (!/^\d{1,8}$/.test(rawId) || id < 1 || id > 16777215 || !/^[A-Z0-9/-]{1,12}$/.test(call) || records.has(id)) throw extraRowError(index);
    records.set(id, cleanName([call, name].filter(Boolean).join(' '), recordLength - 5));
  });
  const bytes = new Uint8Array(DMR_DB_HEADER + records.size * recordLength);
  bytes.set([0x49, 0x64, 0, 0x4A + recordLength]);
  new DataView(bytes.buffer).setUint32(8, records.size, true);
  [...records].sort(([a], [b]) => a - b).forEach(([id, name], index) => {
    const offset = DMR_DB_HEADER + index * recordLength;
    bytes.set(toBcdBytes(id, 4).reverse(), offset);
    bytes.set(Uint8Array.from(name, char => char.charCodeAt(0)), offset + 4);
  });
  return { bytes, count: records.size };
}

async function fetchExtraDmrDb(prefix, progress) {
  const rows = [];
  const url = new URL('/api/radioid', window.location.href);
  url.searchParams.set('prefix', prefix);
  let pages = 1, count = 0;
  for (let page = 1; page <= pages; page++) {
    url.searchParams.set('page', page);
    let result;
    try {
      const response = await fetch(url, { credentials: 'omit', signal: AbortSignal.timeout(20000) });
      if (!response.ok) throw new Error(String(response.status));
      result = await response.json();
      if (!Array.isArray(result?.results) || !Number.isSafeInteger(result.count) || result.count < 0 ||
          !Number.isSafeInteger(result.pages) || result.pages < 0 || result.page !== page) throw new Error('RadioID response');
    } catch {
      throw toldError(t('dmrDbFetchError'));
    }
    if (result.count > DMR_DB_MAX || result.pages > Math.ceil(DMR_DB_MAX / RADIOID_PAGE_SIZE)) {
      throw toldError(t('dmrDbQueryTooLarge'));
    }
    if (page === 1) {
      pages = result.pages;
      count = result.count;
    } else if (pages !== result.pages || count !== result.count) {
      throw toldError(t('dmrDbFetchError'));
    }
    for (const record of result.results) {
      const id = String(record.id ?? record.radio_id ?? '');
      if (!id.startsWith(prefix)) throw toldError(t('dmrDbFetchError'));
      rows.push({
        id, call: String(record.callsign ?? '').trim(),
        name: String(record.name ?? [record.fname, record.lname].filter(Boolean).join(' ')).trim(),
      });
    }
    progress(page, pages);
  }
  if (rows.length !== count) throw toldError(t('dmrDbFetchError'));
  return encodeExtraDmrRecords(rows);
}

// With its CPS screen up, as while a codeplug is written: the radio collects a sector in the buffer its own settings are saved
// through, so nobody may work it meanwhile.
async function withRadioHeld(link, work) {
  try {
    for (const n of [0, 1, 3]) await link.command(n);
    return await work();
  } finally {
    try { await link.command(5); await link.command(7); } catch (e) { /* the radio may be gone */ }
  }
}

async function writeExtraDmrDb(link, bytes, status) {
  // Send the header sector last, once the rest of the records have been verified. The old one is blanked first: with the
  // connection lost in between the radio has no list, and does not show names out of half a new one
  const blank = new Uint8Array(4096).fill(0xFF);
  await link.prepareSector(DMR_DB_START / 4096);
  for (let pos = 0; pos < blank.length; pos += WRITE_CHUNK) await link.sendData(DMR_DB_START + pos, blank.subarray(pos, pos + WRITE_CHUNK));
  await link.writeSector();
  const offsets = [];
  for (let offset = 4096; offset < bytes.length; offset += 4096) offsets.push(offset);
  offsets.push(0);
  let done = 0;
  for (const offset of offsets) {
    const address = DMR_DB_START + offset;
    const data = bytes.subarray(offset, offset + 4096);
    await link.prepareSector(address / 4096);
    for (let pos = 0; pos < data.length; pos += WRITE_CHUNK) {
      await link.sendData(address + pos, data.subarray(pos, pos + WRITE_CHUNK));
    }
    await link.writeSector();
    const readback = await link.read(AREA.FLASH, address, data.length);
    if (!readback.every((value, i) => value === data[i])) throw new Error('DMR ID · 0x' + address.toString(16));
    done += data.length;
    banner(status, '', t('extrasProgress', { done, total: bytes.length }));
  }
}

// Radio types the clock and screen buttons serve: 6 = MD-UV380/390, 8 and 10 = Baofeng DM-1701 / RT84, 9 = MD-2017.
const EXTRA_RADIO_TYPES = [6, 8, 9, 10];
const isDm1701 = (radioType) => radioType === 8 || radioType === 10;

async function captureExtraScreen(link) {
  const { features, radioType } = await link.radioInfo();
  const inverse = (features & 1) ? 0xFFFF : 0;
  const canvas = document.createElement('canvas');
  canvas.width = 160;
  // The DM-1701 screen has 120 rows. Its firmware answers the first 8 rows (2560 bytes) with white,
  // and a read that starts there comes back all white, so start reading after them.
  const skipRows = isDm1701(radioType) ? 8 : 0;
  canvas.height = 128 - skipRows;
  const ctx = canvas.getContext('2d');
  const pixels = ctx.createImageData(canvas.width, canvas.height);
  const bytes = await link.read(AREA.DISPLAY, skipRows * canvas.width * 2, canvas.width * canvas.height * 2);
  for (let i = 0; i < bytes.length; i += 2) {
    const rgb = ((bytes[i] << 8) | bytes[i + 1]) ^ inverse;
    const pixel = i * 2;
    pixels.data[pixel] = Math.round((rgb >> 11) * 255 / 31);
    pixels.data[pixel + 1] = Math.round(((rgb >> 5) & 63) * 255 / 63);
    pixels.data[pixel + 2] = Math.round((rgb & 31) * 255 / 31);
    pixels.data[pixel + 3] = 255;
  }
  ctx.putImageData(pixels, 0, 0);
  const png = await new Promise(resolve => canvas.toBlob(resolve, 'image/png'));
  if (!png) throw new Error('PNG');
  downloadBytes(await png.arrayBuffer(), 'opengd77_' + stamp() + '.png', 'image/png');
}

function refreshExtras() {
  for (const id of ['extraClock', 'extraCapture', 'extraDbWrite']) {
    // The DMR ID database is at the same address in all these models' firmware (uiUtilities.c)
    $(id).disabled = !cps.link || !EXTRA_RADIO_TYPES.includes(cps.info?.radioType) || cps.busy ||
      (id === 'extraDbWrite' && (!extras.database || extras.databaseLoading));
  }
  for (const id of ['extraDbFetch', 'extraDbFile', 'extraDbPrefix']) {
    $(id).disabled = cps.busy || extras.databaseLoading;
  }
  refreshMemory();
}

async function runExtraRadio(status, action) {
  if (!cps.link || cps.busy) return;
  const link = cps.link;
  cps.busy = true;
  setConnected(true);
  banner(status, '', '');
  try {
    await action(link);
  } catch (error) {
    banner(status, 'error', errorText(error));
  } finally {
    cps.busy = false;
    setConnected(!!cps.link);
  }
}

function initExtras() {
  $('extraDbFile').addEventListener('change', async event => {
    const status = $('extraDbStatus');
    const file = event.target.files[0];
    if (!file) return;
    extras.databaseLoading = true;
    extras.database = null;
    refreshExtras();
    try {
      const prefix = $('extraDbPrefix').value.trim();
      if (prefix && !/^\d{3,8}$/.test(prefix)) throw toldError(t('dmrDbPrefixError'));
      extras.database = encodeExtraDmrDb(await file.text(), prefix);
      banner(status, 'ok', t('extrasReady', { n: extras.database.count }));
    } catch (error) {
      banner(status, 'error', error.message);
    } finally {
      event.target.value = '';
      extras.databaseLoading = false;
      refreshExtras();
    }
  });
  $('extraDbPrefix').addEventListener('input', () => {
    extras.database = null;
    banner($('extraDbStatus'), '', '');
    refreshExtras();
  });
  // RadioID does not answer other sites' browser requests (no CORS), so the fetch only works
  // through serve_cps.py on this computer. On the public site the CSV download + import is the way.
  if (!['127.0.0.1', 'localhost', '[::1]'].includes(location.hostname)) $('extraDbFetch').style.display = 'none';
  $('extraDbFetch').addEventListener('click', async () => {
    const status = $('extraDbStatus');
    const prefix = $('extraDbPrefix').value.trim();
    if (!/^\d{3,8}$/.test(prefix)) return banner(status, 'error', t('dmrDbPrefixError'));
    extras.database = null;
    extras.databaseLoading = true;
    refreshExtras();
    banner(status, '', t('dmrDbFetching'));
    try {
      extras.database = await fetchExtraDmrDb(prefix, (page, pages) => {
        banner(status, '', t('dmrDbPage', { page, pages }));
      });
      banner(status, 'ok', t('extrasReady', { n: extras.database.count }));
    } catch (error) {
      banner(status, 'error', error.message);
    } finally {
      extras.databaseLoading = false;
      refreshExtras();
    }
  });
  $('extraDbWrite').addEventListener('click', () => {
    const db = extras.database;
    if (!db || !window.confirm(t('dmrDbConfirm', { n: db.count }))) return;
    const status = $('extraDbStatus');
    runExtraRadio(status, async link => {
      await withRadioHeld(link, () => writeExtraDmrDb(link, db.bytes, status));
      // Restart refreshes the ID cache on platforms using the second flash offset.
      await link.command(6, 1);
      await link.close();
      cps.link = null;
      cps.info = null;
      banner($('connectStatus'), '', '');
      banner(status, 'ok', t('extrasVerified'));
    });
  });
  const status = $('extraRadioStatus');
  $('extraClock').addEventListener('click', () => runExtraRadio(status, async link => {
    await link.setUtcClock();
    banner(status, 'ok', t('clockSent'));
  }));
  $('extraCapture').addEventListener('click', () => runExtraRadio(status, async link => {
    await captureExtraScreen(link);
    banner(status, 'ok', t('screenshotDone'));
  }));
}
